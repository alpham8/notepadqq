#include "include/EditorNS/editor.h"
#include "include/Search/advancedsearchdock.h"
#include "include/Search/searchobjects.h"
#include "include/Sessions/backupservice.h"
#include "include/Sessions/persistentcache.h"
#include "include/Sessions/sessions.h"
#include "include/docengine.h"
#include "include/editoruicontroller.h"
#include "include/mainwindow.h"
#include "include/notepadqq.h"
#include "include/topeditorcontainer.h"

#include <QAbstractEventDispatcher>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QPointer>
#include <QSettings>
#include <QString>
#include <QTemporaryDir>
#include <QTimer>
#include <QUrl>
#include <QtTest>

#include <memory>

#include <optional>

class NotepadqqTest : public QObject {
    Q_OBJECT

public:
    NotepadqqTest();

private Q_SLOTS:
    void initTestCase();
    void cleanupTestCase();
    void editorPathIsHtml();
    void acceptedCloseDisconnectsEditorUiController();
    void directWindowDeletionDestroysEditorUiControllerFirst();
    void closingTabWhileDocumentLoadsIsSafe();
    void editorCommandsReturnWithoutNestedEventLoop();
    void loadingFileShowsTextAndReplacesNewTab();
    void loadingFileInBackgroundShowsText();
    void reloadingFileKeepsCursor();
    void openingSearchResultSelectsMatch();
    void closingWindowWhileOpeningSearchResultIsSafe();
    void sessionSaveRunsWithoutNestedEventLoop();
    void closingTabWhileSessionSavesIsSafe();
    void autosaveWritesAndRemovesBackup();

private:
    QTemporaryDir m_settingsDirectory;
};

NotepadqqTest::NotepadqqTest() {}

void NotepadqqTest::initTestCase()
{
    QVERIFY(m_settingsDirectory.isValid());
    QCoreApplication::setOrganizationName("Notepadqq-tests");
    QCoreApplication::setApplicationName("Notepadqq-tests");
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, m_settingsDirectory.path());
}

void NotepadqqTest::cleanupTestCase()
{
    EditorNS::Editor::invalidateEditorBuffer();
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    QCoreApplication::processEvents();
}

void NotepadqqTest::editorPathIsHtml()
{ QVERIFY(Notepadqq::editorPath().endsWith(".html")); }

// Returns the real editor UI controller owned directly by the window.
static EditorUiController* editorUiController(MainWindow* window)
{
    for (QObject* child : window->children()) {
        if (auto* controller = dynamic_cast<EditorUiController*>(child))
            return controller;
    }
    return nullptr;
}

// Ensures accepted close disconnects container and direct-editor callbacks before deferred deletion.
void NotepadqqTest::acceptedCloseDisconnectsEditorUiController()
{
    auto* window = new MainWindow(QStringList());
    window->setAttribute(Qt::WA_DeleteOnClose, false);

    QPointer<EditorUiController> controller = editorUiController(window);
    QVERIFY(controller);
    EditorNS::Editor* editor = window->currentEditor();
    EditorTabWidget* tabWidget = window->topEditorContainer()->currentTabWidget();
    const int tab = tabWidget->currentIndex();
    // Closing saves the session first, which asks the editor pages for their state; the first close request is
    // declined and the window closes itself once that is done.
    QTRY_VERIFY_WITH_TIMEOUT(window->close(), 10000);
    QVERIFY(controller);

    const QString sentinelTitle("closed-window-sentinel");
    window->setWindowTitle(sentinelTitle);
    QVERIFY(QMetaObject::invokeMethod(window->topEditorContainer(),
        "currentEditorChanged",
        Qt::DirectConnection,
        Q_ARG(EditorTabWidget*, tabWidget),
        Q_ARG(int, tab)));
    QCOMPARE(window->windowTitle(), sentinelTitle);

    QVERIFY(QMetaObject::invokeMethod(editor,
        "currentLanguageChanged",
        Qt::DirectConnection,
        Q_ARG(QString, QStringLiteral("plaintext")),
        Q_ARG(QString, QStringLiteral("Plain Text"))));
    QCOMPARE(window->windowTitle(), sentinelTitle);

    delete window;
}

