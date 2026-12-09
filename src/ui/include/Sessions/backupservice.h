#ifndef AUTOSAVE_H
#define AUTOSAVE_H

#include <QPointer>
#include <QSharedPointer>
#include <QString>
#include <QStringList>
#include <QTimer>
#include <QtPromise>

#include <memory>
#include <set>
#include <tuple>

namespace EditorNS {
class Editor;
}
class MainWindow;

/**
 * @brief The BackupService class handles automatic saving of currently open windows, tabs, and documents.
 *        When this system is used, clearBackupData() should be called at program shutdown.
 *        If, on program start, there is backup data to be found, the system will assume an improper shutdown.
 */
class BackupService {
public:
    /**
     * @brief Asks whether to recover the backups of an improper shutdown and recreates their windows and tabs.
     *
     * The backups that were read stay on disk until the restored windows have been backed up themselves, so a crash
     * in between still finds them, and are removed afterwards, so a later crash does not restore them a second time.
     * Declining the recovery discards the backups. A backup that cannot be loaded is moved out of the backup directory
     * (setAsideBackup()), and the user is told where it is.
     * @return true if at least one window was restored; false if there were no backups, the user declined, or no
     *         backup could be loaded. The caller then loads the normal session.
     */
    static bool restoreFromBackup();

    /**
     * @brief detectImproperShutdown
     * @return True if the system suspects that Nqq has crashed. This means backup data was found.
     */
    static bool detectImproperShutdown();

    /**
     * @brief enableAutosave Starts periodic autosaving.
     */
    static void enableAutosave(int intervalInSeconds);

    /**
     * @brief disableAutosave Stops periodic autosaving.
     */
    static void disableAutosave();

    static void clearBackupData();

    /**
     * @brief Backs up every open window now, whether autosave is due or not; used when the session ends.
     * @return Settles once the backups are written; never rejected.
     */
    static QtPromise::QPromise<void> backupNow();

    /** Keeps the backups at the next proper shutdown, so that the next start offers to recover them. */
    static void keepBackupForRecovery();

    /** Whether the backups are to be kept at shutdown; see keepBackupForRecovery(). */
    static bool isKeptForRecovery();

    /**
     * @brief Pause the timer, if it is running.
     */
    static void pause();
    /**
     * @brief Resume the timer, if it was paused.
     *        You can safely call this method even if the
     *        backup service is disabled by the user, as
     *        the timer is resumed only if it was previously
     *        running.
     */
    static void resume();

private:
    static QTimer s_autosaveTimer;
    static bool s_autosaveEnabled;

    /** Whether a backup is still waiting for editor pages or writing; the timer skips a tick meanwhile. */
    static bool s_backupRunning;

    /**
     * @brief The WindowData struct contains a list Editor*'s and the history generation
     *        at the time of the last autosave. With every new autosave this data will be
     *        compared to the MainWindow's current list of Editor*'s and their history gens
     *        to determine whether the MainWindow has changed since the last save.
     */
    struct WindowData {
        MainWindow* ptr; ///< Identifies the window and names its backup directory; never dereferenced.
        std::vector<std::pair<EditorNS::Editor*, int>> editors;
        QPointer<MainWindow> window; ///< The same window for access; null once it is closed.
        bool loading = false;        ///< An editor was still loading its document, so the window is not backed up yet.

        // Note this is only a shallow comparison. Do deep compares using isFullyEqual().
        bool operator==(const WindowData& other) const { return ptr == other.ptr; }
        bool operator<(const WindowData& other) const { return ptr < other.ptr; }

        bool isFullyEqual(const WindowData& other) const { return ptr == other.ptr && editors == other.editors; }
    };

    /**
     * @brief s_backupWindowData contains the WindowData at the time of the last backup.
     */
    static std::set<WindowData> s_backupWindowData;

    /** Backup directories read by restoreFromBackup(); removed once every window has a complete backup of its own. */
    static QStringList s_restoredBackupDirs;

    /** The backups were written for the next start and must survive the shutdown. */
    static bool s_keptForRecovery;

    /**
     * @brief executeAutosave Updates the data inside s_autosaveData and executes saveSession
     *        for every open MainWindow that needs it.
     */
    static void executeBackup();

    /**
     * @brief writeBackup Writes a backup of the given MainWindow into a unique location inside the backupCache
     * @param wnd Window to back up; nullptr if it was closed meanwhile.
     * @return Settles with true if the backup was created successfully; never rejected.
     */
    static QtPromise::QPromise<bool> writeBackup(MainWindow* wnd);

    /**
     * @brief Asks every editor page of every window for its history generation, all at once.
     * @return Settles with the current WindowData of all windows. An editor whose page did not answer has the
     *         generation -1, which never equals a saved one, so its window is backed up again.
     */
    static QtPromise::QPromise<std::shared_ptr<std::set<WindowData>>> collectWindowData();

    /**
     * @brief Removes the backups of closed windows and writes those of new or changed windows.
     *
     * A window whose editors are still loading keeps its previous backup and is backed up on a later run; its text
     * may not be complete yet.
     * @param newData Current state of all windows, from collectWindowData().
     * @return Settles once all backups are written; s_backupWindowData then holds the windows that were saved.
     */
    static QtPromise::QPromise<void> writeChangedBackups(const std::set<WindowData>& newData);

    /**
     * @brief Removes the backups read at start-up once they are no longer needed.
     * @param currentDirs Backup directories of the windows that are open now; never removed, a new window may reuse
     *                    the address, and so the directory name, of a restored one.
     */
    static void removeRestoredBackups(const QStringList& currentDirs);

    /**
     * @param window Window whose backup directory is wanted; only its address is used.
     * @return Path of the directory that holds the backup of the window.
     */
    static QString backupDirOf(const MainWindow* window);

    /**
     * @brief Moves the backup of one window out of the backup directory, so that neither a later backup nor a proper
     *        shutdown deletes the text cached in it.
     * @param dirPath Backup directory of the window.
     * @return New path of the directory, inside "unreadableBackup-<date>-<time>" next to the backup directory; empty if
     *         moving failed.
     */
    static QString setAsideBackup(const QString& dirPath);
};

/**
 * @brief Utility class used to pause the BackupService within a block of code.
 *        The service is automatically resumed as soon as the program exits
 *        the block.
 */
class BackupServicePauser {
public:
    inline explicit BackupServicePauser() {}

    // We can't pause it from the constructor because then we get a "unused var" warning
    // whenever this object is instantiated.
    inline void pause() { BackupService::pause(); }

    inline ~BackupServicePauser() { BackupService::resume(); }
};

#endif // AUTOSAVE_H
