#include "include/Sessions/backupservice.h"

#include "include/Sessions/persistentcache.h"
#include "include/Sessions/sessions.h"
#include "include/mainwindow.h"

#include <QApplication>
#include <QDateTime>

#include <set>

QTimer BackupService::s_autosaveTimer;
bool BackupService::s_autosaveEnabled = false;
bool BackupService::s_backupRunning = false;
std::set<BackupService::WindowData> BackupService::s_backupWindowData;
QStringList BackupService::s_restoredBackupDirs;
bool BackupService::s_keptForRecovery = false;

void BackupService::executeBackup()
{
    // A backup asks every editor page for its state, which takes a moment. If the previous one is still running,
    // skip this tick; the next one catches up.
    if (s_backupRunning)
        return;

    s_backupRunning = true;
    collectWindowData()
        .then([](const std::shared_ptr<std::set<WindowData>>& newData) { return writeChangedBackups(*newData); })
        .finally([]() {
            s_backupRunning = false;
            // Autosave was switched off while this backup ran; its files must not outlive that.
            if (!s_autosaveEnabled)
                clearBackupData();
        });
}

QtPromise::QPromise<std::shared_ptr<std::set<BackupService::WindowData>>> BackupService::collectWindowData()
{
    // Indexes stay valid while the vector grows, so the answers can find their entries.
    auto windows = std::make_shared<std::vector<WindowData>>();
    QVector<QtPromise::QPromise<void>> pending;

    for (MainWindow* wnd : MainWindow::instances()) {
        windows->push_back(WindowData{wnd, {}, wnd});
        const std::size_t windowIndex = windows->size() - 1;

        wnd->topEditorContainer()->forEachEditor([&](int, int, EditorTabWidget*, Editor* ed) {
            if (ed->isLoading)
                (*windows)[windowIndex].loading = true;
            auto& editors = (*windows)[windowIndex].editors;
            editors.push_back(std::make_pair(ed, -1));
            const std::size_t editorIndex = editors.size() - 1;

            pending.append(ed->getHistoryGeneration()
                    .then([windows, windowIndex, editorIndex](
                              int generation) { (*windows)[windowIndex].editors[editorIndex].second = generation; })
                    .fail([]() {}));
            return true;
        });
    }

    return QtPromise::all(pending).then(
        [windows]() { return std::make_shared<std::set<WindowData>>(windows->begin(), windows->end()); });
}

QtPromise::QPromise<void> BackupService::writeChangedBackups(const std::set<WindowData>& newData)
{
    std::set<WindowData> temp;
    auto savedData = std::make_shared<std::set<WindowData>>();
    QVector<QtPromise::QPromise<void>> writes;

    // Writes the backup of a window and remembers the window as saved if that worked. If writeBackup() fails we
    // don't mark the window as saved; another attempt is made next time executeBackup() runs.
    const auto writeAndRemember = [&writes, savedData](const WindowData& item) {
        writes.append(writeBackup(item.window).then([savedData, item](bool written) {
            if (written)
                savedData->insert(item);
        }));
    };

    // Find all closed windows and remove their backups
    std::set_difference(s_backupWindowData.begin(),
        s_backupWindowData.end(),
        newData.begin(),
        newData.end(),
        std::inserter(temp, temp.end()));

    for (const auto& item : temp)
        QDir(backupDirOf(item.ptr)).removeRecursively();

    // Find all newly created windows and create their backups
    temp.clear();
    std::set_difference(newData.begin(),
        newData.end(),
        s_backupWindowData.begin(),
        s_backupWindowData.end(),
        std::inserter(temp, temp.end()));

    for (const auto& item : temp) {
        if (!item.loading)
            writeAndRemember(item);
    }

    // Find all persisting windows and re-check whether to save them
    temp.clear();
    std::set_intersection(s_backupWindowData.begin(),
        s_backupWindowData.end(),
        newData.begin(),
        newData.end(),
        std::inserter(temp, temp.end()));

    for (const auto& oldItem : temp) { // oldItem is always from the first set (s_backupWindowData)
        const auto& newItem = *newData.find(oldItem);

        // If oldItem and newItem are fully equal, their contents haven't changed and need not be backed up. A window
        // that is still loading keeps its previous backup until its text is complete...
        if (oldItem.isFullyEqual(newItem) || newItem.loading) {
            savedData->insert(oldItem);
            continue;
        }

        // ...otherwise we attempt saving the backup
        writeAndRemember(newItem);
    }

    QStringList currentDirs;
    bool anyLoading = false;
    for (const auto& item : newData) {
        currentDirs.append(backupDirOf(item.ptr));
        anyLoading = anyLoading || item.loading;
    }

    return QtPromise::all(writes).then([savedData, currentDirs, anyLoading, windowCount = newData.size()]() {
        s_backupWindowData = *savedData;
        if (!anyLoading && savedData->size() == windowCount)
            removeRestoredBackups(currentDirs);
    });
}

void BackupService::removeRestoredBackups(const QStringList& currentDirs)
{
    for (const QString& dir : std::as_const(s_restoredBackupDirs)) {
        if (!currentDirs.contains(dir))
            QDir(dir).removeRecursively();
    }
    s_restoredBackupDirs.clear();
}

QString BackupService::backupDirOf(const MainWindow* window)
{
    const auto ptrToInt = reinterpret_cast<uintptr_t>(window);
    return QDir::cleanPath(QDir(PersistentCache::backupDirPath()).absoluteFilePath(QString("window_%1").arg(ptrToInt)));
}

