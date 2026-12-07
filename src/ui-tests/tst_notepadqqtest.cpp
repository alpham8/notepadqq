#include "include/EditorNS/editor.h"
#include "include/Extensions/Stubs/editorstub.h"
#include "include/Extensions/extensionsserver.h"
#include "include/Extensions/runtimesupport.h"
#include "include/Search/advancedsearchdock.h"
#include "include/Search/frmsearchreplace.h"
#include "include/Search/searchinstance.h"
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
#include <QDateTime>
#include <QDeadlineTimer>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocalSocket>
#include <QMessageBox>
#include <QPointer>
#include <QSettings>
#include <QSignalSpy>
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
    void init();
    void cleanup();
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
    void switchingTabsUpdatesTitleWithoutNestedEventLoop();
    void savingDocumentRunsWithoutNestedEventLoop();
    void closingTabWhileSavingIsSafe();
    void closeAllClosesSavedTabs();
    void printingToPdfRunsWithoutNestedEventLoop();
    void searchingOpenDocumentsRunsWithoutNestedEventLoop();
    void selectAllInSearchDialogRunsWithoutNestedEventLoop();
    void extensionRepliesKeepRequestOrder();
    void extensionGetsAnswersOfPromiseMethods();
    void extensionCannotCallMethodReturningUnknownType();

private:
    /**
     * Cancels message boxes that stayed open longer than any test needs to answer them, and remembers them.
     * Notepadqq opens some boxes from asynchronous continuations; unanswered, their event loop would block the test.
     */
    void cancelUnansweredDialogs();

    QTemporaryDir m_settingsDirectory;
    /** Checks for unanswered message boxes while a test function runs. */
    QTimer m_dialogWatch;
    /** Title and text of the message boxes cancelled during the current test function. */
    QStringList m_unansweredDialogs;
};

NotepadqqTest::NotepadqqTest() {}

void NotepadqqTest::initTestCase()
{
    QVERIFY(m_settingsDirectory.isValid());
    QCoreApplication::setOrganizationName("Notepadqq-tests");
    QCoreApplication::setApplicationName("Notepadqq-tests");
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, m_settingsDirectory.path());
    connect(&m_dialogWatch, &QTimer::timeout, this, [this] { cancelUnansweredDialogs(); });
}

// How long a message box may stay open before it counts as unanswered; tests that answer one do so within
// milliseconds.
constexpr qint64 kUnansweredDialogMs = 5000;

void NotepadqqTest::init()
{
    m_unansweredDialogs.clear();
    m_dialogWatch.start(500);
}

void NotepadqqTest::cleanup()
{
    m_dialogWatch.stop();
    if (!m_unansweredDialogs.isEmpty())
        QFAIL(qPrintable("Unanswered message boxes: " + m_unansweredDialogs.join(" | ")));
}

void NotepadqqTest::cancelUnansweredDialogs()
{
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    for (QWidget* widget : QApplication::topLevelWidgets()) {
        auto* box = qobject_cast<QMessageBox*>(widget);
        if (box == nullptr || !box->isVisible())
            continue;

        const QVariant seenAt = box->property("nqqTestSeenAt");
        if (!seenAt.isValid()) {
            box->setProperty("nqqTestSeenAt", now);
        } else if (now - seenAt.toLongLong() >= 2 * kUnansweredDialogMs) {
            // Escape did not close it: the box has no button for cancelling.
            box->reject();
        } else if (now - seenAt.toLongLong() >= kUnansweredDialogMs && !box->property("nqqTestCancelled").isValid()) {
            m_unansweredDialogs.append(box->windowTitle() + ": " + box->text());
            box->setProperty("nqqTestCancelled", true);
            QTest::keyClick(box, Qt::Key_Escape);
        }
    }
}

void NotepadqqTest::cleanupTestCase()
{
    EditorNS::Editor::invalidateEditorBuffer();
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    QCoreApplication::processEvents();
}

void NotepadqqTest::editorPathIsHtml()
{ QVERIFY(Notepadqq::editorPath().endsWith(".html")); }

