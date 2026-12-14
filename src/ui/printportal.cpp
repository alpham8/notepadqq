#include "include/printportal.h"

#include <QDBusArgument>
#include <QDBusConnectionInterface>
#include <QDBusMessage>
#include <QDBusMetaType>
#include <QDBusObjectPath>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDBusUnixFileDescriptor>
#include <QFile>
#include <QHash>
#include <QMarginsF>
#include <QPageSize>
#include <QSizeF>

#include <functional>

namespace {

const QString kPrintInterface = QStringLiteral("org.freedesktop.portal.Print");
const QString kRequestInterface = QStringLiteral("org.freedesktop.portal.Request");
/** Response code of a request the user cancelled. */
constexpr uint kResponseCancelled = 1;

/**
 * @brief Waits for the Response signal of one portal request; QtDBus needs a QObject slot for that.
 *
 * The portal names the request's path only in its answer to the call, and the Response can arrive before that answer
 * is handled. So the listener hears the Response of every request and keeps those that came early, until it knows
 * its own path (setRequestPath()). It handles its own response once, then deletes itself.
 */
class ResponseListener : public QObject {
    Q_OBJECT

public:
    /** @param onResponse Called with the response code and the results. */
    explicit ResponseListener(std::function<void(uint, const QVariantMap&)> onResponse)
        : m_onResponse(std::move(onResponse))
    {
    }

    /** The path of this listener's request, from the answer to the call. */
    void setRequestPath(const QString& path)
    {
        m_requestPath = path;
        const auto early = m_early.constFind(path);
        if (early != m_early.cend())
            deliver(early->first, early->second);
    }

public slots:
    /** The Response signal of any request of the portal; message tells which request it belongs to. */
    void onResponse(uint response, const QVariantMap& results, const QDBusMessage& message)
    {
        if (m_requestPath.isEmpty())
            m_early.insert(message.path(), qMakePair(response, results));
        else if (message.path() == m_requestPath)
            deliver(response, results);
    }

private:
    void deliver(uint response, const QVariantMap& results)
    {
        if (m_isDone)
            return;
        m_isDone = true;
        m_onResponse(response, results);
        deleteLater();
    }

    std::function<void(uint, const QVariantMap&)> m_onResponse;
    QString m_requestPath;
    /** Responses that came before the request's path was known, by path; at most the few requests running. */
    QHash<QString, QPair<uint, QVariantMap>> m_early;
    bool m_isDone = false;
};

/** A nested a{sv} of a portal answer, which QtDBus hands over as a QDBusArgument. */
QVariantMap toMap(const QVariant& value)
{
    if (value.canConvert<QDBusArgument>())
        return qdbus_cast<QVariantMap>(value.value<QDBusArgument>());
    return value.toMap();
}

/** Counts the requests of this process, for handle tokens that differ from each other. */
int nextRequestNumber()
{
    static int number = 0;
    return ++number;
}

} // namespace

PrintPortal::PrintPortal(const QDBusConnection& connection, const QString& service, QObject* parent)
    : QObject(parent)
    , m_connection(connection)
    , m_service(service)
{
}

bool PrintPortal::isAvailableOnSessionBus()
{
    QDBusConnection bus = QDBusConnection::sessionBus();
    return bus.isConnected() && bus.interface() != nullptr && bus.interface()->isServiceRegistered(kDesktopService);
}

QtPromise::QPromise<PrintPortal::Preparation> PrintPortal::prepare(const QString& title, const QString& parentWindow)
{
    const QVariantList arguments{parentWindow, title, QVariantMap(), QVariantMap(), QVariantMap{{"modal", true}}};
    return request(QStringLiteral("PreparePrint"), arguments).then([](const QPair<uint, QVariantMap>& answer) {
        Preparation preparation;
        if (answer.first == kResponseCancelled) {
            preparation.cancelled = true;
            return preparation;
        }
        if (answer.first != 0)
            throw std::runtime_error("The print dialog failed");
        preparation.token = answer.second.value("token").toUInt();
        preparation.pageLayout = pageLayoutFrom(toMap(answer.second.value("page-setup")));
        return preparation;
    });
}