QtPromise::QPromise<bool> BackupService::writeBackup(MainWindow* wnd)
{
    if (wnd == nullptr) {
        return QtPromise::QPromise<bool>::resolve(false);
    }

    // Save this MainWindow as a session inside the autosave path.
    // MainWindow's address is used to have a unique path name.
    const QString cachePath = backupDirOf(wnd);
    const QString sessPath = cachePath + "/window.xml";

    TopEditorContainer* topEdCon = wnd->topEditorContainer();
    if (topEdCon == nullptr) {
        return QtPromise::QPromise<bool>::resolve(false);
    }

    return Sessions::saveSession(wnd->getDocEngine(), wnd->topEditorContainer(), sessPath, cachePath);
}

bool BackupService::restoreFromBackup()
{
    const auto& backupPath = PersistentCache::backupDirPath();

    // Each window is saved as a separate session inside a subdirectory.
    // Grab all subdirs and load the session files inside.
    QDir autosaveDir(backupPath);
    autosaveDir.setFilter(QDir::Dirs | QDir::NoDotAndDotDot);
    const auto& dirs = autosaveDir.entryInfoList();

    if (dirs.isEmpty())
        return false;

    auto ret = QMessageBox::question(nullptr,
        "",
        QObject::tr("Notepadqq was not closed properly. Do you want to recover unsaved changes?"),
        QMessageBox::Yes | QMessageBox::No,
        QMessageBox::Yes);

    if (ret == QMessageBox::No) {
        clearBackupData();
        return false;
    }

    bool restored = false;
    QStringList keptDirs;
    for (const auto& dirInfo : dirs) {
        const QString dirPath = QDir::cleanPath(dirInfo.absoluteFilePath());
        const QString sessPath = dirPath + "/window.xml";

        MainWindow* wnd = new MainWindow(QStringList(), nullptr);
        const Sessions::LoadResult loaded =
            Sessions::loadSession(wnd->getDocEngine(), wnd->topEditorContainer(), sessPath);
        if (loaded == Sessions::LoadResult::Loaded) {
            s_restoredBackupDirs.append(dirPath);
            wnd->show();
            restored = true;
            continue;
        }

        delete wnd;
        if (loaded == Sessions::LoadResult::Missing && QFileInfo::exists(sessPath)) {
            // A backup of a window without tabs: nothing to recover.
            s_restoredBackupDirs.append(dirPath);
            continue;
        }
        const QString kept = setAsideBackup(dirPath);
        keptDirs.append(kept.isEmpty() ? dirPath : kept);
    }

    if (!keptDirs.isEmpty()) {
        QMessageBox::warning(nullptr,
            QObject::tr("Backup not restored"),
            QObject::tr("Some windows could not be restored. Their backup files were kept in:\n%1")
                .arg(QDir::toNativeSeparators(keptDirs.join("\n"))));
    }

    return restored;
}

QString BackupService::setAsideBackup(const QString& dirPath)
{
    const QString stamp = QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd-HHmmss"));
    const QDir configDir = QFileInfo(PersistentCache::backupDirPath()).dir();
    const QString keptParent = configDir.filePath(QStringLiteral("unreadableBackup-") + stamp);
    const QString kept = QDir(keptParent).filePath(QFileInfo(dirPath).fileName());
    if (!QDir().mkpath(keptParent) || !QDir().rename(dirPath, kept))
        return QString();
    return kept;
}

bool BackupService::detectImproperShutdown()
{ return QDir(PersistentCache::backupDirPath()).exists(); }

void BackupService::enableAutosave(int intervalInSeconds)
{
    if (s_autosaveEnabled)
        return;

    static bool initializer = false;
    if (!initializer) {
        // Only create this connection once. Since we're connecting to a plain old function we can't use
        // Qt::UniqueConnection or QObject::disconnect() to make things easier.
        initializer = true;
        QObject::connect(&BackupService::s_autosaveTimer, &QTimer::timeout, &BackupService::executeBackup);

        // Disable the autosave timer when the application goes out of focus.
        QObject::connect(qApp, &QGuiApplication::applicationStateChanged, [](Qt::ApplicationState state) {
            if (!s_autosaveEnabled)
                return;

            switch (state) {
            case Qt::ApplicationInactive:
                s_autosaveTimer.stop();
                break;
            case Qt::ApplicationActive:
                s_autosaveTimer.start();
                break;
            default:
                break;
            }
        });
    }

    s_autosaveEnabled = true;
    s_autosaveTimer.setTimerType(Qt::VeryCoarseTimer);
    s_autosaveTimer.setInterval(intervalInSeconds * 1000);
    s_autosaveTimer.start();
}

void BackupService::disableAutosave()
{
    if (!s_autosaveEnabled)
        return;

    s_autosaveEnabled = false;
    s_autosaveTimer.stop();
    clearBackupData();
}

QtPromise::QPromise<void> BackupService::backupNow()
{
    return collectWindowData()
        .then([](const std::shared_ptr<std::set<WindowData>>& newData) { return writeChangedBackups(*newData); })
        .fail([]() {});
}

void BackupService::keepBackupForRecovery()
{ s_keptForRecovery = true; }

bool BackupService::isKeptForRecovery()
{ return s_keptForRecovery; }

void BackupService::clearBackupData()
{
    const auto& backupPath = PersistentCache::backupDirPath();
    QDir backupDir(backupPath);

    if (backupDir.exists())
        backupDir.removeRecursively();

    s_backupWindowData.clear();
    s_restoredBackupDirs.clear();
}

void BackupService::pause()
{ s_autosaveTimer.stop(); }

void BackupService::resume()
{
    if (s_autosaveEnabled) {
        // The previous interval is persisted in s_autosaveTimer.interval()
        s_autosaveTimer.start();
    }
}
