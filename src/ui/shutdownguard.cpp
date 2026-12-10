#include "include/shutdownguard.h"

#include "include/Sessions/backupservice.h"
#include "include/Sessions/persistentcache.h"
#include "include/Sessions/sessions.h"
#include "include/mainwindow.h"
#include "include/nqqsettings.h"

#include <QDebug>
#include <QPointer>
#include <QSocketNotifier>
#include <QTimer>

#include <fcntl.h>
#include <unistd.h>

#include <csignal>

namespace {

/** Self-pipe: the signal handler writes to [1], the notifier in the main thread reads from [0]. */
int s_signalPipe[2] = {-1, -1};

/** The signals that end a session without closing the windows. */
constexpr int kShutdownSignals[] = {SIGTERM, SIGHUP};

} // namespace

ShutdownGuard::ShutdownGuard(std::function<void()> quit, std::chrono::milliseconds saveTimeLimit, QObject* parent)
    : QObject(parent)
    , m_quit(std::move(quit))
    , m_saveTimeLimit(saveTimeLimit)
{
    // pipe2() would set the flags at once, but it does not exist on macOS.
    if (pipe(s_signalPipe) != 0) {
        qWarning() << "No handler for SIGTERM: the self-pipe could not be created.";
        return;
    }
    for (int end : s_signalPipe) {
        fcntl(end, F_SETFD, FD_CLOEXEC);
        fcntl(end, F_SETFL, fcntl(end, F_GETFL) | O_NONBLOCK);
    }

    m_notifier = new QSocketNotifier(s_signalPipe[0], QSocketNotifier::Read, this);
    connect(m_notifier, &QSocketNotifier::activated, this, [this] {
        char signalNumber = 0;
        while (read(s_signalPipe[0], &signalNumber, 1) > 0) {}
        saveAndQuit();
    });

    struct sigaction action = {};
    action.sa_handler = &ShutdownGuard::onSignal;
    sigemptyset(&action.sa_mask);
    action.sa_flags = SA_RESTART;
    for (int signalNumber : kShutdownSignals)
        sigaction(signalNumber, &action, nullptr);
}

ShutdownGuard::~ShutdownGuard()
{
    for (int signalNumber : kShutdownSignals)
        std::signal(signalNumber, SIG_DFL);
    for (int& end : s_signalPipe) {
        if (end != -1)
            close(end);
        end = -1;
    }
}

void ShutdownGuard::onSignal(int signalNumber)
{
    const char byte = static_cast<char>(signalNumber);
    // Nothing to do if the pipe is full: a save is already on its way.
    [[maybe_unused]] const ssize_t written = write(s_signalPipe[1], &byte, 1);
}

void ShutdownGuard::saveAndQuit()
{
    if (m_saving)
        return;

    m_saving = true;
    QPointer<ShutdownGuard> self = this;
    saveWithoutAsking().then([self] {
        ShutdownGuard* guard = self.data();
        if (guard != nullptr)
            guard->quitOnce();
    });

    // An editor page that does not answer must not keep Notepadqq running until systemd kills it.
    QTimer::singleShot(m_saveTimeLimit, this, [this] {
        if (m_quitCalled)
            return;
        qWarning() << "Saving at shutdown took too long; keeping the autosave backup for the next start.";
        BackupService::keepBackupForRecovery();
        quitOnce();
    });
}

void ShutdownGuard::quitOnce()
{
    if (m_quitCalled)
        return;

    m_quitCalled = true;
    m_quit();
}

QtPromise::QPromise<void> ShutdownGuard::saveWithoutAsking()
{
    const QList<MainWindow*> windows = MainWindow::instances();
    const NqqSettings& settings = NqqSettings::getInstance();

    if (windows.size() == 1 && settings.General.getRememberTabsOnExit()) {
        MainWindow* window = windows.first();
        return Sessions::saveSession(window->getDocEngine(),
            window->topEditorContainer(),
            PersistentCache::cacheSessionPath(),
            PersistentCache::cacheDirPath())
            .then([](bool saved) {
                if (!saved)
                    BackupService::keepBackupForRecovery();
            });
    }

    if (settings.General.getAutosaveInterval() > 0)
        return BackupService::backupNow().then([] { BackupService::keepBackupForRecovery(); });

    return QtPromise::QPromise<void>::resolve();
}
