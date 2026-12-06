#include "include/Sessions/backupservice.h"

#include "include/Sessions/persistentcache.h"
#include "include/Sessions/sessions.h"
#include "include/mainwindow.h"

#include <QApplication>

#include <set>

QTimer BackupService::s_autosaveTimer;
bool BackupService::s_autosaveEnabled = false;
bool BackupService::s_backupRunning = false;
std::set<BackupService::WindowData> BackupService::s_backupWindowData;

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
    const auto& backupPath = PersistentCache::backupDirPath();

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

    for (const auto& item : temp) {
        const auto ptrToInt = reinterpret_cast<uintptr_t>(item.ptr);
        const QString cachePath = backupPath + QString("/window_%1").arg(ptrToInt);
        QDir(cachePath).removeRecursively();
    }

    // Find all newly created windows and create their backups
    temp.clear();
    std::set_difference(newData.begin(),
        newData.end(),
        s_backupWindowData.begin(),
        s_backupWindowData.end(),
        std::inserter(temp, temp.end()));

    for (const auto& item : temp)
        writeAndRemember(item);

    // Find all persisting windows and re-check whether to save them
    temp.clear();
    std::set_intersection(s_backupWindowData.begin(),
        s_backupWindowData.end(),
        newData.begin(),
        newData.end(),
        std::inserter(temp, temp.end()));

    for (const auto& oldItem : temp) { // oldItem is always from the first set (s_backupWindowData)
        const auto& newItem = *newData.find(oldItem);

        // If oldItem and newItem are fully equal, their contents haven't changed and need not be backed up...
        if (oldItem.isFullyEqual(newItem)) {
            savedData->insert(newItem);
            continue;
        }

        // ...otherwise we attempt saving the backup
        writeAndRemember(newItem);
    }

    return QtPromise::all(writes).then([savedData]() { s_backupWindowData = *savedData; });
}

QtPromise::QPromise<bool> BackupService::writeBackup(MainWindow* wnd)
{
    if (wnd == nullptr) {
        return QtPromise::QPromise<bool>::resolve(false);
    }

    // Save this MainWindow as a session inside the autosave path.
    // MainWindow's address is used to have a unique path name.
    const auto& backupPath = PersistentCache::backupDirPath();
    const auto ptrToInt = reinterpret_cast<uintptr_t>(wnd);
    const QString cachePath = backupPath + QString("/window_%1").arg(ptrToInt);
    const QString sessPath = backupPath + QString("/window_%1/window.xml").arg(ptrToInt);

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

    if (ret == QMessageBox::No)
        return false;

    for (const auto& dirInfo : dirs) {
        const auto sessPath = dirInfo.filePath() + "/window.xml";

        MainWindow* wnd = new MainWindow(QStringList(), nullptr);
        Sessions::loadSession(wnd->getDocEngine(), wnd->topEditorContainer(), sessPath);
        wnd->show();
    }

    return true;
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

void BackupService::clearBackupData()
{
    const auto& backupPath = PersistentCache::backupDirPath();
    QDir backupDir(backupPath);

    if (backupDir.exists())
        backupDir.removeRecursively();

    s_backupWindowData.clear();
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
