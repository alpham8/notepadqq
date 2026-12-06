#include "include/dbusactivation.h"

#include <QDBusConnectionInterface>
#include <QDBusMessage>
#include <QDBusReply>
#include <QDebug>

#if defined(Q_OS_UNIX)
#include <unistd.h>
#endif

namespace {

/** How long a newly started process waits for the running instance to accept its command line. */
constexpr int kCallTimeoutMs = 5000;

} // namespace

DBusActivation::DBusActivation(const QDBusConnection& connection, const QString& serviceName, QObject* parent)
    : QObject(parent)
    , m_connection(connection)
    , m_serviceName(serviceName)
{
}

bool DBusActivation::registerInstance()
{
    if (!m_connection.isConnected())
        return false;

    // Export first, so that a process that finds the name can call receive() right away.
    if (!m_connection.registerObject(kObjectPath, this, QDBusConnection::ExportScriptableSlots))
        return false;

    if (m_connection.registerService(m_serviceName))
        return true;

    m_connection.unregisterObject(kObjectPath);
    return false;
}

bool DBusActivation::sendToRunningInstance(const QString& workingDirectory, const QStringList& arguments)
{
    if (!m_connection.isConnected() || !isOwnedBySameUser())
        return false;

    QDBusMessage call =
        QDBusMessage::createMethodCall(m_serviceName, kObjectPath, kInterfaceName, QStringLiteral("receive"));
    call << workingDirectory << arguments;

    const QDBusMessage reply = m_connection.call(call, QDBus::Block, kCallTimeoutMs);
    return reply.type() == QDBusMessage::ReplyMessage;
}

bool DBusActivation::isOwnedBySameUser() const
{
#if defined(Q_OS_UNIX)
    const QDBusReply<uint> ownerUid = m_connection.interface()->serviceUid(m_serviceName);
    return ownerUid.isValid() && ownerUid.value() == ::getuid();
#else
    return true;
#endif
}

void DBusActivation::receive(const QString& workingDirectory, const QStringList& arguments)
{
    if (arguments.isEmpty()) {
        qWarning() << "Ignored a D-Bus activation without a command line.";
        return;
    }

    emit receivedArguments(workingDirectory, arguments);
}