// How long a test waits for an editor page: a fresh page can take a long time to load (QtWebEngine 6.4, sanitizers),
// and the editor itself lets requests wait two minutes for it.
constexpr int kEditorPageTimeoutMs = 120000;

// Waits until the predicate holds, processing events meanwhile; false if it did not within the time. QtWebEngine runs
// Chromium's UI thread in Qt's event loop and loads a page in thousands of steps. QTest::qWaitFor() of Qt 6.4 leaves
// events posted during processing for its next round, 10 ms later, so a page needed 40 s instead of one; qWait()
// handles them right away.
template <typename Predicate> static bool waitUntil(Predicate predicate, int timeoutMs)
{
    const QDeadlineTimer deadline(timeoutMs);
    while (!predicate()) {
        if (deadline.hasExpired())
            return false;
        QTest::qWait(10);
    }
    return true;
}

// Waits for the editor page's answer to a query; empty if it did not answer in time.
template <typename T> static std::optional<T> answerOf(QtPromise::QPromise<T> query)
{
    auto result = std::make_shared<std::optional<T>>();
    query.then([result](const T& value) { *result = value; });
    if (!waitUntil([&result] { return result->has_value(); }, kEditorPageTimeoutMs))
        return std::nullopt;
    return *result;
}

// Reads the editor's text through the promise API, waiting as long as a slow editor page needs.
static QString valueOf(EditorNS::Editor* editor)
{ return answerOf(editor->valueP()).value_or(QString()); }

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
    QTRY_VERIFY_WITH_TIMEOUT(window->close(), kEditorPageTimeoutMs);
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

// Reads whether the document is clean without the blocking isClean().
static bool isCleanOf(EditorNS::Editor* editor)
{ return answerOf(editor->isCleanP()).value_or(false); }

// Reads the cursor position without the blocking cursorPosition(); <-1, -1> if the page did not answer.
static QPair<int, int> cursorOf(EditorNS::Editor* editor)
{ return answerOf(editor->cursorPositionP()).value_or(qMakePair(-1, -1)); }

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
    QTRY_VERIFY_WITH_TIMEOUT(!loading.isPending(), kEditorPageTimeoutMs);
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

    QTRY_VERIFY_WITH_TIMEOUT(
        setValue.isFulfilled() && markClean.isFulfilled() && markDirty.isFulfilled(), kEditorPageTimeoutMs);
    QVERIFY(timerFired);
    QCOMPARE(valueOf(editor), QString("new text"));
    QVERIFY(!isCleanOf(editor));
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
    QTRY_VERIFY_WITH_TIMEOUT(loading.isFulfilled(), kEditorPageTimeoutMs);

    // The new document closes once the editor page has confirmed that it is untouched.
    QTRY_COMPARE_WITH_TIMEOUT(tabWidget->count(), 1, kEditorPageTimeoutMs);
    EditorNS::Editor* editor = tabWidget->currentEditor();
    QCOMPARE(editor->filePath(), url);
    QCOMPARE(valueOf(editor), QString("first line\nsecond line\n"));
    QVERIFY(isCleanOf(editor));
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
    QTRY_VERIFY_WITH_TIMEOUT(loaded.isFulfilled(), kEditorPageTimeoutMs);

    EditorNS::Editor* editor = nullptr;
    loaded.then([&editor](EditorNS::Editor* result) { editor = result; });
    QTRY_VERIFY(editor != nullptr);
    QCOMPARE(editor, loads.first().first);
    QCOMPARE(editor->filePath(), url);
    QCOMPARE(valueOf(editor), QString("loaded in the background\n"));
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
    QTRY_VERIFY_WITH_TIMEOUT(loading.isFulfilled(), kEditorPageTimeoutMs);
    QTRY_COMPARE_WITH_TIMEOUT(tabWidget->count(), 1, kEditorPageTimeoutMs);
    EditorNS::Editor* editor = tabWidget->currentEditor();
    editor->setCursorPosition(1, 3);
    QTRY_COMPARE_WITH_TIMEOUT(cursorOf(editor), qMakePair(1, 3), kEditorPageTimeoutMs);

    QVERIFY(!writeTextFile(directory, "reloaded.txt", "new first\nnew second\n").isEmpty());
    auto reloading = window->getDocEngine()
                         ->getDocumentLoader()
                         .setUrl(url)
                         .setTabWidget(tabWidget)
                         .setReloadAction(DocEngine::ReloadActionDo)
                         .execute();
    QTRY_VERIFY_WITH_TIMEOUT(reloading.isFulfilled(), kEditorPageTimeoutMs);

    QCOMPARE(tabWidget->count(), 1);
    QCOMPARE(tabWidget->currentEditor(), editor);
    QTRY_COMPARE_WITH_TIMEOUT(valueOf(editor), QString("new first\nnew second\n"), kEditorPageTimeoutMs);
    QTRY_COMPARE_WITH_TIMEOUT(cursorOf(editor), qMakePair(1, 3), kEditorPageTimeoutMs);
}

