#ifndef SINGLEAPPLICATION_H
#define SINGLEAPPLICATION_H

#include <QApplication>
#include <QLocalServer>

class DBusActivation;

/**
 * @brief QApplication subclass which makes sure only one instance of the application is running at the same time.
 *        A newly started process hands its command line to the running instance and exits. On a D-Bus session bus
 *        this goes through DBusActivation; without one, through a local socket.
 */
class SingleApplication : public QApplication {
    Q_OBJECT
public:
    explicit SingleApplication(int& argc, char** argv);

    /**
     * @brief Makes this process the instance that receives the command lines of processes started later: over the
     *        D-Bus session bus if one is available, through a local socket otherwise.
     */
    void startServer();

    /**
     * @brief If another instance of Notepadqq is opened, sends it
     *        the current command line arguments.
     * @return true if another instance was found and received the arguments,
     *         false otherwise.
     */
    bool attachToOtherInstance();
signals:
    void receivedArguments(const QString& workingDirectory, const QStringList& arguments);

private:
    /**
     * @brief Returns the D-Bus side of the single instance, created on first use: connecting to the session bus is
     *        I/O, which the constructor must not do.
     */
    DBusActivation* dbusActivation();

    DBusActivation* m_dbusActivation = nullptr;
    QLocalServer* m_localServer = nullptr;

    bool sendCommandLineArguments(QLocalSocket* socket);
    QLocalSocket* alreadyRunningInstance();
    void newConnection();

    /**
     * @brief Handles every message from a client that has fully arrived, without waiting for more data.
     *
     * Runs in the GUI thread on each readyRead, so it must never block: a slow, crashed or misbehaving
     * client would otherwise freeze the running instance. An invalid message aborts the connection.
     *
     * @param connection Accepted client socket.
     * @param expectingArguments Per-connection state: true after "ARGS", when the next message carries
     *                           the serialized working directory and arguments.
     */
    void processClientMessages(QLocalSocket* connection, bool& expectingArguments);
    QString socketNameForUser();
};

#endif // SINGLEAPPLICATION_H