// Ensures direct deletion tears down the controller before MainWindow's QObject destruction phase.
void NotepadqqTest::directWindowDeletionDestroysEditorUiControllerFirst()
{
    auto* window = new MainWindow(QStringList());
    EditorUiController* controller = editorUiController(window);
    QVERIFY(controller);

    QStringList destructionOrder;
    connect(controller, &QObject::destroyed, this, [&destructionOrder] { destructionOrder.append("controller"); });
    connect(window, &QObject::destroyed, this, [&destructionOrder] { destructionOrder.append("window"); });

    delete window;

    QCOMPARE(destructionOrder, QStringList({"controller", "window"}));
}

// Writes the text to a new file in the directory and returns its URL, or an empty URL if writing failed.
static QUrl writeTextFile(const QTemporaryDir& directory, const QString& name, const QByteArray& text)
{
    QFile file(directory.filePath(name));
    if (!file.open(QIODevice::WriteOnly) || file.write(text) != text.size())
        return QUrl();
    return QUrl::fromLocalFile(file.fileName());
}

// Ensures closing a tab while its document is still loading neither touches the deleted editor nor leaves the
// loader hanging. Before the fix the loader waited for the editor page in a nested event loop; the tab could be
// closed inside that loop, and the loader then went on with its raw pointer to the deleted editor.
void NotepadqqTest::closingTabWhileDocumentLoadsIsSafe()
{
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QUrl url = writeTextFile(directory, "loading.txt", "text being loaded\n");
    QVERIFY(!url.isEmpty());

    // unique_ptr also deletes the window when a QVERIFY returns early; a leaked window crashes Qt at exit.
    const auto window = std::make_unique<MainWindow>(QStringList());
    window->setAttribute(Qt::WA_DeleteOnClose, false);
    EditorTabWidget* tabWidget = window->topEditorContainer()->currentTabWidget();
    const int tabsBefore = tabWidget->count();

    // Closes the new tab the first time the event loop runs after the loader added it, which is while the loader
    // waits for the editor page to take the text. QPromise::wait() never blocks, so aboutToBlock would not fire.
    bool closed = false;
    const auto connection = connect(
        QAbstractEventDispatcher::instance(), &QAbstractEventDispatcher::awake, this, [&closed, tabWidget, tabsBefore] {
            if (closed || tabWidget->count() <= tabsBefore)
                return;
            closed = true;
            tabWidget->closeEditorTab(tabWidget->count() - 1);
        });

    auto loading = window->getDocEngine()->getDocumentLoader().setUrl(url).setTabWidget(tabWidget).execute();
    QTRY_VERIFY_WITH_TIMEOUT(!loading.isPending(), 10000);
    disconnect(connection);

    QVERIFY(closed);
    QTRY_COMPARE(tabWidget->count(), tabsBefore);
}

// Ensures setValue(), markClean() and markDirty() return at once instead of running a nested event loop until the
// editor page answers. Inside such a loop any other event can run, for example closing the tab being changed.
void NotepadqqTest::editorCommandsReturnWithoutNestedEventLoop()
{
    // unique_ptr also deletes the window when a QVERIFY returns early; a leaked window crashes Qt at exit.
    const auto window = std::make_unique<MainWindow>(QStringList());
    EditorNS::Editor* editor = window->currentEditor();

    // A zero timer only fires when an event loop runs, so it shows whether a call ran one.
    bool timerFired = false;
    QTimer::singleShot(0, this, [&timerFired] { timerFired = true; });

    auto setValue = editor->setValue("new text");
    auto markClean = editor->markClean();
    auto markDirty = editor->markDirty();
    QVERIFY(!timerFired);

    QTRY_VERIFY_WITH_TIMEOUT(setValue.isFulfilled() && markClean.isFulfilled() && markDirty.isFulfilled(), 10000);
    QVERIFY(timerFired);
    QCOMPARE(editor->value(), QString("new text"));
    QVERIFY(!editor->isClean());
}

