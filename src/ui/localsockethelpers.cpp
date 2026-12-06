#include "include/localsockethelpers.h"

#include <QDebug>
#include <QDir>
#include <QLocalServer>
#include <QLocalSocket>
#include <QPointer>
#include <QStandardPaths>

#include <memory>

QLocalSocket* LocalSocketHelpers::probe(
    QObject* owner, const QString& serverName, const std::function<bool(QLocalSocket*)>& handshake)
{
    auto socket = std::make_unique<QLocalSocket>(owner);
    socket->connectToServer(serverName);
    if (!socket->waitForConnected(2000) || !handshake(socket.get())) {
        return nullptr;
    }
    return socket.release();
}

void LocalSocketHelpers::deleteOnDisconnect(QLocalSocket* socket)
{
    if (socket == nullptr) {
        return;
    }
    QObject::connect(socket, &QLocalSocket::disconnected, socket, &QObject::deleteLater);
}

QString LocalSocketHelpers::privateServerName(const QString& name)
{
#ifdef Q_OS_WIN
    return name;
#else
    const QString runtimeDirectory = QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation);
    if (runtimeDirectory.isEmpty())
        return name;
    return QDir(runtimeDirectory).filePath(name);
#endif
}

bool LocalSocketHelpers::listenPrivately(QLocalServer* server, const QString& name)
{
    server->setSocketOptions(QLocalServer::UserAccessOption);
    QLocalServer::removeServer(name);
    if (server->listen(name))
        return true;

    qWarning() << "Cannot listen on local socket" << name << ":" << server->errorString();
    return false;
}