// Reads the selected texts of an editor, waiting for the editor page to answer.
static QStringList selectedTextsOf(EditorNS::Editor* editor)
{ return answerOf(editor->selectedTexts()).value_or(QStringList()); }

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
    QTRY_VERIFY_WITH_TIMEOUT(tabWidget->findOpenEditorByUrl(url) != -1, kEditorPageTimeoutMs);
    EditorNS::Editor* editor = tabWidget->editor(tabWidget->findOpenEditorByUrl(url));
    QTRY_COMPARE_WITH_TIMEOUT(selectedTextsOf(editor), QStringList({"gamma"}), kEditorPageTimeoutMs);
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
    QTRY_VERIFY_WITH_TIMEOUT(deleted, kEditorPageTimeoutMs);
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
{ return answerOf(saving).value_or(false); }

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
    QTRY_VERIFY_WITH_TIMEOUT(typing.isFulfilled(), kEditorPageTimeoutMs);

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
    QTRY_VERIFY_WITH_TIMEOUT(keptText.isFulfilled() && closedText.isFulfilled(), kEditorPageTimeoutMs);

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
    QTRY_VERIFY_WITH_TIMEOUT(typing.isFulfilled(), kEditorPageTimeoutMs);

    const QString backupPath = PersistentCache::backupDirPath();
    const auto backupSessions = [&backupPath] {
        QStringList sessions;
        for (const QString& windowDir : QDir(backupPath).entryList(QStringList("window_*"), QDir::Dirs))
            if (QFileInfo::exists(QDir(backupPath).filePath(windowDir + "/window.xml")))
                sessions.append(windowDir);
        return sessions;
    };

    BackupService::enableAutosave(1);
    QTRY_VERIFY_WITH_TIMEOUT(!backupSessions().isEmpty(), kEditorPageTimeoutMs);

    BackupService::disableAutosave();
    QTRY_VERIFY_WITH_TIMEOUT(!QDir(backupPath).exists(), kEditorPageTimeoutMs);
}

// Ensures switching tabs does not run a nested event loop for the window title, and the title still marks a document
// with unsaved changes. Before the fix the title asked the editor page with the blocking isClean().
void NotepadqqTest::switchingTabsUpdatesTitleWithoutNestedEventLoop()
{
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QUrl url = writeTextFile(directory, "titled.txt", "text\n");
    QVERIFY(!url.isEmpty());

    const auto window = std::make_unique<MainWindow>(QStringList());
    window->setAttribute(Qt::WA_DeleteOnClose, false);
    EditorTabWidget* tabWidget = window->topEditorContainer()->currentTabWidget();
    auto loading = window->getDocEngine()->getDocumentLoader().setUrl(url).setTabWidget(tabWidget).execute();
    QTRY_VERIFY_WITH_TIMEOUT(!loading.isPending(), kEditorPageTimeoutMs);
    EditorNS::Editor* fileEditor = tabWidget->editor(tabWidget->findOpenEditorByUrl(url));
    auto typing = fileEditor->setValue("changed\n");
    QTRY_VERIFY_WITH_TIMEOUT(typing.isFulfilled(), kEditorPageTimeoutMs);

    window->getDocEngine()->addNewDocument("other", true, tabWidget);
    QTRY_VERIFY_WITH_TIMEOUT(!window->windowTitle().startsWith("titled.txt"), kEditorPageTimeoutMs);

    // A zero timer only fires when an event loop runs, so it shows whether switching ran one.
    bool timerFired = false;
    QTimer::singleShot(0, this, [&timerFired] { timerFired = true; });
    tabWidget->setCurrentWidget(fileEditor);
    QVERIFY(!timerFired);

    QTRY_VERIFY_WITH_TIMEOUT(window->windowTitle().startsWith("titled.txt*"), kEditorPageTimeoutMs);
}