// Ensures loading a file still works without waiting for the editor page: the text arrives in a new tab, the
// document is clean, and the untouched new document the window started with is closed.
void NotepadqqTest::loadingFileShowsTextAndReplacesNewTab()
{
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QUrl url = writeTextFile(directory, "loaded.txt", "first line\nsecond line\n");
    QVERIFY(!url.isEmpty());

    const auto window = std::make_unique<MainWindow>(QStringList());
    window->setAttribute(Qt::WA_DeleteOnClose, false);
    EditorTabWidget* tabWidget = window->topEditorContainer()->currentTabWidget();
    QCOMPARE(tabWidget->count(), 1);

    auto loading = window->getDocEngine()->getDocumentLoader().setUrl(url).setTabWidget(tabWidget).execute();
    QTRY_VERIFY_WITH_TIMEOUT(loading.isFulfilled(), 10000);

    // The new document closes once the editor page has confirmed that it is untouched.
    QTRY_COMPARE_WITH_TIMEOUT(tabWidget->count(), 1, 10000);
    EditorNS::Editor* editor = tabWidget->currentEditor();
    QCOMPARE(editor->filePath(), url);
    QCOMPARE(editor->value(), QString("first line\nsecond line\n"));
    QVERIFY(editor->isClean());
}

// Ensures the background loader, which restores sessions, still puts the text into the editor and resolves with it.
void NotepadqqTest::loadingFileInBackgroundShowsText()
{
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QUrl url = writeTextFile(directory, "background.txt", "loaded in the background\n");
    QVERIFY(!url.isEmpty());

    const auto window = std::make_unique<MainWindow>(QStringList());
    window->setAttribute(Qt::WA_DeleteOnClose, false);
    EditorTabWidget* tabWidget = window->topEditorContainer()->currentTabWidget();

    const auto loads =
        window->getDocEngine()->getDocumentLoader().setUrl(url).setTabWidget(tabWidget).executeInBackground();
    QCOMPARE(loads.size(), 1);
    auto loaded = loads.first().second;
    QTRY_VERIFY_WITH_TIMEOUT(loaded.isFulfilled(), 10000);

    EditorNS::Editor* editor = nullptr;
    loaded.then([&editor](EditorNS::Editor* result) { editor = result; });
    QTRY_VERIFY(editor != nullptr);
    QCOMPARE(editor, loads.first().first);
    QCOMPARE(editor->filePath(), url);
    QCOMPARE(editor->value(), QString("loaded in the background\n"));
    QVERIFY(!editor->isLoading);
}

// Ensures reloading a changed file shows the new text and keeps the cursor where it was. The loader now asks the
// editor page for the cursor without waiting, so this guards that the answer is still used.
void NotepadqqTest::reloadingFileKeepsCursor()
{
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QUrl url = writeTextFile(directory, "reloaded.txt", "old first\nold second\n");
    QVERIFY(!url.isEmpty());

    const auto window = std::make_unique<MainWindow>(QStringList());
    window->setAttribute(Qt::WA_DeleteOnClose, false);
    EditorTabWidget* tabWidget = window->topEditorContainer()->currentTabWidget();
    auto loading = window->getDocEngine()->getDocumentLoader().setUrl(url).setTabWidget(tabWidget).execute();
    QTRY_VERIFY_WITH_TIMEOUT(loading.isFulfilled(), 10000);
    QTRY_COMPARE_WITH_TIMEOUT(tabWidget->count(), 1, 10000);
    EditorNS::Editor* editor = tabWidget->currentEditor();
    editor->setCursorPosition(1, 3);
    QTRY_COMPARE_WITH_TIMEOUT(editor->cursorPosition(), qMakePair(1, 3), 10000);

    QVERIFY(!writeTextFile(directory, "reloaded.txt", "new first\nnew second\n").isEmpty());
    auto reloading = window->getDocEngine()
                         ->getDocumentLoader()
                         .setUrl(url)
                         .setTabWidget(tabWidget)
                         .setReloadAction(DocEngine::ReloadActionDo)
                         .execute();
    QTRY_VERIFY_WITH_TIMEOUT(reloading.isFulfilled(), 10000);

    QCOMPARE(tabWidget->count(), 1);
    QCOMPARE(tabWidget->currentEditor(), editor);
    QTRY_COMPARE_WITH_TIMEOUT(editor->value(), QString("new first\nnew second\n"), 10000);
    QTRY_COMPARE_WITH_TIMEOUT(editor->cursorPosition(), qMakePair(1, 3), 10000);
}

