#ifndef LOCALCOMMUNICATION_H
#define LOCALCOMMUNICATION_H

#include <QLocalSocket>
#include <QString>

/**
 * @brief Send and receive messages through local sockets.
 *
 * Every message is sent as a fixed-width decimal header with the body size, followed by the body. Receivers
 * never wait forever: the blocking functions give up after a timeout or when the peer disconnects, and
 * readAvailableMessage() lets an event-driven receiver consume only messages that have fully arrived.
 */
class LocalCommunication {
public:
    /**
     * @brief Result of readAvailableMessage().
     *
     * Complete: a whole message was read and removed from the socket.
     * Incomplete: the next message has not fully arrived yet; nothing was consumed.
     * Invalid: the header is not a valid message size; the caller should drop the connection.
     */
    enum class ReceiveStatus { Complete, Incomplete, Invalid };

    /**
     * @brief Default time a blocking receive waits for the rest of a message, in milliseconds.
     */
    static constexpr int RECEIVE_TIMEOUT_MS = 5000;

    /**
     * @brief Queues a message for sending.
     * @param data Message body; at most 999999 bytes.
     * @param socket Connected socket the message is written to.
     * @return false if the body is too large or the socket refused the data.
     */
    static bool sendRaw(QByteArray data, QLocalSocket* socket);

    /**
     * @brief Queues a text message for sending, encoded as UTF-8. See sendRaw().
     */
    static bool send(QString message, QLocalSocket* socket);

    /**
     * @brief Blocks until the next message has fully arrived.
     * @param socket Connected socket to read from; must live in the calling thread.
     * @param timeoutMs Maximum time to wait for the whole message, in milliseconds.
     * @return The message body, or an empty array if the peer disconnected, the header was invalid or the
     *         timeout expired first.
     */
    static QByteArray receiveRaw(QLocalSocket* socket, int timeoutMs = RECEIVE_TIMEOUT_MS);

    /**
     * @brief Text variant of receiveRaw(); decodes the body as UTF-8.
     */
    static QString receive(QLocalSocket* socket, int timeoutMs = RECEIVE_TIMEOUT_MS);

    /**
     * @brief Reads the next message only if it has fully arrived; never blocks.
     * @param socket Socket whose buffered data is inspected.
     * @param message Receives the body when the result is Complete; left untouched otherwise.
     * @return Whether a message was read, more data is needed, or the data is not a valid message.
     */
    static ReceiveStatus readAvailableMessage(QLocalSocket* socket, QByteArray* message);

    /**
     * @brief Number of decimal digits of n, counting a minus sign as one digit.
     */
    static int numOfDigits(int n);

private:
    static const int MAX_PKT_SIZE = 999999;
};

#endif // LOCALCOMMUNICATION_H