// Opens a file in the window's current tab widget and waits until it is loaded and the start tab is gone.
static EditorNS::Editor* openFile(MainWindow* window, const QUrl& url)
{
    EditorTabWidget* tabWidget = window->topEditorContainer()->currentTabWidget();
    auto loading = window->getDocEngine()->getDocumentLoader().setUrl(url).setTabWidget(tabWidget).execute();
    if (!waitUntil([&loading] { return !loading.isPending(); }, kEditorPageTimeoutMs))
        return nullptr;
    const int tab = tabWidget->findOpenEditorByUrl(url);
    return tab == -1 ? nullptr : tabWidget->editor(tab);
}

// Triggers one of the window's menu actions, as a click would.
static bool triggerAction(MainWindow* window, const QString& name)
{
    auto* action = window->findChild<QAction*>(name);
    if (action == nullptr)
        return false;
    action->trigger();
    return true;
}

// Ensures saving returns at once instead of waiting for the editor page in a nested event loop, and still writes the
// text the page holds.
void NotepadqqTest::savingDocumentRunsWithoutNestedEventLoop()
{
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QUrl url = writeTextFile(directory, "saved.txt", "old text\n");
    QVERIFY(!url.isEmpty());

    const auto window = std::make_unique<MainWindow>(QStringList());
    window->setAttribute(Qt::WA_DeleteOnClose, false);
    EditorNS::Editor* editor = openFile(window.get(), url);
    QVERIFY(editor != nullptr);
    auto typing = editor->setValue("new text\n");
    QTRY_VERIFY_WITH_TIMEOUT(typing.isFulfilled(), kEditorPageTimeoutMs);

    // A zero timer only fires when an event loop runs, so it shows whether saving ran one.
    bool timerFired = false;
    QTimer::singleShot(0, this, [&timerFired] { timerFired = true; });
    QVERIFY(triggerAction(window.get(), "actionSave"));
    QVERIFY(!timerFired);

    QTRY_COMPARE_WITH_TIMEOUT(fileText(url.toLocalFile()), QString("new text\n"), kEditorPageTimeoutMs);
    QTRY_VERIFY_WITH_TIMEOUT(isCleanOf(editor), kEditorPageTimeoutMs);
}

// Ensures closing a tab while its document is being saved neither crashes nor hangs. Before the fix saving read the
// text with a blocking call, whose nested event loop let the tab close in the middle of writing it.
void NotepadqqTest::closingTabWhileSavingIsSafe()
{
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QUrl url = writeTextFile(directory, "closed.txt", "old text\n");
    QVERIFY(!url.isEmpty());

    const auto window = std::make_unique<MainWindow>(QStringList());
    window->setAttribute(Qt::WA_DeleteOnClose, false);
    EditorTabWidget* tabWidget = window->topEditorContainer()->currentTabWidget();
    QPointer<EditorNS::Editor> editor = openFile(window.get(), url);
    QVERIFY(editor);
    auto typing = editor->setValue("unsaved change\n");
    QTRY_VERIFY_WITH_TIMEOUT(typing.isFulfilled(), kEditorPageTimeoutMs);

    // Closes the tab the first time the event loop runs once saving has started.
    bool armed = false;
    bool closed = false;
    const auto connection = connect(QAbstractEventDispatcher::instance(), &QAbstractEventDispatcher::awake, this, [&] {
        if (!armed || closed || !editor)
            return;
        closed = true;
        tabWidget->closeEditorTab(tabWidget->indexOf(editor));
    });

    armed = true;
    QVERIFY(triggerAction(window.get(), "actionSave"));
    QTRY_VERIFY_WITH_TIMEOUT(closed, kEditorPageTimeoutMs);
    disconnect(connection);

    QTRY_VERIFY_WITH_TIMEOUT(editor.isNull(), kEditorPageTimeoutMs);
    // Whatever the save managed before the tab closed, the file holds one of the two texts, never a mix.
    QTest::qWait(500);
    const QString saved = fileText(url.toLocalFile());
    QVERIFY2(saved == "old text\n" || saved == "unsaved change\n", qPrintable(saved));
}

