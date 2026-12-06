#ifndef LOCALSOCKETHELPERS_H
#define LOCALSOCKETHELPERS_H

#include <functional>

class QObject;
class QLocalServer;
class QLocalSocket;
class QString;

namespace LocalSocketHelpers {
// Probes a server with scoped ownership and releases the socket only after a valid handshake.
QLocalSocket* probe(QObject* owner, const QString& serverName, const std::function<bool(QLocalSocket*)>& handshake);

// Makes a server-side socket self-cleaning when its peer disconnects.
void deleteOnDisconnect(QLocalSocket* socket);

/**
 * @brief Turns a server name into a socket path inside the user's private runtime directory.
 *
 * Qt places relative server names in the shared temp directory, where other users can create a socket with the
 * same name first. The runtime directory (XDG_RUNTIME_DIR on Linux; Qt creates a private fallback when it is not
 * set) is accessible to the current user only.
 *
 * @param name Server name without a directory.
 * @return Absolute socket path in the runtime directory; the unchanged name on Windows, where local servers are
 *         named pipes, or if there is no runtime directory.
 */
QString privateServerName(const QString& name);

/**
 * @brief Starts listening with access restricted to the current user.
 *
 * Removes a stale socket of the same name first, as left behind by a crashed instance.
 *
 * @param server Server to start; its socket options are changed.
 * @param name Server name or socket path, usually from privateServerName().
 * @return false if the server could not listen; the reason is logged.
 */
bool listenPrivately(QLocalServer* server, const QString& name);
} // namespace LocalSocketHelpers

#endif