QtPromise::QPromise<bool> PrintPortal::print(
    const QString& title, const QString& pdfPath, quint32 token, const QString& parentWindow)
{
    QFile pdf(pdfPath);
    if (!pdf.open(QIODevice::ReadOnly))
        return QtPromise::QPromise<bool>::reject(std::runtime_error("The PDF cannot be read"));

    // The descriptor is duplicated for the message, so the file may close when this function returns.
    const QDBusUnixFileDescriptor descriptor(pdf.handle());
    const QVariantList arguments{parentWindow,
        title,
        QVariant::fromValue(descriptor),
        QVariantMap{{"modal", true}, {"token", QVariant::fromValue<uint>(token)}}};
    return request(QStringLiteral("Print"), arguments).then([](const QPair<uint, QVariantMap>& answer) {
        if (answer.first == kResponseCancelled)
            return false;
        if (answer.first != 0)
            throw std::runtime_error("Printing failed");
        return true;
    });
}

QPageLayout PrintPortal::pageLayoutFrom(const QVariantMap& pageSetup)
{
    const double width = pageSetup.value("Width").toDouble();
    const double height = pageSetup.value("Height").toDouble();
    const QPageSize size =
        width > 0 && height > 0
            ? QPageSize(QSizeF(width, height), QPageSize::Millimeter, QString(), QPageSize::FuzzyMatch)
            : QPageSize(QPageSize::A4);
    const QPageLayout::Orientation orientation = pageSetup.value("Orientation").toString().contains("landscape")
                                                     ? QPageLayout::Landscape
                                                     : QPageLayout::Portrait;
    const QMarginsF margins(pageSetup.value("MarginLeft").toDouble(),
        pageSetup.value("MarginTop").toDouble(),
        pageSetup.value("MarginRight").toDouble(),
        pageSetup.value("MarginBottom").toDouble());
    return QPageLayout(size, orientation, margins, QPageLayout::Millimeter);
}

QtPromise::QPromise<QPair<uint, QVariantMap>> PrintPortal::request(const QString& method, QVariantList arguments)
{
    const QString token = QStringLiteral("notepadqq%1").arg(nextRequestNumber());
    QVariantMap options = arguments.last().toMap();
    options.insert("handle_token", token);
    arguments.last() = options;

    QDBusConnection connection = m_connection;
    const QString service = m_service;
    return QtPromise::QPromise<QPair<uint, QVariantMap>>(
        [connection, service, method, arguments](const QtPromise::QPromiseResolve<QPair<uint, QVariantMap>>& resolve,
            const QtPromise::QPromiseReject<QPair<uint, QVariantMap>>& reject) mutable {
            auto* listener = new ResponseListener(
                [resolve](uint response, const QVariantMap& results) { resolve(qMakePair(response, results)); });
            // Listening before the call: the Response can arrive before the answer that names the request.
            connection.connect(service,
                QString(),
                kRequestInterface,
                "Response",
                listener,
                SLOT(onResponse(uint, QVariantMap, QDBusMessage)));

            QDBusMessage call = QDBusMessage::createMethodCall(service, kDesktopPath, kPrintInterface, method);
            call.setArguments(arguments);
            auto* watcher = new QDBusPendingCallWatcher(connection.asyncCall(call), listener);
            QObject::connect(watcher,
                &QDBusPendingCallWatcher::finished,
                listener,
                [listener, reject](QDBusPendingCallWatcher* done) {
                    const QDBusPendingReply<QDBusObjectPath> reply = *done;
                    done->deleteLater();
                    if (reply.isError()) {
                        listener->deleteLater();
                        reject(std::runtime_error(reply.error().message().toStdString()));
                        return;
                    }
                    listener->setRequestPath(reply.value().path());
                });
        });
}

#include "printportal.moc"
