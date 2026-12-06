#ifndef DBUSACTIVATION_H
#define DBUSACTIVATION_H

#include <QDBusConnection>
#include <QObject>
#include <QString>
#include <QStringList>

/**
 * Hands the command line of a newly started Notepadqq to the instance that is already running, over the user's D-Bus
 * session bus. Kate and GNOME Text Editor reuse a running instance the same way.
 *
 * The running instance owns a well-known name on the bus and exports receive() at kObjectPath. A newly started
 * process calls receive() and exits. The session bus belongs to the user's login session, so other users cannot reach
 * the instance, and D-Bus takes care of framing and argument types.
 */
class DBusActivation : public QObject {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "com.notepadqq.Notepadqq")

public:
    /** Well-known name the running Notepadqq owns on the session bus. */
    static inline const QString kServiceName = QStringLiteral("com.notepadqq.Notepadqq");

    /** Interface of receive(); the same name as in Q_CLASSINFO above, which only takes a literal. */
    static inline const QString kInterfaceName = QStringLiteral("com.notepadqq.Notepadqq");

    /** Object path at which the running instance exports receive(). */
    static inline const QString kObjectPath = QStringLiteral("/com/notepadqq/Notepadqq");

    /**
     * @param connection Bus connection to use: the session bus in Notepadqq, a separate connection in tests.
     * @param serviceName Well-known name the running instance owns; kServiceName except in tests.
     * @param parent QObject parent.
     */
    DBusActivation(const QDBusConnection& connection, const QString& serviceName, QObject* parent = nullptr);

    /**
     * @brief Makes this process the instance that receives the command lines of processes started later.
     * @return true once receive() is exported and the name is owned; false if no bus is connected or another process
     *         owns the name already.
     */
    bool registerInstance();

    /**
     * @brief Hands a command line to the running instance. Waits for its answer without running an event loop.
     *        The command line is only sent to a name owner that runs as the same user.
     * @param workingDirectory Directory that relative paths in @p arguments refer to.
     * @param arguments Command line, starting with the program name.
     * @return true if a running instance accepted the command line; false if there is none, no bus is connected, the
     *         owner of the name runs as another user, or the instance did not answer within five seconds.
     */
    bool sendToRunningInstance(const QString& workingDirectory, const QStringList& arguments);

public slots:
    /**
     * @brief Called over D-Bus by a newly started process. A command line without a program name is ignored.
     * @param workingDirectory Working directory of the calling process.
     * @param arguments Command line of the calling process, starting with the program name.
     */
    Q_SCRIPTABLE void receive(const QString& workingDirectory, const QStringList& arguments);

signals:
    /** A newly started process handed over its command line. */
    void receivedArguments(const QString& workingDirectory, const QStringList& arguments);

private:
    /**
     * @brief Finds the connection that owns the name and checks with the bus that it runs as the user of this process.
     *        The command line holds file paths, and a session bus that admits other users must not hand them to one.
     *        Calls go to the returned unique name, which never passes to another connection, so the owner cannot
     *        change between this check and the call.
     * @return Unique bus name of the owner, or an empty string if the name has no owner or the owner runs as another
     *         user. Where there are no Unix user ids, the owner is not checked.
     */
    QString findOwnerOfSameUser() const;

    QDBusConnection m_connection;
    QString m_serviceName;
};

#endif // DBUSACTIVATION_H