// Reads the selected texts of an editor, waiting up to five seconds for the editor page to answer.
static QStringList selectedTextsOf(EditorNS::Editor* editor)
{
    auto texts = std::make_shared<std::optional<QStringList>>();
    editor->selectedTexts().then([texts](const QStringList& result) { *texts = result; });
    if (!QTest::qWaitFor([&texts] { return texts->has_value(); }, 5000))
        return QStringList();
    return texts->value();
}

// Opens a search result the way a click in the search dock does: through the dock's itemInteracted() signal.
static bool openSearchResult(MainWindow* window, const DocResult& doc, const MatchResult* match)
{
    auto* dock = window->findChild<AdvancedSearchDock*>();
    if (dock == nullptr)
        return false;
    emit dock->itemInteracted(doc, match, SearchUserInteraction::OpenDocument);
    return true;
}

// Builds a search result for a match in a file: "gamma" in the second line of "alpha\nbeta gamma\n".
static MatchResult gammaMatch()
{
    MatchResult match;
    match.matchLineString = "beta gamma";
    match.lineNumber = 2;
    match.positionInFile = 11;
    match.positionInLine = 5;
    match.matchLength = 5;
    return match;
}

// Ensures opening a search result in a file that is not open yet loads it and selects the match. The window now
// waits for the file without a nested event loop, so the selection is made once loading has finished.
void NotepadqqTest::openingSearchResultSelectsMatch()
{
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QUrl url = writeTextFile(directory, "result.txt", "alpha\nbeta gamma\n");
    QVERIFY(!url.isEmpty());

    const auto window = std::make_unique<MainWindow>(QStringList());
    window->setAttribute(Qt::WA_DeleteOnClose, false);
    DocResult doc;
    doc.docType = DocResult::TypeFile;
    doc.fileName = url.toLocalFile();
    const MatchResult match = gammaMatch();

    QVERIFY(openSearchResult(window.get(), doc, &match));

    EditorTabWidget* tabWidget = window->topEditorContainer()->currentTabWidget();
    QTRY_VERIFY_WITH_TIMEOUT(tabWidget->findOpenEditorByUrl(url) != -1, 10000);
    EditorNS::Editor* editor = tabWidget->editor(tabWidget->findOpenEditorByUrl(url));
    QTRY_COMPARE_WITH_TIMEOUT(selectedTextsOf(editor), QStringList({"gamma"}), 10000);
}

// Ensures closing the window while a search result's file is still loading is safe. Before the fix the window
// waited for the file in a nested event loop and went on with its deleted members once the loop returned.
void NotepadqqTest::closingWindowWhileOpeningSearchResultIsSafe()
{
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QUrl url = writeTextFile(directory, "result.txt", "alpha\nbeta gamma\n");
    QVERIFY(!url.isEmpty());

    auto window = std::make_unique<MainWindow>(QStringList());
    window->setAttribute(Qt::WA_DeleteOnClose, false);
    EditorTabWidget* tabWidget = window->topEditorContainer()->currentTabWidget();
    const int tabsBefore = tabWidget->count();
    DocResult doc;
    doc.docType = DocResult::TypeFile;
    doc.fileName = url.toLocalFile();
    const MatchResult match = gammaMatch();

    // Deletes the window the first time the event loop runs after the file got its tab, i.e. while it loads.
    bool deleted = false;
    const auto connection = connect(QAbstractEventDispatcher::instance(), &QAbstractEventDispatcher::awake, this, [&] {
        if (deleted || tabWidget->count() <= tabsBefore)
            return;
        deleted = true;
        window.reset();
    });

    QVERIFY(openSearchResult(window.get(), doc, &match));
    QTRY_VERIFY_WITH_TIMEOUT(deleted, 10000);
    disconnect(connection);

    // Let everything that was still pending for the deleted window run.
    QTest::qWait(500);
    QVERIFY(!window);
}

// Reads a whole text file; empty if it cannot be read.
static QString fileText(const QString& path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return QString();
    return QString::fromUtf8(file.readAll());
}

// Waits for a promise of the session save and returns its result; false if it did not settle in time.
static bool savedResult(QtPromise::QPromise<bool> saving)
{
    auto result = std::make_shared<std::optional<bool>>();
    saving.then([result](bool saved) { *result = saved; });
    if (!QTest::qWaitFor([&result] { return result->has_value(); }, 10000))
        return false;
    return result->value();
}

