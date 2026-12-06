#ifndef EXTENSIONSSERVER_H
#define EXTENSIONSSERVER_H

#include "include/Extensions/runtimesupport.h"

#include <QHash>
#include <QLocalServer>
#include <QObject>
#include <QtPromise>

#include <deque>
#include <memory>

#include <optional>

namespace Extensions {

class ExtensionsServer : public QObject {
    Q_OBJECT
public:
    explicit ExtensionsServer(QSharedPointer<RuntimeSupport> extensionsRTS, QObject* parent = 0);
    ~ExtensionsServer();
    bool startServer(QString name);
    void broadcastMessage(const QJsonObject& message);
    QSharedPointer<RuntimeSupport> runtimeSupport();
    QString socketPath();

signals:

public slots:

private slots:
    void on_newConnection();

private:
    QSharedPointer<RuntimeSupport> m_extensionsRTS;
    QLocalServer* m_server;
    QString m_bufferedData = "";
    QList<QLocalSocket*> m_sockets;

    void on_clientMessage(QLocalSocket* socket);
    void on_socketDisconnected(QLocalSocket* socket);

    /**
     * @brief Queues the reply to a request; it is sent once it and all earlier replies of the socket are ready.
     *        Extensions match replies to requests by their order, and some replies wait for an editor page.
     * @param socket Connection of the extension that sent the request.
     * @param reply The reply, from RuntimeSupport::handleRequest().
     */
    void queueReply(QLocalSocket* socket, QtPromise::QPromise<QJsonObject> reply);

    /** Sends the replies at the front of a socket's queue that are ready, in order. */
    void sendReadyReplies(QLocalSocket* socket);

    /** Replies per socket in request order; an empty optional is a reply that is not ready yet. */
    QHash<QLocalSocket*, std::deque<std::shared_ptr<std::optional<QJsonObject>>>> m_pendingReplies;
    void sendMessage(QLocalSocket* socket, const QJsonObject& message);
};

} // namespace Extensions

#endif // EXTENSIONSSERVER_H