// Ensures "Close All" still closes every tab whose document is saved, now that it asks the editor pages without
// waiting, and leaves one new document behind.
void NotepadqqTest::closeAllClosesSavedTabs()
{
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QUrl first = writeTextFile(directory, "first.txt", "first\n");
    const QUrl second = writeTextFile(directory, "second.txt", "second\n");
    QVERIFY(!first.isEmpty() && !second.isEmpty());

    const auto window = std::make_unique<MainWindow>(QStringList());
    window->setAttribute(Qt::WA_DeleteOnClose, false);
    EditorTabWidget* tabWidget = window->topEditorContainer()->currentTabWidget();
    QVERIFY(openFile(window.get(), first) != nullptr);
    QVERIFY(openFile(window.get(), second) != nullptr);
    QTRY_COMPARE_WITH_TIMEOUT(tabWidget->count(), 2, kEditorPageTimeoutMs);

    QVERIFY(triggerAction(window.get(), "actionClose_All"));

    QTRY_COMPARE_WITH_TIMEOUT(tabWidget->findOpenEditorByUrl(first), -1, kEditorPageTimeoutMs);
    QTRY_COMPARE_WITH_TIMEOUT(tabWidget->findOpenEditorByUrl(second), -1, kEditorPageTimeoutMs);
    QTRY_COMPARE_WITH_TIMEOUT(tabWidget->count(), 1, kEditorPageTimeoutMs);
    QVERIFY(tabWidget->currentEditor()->filePath().isEmpty());
}

// Ensures printing to PDF returns at once instead of waiting for the print style in a nested event loop, and still
// produces a PDF.
void NotepadqqTest::printingToPdfRunsWithoutNestedEventLoop()
{
    const auto window = std::make_unique<MainWindow>(QStringList());
    window->setAttribute(Qt::WA_DeleteOnClose, false);
    EditorNS::Editor* editor = window->currentEditor();
    auto typing = editor->setValue("printed text\n");
    QTRY_VERIFY_WITH_TIMEOUT(typing.isFulfilled(), kEditorPageTimeoutMs);

    // A zero timer only fires when an event loop runs, so it shows whether printing ran one.
    bool timerFired = false;
    QTimer::singleShot(0, this, [&timerFired] { timerFired = true; });
    auto printing = editor->printToPdf();
    QVERIFY(!timerFired);

    const std::optional<QByteArray> pdf = answerOf(printing);
    QVERIFY(pdf.has_value());
    QVERIFY(pdf->startsWith("%PDF"));
}

// Ensures searching the open documents asks the editor pages without waiting and finds the matches of every document
// that is still open when the pages answer; a tab closed in between drops out.
void NotepadqqTest::searchingOpenDocumentsRunsWithoutNestedEventLoop()
{
    const auto window = std::make_unique<MainWindow>(QStringList());
    window->setAttribute(Qt::WA_DeleteOnClose, false);
    EditorTabWidget* tabWidget = window->topEditorContainer()->currentTabWidget();
    DocEngine* docEngine = window->getDocEngine();

    auto first = window->currentEditor()->setValue("needle one\nneedle two\n");
    auto second = tabWidget->editor(docEngine->addNewDocument("second", false, tabWidget))->setValue("no match\n");
    QPointer<EditorNS::Editor> closed = tabWidget->editor(docEngine->addNewDocument("closed", false, tabWidget));
    auto third = closed->setValue("needle closed\n");
    QTRY_VERIFY_WITH_TIMEOUT(first.isFulfilled() && second.isFulfilled() && third.isFulfilled(), kEditorPageTimeoutMs);

    SearchConfig config;
    config.searchString = "needle";
    config.searchScope = SearchConfig::ScopeAllOpenDocuments;
    config.targetWindow = window.get();

    // A zero timer only fires when an event loop runs, so it shows whether starting the search ran one.
    bool timerFired = false;
    QTimer::singleShot(0, this, [&timerFired] { timerFired = true; });
    SearchInstance search(config);
    QVERIFY(!timerFired);
    QSignalSpy completed(&search, &SearchInstance::searchCompleted);
    tabWidget->closeEditorTab(tabWidget->indexOf(closed));

    QTRY_COMPARE_WITH_TIMEOUT(completed.count(), 1, kEditorPageTimeoutMs);
    const SearchResult& result = search.getSearchResult();
    QCOMPARE(result.results.size(), 1);
    QCOMPARE(result.results.first().results.size(), 2);
}