// Ensures saving a session returns at once instead of running a nested event loop per editor, and still writes the
// unsaved text of a tab into the session cache.
void NotepadqqTest::sessionSaveRunsWithoutNestedEventLoop()
{
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString sessionPath = directory.filePath("session.xml");
    const QString cachePath = directory.filePath("cache");

    const auto window = std::make_unique<MainWindow>(QStringList());
    window->setAttribute(Qt::WA_DeleteOnClose, false);
    auto typing = window->currentEditor()->setValue("unsaved text");
    QTRY_VERIFY_WITH_TIMEOUT(typing.isFulfilled(), 10000);

    // A zero timer only fires when an event loop runs, so it shows whether the call ran one.
    bool timerFired = false;
    QTimer::singleShot(0, this, [&timerFired] { timerFired = true; });
    auto saving = Sessions::saveSession(window->getDocEngine(), window->topEditorContainer(), sessionPath, cachePath);
    QVERIFY(!timerFired);

    QVERIFY(savedResult(saving));
    QVERIFY(QFileInfo::exists(sessionPath));
    const QStringList cacheFiles = QDir(cachePath).entryList(QDir::Files);
    QCOMPARE(cacheFiles.size(), 1);
    QCOMPARE(fileText(QDir(cachePath).filePath(cacheFiles.first())), QString("unsaved text"));
}

// Ensures closing a tab while the session is being saved neither crashes nor fails the save: the closed tab drops out
// of the session, the other one is kept.
void NotepadqqTest::closingTabWhileSessionSavesIsSafe()
{
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString sessionPath = directory.filePath("session.xml");
    const QString cachePath = directory.filePath("cache");

    const auto window = std::make_unique<MainWindow>(QStringList());
    window->setAttribute(Qt::WA_DeleteOnClose, false);
    EditorTabWidget* tabWidget = window->topEditorContainer()->currentTabWidget();
    auto keptText = window->currentEditor()->setValue("kept text");
    const int closedTab = window->getDocEngine()->addNewDocument("closed while saving", false, tabWidget);
    QPointer<EditorNS::Editor> closedEditor = tabWidget->editor(closedTab);
    auto closedText = closedEditor->setValue("closed text");
    QTRY_VERIFY_WITH_TIMEOUT(keptText.isFulfilled() && closedText.isFulfilled(), 10000);

    auto saving = Sessions::saveSession(window->getDocEngine(), window->topEditorContainer(), sessionPath, cachePath);
    // The editor pages have not answered yet; close one of the tabs now.
    tabWidget->closeEditorTab(tabWidget->indexOf(closedEditor));

    QVERIFY(savedResult(saving));
    QTRY_VERIFY(closedEditor.isNull());
    const QStringList cacheFiles = QDir(cachePath).entryList(QDir::Files);
    QCOMPARE(cacheFiles.size(), 1);
    QCOMPARE(fileText(QDir(cachePath).filePath(cacheFiles.first())), QString("kept text"));
}

// Ensures the autosave, which now collects the editor states without waiting, still writes a backup of a window with
// unsaved text, and that switching it off removes the backup again.
void NotepadqqTest::autosaveWritesAndRemovesBackup()
{
    const auto window = std::make_unique<MainWindow>(QStringList());
    window->setAttribute(Qt::WA_DeleteOnClose, false);
    auto typing = window->currentEditor()->setValue("autosaved text");
    QTRY_VERIFY_WITH_TIMEOUT(typing.isFulfilled(), 10000);

    const QString backupPath = PersistentCache::backupDirPath();
    const auto backupSessions = [&backupPath] {
        QStringList sessions;
        for (const QString& windowDir : QDir(backupPath).entryList(QStringList("window_*"), QDir::Dirs))
            if (QFileInfo::exists(QDir(backupPath).filePath(windowDir + "/window.xml")))
                sessions.append(windowDir);
        return sessions;
    };

    BackupService::enableAutosave(1);
    QTRY_VERIFY_WITH_TIMEOUT(!backupSessions().isEmpty(), 10000);

    BackupService::disableAutosave();
    QTRY_VERIFY_WITH_TIMEOUT(!QDir(backupPath).exists(), 10000);
}

QTEST_MAIN(NotepadqqTest)

#include "tst_notepadqqtest.moc"
