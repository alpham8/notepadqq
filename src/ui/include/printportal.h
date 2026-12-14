#ifndef PRINTPORTAL_H
#define PRINTPORTAL_H

#include <QDBusConnection>
#include <QObject>
#include <QPageLayout>
#include <QString>
#include <QVariantMap>
#include <QtPromise>

/**
 * @brief Prints through the desktop's print portal (org.freedesktop.portal.Print of xdg-desktop-portal), which
 *        shows the desktop's own print dialog, as KDE's and GNOME's editors do.
 *
 * Printing takes two steps: prepare() shows the dialog and returns the page setup the user chose, together with a
 * token; the caller renders the document as a PDF in that page layout, and print() hands the PDF to the portal with
 * the token. Each portal call answers with a request object, whose Response signal carries the result.
 *
 * The portal is reached over the connection given to the constructor: the session bus for Notepadqq, a private
 * peer-to-peer connection for tests.
 */
class PrintPortal : public QObject {
    Q_OBJECT

public:
    /** The portal's service on the session bus, and the object that offers the Print interface. */
    static constexpr const char* kDesktopService = "org.freedesktop.portal.Desktop";
    static constexpr const char* kDesktopPath = "/org/freedesktop/portal/desktop";

    /** What the print dialog returned. */
    struct Preparation {
        bool cancelled = false; ///< The user closed the dialog without printing; nothing else is set then.
        quint32 token = 0;      ///< Identifies the dialog's choices for print().
        QPageLayout pageLayout; ///< Paper, orientation and margins chosen in the dialog.
    };

    /**
     * @param connection Connection the portal is reached over.
     * @param service Bus name of the portal; empty on a peer-to-peer connection.
     * @param parent Owning object, if any.
     */
    PrintPortal(const QDBusConnection& connection, const QString& service, QObject* parent = nullptr);

    /**
     * @brief Whether the session bus has a desktop portal; if not, printing has to go another way.
     * @return True if the portal's service is registered.
     */
    static bool isAvailableOnSessionBus();

    /**
     * @brief Shows the desktop's print dialog.
     * @param title Title of the print job, such as the document's name.
     * @param parentWindow Window the dialog belongs to, as the portal names windows ("x11:<id>"); may be empty.
     * @return Settles with the user's choice; rejected if the portal fails or does not answer.
     */
    QtPromise::QPromise<Preparation> prepare(const QString& title, const QString& parentWindow);

    /**
     * @brief Prints a PDF with the choices of a prepare() call.
     * @param title Title of the print job.
     * @param pdfPath The PDF to print, rendered in the page layout prepare() returned.
     * @param token The token prepare() returned.
     * @param parentWindow Window a dialog of the portal would belong to; may be empty.
     * @return Settles with true once the job was handed to the printer, false if the user cancelled; rejected if the
     *         file cannot be read or the portal fails.
     */
    QtPromise::QPromise<bool> print(
        const QString& title, const QString& pdfPath, quint32 token, const QString& parentWindow);

    /**
     * @brief The page layout of a page setup as the portal describes it (the keys of a GTK page setup).
     * @param pageSetup Width and Height of the paper and the four margins in millimetres, and Orientation
     *        ("portrait", "landscape", "reverse_portrait" or "reverse_landscape").
     * @return The layout; A4 portrait with the given margins where paper size or orientation are missing.
     */
    static QPageLayout pageLayoutFrom(const QVariantMap& pageSetup);

private:
    /**
     * @brief Calls a portal method that answers with a request object, and waits for the request's Response.
     * @param method Method of the Print interface.
     * @param arguments Its arguments; the options are the last one, which gets a handle token here.
     * @return Settles with the response code (0 success, 1 cancelled, 2 other) and the results; rejected if the call
     *         fails.
     */
    QtPromise::QPromise<QPair<uint, QVariantMap>> request(const QString& method, QVariantList arguments);

    QDBusConnection m_connection;
    QString m_service;
};

#endif // PRINTPORTAL_H