// Ensures "Select all" in the search dialog asks the editor page without waiting and still selects every match.
void NotepadqqTest::selectAllInSearchDialogRunsWithoutNestedEventLoop()
{
    const auto window = std::make_unique<MainWindow>(QStringList());
    window->setAttribute(Qt::WA_DeleteOnClose, false);
    EditorNS::Editor* editor = window->currentEditor();
    auto typing = editor->setValue("one two one\n");
    QTRY_VERIFY_WITH_TIMEOUT(typing.isFulfilled(), kEditorPageTimeoutMs);

    frmSearchReplace dialog(window->topEditorContainer(), window.get());
    dialog.setSearchText("one");

    bool timerFired = false;
    QTimer::singleShot(0, this, [&timerFired] { timerFired = true; });
    QVERIFY(QMetaObject::invokeMethod(&dialog, "on_btnSelectAll_clicked", Qt::DirectConnection));
    QVERIFY(!timerFired);

    QTRY_COMPARE_WITH_TIMEOUT(selectedTextsOf(editor), QStringList({"one", "one"}), kEditorPageTimeoutMs);
}

// Ensures an extension gets an editor's text without the editor waiting in a nested event loop, and that replies keep
// the order of the requests although the first one waits for the editor page: extensions match replies by order.
void NotepadqqTest::extensionRepliesKeepRequestOrder()
{
    const auto window = std::make_unique<MainWindow>(QStringList());
    window->setAttribute(Qt::WA_DeleteOnClose, false);
    EditorNS::Editor* editor = window->currentEditor();
    auto typing = editor->setValue("extension text\n");
    QTRY_VERIFY_WITH_TIMEOUT(typing.isFulfilled(), kEditorPageTimeoutMs);

    auto runtime = QSharedPointer<Extensions::RuntimeSupport>::create();
    auto stub = QSharedPointer<Extensions::Stubs::Stub>(new Extensions::Stubs::EditorStub(editor, runtime.data()));
    const qint64 editorId = runtime->presentObject(stub);

    // A zero timer only fires when an event loop runs, so it shows whether answering the extension ran one.
    bool timerFired = false;
    QTimer::singleShot(0, this, [&timerFired] { timerFired = true; });
    Extensions::Stubs::Stub::StubReturnValue directReply;
    QVERIFY(stub->invoke("value", directReply, QJsonArray()));
    QVERIFY(!timerFired);
    Extensions::ExtensionsServer server(runtime);
    QVERIFY(server.startServer(QString("nqq-test-extensions-%1").arg(QCoreApplication::applicationPid())));

    QLocalSocket client;
    client.connectToServer(server.socketPath());
    QVERIFY(client.waitForConnected(5000));
    const QString requests = QString(
        "{\"objectId\":%1,\"method\":\"value\",\"args\":[]}\n"
        "{\"objectId\":%1,\"method\":\"fileOnDiskChanged\",\"args\":[]}\n")
                                 .arg(editorId);
    client.write(requests.toUtf8());
    client.flush();

    // The first line announces the started extension; the replies follow in the order of the requests.
    QStringList lines;
    const auto readLines = [&client, &lines] {
        while (client.canReadLine())
            lines.append(QString::fromUtf8(client.readLine()).trimmed());
        return lines.size() >= 3;
    };
    QTRY_VERIFY_WITH_TIMEOUT(readLines(), kEditorPageTimeoutMs);

    const QJsonObject valueReply = QJsonDocument::fromJson(lines[1].toUtf8()).object();
    QCOMPARE(valueReply.value("err").toInt(), 0);
    QCOMPARE(valueReply.value("result").toString(), QString("extension text\n"));
    const QJsonObject flagReply = QJsonDocument::fromJson(lines[2].toUtf8()).object();
    QCOMPARE(flagReply.value("err").toInt(), 0);
    QCOMPARE(flagReply.value("result").toBool(true), false);
}

