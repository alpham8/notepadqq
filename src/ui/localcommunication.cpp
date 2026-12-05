#include "include/localcommunication.h"

#include <QDeadlineTimer>

bool LocalCommunication::sendRaw(QByteArray data, QLocalSocket* socket)
{
    if (data.length() > MAX_PKT_SIZE)
        return false;

    const QByteArray header = QString::number(data.length()).rightJustified(numOfDigits(MAX_PKT_SIZE), '0').toUtf8();
    const QByteArray packet = header + data;

    return socket->write(packet) == packet.length();
}

bool LocalCommunication::send(QString message, QLocalSocket* socket)
{ return sendRaw(message.toUtf8(), socket); }

QByteArray LocalCommunication::receiveRaw(QLocalSocket* socket, int timeoutMs)
{
    const QDeadlineTimer deadline(timeoutMs);
    QByteArray message;

    for (;;) {
        switch (readAvailableMessage(socket, &message)) {
        case ReceiveStatus::Complete:
            return message;
        case ReceiveStatus::Invalid:
            return QByteArray();
        case ReceiveStatus::Incomplete:
            break;
        }

        // Returns false at once when the peer has disconnected, so a truncated message cannot block us.
        if (!socket->waitForReadyRead(static_cast<int>(deadline.remainingTime())))
            return QByteArray();
    }
}

QString LocalCommunication::receive(QLocalSocket* socket, int timeoutMs)
{ return QString::fromUtf8(receiveRaw(socket, timeoutMs)); }

LocalCommunication::ReceiveStatus LocalCommunication::readAvailableMessage(QLocalSocket* socket, QByteArray* message)
{
    const int headerSize = numOfDigits(MAX_PKT_SIZE);
    if (socket->bytesAvailable() < headerSize)
        return ReceiveStatus::Incomplete;

    bool isNumber = false;
    const int size = QString::fromLatin1(socket->peek(headerSize)).toInt(&isNumber);
    if (!isNumber || size < 0 || size > MAX_PKT_SIZE)
        return ReceiveStatus::Invalid;

    if (socket->bytesAvailable() < headerSize + size)
        return ReceiveStatus::Incomplete;

    socket->skip(headerSize);
    *message = socket->read(size);
    return ReceiveStatus::Complete;
}

int LocalCommunication::numOfDigits(int n)
{
    int digits = 0;
    if (n <= 0) {
        n = -n;
        ++digits;
    }
    while (n) {
        n /= 10;
        ++digits;
    }
    return digits;
}
