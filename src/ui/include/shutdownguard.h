#ifndef SHUTDOWNGUARD_H
#define SHUTDOWNGUARD_H

#include <QObject>
#include <QtPromise>

#include <chrono>
#include <functional>

class QSocketNotifier;

/**
 * @brief Keeps the open documents when the session ends without Notepadqq being closed: on logout, reboot or a
 *        SIGTERM / SIGHUP from systemd.
 *
 * Nothing may ask the user at that point, so the guard saves what it can without a question: the session, if there is
 * one window and Notepadqq remembers its tabs; otherwise a backup of every window, if autosave is on, which the next
 * start offers to recover. Only one guard may exist at a time, because the signal handlers are process wide.
 */
class ShutdownGuard : public QObject {
    Q_OBJECT
public:
    /** Longest a shutdown waits for the documents to be saved; systemd ends a service 90 s after SIGTERM. */
    static constexpr std::chrono::milliseconds kSaveTimeLimit{30000};

    /**
     * @brief Installs the handlers for SIGTERM and SIGHUP.
     * @param quit Ends the application once everything is saved, or once saving took longer than
     *             @p saveTimeLimit; qApp->quit() in the application, a stand-in in tests.
     * @param saveTimeLimit How long to wait for an editor page that does not answer. Past it, Notepadqq quits
     *                      anyway and keeps the autosave backup for the next start.
     * @param parent QObject parent.
     */
    explicit ShutdownGuard(std::function<void()> quit,
        std::chrono::milliseconds saveTimeLimit = kSaveTimeLimit,
        QObject* parent = nullptr);

    /** Puts back the default handlers for SIGTERM and SIGHUP. */
    ~ShutdownGuard() override;

    /**
     * @brief Saves the open documents without asking, as described for the class.
     * @return Settles once everything that could be saved is written; never rejected.
     */
    static QtPromise::QPromise<void> saveWithoutAsking();

private:
    /** Saves without asking and then quits; runs in the main thread once a signal has arrived. */
    void saveAndQuit();

    /** The signal handler: only writes to the pipe, which is all a signal handler may do. */
    static void onSignal(int);

    /** Calls the quit function, the first time only: saving and the time limit may both end. */
    void quitOnce();

    QSocketNotifier* m_notifier = nullptr;
    std::function<void()> m_quit;
    std::chrono::milliseconds m_saveTimeLimit;
    bool m_saving = false;
    bool m_quitCalled = false;
};

#endif // SHUTDOWNGUARD_H