// Ensures extensions get the answers of the editor methods that return a promise. The stub waits for the editor page
// instead of handing out the promise, which an extension cannot receive.
void NotepadqqTest::extensionGetsAnswersOfPromiseMethods()
{
    const auto window = std::make_unique<MainWindow>(QStringList());
    window->setAttribute(Qt::WA_DeleteOnClose, false);
    EditorNS::Editor* editor = window->currentEditor();
    auto typing = editor->setValue("alpha beta\n");
    QTRY_VERIFY_WITH_TIMEOUT(typing.isFulfilled(), kEditorPageTimeoutMs);
    editor->setSelection(0, 0, 0, 5);

    auto runtime = QSharedPointer<Extensions::RuntimeSupport>::create();
    Extensions::Stubs::EditorStub stub(editor, runtime.data());
    // Calls a method the way an extension does and waits for the answer the extension would get.
    const auto call = [&stub](const QString& method) -> std::optional<QJsonValue> {
        Extensions::Stubs::Stub::StubReturnValue reply;
        if (!stub.invoke(method, reply, QJsonArray()) || !reply.deferredResult)
            return std::nullopt;
        return answerOf(*reply.deferredResult);
    };

    QCOMPARE(call("selectedTexts").value_or(QJsonValue()).toArray(), QJsonArray({"alpha"}));
    QVERIFY(call("getHistoryGeneration").value_or(QJsonValue()).toInt() > 0);
    QVERIFY(call("markDirty").has_value());
    QVERIFY(!isCleanOf(editor));
    QVERIFY(call("markClean").has_value());
    QVERIFY(isCleanOf(editor));
}

// An object an extension calls into: one method returns a promise, a type Qt does not know by name, the other a plain
// value. It counts the calls that reached it.
class ExtensionTarget : public QObject {
    Q_OBJECT

public:
    Q_INVOKABLE QtPromise::QPromise<int> promised()
    {
        ++calls;
        return QtPromise::QPromise<int>::resolve(1);
    }

    Q_INVOKABLE int plain()
    {
        ++calls;
        return 42;
    }

    int calls = 0;
};

// The smallest stub through which extensions reach every invokable method of an ExtensionTarget.
class ExtensionTargetStub : public Extensions::Stubs::Stub {
public:
    ExtensionTargetStub(QObject* object, Extensions::RuntimeSupport* runtime)
        : Stub(object, runtime)
    {
    }

    ~ExtensionTargetStub() override {}

    NQQ_STUB_NAME("ExtensionTarget")
};

// Ensures an extension cannot call a method whose return type Qt does not know by name. Before the fix the call went
// ahead and wrote the result into a variant that held no such object: undefined behaviour, which UBSan reports, and
// the promise leaked.
void NotepadqqTest::extensionCannotCallMethodReturningUnknownType()
{
    ExtensionTarget target;
    auto runtime = QSharedPointer<Extensions::RuntimeSupport>::create();
    ExtensionTargetStub stub(&target, runtime.data());

    Extensions::Stubs::Stub::StubReturnValue promised;
    QVERIFY(!stub.invoke("promised", promised, QJsonArray()));
    QCOMPARE(static_cast<int>(promised.error), static_cast<int>(Extensions::Stubs::Stub::ErrorCode::UNSUPPORTED_TYPE));
    QCOMPARE(target.calls, 0);

    Extensions::Stubs::Stub::StubReturnValue plain;
    QVERIFY(stub.invoke("plain", plain, QJsonArray()));
    QCOMPARE(plain.result.toInt(), 42);
    QCOMPARE(target.calls, 1);
}

QTEST_MAIN(NotepadqqTest)

#include "tst_notepadqqtest.moc"
