#include "include/EditorNS/editor.h"
#include "include/EditorNS/editorpage.h"
#include "include/EditorNS/languageservice.h"
#include "include/EditorNS/valueblocks.h"
#include "include/Extensions/Stubs/editorstub.h"
#include "include/Extensions/extension.h"
#include "include/Extensions/extensionproblems.h"
#include "include/Extensions/extensionsloader.h"
#include "include/Extensions/extensionsserver.h"
#include "include/Extensions/installextension.h"
#include "include/Extensions/runtimesupport.h"
#include "include/Search/advancedsearchdock.h"
#include "include/Search/filereplacer.h"
#include "include/Search/filesearcher.h"
#include "include/Search/frmsearchreplace.h"
#include "include/Search/searchinstance.h"
#include "include/Search/searchobjects.h"
#include "include/Sessions/backupservice.h"
#include "include/Sessions/persistentcache.h"
#include "include/Sessions/sessions.h"
#include "include/docengine.h"
#include "include/editoruicontroller.h"
#include "include/frmabout.h"
#include "include/frmpreferences.h"
#include "include/keygrabber.h"
#include "include/largefileview.h"
#include "include/macrocontroller.h"
#include "include/mainwindow.h"
#include "include/notepadqq.h"
#include "include/nqqfiledialog.h"
#include "include/nqqrun.h"
#include "include/nqqsettings.h"
#include "include/shutdownguard.h"
#include "include/spellchecker.h"
#include "include/topeditorcontainer.h"

#include <QAbstractButton>
#include <QAbstractEventDispatcher>
#include <QApplication>
#include <QBuffer>
#include <QCheckBox>
#include <QCloseEvent>
#include <QComboBox>
#include <QDateTime>
#include <QDeadlineTimer>
#include <QDir>
#include <QDirIterator>
#include <QDockWidget>
#include <QElapsedTimer>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QFileSystemModel>
#include <QGroupBox>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QLocalSocket>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QPointer>
#include <QProcess>
#include <QPushButton>
#include <QRadioButton>
#include <QScopeGuard>
#include <QSettings>
#include <QShowEvent>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QStatusBar>
#include <QString>
#include <QTabBar>
#include <QTemporaryDir>
#include <QTextCodec>
#include <QThread>
#include <QTimer>
#include <QToolButton>
#include <QTranslator>
#include <QTreeWidget>
#include <QUrl>
#include <QWebEnginePage>
#include <QWebEngineView>
#include <QWheelEvent>
#include <QXmlStreamReader>
#include <QtTest>

#include <algorithm>
#include <chrono>
#include <memory>

#include <optional>

#ifdef Q_OS_UNIX
#include <sys/resource.h>
#include <sys/wait.h>
#include <unistd.h>

#include <csignal>
#endif
#ifdef Q_OS_LINUX
#include <sys/prctl.h>
#endif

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
    void acceptedCloseKeepsTabWidgetDestroyedObservers();
    void directWindowDeletionDestroysEditorUiControllerFirst();
    void closingTabWhileDocumentLoadsIsSafe();
    void editorCommandsReturnWithoutNestedEventLoop();
    void editorPageWaitsForItsModules();
    void loadingFileShowsTextAndReplacesNewTab();
    void loadingFileWaitsForABusyPage();
    void loadingFileInBackgroundShowsText();
    void mixedEncodingIsShownAndSavedAsUtf8();
    void reloadingFileKeepsCursor();
    void openingSearchResultSelectsMatch();
    void closingWindowWhileOpeningSearchResultIsSafe();
    void sessionSaveRunsWithoutNestedEventLoop();
    void closingTabWhileSessionSavesIsSafe();
    void autosaveWritesAndRemovesBackup();
    void changingFontRefreshesEditor();
    void indentGuidesAndWrapSymbolCanBeShown();
    void markdownStandsOutInEveryTheme();
    void markdownInlineHtmlEndsWithItsTag_data();
    void markdownInlineHtmlEndsWithItsTag();
    void juliaModeDoesNotHang();
    void reopenClosedTabBringsFilesBack();
    void moveTabActionsReorderTabs();
    void formatActionsIndentDocumentOrSelection();
    void searchWindowRemembersItsOptions();
    void statusBarAndTabBarCanBeHidden();
    void hiddenMenuBarCanBeBroughtBack();
    void changedFileIsReloadedAutomatically_data();
    void changedFileIsReloadedAutomatically();
    void changedFileWithUnsavedChangesAsks();
    void searchInSelectionLimitsMatches_data();
    void searchInSelectionLimitsMatches();
    void searchWindowReportsWhatHappened();
    void languageIsFoundByPath_data();
    void languageIsFoundByPath();
    void languageIsFoundByFirstLine_data();
    void languageIsFoundByFirstLine();
    void newLanguagesAreHighlighted_data();
    void newLanguagesAreHighlighted();
    void editorConfigAppliesWhenOpeningAndSaving();
    void multipleSelectionActionsSelect_data();
    void multipleSelectionActionsSelect();
    void bookmarksFollowActionsEditsAndClicks();
    void spellCheckUnderlinesAndCorrects();
    void clonedDocumentStaysInSync();
    void macrosRecordAndPlayBack();
    void lineOperationsJoinAndMoveLines_data();
    void lineOperationsJoinAndMoveLines();
    void scrollLineKeepsTheCursor();
    void commentActionsToggleComments_data();
    void commentActionsToggleComments();
    void cursorInTagMarksItsPartner();
    void longSelectionStaysOutOfTheInput();
    void typingBracketSurroundsSelection();
    void columnRulerFollowsMenuAndPreferences();
    void selectAllCountsEveryMatch_data();
    void selectAllCountsEveryMatch();
    void openEditorIsFoundByRelativePath();
    void indentFoldKeepsTrailingComments_data();
    void indentFoldKeepsTrailingComments();
    void aboutDialogFitsLongTexts();
    void searchWindowIsDialogAndReturnsFocus();
    void replaceAllHandlesZeroLengthMatches_data();
    void replaceAllHandlesZeroLengthMatches();
    void replaceStepsThroughZeroLengthMatches_data();
    void replaceStepsThroughZeroLengthMatches();
    void findNextMovesPastEmptyMatches();
    void editorKeysRunTheConfiguredActions();
    void selectedWordHighlightsWholeWords_data();
    void selectedWordHighlightsWholeWords();
    void savingNewFileAddsItToRecentDocuments();
    void qtTranslationCoversStandardButtons();
    void englishTranslationWritesPlurals();
    void largeTextReachesThePageInBlocks();
    void onlyVeryLargeFilesAskBeforeOpening();
    void largeFileOpensReadOnlyInTheViewer();
    void largeFileViewNavigatesSelectsAndFinds();
    void helpNoLongerOffersRunningAsRoot();
    void hiddenFilesSettingDrivesDialogFilter();
    void showingHiddenFilesGivesUpTheNativeDialog();
    void entryFiltersRevealDotFiles();
    void forcedQtDialogActuallyListsHiddenEntries();
    void hiddenFilesAreOffByDefault();
    void newViewTakesCurrentZoom();
    void newDocumentsTakeLowestFreeNumber();
    void savingUnencodableTextAsks_data();
    void savingUnencodableTextAsks();
    void unicodeFallbackPrefersUtf8();
    void crashRecoveryRestoresEachWindowOnce();
    void decliningCrashRecoveryDiscardsBackups();
    void unreadableBackupIsKeptNotRestored();
    void terminationSignalSavesSession();
    void terminationSignalBacksUpEveryWindow();
    void loadingSessionReportsUnreadableFile();
    void settingAsideSessionKeepsItsCache();
    void sessionCacheKeepsCharactersOfLegacyEncoding();
    void restoredUntitledTabKeepsItsName();
    void restoredSessionLoadsBackgroundTabsOnFirstShow();
    void shutdownQuitsWhenAPageDoesNotAnswer();
    void keyGrabberReportsFirstConflictInMenuOrder();
    void writeFromStringWritesUtf8BomOnRequest_data();
    void writeFromStringWritesUtf8BomOnRequest();
    void editorFontKeepsNamesWithQuotes_data();
    void editorFontKeepsNamesWithQuotes();
    void ctrlWheelZoomsInFineSteps_data();
    void ctrlWheelZoomsInFineSteps();
    void advancedSearchDockOwnsAllItsWidgets();
    void advancedSearchDockTogglesReplaceOptions();
    void openingFileReplacesUntouchedNewTab();
    void openingFileKeepsTabThatIsStillLoading();
    void readToStringDetectsEncoding_data();
    void readToStringDetectsEncoding();
    void writeFromStringKeepsUtf16WithoutBom_data();
    void writeFromStringKeepsUtf16WithoutBom();
    void replaceAllReplacesEveryMatch_data();
    void replaceAllReplacesEveryMatch();
    void replaceAllResolvesBackReferences_data();
    void replaceAllResolvesBackReferences();
    void replaceInFilesWritesReplacedContent();
    void replaceInFilesSkipsFileChangedSinceSearch();
    void sessionSaveFailureKeepsPreviousSession();
    void sessionSaveKeepsOnlyCurrentCacheFiles();
    void sessionSaveKeepsSessionFileInsideCacheDirectory();
    void sessionRestoresUnsavedTextFromCache();
    void writeFromStringReportsFullDisk();
    void writeKeepsOriginalWhenWritingFails();
    void writeKeepsSymlinkAndPermissions();
    void writeFallsBackToDirectWriteInReadOnlyDirectory();
    void saveKeepsWatchingTheReplacedFile();
    void runCommandKeepsEachPlaceholderValueInOneArgument_data();
    void runCommandKeepsEachPlaceholderValueInOneArgument();
    void editorStubNoticesClosedEditor();
    void closeDocumentSilencesEditorButKeepsDestroyed();
    void installDialogReportsInstallerThatCannotStart();
    void installDialogReportsCrashedInstaller();
    void installDialogAcceptsSuccessfulInstall();
    void switchingTabsUpdatesTitleWithoutNestedEventLoop();
    void savingDocumentRunsWithoutNestedEventLoop();
    void closingTabWhileSavingIsSafe();
    void closeAllClosesSavedTabs();
    void printingToPdfRunsWithoutNestedEventLoop();
    void searchingOpenDocumentsRunsWithoutNestedEventLoop();
    void selectAllInSearchDialogRunsWithoutNestedEventLoop();
    void extensionRepliesKeepRequestOrder();
    void replacingInOpenDocumentsReplacesMatches();
    void extensionStartsWithCurrentNodeOptions();
    void extensionReportsRuntimeThatExits();
    void savingAsRootDoesNotBlockTheWindow();
    void dismissingRootAuthenticationCancelsSave();
    void editingWhileSavingAsRootKeepsDocumentDirty();
    void failedEditorPageShowsBannerUntilReloaded();
    void crashedRendererReloadsFileFromDisk();
    void editorPageDoesNotFollowLinks();
    void editorPageAcceptsItsResolvedAddress();
    void mathRenderingDropsScriptLinks();
    void mathSkipsMarkdownCode();
    void extensionGetsAnswersOfPromiseMethods();
    void extensionCannotCallMethodReturningUnknownType();
    void installDialogRejectsBrokenManifest_data();
    void installDialogRejectsBrokenManifest();
    void extensionProblemsShowBannerAndList();
    void extensionProblemReportedLaterShowsBanner();
    void runtimeCheckReportsUnusableNode_data();
    void runtimeCheckReportsUnusableNode();
    void rootCopyCommandResolvesLinksForHelper();

private:
    /**
     * Cancels message boxes that stayed open longer than any test needs to answer them, and remembers them.
     * Notepadqq opens some boxes from asynchronous continuations; unanswered, their event loop would block the test.
     */
    void cancelUnansweredDialogs();

    QTemporaryDir m_settingsDirectory;
    /** Holds the test dictionary "xx_TEST" (see initTestCase()), found through $DICPATH. */
    QTemporaryDir m_dictionaryDirectory;
    /** The English translation, installed as Notepadqq installs it for English: it writes the plural forms. */
    QTranslator m_englishTranslation;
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

    // A dictionary of its own, so that spell checking tests do not depend on the dictionaries installed. It has to
    // be in $DICPATH before SpellChecker::shared() is first used, which happens with the first editor.
    QVERIFY(m_dictionaryDirectory.isValid());
    QFile affix(m_dictionaryDirectory.filePath("xx_TEST.aff"));
    QFile words(m_dictionaryDirectory.filePath("xx_TEST.dic"));
    QVERIFY(affix.open(QIODevice::WriteOnly) && words.open(QIODevice::WriteOnly));
    affix.write("SET UTF-8\nTRY esianrtolcdugmphbyfvkwz\n");
    words.write("4\nhello\nworld\nand\nthe\n");
    affix.close();
    words.close();
    qputenv("DICPATH", QFile::encodeName(m_dictionaryDirectory.path()));

    // The tests compare English texts, as an English user sees them.
    QVERIFY(m_englishTranslation.load(QLocale("en"), "notepadqq", "_", ":/translations"));
    QCoreApplication::installTranslator(&m_englishTranslation);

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

/** Line and column, as Editor::cursorPositionP() reports them; a name keeps the comma out of QCOMPARE. */
using CursorPosition = QPair<int, int>;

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
    // unique_ptr also deletes the window when a QVERIFY returns early; a leaked window crashes Qt at exit.
    const auto window = std::make_unique<MainWindow>(QStringList());
    window->setAttribute(Qt::WA_DeleteOnClose, false);

    QPointer<EditorUiController> controller = editorUiController(window.get());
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
}

// Ensures the exit-time disconnect leaves destroyed() observers of tab widgets intact.
// Qt's style sheet cache, for instance, uses destroyed() to drop the entries it keeps per widget
// address; losing that connection leaves them behind while other windows keep running, and
// Qt 6.9+ warns about it ("wildcard call disconnects from destroyed signal").
void NotepadqqTest::acceptedCloseKeepsTabWidgetDestroyedObservers()
{
    auto* window = new MainWindow(QStringList());
    window->setAttribute(Qt::WA_DeleteOnClose, false);

    EditorTabWidget* tabWidget = window->topEditorContainer()->currentTabWidget();
    bool observerNotified = false;
    connect(tabWidget, &QObject::destroyed, this, [&observerNotified] { observerNotified = true; });

    // Closing saves the session first, which asks the editor pages for their state; the first close request is
    // declined and the window closes itself once that is done.
    QTRY_VERIFY_WITH_TIMEOUT(window->close(), kEditorPageTimeoutMs);

    delete window;

    // The observer must still fire, because only the container's own connections were cut.
    QVERIFY(observerNotified);
}

// Ensures direct deletion tears down the controller before MainWindow's QObject destruction phase.
void NotepadqqTest::directWindowDeletionDestroysEditorUiControllerFirst()
{
    auto window = std::make_unique<MainWindow>(QStringList());
    EditorUiController* controller = editorUiController(window.get());
    QVERIFY(controller);

    QStringList destructionOrder;
    connect(controller, &QObject::destroyed, this, [&destructionOrder] { destructionOrder.append("controller"); });
    connect(window.get(), &QObject::destroyed, this, [&destructionOrder] { destructionOrder.append("window"); });

    window.reset();

    QCOMPARE(destructionOrder, QStringList({"controller", "window"}));
}

// Creates an empty file in the given directory and returns its URL.
static QUrl createEmptyFile(const QTemporaryDir& directory, const QString& fileName)
{
    QFile file(directory.filePath(fileName));
    if (!file.open(QIODevice::WriteOnly))
        return QUrl();
    return QUrl::fromLocalFile(file.fileName());
}

// Guards the intended behaviour: the untouched "new 1" tab of a fresh window gives way to the opened file.
void NotepadqqTest::openingFileReplacesUntouchedNewTab()
{
    QTemporaryDir files;
    QVERIFY(files.isValid());
    const QUrl openedUrl = createEmptyFile(files, "opened.txt");
    QVERIFY(!openedUrl.isEmpty());

    auto* window = new MainWindow(QStringList());
    EditorTabWidget* tabWidget = window->topEditorContainer()->currentTabWidget();
    QCOMPARE(tabWidget->count(), 1);

    window->getDocEngine()->getDocumentLoader().setUrl(openedUrl).setTabWidget(tabWidget).execute().wait();

    // The new document closes once its editor page has confirmed that it is untouched.
    QTRY_COMPARE_WITH_TIMEOUT(tabWidget->count(), 1, kEditorPageTimeoutMs);
    QCOMPARE(tabWidget->editor(0)->filePath(), openedUrl);

    delete window;
}

// Ensures opening a file does not close a tab whose background load has not finished yet.
//
// On startup the session restores tabs with DocEngine::loadDocumentsInBackground(), which marks each editor as
// isLoading until its content has been read. An unsaved tab restored from an empty cache file looks exactly like
// the untouched "new 1" tab meanwhile: no file path and clean. When a file passed on the command line was opened
// in that window, the foreground loader closed the restored tab, and the pending session callback then crashed on
// a tab index of -1 (Editor::tabName() called on a null editor).
void NotepadqqTest::openingFileKeepsTabThatIsStillLoading()
{
    QTemporaryDir files;
    QVERIFY(files.isValid());
    const QUrl openedUrl = createEmptyFile(files, "opened.txt");
    QVERIFY(!openedUrl.isEmpty());

    auto* window = new MainWindow(QStringList());
    EditorTabWidget* tabWidget = window->topEditorContainer()->currentTabWidget();
    QCOMPARE(tabWidget->count(), 1);

    // Put the only tab into the state of a restored tab whose background load is still running. Setting the flag
    // directly keeps the test deterministic instead of depending on the timing of a real background load.
    QPointer<EditorNS::Editor> loadingEditor = tabWidget->editor(0);
    QVERIFY(loadingEditor->filePath().isEmpty());
    loadingEditor->isLoading = true;

    window->getDocEngine()->getDocumentLoader().setUrl(openedUrl).setTabWidget(tabWidget).execute().wait();

    EditorNS::Editor* stillThere = loadingEditor.data();
    QVERIFY(stillThere);
    QCOMPARE(tabWidget->count(), 2);
    QCOMPARE(tabWidget->indexOf(stillThere), 0);
    QCOMPARE(tabWidget->editor(1)->filePath(), openedUrl);

    stillThere->isLoading = false;
    delete window;
}

// Encodes text with the named codec, as an editor saving in that encoding would write it to disk.
static QByteArray encodeAs(const char* codecName, const QString& text)
{ return QTextCodec::codecForName(codecName)->fromUnicode(text); }

static QByteArray encodeWithoutBom(const char* codecName, const QString& text)
{
    QTextCodec::ConverterState state(QTextCodec::IgnoreHeader);
    return QTextCodec::codecForName(codecName)->fromUnicode(text.constData(), static_cast<int>(text.size()), &state);
}

// Every row is a file content and the text a user expects to see when opening it. The expected codec is only
// checked where it is unambiguous: for single-byte encodings uchardet may pick any codec that decodes the
// sample correctly, e.g. ISO-8859-3 instead of ISO-8859-1 for German text.
void NotepadqqTest::readToStringDetectsEncoding_data()
{
    QTest::addColumn<QByteArray>("contents");
    QTest::addColumn<QString>("expectedText");
    QTest::addColumn<QByteArray>("expectedCodec");

    // A long ASCII part pushes the non-ASCII bytes beyond the 64 KiB uchardet used to look at.
    const QString asciiFiller = QStringLiteral("This line is plain ASCII text used as filler.\n").repeated(1600);
    // Source code with a single umlaut in a comment: uchardet took this for ISO-8859-1.
    const QString code = QStringLiteral("int add(int a, int b)\n{\n    return a + b;\n}\n").repeated(3);
    const QString codeWithUmlaut = code + QStringLiteral("// Prüfung\n") + code;

    // UTF-8 that uchardet guessed wrong, shown as "Ã„rger", "StraÃŸe" or "PrÃ¼fung" before.
    QTest::newRow("utf8-capital-umlaut") << QStringLiteral("Ärger\n").toUtf8() << QStringLiteral("Ärger\n")
                                         << QByteArray("UTF-8");
    QTest::newRow("utf8-sharp-s") << QStringLiteral("Straße\n").toUtf8() << QStringLiteral("Straße\n")
                                  << QByteArray("UTF-8");
    QTest::newRow("utf8-single-umlaut-in-code") << codeWithUmlaut.toUtf8() << codeWithUmlaut << QByteArray("UTF-8");

    // Behaviour that must not change.
    QTest::newRow("utf8-sentence") << QStringLiteral("Die Größe der Straße ändert sich.\n").toUtf8()
                                   << QStringLiteral("Die Größe der Straße ändert sich.\n") << QByteArray("UTF-8");
    QTest::newRow("ascii-is-utf8") << QByteArray("Just ASCII.\n") << QStringLiteral("Just ASCII.\n")
                                   << QByteArray("UTF-8");
    QTest::newRow("empty-is-utf8") << QByteArray() << QString() << QByteArray("UTF-8");
    QTest::newRow("latin1-sentence") << encodeAs("ISO-8859-1", QStringLiteral("Die Größe der Straße ändert sich.\n"))
                                     << QStringLiteral("Die Größe der Straße ändert sich.\n") << QByteArray();
    QTest::newRow("windows1251-russian") << encodeAs("windows-1251",
                                                QStringLiteral("Привет, это тестовый текст на русском языке.\n"))
                                         << QStringLiteral("Привет, это тестовый текст на русском языке.\n")
                                         << QByteArray("windows-1251");

    // Latin-1 after a long ASCII part was decoded as UTF-8, turning every umlaut into U+FFFD.
    QTest::newRow("latin1-after-64k") << encodeAs("ISO-8859-1", asciiFiller + QStringLiteral("Grüße\n"))
                                      << asciiFiller + QStringLiteral("Grüße\n") << QByteArray();

    const QString german = QStringLiteral("Die Größe der Straße ändert sich.\n");
    const QString japanese = QStringLiteral("1. これは日本語のテキストです。\n");
    QTest::newRow("utf16le-german") << encodeWithoutBom("UTF-16LE", german) << german << QByteArray("UTF-16LE");
    QTest::newRow("utf16be-german") << encodeWithoutBom("UTF-16BE", german) << german << QByteArray("UTF-16BE");
    QTest::newRow("utf16le-japanese") << encodeWithoutBom("UTF-16LE", japanese) << japanese << QByteArray("UTF-16LE");
    QTest::newRow("ascii-with-nul-is-not-utf16")
        << QByteArray("Hello\0World!", 12) << QString::fromLatin1("Hello\0World!", 12) << QByteArray("UTF-8");
    QTest::newRow("aligned-nul-is-not-utf16")
        << QByteArray("A\0\0\0B\0", 6) << QString::fromLatin1("A\0\0\0B\0", 6) << QByteArray("UTF-8");
}

// Ensures files are decoded with the encoding they were written in when no BOM tells it.
void NotepadqqTest::readToStringDetectsEncoding()
{
    QFETCH(QByteArray, contents);
    QFETCH(QString, expectedText);
    QFETCH(QByteArray, expectedCodec);

    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    QFile file(directory.filePath("sample.txt"));
    QVERIFY(file.open(QIODevice::WriteOnly));
    QCOMPARE(file.write(contents), contents.size());
    file.close();

    const DocEngine::DecodedText decoded = DocEngine::readToString(&file);

    QVERIFY(!decoded.error);
    QVERIFY(decoded.codec != nullptr);
    QVERIFY(!decoded.bom);
    QCOMPARE(decoded.text, expectedText);
    if (!expectedCodec.isEmpty()) {
        QCOMPARE(decoded.codec->name(), expectedCodec);
    }
}

void NotepadqqTest::writeFromStringKeepsUtf16WithoutBom_data()
{
    QTest::addColumn<QByteArray>("codecName");
    QTest::addColumn<bool>("bom");

    QTest::newRow("utf16le") << QByteArray("UTF-16LE") << false;
    QTest::newRow("utf16be") << QByteArray("UTF-16BE") << false;
    QTest::newRow("utf16le-bom") << QByteArray("UTF-16LE") << true;
    QTest::newRow("utf16be-bom") << QByteArray("UTF-16BE") << true;
}

// Ensures saving writes a BOM exactly when the document has one, so a file opened without BOM is saved unchanged.
void NotepadqqTest::writeFromStringKeepsUtf16WithoutBom()
{
    QFETCH(QByteArray, codecName);
    QFETCH(bool, bom);

    const QString text = QStringLiteral("Größe\n");
    const QByteArray expected =
        bom ? encodeAs(codecName.constData(), text) : encodeWithoutBom(codecName.constData(), text);

    DocEngine::DecodedText document;
    document.text = text;
    document.codec = QTextCodec::codecForName(codecName);
    document.bom = bom;

    QBuffer buffer;
    QVERIFY(DocEngine::writeFromString(&buffer, document));

    QCOMPARE(buffer.data(), expected);
}

void NotepadqqTest::replaceAllReplacesEveryMatch_data()
{
    QTest::addColumn<QString>("content");
    QTest::addColumn<QString>("search");
    QTest::addColumn<QString>("replacement");
    QTest::addColumn<QString>("expected");

    // Shorter, equal and longer replacements shift the text after each match differently; the longer one
    // also makes the result outgrow the original buffer.
    QTest::newRow("same length") << "foo bar foo" << "foo" << "baz" << "baz bar baz";
    QTest::newRow("shorter") << "foo bar foo" << "foo" << "x" << "x bar x";
    QTest::newRow("longer") << "foo bar foo" << "foo" << "longer" << "longer bar longer";
    QTest::newRow("empty replacement") << "foo bar foo" << "foo" << "" << " bar ";
    QTest::newRow("adjacent matches") << "foofoo" << "foo" << "x" << "xx";
    QTest::newRow("match is whole content") << "foo" << "foo" << "bar" << "bar";
    QTest::newRow("no match") << "foo bar" << "baz" << "x" << "foo bar";
    // Characters outside ASCII take more than one byte in UTF-8, which the old code copied into UTF-16.
    QTest::newRow("umlauts") << QString::fromUtf8("Grüße foo Straße") << "foo" << QString::fromUtf8("Maß")
                             << QString::fromUtf8("Grüße Maß Straße");
}

// Ensures that replacing plain-text matches only changes the matched text.
void NotepadqqTest::replaceAllReplacesEveryMatch()
{
    QFETCH(QString, content);
    QFETCH(QString, search);
    QFETCH(QString, replacement);
    QFETCH(QString, expected);

    SearchConfig config;
    config.searchString = search;
    config.searchMode = SearchConfig::ModePlainText;
    config.matchCase = true;
    const DocResult matches = FileSearcher::searchPlainText(config, content);

    FileReplacer::replaceAll(matches, content, replacement);

    QCOMPARE(content, expected);
}

void NotepadqqTest::replaceAllResolvesBackReferences_data()
{
    QTest::addColumn<QString>("content");
    QTest::addColumn<QString>("pattern");
    QTest::addColumn<QString>("replacement");
    QTest::addColumn<QString>("expected");

    QTest::newRow("swapped groups") << "mail alice@example and bob@host" << R"((\w+)@(\w+))" << R"(\2 at \1)"
                                    << "mail example at alice and host at bob";
    // A reference to a group the pattern does not have stays in the text unchanged.
    QTest::newRow("unknown group") << "ab" << "(a)(b)" << R"(\3-\1)" << R"(\3-a)";
    // A group that did not take part in the match inserts nothing.
    QTest::newRow("optional group") << "ac" << "(a)(b)?(c)" << R"([\2]\3)" << "[]c";
}

// Ensures that \1 to \9 in the replacement insert the matching capture group of every regex match.
void NotepadqqTest::replaceAllResolvesBackReferences()
{
    QFETCH(QString, content);
    QFETCH(QString, pattern);
    QFETCH(QString, replacement);
    QFETCH(QString, expected);

    const DocResult matches = FileSearcher::searchRegExp(QRegularExpression(pattern), content);

    FileReplacer::replaceAll(matches, content, replacement);

    QCOMPARE(content, expected);
}

// Ensures that "Replace in files" writes the replaced text to disk instead of corrupting the file.
void NotepadqqTest::replaceInFilesWritesReplacedContent()
{
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString filePath = directory.filePath("replace.txt");
    const QByteArray original("foo bar\nfoo baz\n");
    {
        QFile file(filePath);
        QVERIFY(file.open(QIODevice::WriteOnly));
        QCOMPARE(file.write(original), original.size());
    }

    // Build the search result the same way the advanced search dock does for a file system search.
    SearchConfig config;
    config.searchString = "foo";
    config.searchMode = SearchConfig::ModePlainText;
    config.matchCase = true;
    DocResult matches = FileSearcher::searchPlainText(config, QString::fromUtf8(original));
    matches.docType = DocResult::TypeFile;
    matches.fileName = filePath;
    SearchResult searchResult;
    searchResult.results.append(matches);

    FileReplacer replacer(searchResult, "replaced");
    replacer.start();
    QVERIFY(replacer.wait(10000));
    QVERIFY(!replacer.hasErrors());

    QFile file(filePath);
    QVERIFY(file.open(QIODevice::ReadOnly));
    QCOMPARE(file.readAll(), QByteArray("replaced bar\nreplaced baz\n"));
}

// Gives the current tab of the window unsaved content, as typed by the user.
// Waits until the editor page has answered a command; false if it did not settle in time. setValue() and
// markDirty() no longer wait themselves.
static bool settled(QtPromise::QPromise<void> command)
{
    return waitUntil([&command] { return !command.isPending(); }, kEditorPageTimeoutMs);
}

static void setUnsavedText(MainWindow* window, const QString& text)
{
    EditorNS::Editor* editor = window->currentEditor();
    QVERIFY(settled(editor->setValue(text)));
    QVERIFY(settled(editor->markDirty()));
}

// Returns the cache files a session file refers to.
static QStringList cacheFilePathsIn(const QString& sessionPath)
{
    QFile file(sessionPath);
    if (!file.open(QIODevice::ReadOnly))
        return {};

    QStringList paths;
    QXmlStreamReader reader(&file);
    while (!reader.atEnd()) {
        reader.readNext();
        if (!reader.isStartElement() || reader.name() != QStringLiteral("Tab"))
            continue;

        const QString path = reader.attributes().value("cacheFilePath").toString();
        if (!path.isEmpty())
            paths.append(path);
    }
    return paths;
}

// Returns the UTF-8 content of a file, or a null string if it cannot be read.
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

// Returns every file below a directory.
static QStringList filesBelow(const QString& directory)
{
    QStringList files;
    QDirIterator it(directory, QDir::Files | QDir::Hidden, QDirIterator::Subdirectories);
    while (it.hasNext())
        files.append(it.next());
    return files;
}

// Ensures a session save that fails leaves the previous session complete: its session file must still point
// to cache files that exist. Before the fix the cache directory was emptied first, so a failure while writing
// the new session lost every unsaved tab of the old one.
void NotepadqqTest::sessionSaveFailureKeepsPreviousSession()
{
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString sessionPath = directory.filePath("session.xml");
    const QString cachePath = directory.filePath("tabCache");

    // unique_ptr also deletes the window when a QVERIFY returns early; a leaked window crashes Qt at exit.
    auto window = std::make_unique<MainWindow>(QStringList());
    window->setAttribute(Qt::WA_DeleteOnClose, false);

    setUnsavedText(window.get(), "first unsaved text");
    QVERIFY(savedResult(
        Sessions::saveSession(window->getDocEngine(), window->topEditorContainer(), sessionPath, cachePath)));
    const QStringList firstCacheFiles = cacheFilePathsIn(sessionPath);
    QCOMPARE(firstCacheFiles.size(), 1);

    // A read-only session file makes the second save fail at its very last step.
    QVERIFY(QFile::setPermissions(sessionPath, QFile::ReadOwner));
    if (QFileInfo(sessionPath).isWritable()) {
        QFile::setPermissions(sessionPath, QFile::ReadOwner | QFile::WriteOwner);
        QSKIP("File permissions are not enforced for this user (root?)");
    }

    setUnsavedText(window.get(), "second unsaved text");
    const bool secondSaveSucceeded = savedResult(
        Sessions::saveSession(window->getDocEngine(), window->topEditorContainer(), sessionPath, cachePath));
    QFile::setPermissions(sessionPath, QFile::ReadOwner | QFile::WriteOwner);
    window.reset();

    QVERIFY(!secondSaveSucceeded);
    QCOMPARE(cacheFilePathsIn(sessionPath), firstCacheFiles);
    QCOMPARE(fileText(firstCacheFiles.first()), QStringLiteral("first unsaved text"));
}

// Ensures that after a successful save the cache only holds the files of the new session.
void NotepadqqTest::sessionSaveKeepsOnlyCurrentCacheFiles()
{
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString sessionPath = directory.filePath("session.xml");
    const QString cachePath = directory.filePath("tabCache");

    auto window = std::make_unique<MainWindow>(QStringList());
    window->setAttribute(Qt::WA_DeleteOnClose, false);

    setUnsavedText(window.get(), "first unsaved text");
    QVERIFY(savedResult(
        Sessions::saveSession(window->getDocEngine(), window->topEditorContainer(), sessionPath, cachePath)));
    setUnsavedText(window.get(), "second unsaved text");
    QVERIFY(savedResult(
        Sessions::saveSession(window->getDocEngine(), window->topEditorContainer(), sessionPath, cachePath)));
    window.reset();

    const QStringList cacheFiles = cacheFilePathsIn(sessionPath);
    QCOMPARE(cacheFiles.size(), 1);
    QCOMPARE(fileText(cacheFiles.first()), QStringLiteral("second unsaved text"));
    QCOMPARE(filesBelow(cachePath), cacheFiles);
}

// Ensures the cleanup after a save keeps a session file stored inside the cache directory, as the crash
// backup does with "window_<id>/window.xml".
void NotepadqqTest::sessionSaveKeepsSessionFileInsideCacheDirectory()
{
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString cachePath = directory.filePath("window_1");
    const QString sessionPath = cachePath + "/window.xml";

    auto window = std::make_unique<MainWindow>(QStringList());
    window->setAttribute(Qt::WA_DeleteOnClose, false);

    setUnsavedText(window.get(), "first unsaved text");
    QVERIFY(savedResult(
        Sessions::saveSession(window->getDocEngine(), window->topEditorContainer(), sessionPath, cachePath)));
    setUnsavedText(window.get(), "second unsaved text");
    QVERIFY(savedResult(
        Sessions::saveSession(window->getDocEngine(), window->topEditorContainer(), sessionPath, cachePath)));
    window.reset();

    QVERIFY(QFileInfo::exists(sessionPath));
    const QStringList cacheFiles = cacheFilePathsIn(sessionPath);
    QCOMPARE(cacheFiles.size(), 1);
    QCOMPARE(fileText(cacheFiles.first()), QStringLiteral("second unsaved text"));
}

// Returns whether any tab of the window currently shows exactly the given text.
static bool windowShowsText(MainWindow* window, const QString& text)
{
    bool found = false;
    window->topEditorContainer()->forEachEditor([&](int, int, EditorTabWidget*, EditorNS::Editor* editor) {
        found = valueOf(editor) == text;
        return !found;
    });
    return found;
}

// Ensures a saved session brings unsaved text back when it is loaded into a new window, including the cache
// files that each save now keeps in its own subdirectory.
void NotepadqqTest::sessionRestoresUnsavedTextFromCache()
{
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString sessionPath = directory.filePath("session.xml");
    const QString cachePath = directory.filePath("tabCache");

    auto window = std::make_unique<MainWindow>(QStringList());
    window->setAttribute(Qt::WA_DeleteOnClose, false);
    setUnsavedText(window.get(), "restored unsaved text");
    QVERIFY(savedResult(
        Sessions::saveSession(window->getDocEngine(), window->topEditorContainer(), sessionPath, cachePath)));
    window.reset();

    const auto restored = std::make_unique<MainWindow>(QStringList());
    restored->setAttribute(Qt::WA_DeleteOnClose, false);
    Sessions::loadSession(restored->getDocEngine(), restored->topEditorContainer(), sessionPath);

    // Session tabs load in the background, so wait until the cached text shows up.
    QTRY_VERIFY_WITH_TIMEOUT(windowShowsText(restored.get(), "restored unsaved text"), kEditorPageTimeoutMs);
}

// Creates a file with the given bytes; false if it cannot be written.
static bool createFileWithBytes(const QString& path, const QByteArray& bytes)
{
    QFile file(path);
    return file.open(QIODevice::WriteOnly) && file.write(bytes) == bytes.size();
}

// Returns the bytes of a file, or an empty array if it cannot be read.
static QByteArray readBytes(const QString& path)
{
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}

// Ensures a write that fails when the buffered data is flushed is reported. QFile buffers small writes, so
// on a full disk only the final flush fails; before the fix that error was ignored and the save counted as
// successful.
void NotepadqqTest::writeFromStringReportsFullDisk()
{
    if (!QFile::exists("/dev/full"))
        QSKIP("/dev/full is not available on this system");

    QFile file("/dev/full");
    DocEngine::DecodedText text;
    text.text = "hello";
    text.codec = QTextCodec::codecForName("UTF-8");

    QVERIFY(!DocEngine::writeFromString(&file, text));
}

#if defined(Q_OS_UNIX) && !defined(Q_OS_MACOS)
/** How long the child process of writeWithSmallFileSizeLimit() may take before it counts as hanging. */
static constexpr int kChildWriteTimeoutMs = 30000;

// Writes the content with DocEngine::write() in a child process whose file size limit is 4 KiB, so that writing
// fails half way as on a full disk. The limit applies to a whole process: set in the test process, it also hit the
// threads of QtWebEngine, and the next editor page sometimes never became ready. The child never dumps core; one
// that hangs is killed. Returns what write() returned, or nothing if the child did not finish normally.
static std::optional<bool> writeWithSmallFileSizeLimit(const QString& path, const DocEngine::DecodedText& content)
{
    const pid_t child = fork();
    if (child == -1)
        return std::nullopt;

    if (child == 0) {
#ifdef Q_OS_LINUX
        prctl(PR_SET_DUMPABLE, 0);
#endif
        const rlimit noCore{0, 0};
        setrlimit(RLIMIT_CORE, &noCore);
        // Exceeding the limit raises SIGXFSZ, which would end the child; ignored, write() fails with EFBIG.
        std::signal(SIGXFSZ, SIG_IGN);
        const rlimit smallFiles{4096, 4096};
        setrlimit(RLIMIT_FSIZE, &smallFiles);
        _exit(DocEngine::write(QUrl::fromLocalFile(path), content) ? 0 : 1);
    }

    const QDeadlineTimer deadline(kChildWriteTimeoutMs);
    int status = 0;
    pid_t finished = 0;
    while ((finished = waitpid(child, &status, WNOHANG)) == 0 && !deadline.hasExpired())
        QThread::msleep(10);
    if (finished == 0) {
        kill(child, SIGKILL);
        waitpid(child, &status, 0);
        return std::nullopt;
    }
    if (finished != child || !WIFEXITED(status))
        return std::nullopt;
    return WEXITSTATUS(status) == 0;
}
#endif

// Ensures that a save which fails half way leaves the previous file content intact. A file size limit makes
// every write beyond 4 KiB fail, like a disk that fills up during the save. Before the fix the file was
// truncated first and then written in place, so it ended up holding only the first 4 KiB of the new text.
void NotepadqqTest::writeKeepsOriginalWhenWritingFails()
{
#ifndef Q_OS_UNIX
    QSKIP("Needs RLIMIT_FSIZE");
#elif defined(Q_OS_MACOS)
    // The child would use Cocoa, which aborts in a child forked from a process with threads; QSaveFile, which this
    // tests, behaves the same everywhere.
    QSKIP("fork() without exec() is not safe in a process that uses Cocoa");
#else
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString path = directory.filePath("document.txt");
    const QByteArray original("original content\n");
    QVERIFY(createFileWithBytes(path, original));

    DocEngine::DecodedText content;
    content.text = QString(64 * 1024, QLatin1Char('x'));
    content.codec = QTextCodec::codecForName("UTF-8");

    QCOMPARE(writeWithSmallFileSizeLimit(path, content), std::optional<bool>(false));
    QCOMPARE(readBytes(path), original);
#endif
}

// Ensures saving through a symbolic link updates the link target and keeps both the link and the target's
// permissions, as QSaveFile replaces the file with a new one.
void NotepadqqTest::writeKeepsSymlinkAndPermissions()
{
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString target = directory.filePath("target.txt");
    const QString link = directory.filePath("link.txt");
    QVERIFY(createFileWithBytes(target, "old\n"));
    const QFile::Permissions permissions = QFile::ReadOwner | QFile::WriteOwner | QFile::ReadGroup;
    QVERIFY(QFile::setPermissions(target, permissions));
    if (!QFile::link(target, link))
        QSKIP("Symbolic links are not supported here");

    auto window = std::make_unique<MainWindow>(QStringList());
    window->setAttribute(Qt::WA_DeleteOnClose, false);
    QVERIFY(settled(window->currentEditor()->setValue("new content")));
    const auto content = answerOf(DocEngine::contentOf(window->currentEditor()));
    QVERIFY(content.has_value());
    const bool written = DocEngine::write(QUrl::fromLocalFile(link), *content);
    window.reset();

    QVERIFY(written);
    QVERIFY(QFileInfo(link).isSymLink());
    QCOMPARE(readBytes(target), QByteArray("new content"));
    // Compare owner, group and other bits only; the "User" bits describe the current user's access.
    const QFile::Permissions fileModeBits(0x7077);
    QCOMPARE(QFile::permissions(target) & fileModeBits, permissions & fileModeBits);
}

// Ensures a writable file in a directory without write permission can still be saved: QSaveFile cannot create
// its temporary file there and falls back to writing in place.
void NotepadqqTest::writeFallsBackToDirectWriteInReadOnlyDirectory()
{
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString subdirectory = directory.filePath("readonly");
    QVERIFY(QDir().mkpath(subdirectory));
    const QString path = subdirectory + "/document.txt";
    QVERIFY(createFileWithBytes(path, "old\n"));
    QVERIFY(QFile::setPermissions(subdirectory, QFile::ReadOwner | QFile::ExeOwner));
    if (createFileWithBytes(subdirectory + "/probe.txt", "probe")) {
        QFile::setPermissions(subdirectory, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
        QSKIP("Directory permissions are not enforced for this user (root?)");
    }

    auto window = std::make_unique<MainWindow>(QStringList());
    window->setAttribute(Qt::WA_DeleteOnClose, false);
    QVERIFY(settled(window->currentEditor()->setValue("new content")));
    const auto content = answerOf(DocEngine::contentOf(window->currentEditor()));
    QVERIFY(content.has_value());
    const bool written = DocEngine::write(QUrl::fromLocalFile(path), *content);
    window.reset();
    QFile::setPermissions(subdirectory, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);

    QVERIFY(written);
    QCOMPARE(readBytes(path), QByteArray("new content"));
}

// Ensures that saving, which now replaces the file with a new one, neither reports the own save as an external
// change nor stops noticing real external changes afterwards. macOS reports changes late, so the report of the own
// save can come once the file is watched again; it must not count either. Before the fix it sometimes did there.
void NotepadqqTest::saveKeepsWatchingTheReplacedFile()
{
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString path = directory.filePath("watched.txt");

    const auto window = std::make_unique<MainWindow>(QStringList());
    window->setAttribute(Qt::WA_DeleteOnClose, false);
    DocEngine* docEngine = window->getDocEngine();
    EditorTabWidget* tabWidget = window->topEditorContainer()->currentTabWidget();
    EditorNS::Editor* editor = window->currentEditor();
    const int tab = tabWidget->currentIndex();

    // The first save creates the file and starts watching it; the second one replaces the watched file.
    QVERIFY(settled(editor->setValue("first")));
    QCOMPARE(answerOf(docEngine->saveDocument(tabWidget, tab, QUrl::fromLocalFile(path))).value_or(-1),
        static_cast<int>(DocEngine::saveFileResult_Saved));
    QVERIFY(settled(editor->setValue("second")));
    QCOMPARE(answerOf(docEngine->saveDocument(tabWidget, tab)).value_or(-1),
        static_cast<int>(DocEngine::saveFileResult_Saved));
    QCOMPARE(readBytes(path), QByteArray("second"));

    QTest::qWait(500);
    QVERIFY2(!editor->fileOnDiskChanged(), "the own save must not count as an external change");

    // A late report of the own save, as the file system watcher sends it on macOS.
    QVERIFY(QMetaObject::invokeMethod(docEngine, "documentChanged", Q_ARG(QString, path)));
    QVERIFY2(!editor->fileOnDiskChanged(), "a late report of the own save must not count as an external change");

    QVERIFY(createFileWithBytes(path, "changed by another program"));
    QTRY_VERIFY_WITH_TIMEOUT(editor->fileOnDiskChanged(), 5000);
}

// Ensures "Replace in files" leaves a file alone that changed between search and replace: the stored match
// positions would hit the wrong text. Before the fix the replacement was written at the old offsets.
void NotepadqqTest::replaceInFilesSkipsFileChangedSinceSearch()
{
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString filePath = directory.filePath("changed.txt");
    const auto writeFile = [&filePath](const QByteArray& bytes) {
        QFile file(filePath);
        return file.open(QIODevice::WriteOnly) && file.write(bytes) == bytes.size();
    };
    QVERIFY(writeFile("foo bar\n"));

    SearchConfig config;
    config.searchString = "foo";
    config.searchMode = SearchConfig::ModePlainText;
    DocResult matches = FileSearcher::searchPlainText(config, QStringLiteral("foo bar\n"));
    matches.docType = DocResult::TypeFile;
    matches.fileName = filePath;
    SearchResult searchResult;
    searchResult.results.append(matches);

    // Another program edits the file after the search; "foo" moves 8 characters to the right.
    const QByteArray changed("changed foo bar\n");
    QVERIFY(writeFile(changed));

    FileReplacer replacer(searchResult, "x");
    replacer.start();
    QVERIFY(replacer.wait(10000));

    QVERIFY(replacer.hasErrors());
    QVERIFY(replacer.getErrors().first().contains(filePath));
    QFile file(filePath);
    QVERIFY(file.open(QIODevice::ReadOnly));
    QCOMPARE(file.readAll(), changed);
}

void NotepadqqTest::runCommandKeepsEachPlaceholderValueInOneArgument_data()
{
    QTest::addColumn<QString>("command");
    QTest::addColumn<QString>("path");
    QTest::addColumn<QStringList>("expected");

    QTest::newRow("path with spaces") << "gedit %path%" << "/tmp/my file.txt"
                                      << QStringList({"gedit", "/tmp/my file.txt"});
    QTest::newRow("quoted placeholder") << R"(gedit "%path%")" << "/tmp/my file.txt"
                                        << QStringList({"gedit", "/tmp/my file.txt"});
    // Before the fix the quotes in the file name closed the template's quotes and added "--new-window.txt" as
    // an option of its own.
    QTest::newRow("quotes in file name") << R"(gedit "%path%")" << R"(/tmp/a" "--new-window.txt)"
                                         << QStringList({"gedit", R"(/tmp/a" "--new-window.txt)"});
    QTest::newRow("placeholder inside argument")
        << "tool --file=%path%" << "/tmp/my file.txt" << QStringList({"tool", "--file=/tmp/my file.txt"});
    QTest::newRow("several placeholders") << "cp %path% %directory%/backup" << "/tmp/my file.txt"
                                          << QStringList({"cp", "/tmp/my file.txt", "/tmp/backup"});
    // A value that looks like a placeholder is inserted as it is, not expanded a second time.
    QTest::newRow("value containing a placeholder")
        << "echo %path%" << "/tmp/%filename%.txt" << QStringList({"echo", "/tmp/%filename%.txt"});
    QTest::newRow("placeholder without value")
        << "grep %selection% %path%" << "/tmp/a.txt" << QStringList({"grep", "%selection%", "/tmp/a.txt"});
    QTest::newRow("empty command") << "" << "/tmp/a.txt" << QStringList();
}

// Ensures that a file name or selection inserted into a "Run" command stays exactly one argument, whatever
// characters it contains.
void NotepadqqTest::runCommandKeepsEachPlaceholderValueInOneArgument()
{
    QFETCH(QString, command);
    QFETCH(QString, path);
    QFETCH(QStringList, expected);

    const QHash<QString, QString> placeholders = {
        {"%path%", path},
        {"%filename%", "my file.txt"},
        {"%directory%", "/tmp"},
    };

    QCOMPARE(NqqRun::RunDialog::expandCommand(command, placeholders), expected);
}

// Ensures an extension stub stops pointing at an editor once its tab is closed and the editor deleted, so
// RuntimeSupport answers OBJECT_DEALLOCATED instead of calling into freed memory. Before the fix the stub
// tracked the editor through a destroyed() connection that closeDocument() cut with editor->disconnect().
void NotepadqqTest::editorStubNoticesClosedEditor()
{
    // unique_ptr also deletes the window when a QVERIFY returns early; a leaked window crashes Qt at exit.
    auto window = std::make_unique<MainWindow>(QStringList());
    window->setAttribute(Qt::WA_DeleteOnClose, false);
    EditorTabWidget* tabWidget = window->topEditorContainer()->currentTabWidget();
    window->getDocEngine()->addNewDocument("closed by test", true, tabWidget);

    Extensions::Stubs::EditorStub stub(window->currentEditor(), nullptr);
    QVERIFY(stub.isAlive());

    window->getDocEngine()->closeDocument(tabWidget, tabWidget->currentIndex());
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    const bool isAliveAfterClose = stub.isAlive();
    window.reset();

    QVERIFY(!isAliveAfterClose);
}

// Ensures closing a tab stops the editor from calling any connected slot, while destroyed() still reaches its
// observers when the editor is deleted.
void NotepadqqTest::closeDocumentSilencesEditorButKeepsDestroyed()
{
    auto window = std::make_unique<MainWindow>(QStringList());
    window->setAttribute(Qt::WA_DeleteOnClose, false);
    EditorTabWidget* tabWidget = window->topEditorContainer()->currentTabWidget();
    window->getDocEngine()->addNewDocument("closed by test", true, tabWidget);
    EditorNS::Editor* editor = window->currentEditor();

    int cleanChangedCalls = 0;
    bool destroyedReceived = false;
    connect(editor, &EditorNS::Editor::cleanChanged, this, [&cleanChangedCalls] { ++cleanChangedCalls; });
    connect(editor, &QObject::destroyed, this, [&destroyedReceived] { destroyedReceived = true; });

    window->getDocEngine()->closeDocument(tabWidget, tabWidget->currentIndex());
    // The editor still exists until the deferred delete runs; anything it emits now must not arrive.
    emit editor->cleanChanged(true);
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    window.reset();

    QCOMPARE(cleanChangedCalls, 0);
    QVERIFY(destroyedReceived);
}

// Closes every message box that becomes modal while this object exists and remembers the window titles, so tests
// can drive code that calls QMessageBox::exec().
class MessageBoxCloser : public QObject {
public:
    MessageBoxCloser()
    {
        connect(&m_timer, &QTimer::timeout, this, [this] { closeMessageBox(); });
        m_timer.start(20);
    }

    QStringList titles;

private:
    void closeMessageBox()
    {
        auto* box = qobject_cast<QMessageBox*>(QApplication::activeModalWidget());
        if (box == nullptr)
            return;
        titles.append(box->windowTitle());
        box->done(QMessageBox::Ok);
    }

    QTimer m_timer;
};

// Whether the extension tools are staged next to the test binary. The install dialog runs its Node.js process in
// that folder; it is missing when only the test targets were built, and in the macOS test bundle.
static bool hasExtensionTools()
{ return QDir(Notepadqq::extensionToolsPath()).exists(); }

// What the user sees after clicking "Install" in the extension dialog.
struct InstallOutcome {
    QStringList messageTitles;
    bool isDialogEnabled = false;
    int dialogResult = QDialog::Rejected;
};

// Opens the install dialog with a shell script standing in for Node.js: it prints a manifest for
// readmanifest.js and runs installCommands for install.js. With canStartInstaller == false the runtime path is
// switched to a missing file after the manifest has been read, so starting install.js fails.
static InstallOutcome runExtensionInstall(const QString& installCommands, bool canStartInstaller)
{
    QTemporaryDir directory;
    const QString fakeNode = directory.filePath("fake-node");
    QFile script(fakeNode);
    if (!script.open(QIODevice::WriteOnly))
        return {};
    script.write(
        "#!/bin/sh\ncase \"$1\" in\n"
        "readmanifest.js) echo '{\"name\":\"Fake\",\"unique_name\":\"test.fake\",\"version\":\"1.0.0\","
        "\"runtime\":\"nodejs\"}' ;;\n"
        "install.js) " +
        installCommands.toUtf8() + " ;;\nesac\n");
    script.close();
    script.setPermissions(QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);

    NqqSettings& settings = NqqSettings::getInstance();
    settings.Extensions.setRuntimeNodeJS(fakeNode);
    Extensions::InstallExtension dialog(directory.filePath("extension.nqqext"));
    if (!canStartInstaller)
        settings.Extensions.setRuntimeNodeJS(directory.filePath("missing-node"));

    MessageBoxCloser closer;
    dialog.findChild<QPushButton*>("btnInstall")->click();
    if (!QTest::qWaitFor([&closer] { return !closer.titles.isEmpty(); }, 10000))
        qWarning("The install dialog showed no message within 10 s");
    settings.Extensions.setRuntimeNodeJS(QString());

    return {closer.titles, dialog.isEnabled(), dialog.result()};
}

// Ensures a Node.js runtime that cannot be started is reported and the dialog stays usable. Before the fix the
// handler was connected to QProcess::error, which is no signal in Qt 6: nothing happened and the disabled dialog,
// "Cancel" included, never came back.
void NotepadqqTest::installDialogReportsInstallerThatCannotStart()
{
#ifndef Q_OS_UNIX
    QSKIP("Uses a shell script as fake Node.js runtime");
#else
    if (!hasExtensionTools())
        QSKIP("The extension tools are not staged next to the test binary");
    const InstallOutcome outcome = runExtensionInstall("exit 0", false);
    QCOMPARE(outcome.messageTitles, QStringList({"Error installing the extension"}));
    QVERIFY(outcome.isDialogEnabled);
#endif
}

// Ensures a crashing installer is reported as an error, once, and the dialog stays usable. SIGKILL ends the
// script like a crash (QProcess::CrashExit) without making the system write a core dump.
void NotepadqqTest::installDialogReportsCrashedInstaller()
{
#ifndef Q_OS_UNIX
    QSKIP("Uses a shell script as fake Node.js runtime");
#else
    if (!hasExtensionTools())
        QSKIP("The extension tools are not staged next to the test binary");
    const InstallOutcome outcome = runExtensionInstall("kill -KILL $$", true);
    QCOMPARE(outcome.messageTitles, QStringList({"Error installing the extension"}));
    QVERIFY(outcome.isDialogEnabled);
    QVERIFY(outcome.dialogResult != QDialog::Accepted);
#endif
}

// Ensures a successful installation is still reported as such and closes the dialog with "accepted".
void NotepadqqTest::installDialogAcceptsSuccessfulInstall()
{
#ifndef Q_OS_UNIX
    QSKIP("Uses a shell script as fake Node.js runtime");
#else
    if (!hasExtensionTools())
        QSKIP("The extension tools are not staged next to the test binary");
    const InstallOutcome outcome = runExtensionInstall("echo installed", true);
    QCOMPARE(outcome.messageTitles, QStringList({"Extension installed"}));
    QCOMPARE(outcome.dialogResult, int(QDialog::Accepted));
#endif
}

// Returns the replace text field of the advanced search, or nullptr if it is not inside the dock.
static QComboBox* findReplaceTextField(QDockWidget* dock)
{
    for (QComboBox* comboBox : dock->findChildren<QComboBox*>()) {
        if (comboBox->lineEdit() != nullptr && comboBox->lineEdit()->placeholderText() == "Replace Text")
            return comboBox;
    }
    return nullptr;
}

// Ensures every part of the advanced search dock is owned by the dock and is deleted with it. Before the fix the
// "more options" menu had no parent, and the replace options were only attached to the dock while shown, so a
// window whose replace options were never opened leaked them; LeakSanitizer reported over 4,000 allocations.
void NotepadqqTest::advancedSearchDockOwnsAllItsWidgets()
{
    // unique_ptr also deletes the window when a QVERIFY returns early; a leaked window crashes Qt at exit.
    const auto window = std::make_unique<MainWindow>(QStringList());
    auto* dock = window->findChild<QDockWidget*>("advancedSearchDockWidget");
    QVERIFY(dock != nullptr);

    QVERIFY2(findReplaceTextField(dock) != nullptr, "the hidden replace options must belong to the dock");
    for (QToolButton* button : dock->findChildren<QToolButton*>()) {
        if (button->menu() != nullptr)
            QVERIFY2(button->menu()->parent() != nullptr, "QToolButton::setMenu() does not take ownership");
    }
}

// Ensures the "Replace Options" button still shows and hides the replace options.
void NotepadqqTest::advancedSearchDockTogglesReplaceOptions()
{
    const auto window = std::make_unique<MainWindow>(QStringList());
    auto* dock = window->findChild<QDockWidget*>("advancedSearchDockWidget");
    QVERIFY(dock != nullptr);
    QComboBox* replaceText = findReplaceTextField(dock);
    QVERIFY(replaceText != nullptr);

    QToolButton* toggle = nullptr;
    for (QToolButton* button : dock->findChildren<QToolButton*>()) {
        if (button->text() == "Replace Options")
            toggle = button;
    }
    QVERIFY(toggle != nullptr);

    QVERIFY(!replaceText->isVisibleTo(dock));
    toggle->setChecked(true);
    QVERIFY(replaceText->isVisibleTo(dock));
    toggle->setChecked(false);
    QVERIFY(!replaceText->isVisibleTo(dock));
}

void NotepadqqTest::ctrlWheelZoomsInFineSteps_data()
{
    QTest::addColumn<int>("angleDelta");
    QTest::addColumn<int>("eventCount");
    QTest::addColumn<bool>("isCtrlPressed");
    QTest::addColumn<double>("expectedZoomChange");

    // Touchpads and high-resolution wheels split one notch (120) into several small events. Before the fix
    // angleDelta().y() / 120 was an integer division, so each of these events changed the zoom by 0.
    QTest::newRow("touchpad steps") << 15 << 8 << true << 0.1;
    QTest::newRow("mouse wheel notch") << 120 << 1 << true << 0.1;
    QTest::newRow("zoom out") << -120 << 2 << true << -0.2;
    QTest::newRow("without Ctrl") << 120 << 1 << false << 0.0;
}

// Ensures Ctrl + wheel zooms by 0.1 per notch, however the notch is split into events.
void NotepadqqTest::ctrlWheelZoomsInFineSteps()
{
    QFETCH(int, angleDelta);
    QFETCH(int, eventCount);
    QFETCH(bool, isCtrlPressed);
    QFETCH(double, expectedZoomChange);

    const auto window = std::make_unique<MainWindow>(QStringList());
    EditorUiController* controller = editorUiController(window.get());
    QVERIFY(controller);
    // Leave the default zoom behind for the following tests, even if a check fails.
    const auto restoreZoom = qScopeGuard([controller] { controller->restoreDefaultZoom(); });

    EditorTabWidget* tabWidget = window->topEditorContainer()->currentTabWidget();
    const int tab = tabWidget->currentIndex();
    const qreal zoomBefore = tabWidget->editor(tab)->zoomFactor();
    const Qt::KeyboardModifiers modifiers = isCtrlPressed ? Qt::ControlModifier : Qt::NoModifier;

    for (int i = 0; i < eventCount; ++i) {
        const QPointF position(10, 10);
        QWheelEvent event(
            position, position, QPoint(), QPoint(0, angleDelta), Qt::NoButton, modifiers, Qt::NoScrollPhase, false);
        controller->handleMouseWheel(tabWidget, tab, &event);
    }

    QVERIFY2(qAbs(tabWidget->editor(tab)->zoomFactor() - (zoomBefore + expectedZoomChange)) < 1e-6,
        qPrintable(QString("zoom went from %1 to %2").arg(zoomBefore).arg(tabWidget->editor(tab)->zoomFactor())));
}

// Runs JavaScript in the editor page and returns the result as a string, or a null string if it did not answer
// in time. The result lives in shared state, so a late answer cannot write to a finished test.
static QString evaluateInEditor(EditorNS::Editor* editor, const QString& script)
{
    auto* view = editor->findChild<QWebEngineView*>();
    if (view == nullptr)
        return QString();

    auto result = std::make_shared<std::pair<bool, QString>>(false, QString());
    view->page()->runJavaScript(script, [result](const QVariant& value) { *result = {true, value.toString()}; });
    if (!waitUntil([&result] { return result->first; }, 5000))
        return QString();
    return result->second;
}

// Waits until the editor page has created its editor. The page reports J_EVT_READY in the same step, so a
// request sent afterwards is not held back. A request sent earlier waits for that report, but is dropped after
// the ten seconds request timeout if the page is slow to load.
static bool waitForEditorPage(EditorNS::Editor* editor)
{
    const QString script = "String(document.querySelector('.CodeMirror, .monaco-editor') !== null)";
    return waitUntil([editor, &script] { return evaluateInEditor(editor, script) == "true"; }, 120000);
}

void NotepadqqTest::editorFontKeepsNamesWithQuotes_data()
{
    QTest::addColumn<QString>("family");
    // How the browser serializes the parsed name (CSSOM): inside "..." a backslash appears escaped.
    QTest::addColumn<QString>("serialized");

    QTest::newRow("plain") << "DejaVu Sans Mono" << "DejaVu Sans Mono";
    QTest::newRow("one quote") << "Bob's Mono" << "Bob's Mono";
    // Before the fix only the first quote was escaped; the second one ended the CSS string early.
    QTest::newRow("two quotes") << "Bob's Font's Mono" << "Bob's Font's Mono";
    QTest::newRow("backslash") << R"(Back\Slash Mono)" << R"(Back\\Slash Mono)";
}

// Ensures the editor applies the configured font whatever characters its name contains. A broken CSS declaration
// is silently dropped by the browser, so the editor fell back to its default font.
void NotepadqqTest::editorFontKeepsNamesWithQuotes()
{
    QFETCH(QString, family);
    QFETCH(QString, serialized);

    const auto window = std::make_unique<MainWindow>(QStringList());
    EditorNS::Editor* editor = window->currentEditor();
    QVERIFY(waitForEditorPage(editor));
    editor->setFont(family, 12, 1.0);

    // The font-family of the rule the editor generated; empty if the browser rejected the declaration.
    const QString script =
        "(function () { var tag = document.getElementById('userFont');"
        "  return tag && tag.sheet && tag.sheet.cssRules.length"
        "      ? tag.sheet.cssRules[0].style.fontFamily : ''; })()";
    QTRY_VERIFY_WITH_TIMEOUT(evaluateInEditor(editor, script).contains(serialized), 10000);
}

void NotepadqqTest::writeFromStringWritesUtf8BomOnRequest_data()
{
    QTest::addColumn<QByteArray>("codecName");
    QTest::addColumn<bool>("bom");
    QTest::addColumn<QByteArray>("expected");

    // "ä" followed by a line break, encoded in the codec of the row.
    const QByteArray utf8Bom("\xEF\xBB\xBF");
    QTest::newRow("UTF-8 with BOM") << QByteArray("UTF-8") << true << utf8Bom + "\xC3\xA4\n";
    QTest::newRow("UTF-8 without BOM") << QByteArray("UTF-8") << false << QByteArray("\xC3\xA4\n");
    // Only UTF-8 gets a BOM written by Notepadqq; a single-byte codec has none.
    QTest::newRow("ISO-8859-1 with BOM") << QByteArray("ISO-8859-1") << true << QByteArray("\xE4\n");
}

// Ensures a document saved as "UTF-8 with BOM" starts with exactly the three BOM bytes, followed by the text.
void NotepadqqTest::writeFromStringWritesUtf8BomOnRequest()
{
    QFETCH(QByteArray, codecName);
    QFETCH(bool, bom);
    QFETCH(QByteArray, expected);

    DocEngine::DecodedText text;
    text.text = QString::fromUtf8("\xC3\xA4\n");
    text.codec = QTextCodec::codecForName(codecName);
    text.bom = bom;
    QVERIFY(text.codec != nullptr);

    QBuffer buffer;
    QVERIFY(DocEngine::writeFromString(&buffer, text));
    QCOMPARE(buffer.data(), expected);
}

// Ensures the shortcut conflict the preferences dialog scrolls to is the first conflicting action in menu order.
// std::sort may reorder elements that compare equal, and libstdc++ does so for lists longer than 16 entries, so
// before the fix the reported conflict depended on the standard library.
void NotepadqqTest::keyGrabberReportsFirstConflictInMenuOrder()
{
    QMenu menu;
    menu.setObjectName("menuTest");
    for (int i = 0; i < 40; ++i) {
        QAction* action = menu.addAction(QString("Action %1").arg(i));
        action->setObjectName(QString("action%1").arg(i));
        action->setShortcut(QKeySequence("Ctrl+K"));
    }

    KeyGrabber grabber;
    grabber.addMenus({&menu});
    grabber.expandAll();
    // A view a few rows high, so that only scrolling can bring the first action into view.
    grabber.resize(400, 120);
    grabber.show();
    QVERIFY(QTest::qWaitForWindowExposed(&grabber));

    grabber.checkForConflicts();
    QVERIFY(grabber.hasConflicts());
    grabber.scrollToBottom();
    grabber.scrollToConflict();

    // Only the vertical position matters; the rows are wider than the view.
    QTreeWidgetItem* firstAction = grabber.topLevelItem(0)->child(0);
    QCOMPARE(firstAction->text(0), QString("Action 0"));
    const QRect firstActionRect = grabber.visualItemRect(firstAction);
    QVERIFY(firstActionRect.top() >= 0);
    QVERIFY(firstActionRect.bottom() < grabber.viewport()->height());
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

// Ensures require.js on the editor page waits for its modules as long as they take. With its default limit of seven
// seconds, a page that started slowly lost a module ("Load timeout for modules") and never answered Notepadqq.
void NotepadqqTest::editorPageWaitsForItsModules()
{
#ifdef NQQ_USE_MONACO
    QSKIP("The Monaco page loads its modules without require.js");
#else
    const auto window = std::make_unique<MainWindow>(QStringList());
    window->setAttribute(Qt::WA_DeleteOnClose, false);
    EditorNS::Editor* editor = window->currentEditor();
    QVERIFY(waitForEditorPage(editor));

    QCOMPARE(evaluateInEditor(editor, "String(requirejs.s.contexts._.config.waitSeconds)"), QString("0"));
#endif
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

// Ensures a page that is busy for a while does not make a good file unreadable. The page had ten seconds to answer a
// request; on a busy machine it sometimes needed longer, and Notepadqq said "Error trying to open" (#141).
void NotepadqqTest::loadingFileWaitsForABusyPage()
{
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QUrl url = writeTextFile(directory, "busy.txt", "first line\n");
    QVERIFY(!url.isEmpty());

    const auto window = std::make_unique<MainWindow>(QStringList());
    window->setAttribute(Qt::WA_DeleteOnClose, false);
    EditorTabWidget* tabWidget = window->topEditorContainer()->currentTabWidget();
    auto loading = window->getDocEngine()->getDocumentLoader().setUrl(url).setTabWidget(tabWidget).execute();
    QTRY_VERIFY_WITH_TIMEOUT(loading.isFulfilled(), kEditorPageTimeoutMs);
    QTRY_COMPARE_WITH_TIMEOUT(tabWidget->count(), 1, kEditorPageTimeoutMs);
    EditorNS::Editor* editor = tabWidget->currentEditor();

    // The page does nothing else for twelve seconds; the reload's requests wait behind this script.
    QVERIFY(!writeTextFile(directory, "busy.txt", "changed line\n").isEmpty());
    editor->findChild<QWebEngineView*>()->page()->runJavaScript(
        "var busySince = Date.now(); while (Date.now() - busySince < 12000) {}");
    auto reloading = window->getDocEngine()
                         ->getDocumentLoader()
                         .setUrl(url)
                         .setTabWidget(tabWidget)
                         .setReloadAction(DocEngine::ReloadActionDo)
                         .execute();
    QTRY_VERIFY_WITH_TIMEOUT(!reloading.isPending(), kEditorPageTimeoutMs);
    QCOMPARE(valueOf(editor), QString("changed line\n"));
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

// Ensures a file that mixes UTF-8 with single bytes of a Mac encoding, as Notepadqq 2.1.1 wrote it, shows every
// character and says so, also after reloading it with the remembered encoding, and that saving writes clean UTF-8.
// Before the fix the Mac bytes became U+FFFD, and saving lost them (#139).
void NotepadqqTest::mixedEncodingIsShownAndSavedAsUtf8()
{
    const QByteArray contents(
        "Pr\xC3\xA4sentation\nTests f\x9Fr die Au\xA7"
        "enstelle\n");
    const QString expected = QStringLiteral("Präsentation\nTests für die Außenstelle\n");
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QUrl url = writeTextFile(directory, "mixed.txt", contents);
    QVERIFY(!url.isEmpty());

    const auto window = std::make_unique<MainWindow>(QStringList());
    window->setAttribute(Qt::WA_DeleteOnClose, false);
    EditorTabWidget* tabWidget = window->topEditorContainer()->currentTabWidget();
    auto loading = window->getDocEngine()->getDocumentLoader().setUrl(url).setTabWidget(tabWidget).execute();
    QTRY_VERIFY_WITH_TIMEOUT(loading.isFulfilled(), kEditorPageTimeoutMs);
    QTRY_COMPARE_WITH_TIMEOUT(tabWidget->count(), 1, kEditorPageTimeoutMs);

    EditorNS::Editor* editor = tabWidget->currentEditor();
    QCOMPARE(valueOf(editor), expected);
    QCOMPARE(editor->codec()->name(), QByteArray("UTF-8"));
    QVERIFY(isCleanOf(editor));
    QCOMPARE(editor->findChildren<QWidget*>("mixedencoding").size(), 1);

    // Reloading passes the encoding of the tab, UTF-8, instead of detecting it. The bar must not be there twice.
    auto reloading = window->getDocEngine()
                         ->getDocumentLoader()
                         .setUrl(url)
                         .setTabWidget(tabWidget)
                         .setTextCodec(editor->codec())
                         .setBOM(editor->bom())
                         .execute();
    QTRY_VERIFY_WITH_TIMEOUT(reloading.isFulfilled(), kEditorPageTimeoutMs);
    QCOMPARE(valueOf(editor), expected);
    QCOMPARE(editor->findChildren<QWidget*>("mixedencoding").size(), 1);

    // OK closes the bar; the click handler must survive that the bar with its button is deleted.
    auto* ok = editor->findChild<QWidget*>("mixedencoding")->findChild<QPushButton*>();
    QVERIFY(ok != nullptr);
    ok->click();
    QTRY_COMPARE(editor->findChildren<QWidget*>("mixedencoding").size(), 0);

    auto saving = window->getDocEngine()->saveDocument(tabWidget, tabWidget->indexOf(editor));
    QTRY_VERIFY_WITH_TIMEOUT(saving.isFulfilled(), kEditorPageTimeoutMs);
    QFile saved(url.toLocalFile());
    QVERIFY(saved.open(QIODevice::ReadOnly));
    QCOMPARE(saved.readAll(), expected.toUtf8());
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
    const QStringList cacheFiles = cacheFilePathsIn(sessionPath);
    QCOMPARE(cacheFiles.size(), 1);
    QCOMPARE(fileText(cacheFiles.first()), QString("unsaved text"));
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
    const QStringList cacheFiles = cacheFilePathsIn(sessionPath);
    QCOMPARE(cacheFiles.size(), 1);
    QCOMPARE(fileText(cacheFiles.first()), QString("kept text"));
}

// Ensures loading a session tells a damaged session file apart from a missing one. Before the fix both returned
// silently, and the next save deleted the cached text of every unsaved tab of the damaged session.
void NotepadqqTest::loadingSessionReportsUnreadableFile()
{
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString sessionPath = directory.filePath("session.xml");
    const auto window = std::make_unique<MainWindow>(QStringList());
    window->setAttribute(Qt::WA_DeleteOnClose, false);

    QCOMPARE(Sessions::loadSession(window->getDocEngine(), window->topEditorContainer(), sessionPath),
        Sessions::LoadResult::Missing);

    QFile damaged(sessionPath);
    QVERIFY(damaged.open(QIODevice::WriteOnly));
    damaged.write("<notepadqq><view><tab filePath=");
    damaged.close();
    QCOMPARE(Sessions::loadSession(window->getDocEngine(), window->topEditorContainer(), sessionPath),
        Sessions::LoadResult::Unreadable);
}

// Ensures a session set aside keeps its file and its cached texts, also when a new session is saved to the same
// place afterwards, which deletes every cache file it does not use.
void NotepadqqTest::settingAsideSessionKeepsItsCache()
{
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString sessionPath = directory.filePath("session.xml");
    const QString cacheDir = directory.filePath("tabCache");
    QVERIFY(QDir().mkpath(cacheDir + "/generation"));
    QFile damaged(sessionPath);
    QVERIFY(damaged.open(QIODevice::WriteOnly));
    damaged.write("<notepadqq><view><tab filePath=");
    damaged.close();
    QFile cached(cacheDir + "/generation/new 1.txt");
    QVERIFY(cached.open(QIODevice::WriteOnly));
    cached.write("unsaved text");
    cached.close();

    const QString kept = Sessions::setAsideSession(sessionPath, cacheDir);
    QVERIFY(!kept.isEmpty());
    QVERIFY(!QFileInfo::exists(sessionPath));
    QVERIFY(!QFileInfo::exists(cacheDir));

    // A new session saved to the same place leaves the set-aside files alone.
    const auto window = std::make_unique<MainWindow>(QStringList());
    window->setAttribute(Qt::WA_DeleteOnClose, false);
    auto typing = window->currentEditor()->setValue("new text");
    QVERIFY(waitUntil([&typing] { return typing.isFulfilled(); }, kEditorPageTimeoutMs));
    QVERIFY(answerOf(Sessions::saveSession(window->getDocEngine(), window->topEditorContainer(), sessionPath, cacheDir))
            .value_or(false));

    QCOMPARE(fileText(kept + "/tabCache/generation/new 1.txt"), QString("unsaved text"));
    QVERIFY(QFileInfo::exists(kept + "/session.xml"));
}

void NotepadqqTest::savingUnencodableTextAsks_data()
{
    QTest::addColumn<QString>("answer");
    QTest::addColumn<bool>("saved");
    QTest::addColumn<QByteArray>("fileContent");

    QTest::newRow("save as UTF-8") << "Save as UTF-8" << true << QByteArray("Preis: 5 \xE2\x82\xAC\n");
    QTest::newRow("cancel") << "Cancel" << false << QByteArray();
}

// Ensures saving asks before characters get lost that the document's encoding cannot represent. Before the fix "€"
// in an ISO-8859-1 document was silently written as "?".
void NotepadqqTest::savingUnencodableTextAsks()
{
    QFETCH(QString, answer);
    QFETCH(bool, saved);
    QFETCH(QByteArray, fileContent);

    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString path = directory.filePath("price.txt");
    const auto window = std::make_unique<MainWindow>(QStringList());
    window->setAttribute(Qt::WA_DeleteOnClose, false);
    EditorTabWidget* tabWidget = window->topEditorContainer()->currentTabWidget();
    EditorNS::Editor* editor = window->currentEditor();
    editor->setCodec(QTextCodec::codecForName("ISO-8859-1"));
    auto typing = editor->setValue("Preis: 5 €\n");
    QVERIFY(waitUntil([&typing] { return typing.isFulfilled(); }, kEditorPageTimeoutMs));

    QStringList boxTexts;
    QTimer answerer;
    connect(&answerer, &QTimer::timeout, this, [&boxTexts, answer] {
        auto* box = qobject_cast<QMessageBox*>(QApplication::activeModalWidget());
        if (box == nullptr || !box->isVisible())
            return;
        boxTexts.append(box->text());
        for (QAbstractButton* button : box->buttons()) {
            if (button->text().remove('&') == answer) {
                button->click();
                return;
            }
        }
    });
    answerer.start(10);

    const std::optional<int> result = answerOf(
        window->getDocEngine()->saveDocument(tabWidget, tabWidget->indexOf(editor), QUrl::fromLocalFile(path)));

    QCOMPARE(boxTexts.size(), 1);
    QVERIFY2(boxTexts.first().contains("ISO-8859-1"), qPrintable(boxTexts.first()));
    QCOMPARE(result.value_or(-1),
        static_cast<int>(saved ? DocEngine::saveFileResult_Saved : DocEngine::saveFileResult_Canceled));
    QFile file(path);
    QCOMPARE(file.exists(), saved);
    if (saved) {
        QVERIFY(file.open(QIODevice::ReadOnly));
        QCOMPARE(file.readAll(), fileContent);
        QCOMPARE(QByteArray(editor->codec()->name()), QByteArray("UTF-8"));
    }
}

// Ensures a new document takes the lowest number no tab of the window uses. Before the fix the number came from a
// counter that never went back, so after the start-up tab was replaced by an opened file, the first new document was
// "new 2".
void NotepadqqTest::newDocumentsTakeLowestFreeNumber()
{
    const auto window = std::make_unique<MainWindow>(QStringList());
    window->setAttribute(Qt::WA_DeleteOnClose, false);
    EditorTabWidget* tabWidget = window->topEditorContainer()->currentTabWidget();
    DocEngine* docEngine = window->getDocEngine();
    QCOMPARE(tabWidget->count(), 1);
    QCOMPARE(tabWidget->tabText(0), QString("new 1"));

    QCOMPARE(docEngine->getNewDocumentName(), QString("new 2"));
    docEngine->addNewDocument(docEngine->getNewDocumentName(), false, tabWidget);
    QCOMPARE(docEngine->getNewDocumentName(), QString("new 3"));

    // The number of a closed tab is free again.
    tabWidget->closeEditorTab(0);
    QCOMPARE(docEngine->getNewDocumentName(), QString("new 1"));
}

// Ensures a second view shows its documents with the zoom of the view the user works in. Before the fix a new view
// started at 100 %, although the zoom was saved for all views.
void NotepadqqTest::newViewTakesCurrentZoom()
{
    constexpr qreal zoom = 1.5;
    const auto window = std::make_unique<MainWindow>(QStringList());
    window->setAttribute(Qt::WA_DeleteOnClose, false);
    window->topEditorContainer()->currentTabWidget()->setZoomFactor(zoom);

    EditorTabWidget* secondView = window->topEditorContainer()->inactiveTabWidget(true);
    QVERIFY(secondView != nullptr);
    const int tab = window->getDocEngine()->addNewDocument("second view", false, secondView);

    QCOMPARE(secondView->zoomFactor(), zoom);
    QCOMPARE(secondView->editor(tab)->zoomFactor(), zoom);
}

// Ensures the help no longer offers --allow-root. Notepadqq cannot run as root, because QtWebEngine does not start its
// renderer as root inside Chromium's sandbox; the option stays accepted so that scripts passing it keep working.
void NotepadqqTest::helpNoLongerOffersRunningAsRoot()
{
    const auto parser = Notepadqq::getCommandLineArgumentsParser({"notepadqq", "--allow-root"});

    QVERIFY(!parser->helpText().contains("allow-root"));
    QVERIFY(parser->isSet("allow-root"));
}

// Ensures Qt's own texts, such as the standard buttons of message boxes, can be shown in the user's language. Before
// the fix only Notepadqq's translation was loaded, and those buttons stayed in English.
void NotepadqqTest::qtTranslationCoversStandardButtons()
{
    QTranslator translator;
    if (!Notepadqq::loadQtTranslation(&translator, "de"))
        QSKIP("Qt's own translations are not installed");

    QCOMPARE(translator.translate("QPlatformTheme", "Cancel"), QString("Abbrechen"));
}

// Ensures a text larger than one block reaches the editor page whole and in one step: lines, multi-byte characters
// and Windows line breaks survive the block borders, and undo takes the whole text back at once, as it did when the
// text came in one message. Large files are sent in blocks so that no single message holds all of them.
void NotepadqqTest::largeTextReachesThePageInBlocks()
{
    const auto window = std::make_unique<MainWindow>(QStringList());
    window->setAttribute(Qt::WA_DeleteOnClose, false);
    EditorNS::Editor* editor = window->currentEditor();
    QVERIFY(waitForEditorPage(editor));

    QString text;
    for (int line = 0; text.size() < EditorNS::kValueBlockSize * 2 + 1000; ++line)
        text += QString::fromUtf8("Zeile %1 mit Umlauten äöü und 😀\r\n").arg(line);
    QVERIFY(EditorNS::splitIntoBlocks(text).size() >= 3);

    QVERIFY(settled(editor->setValue(text)));
    // CodeMirror reports \n line breaks; Monaco keeps the document's own.
    QString pageText = text;
#ifndef NQQ_USE_MONACO
    pageText.replace("\r\n", "\n");
#endif
    QVERIFY(valueOf(editor) == pageText);
#ifndef NQQ_USE_MONACO
    QCOMPARE(evaluateInEditor(editor, "String(editor.historySize().undo)"), QString("1"));
#endif
}

// Ensures Notepadqq asks before opening a file only from 80 MiB on. It used to ask from 1 MiB on, although files of
// many megabytes open within a second.
void NotepadqqTest::onlyVeryLargeFilesAskBeforeOpening()
{
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QByteArray twoMebibytes = QByteArray("a line of text\n").repeated(2 * 1024 * 1024 / 15 + 1);
    const QUrl ordinary = writeTextFile(directory, "ordinary.txt", twoMebibytes);
    const QUrl veryLarge = writeTextFile(directory, "very-large.txt", "start\n");
    // Grows the file without writing to it; it is not read, because the test answers No.
    QVERIFY(QFile::resize(veryLarge.toLocalFile(), 80 * 1024 * 1024 + 1));

    QStringList questions;
    QTimer answerer;
    connect(&answerer, &QTimer::timeout, this, [&questions] {
        auto* box = qobject_cast<QMessageBox*>(QApplication::activeModalWidget());
        if (box == nullptr || !box->isVisible())
            return;
        questions.append(box->text());
        box->button(QMessageBox::No)->click();
    });
    answerer.start(10);

    const auto window = std::make_unique<MainWindow>(QStringList());
    window->setAttribute(Qt::WA_DeleteOnClose, false);
    EditorTabWidget* tabWidget = window->topEditorContainer()->currentTabWidget();
    const auto open = [&](const QUrl& url) {
        auto loading = window->getDocEngine()->getDocumentLoader().setUrl(url).setTabWidget(tabWidget).execute();
        return waitUntil([&loading] { return !loading.isPending(); }, kEditorPageTimeoutMs);
    };

    QVERIFY(open(ordinary));
    QCOMPARE(questions, QStringList());
    QTRY_COMPARE_WITH_TIMEOUT(tabWidget->count(), 1, kEditorPageTimeoutMs);
    QCOMPARE(tabWidget->currentEditor()->filePath(), ordinary);

    QVERIFY(open(veryLarge));
    QCOMPARE(questions.size(), 1);
    QVERIFY2(questions.first().contains("very-large.txt"), qPrintable(questions.first()));
    QCOMPARE(tabWidget->count(), 1);
    QCOMPARE(tabWidget->currentEditor()->filePath(), ordinary);
}

// Ensures a file of at least the viewer size opens in the read-only large file viewer instead of the editor page:
// the viewer has the lines, the tab is clean, saving is refused so that the empty page cannot overwrite the file,
// and once the user asked to edit it, reloading puts the whole text into the editor.
void NotepadqqTest::largeFileOpensReadOnlyInTheViewer()
{
    NqqSettings& settings = NqqSettings::getInstance();
    const int savedViewerSize = settings.General.getLargeFileViewerSize();
    const auto restoreSettings = qScopeGuard([&] { settings.General.setLargeFileViewerSize(savedViewerSize); });
    // 1 MiB: the file below is just above it, so the test stays small.
    settings.General.setLargeFileViewerSize(1);

    // Windows line breaks and umlauts: the viewer must find the line ending and decode UTF-8.
    QByteArray content;
    int lines = 0;
    while (content.size() <= 1024 * 1024) {
        content += QStringLiteral("Zeile ü %1\r\n").arg(lines).toUtf8();
        ++lines;
    }
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QUrl url = writeTextFile(directory, "dump.sql", content);
    QVERIFY(!url.isEmpty());

    const auto window = std::make_unique<MainWindow>(QStringList());
    window->setAttribute(Qt::WA_DeleteOnClose, false);
    EditorTabWidget* tabWidget = window->topEditorContainer()->currentTabWidget();
    auto loading = window->getDocEngine()->getDocumentLoader().setUrl(url).setTabWidget(tabWidget).execute();
    QTRY_VERIFY_WITH_TIMEOUT(loading.isFulfilled(), kEditorPageTimeoutMs);
    QTRY_COMPARE_WITH_TIMEOUT(tabWidget->count(), 1, kEditorPageTimeoutMs);

    EditorNS::Editor* editor = tabWidget->currentEditor();
    QVERIFY(editor->isLargeFileViewer());
    LargeFileView* view = editor->largeFileView();
    QVERIFY(view != nullptr);
    // The file ends with a line break, so its last line is empty, as in the editor.
    QCOMPARE(view->document().lineCount(), lines + 1);
    QCOMPARE(view->document().lineText(1), QStringLiteral("Zeile ü 1"));
    QCOMPARE(editor->endOfLineSequence(), QStringLiteral("\r\n"));
    QCOMPARE(editor->codec()->name(), QByteArray("UTF-8"));
    QVERIFY(editor->findChild<QWidget*>("largefileviewer") != nullptr);
    QVERIFY(isCleanOf(editor));

    // Saving would write the empty editor page over the file; it is refused and the file stays as it was.
    auto saving = window->getDocEngine()->saveDocument(tabWidget, tabWidget->indexOf(editor));
    QTRY_VERIFY_WITH_TIMEOUT(!saving.isPending(), kEditorPageTimeoutMs);
    int saveResult = -1;
    saving.then([&saveResult](int result) { saveResult = result; }).wait();
    QTRY_COMPARE(saveResult, static_cast<int>(DocEngine::saveFileResult_Canceled));
    QFile file(url.toLocalFile());
    QVERIFY(file.open(QIODevice::ReadOnly));
    QCOMPARE(file.readAll(), content);
    file.close();

    // "Open for Editing" turns the viewer off for this tab; the reload then loads the text into the editor.
    editor->setLargeFileViewerAllowed(false);
    auto reloading = window->getDocEngine()
                         ->getDocumentLoader()
                         .setUrl(url)
                         .setTabWidget(tabWidget)
                         .setTextCodec(editor->codec())
                         .setBOM(editor->bom())
                         .execute();
    QTRY_VERIFY_WITH_TIMEOUT(reloading.isFulfilled(), kEditorPageTimeoutMs);
    QVERIFY(!editor->isLargeFileViewer());
    QVERIFY(waitForEditorPage(editor));
    const QString text = valueOf(editor);
    QVERIFY2(text.startsWith(QStringLiteral("Zeile ü 0")), qPrintable(text.left(40)));
    QCOMPARE(text.count(QLatin1Char('\n')), lines);
}

// Ensures the large file viewer's keyboard navigation, selection and search: keys move the cursor and Shift
// selects, a search selects its match and wraps around the end of the file, and Select All takes the whole text.
void NotepadqqTest::largeFileViewNavigatesSelectsAndFinds()
{
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QUrl url = writeTextFile(directory, "small.txt", "alpha\n\tbeta gamma\nGamma delta\n");
    QVERIFY(!url.isEmpty());

    LargeFileView view;
    QVERIFY(view.open(url.toLocalFile(), QTextCodec::codecForName("UTF-8"), 0));
    QSignalSpy cursorMoves(&view, &LargeFileView::cursorPositionChanged);

    // Down, then End: the end of the second line, which counts its tab as one character.
    QTest::keyClick(&view, Qt::Key_Down);
    QTest::keyClick(&view, Qt::Key_End);
    QCOMPARE(view.cursorPosition(), LargeFileView::Position({1, 11}));
    QCOMPARE(cursorMoves.size(), 2);
    QCOMPARE(cursorMoves.last().at(0).toLongLong(), 1);
    QCOMPARE(cursorMoves.last().at(1).toLongLong(), 11);

    // Shift+Home selects back to the start of the line.
    QTest::keyClick(&view, Qt::Key_Home, Qt::ShiftModifier);
    QCOMPARE(view.selectedText(), QStringLiteral("\tbeta gamma"));

    // Forward, the search starts after the selection: ignoring case, "gamma" next is "Gamma" in the third line.
    QVERIFY(view.find("gamma", LargeFileView::SearchDirection::Forward, Qt::CaseInsensitive));
    QCOMPARE(view.selectedText(), QStringLiteral("Gamma"));
    QCOMPARE(view.cursorPosition(), LargeFileView::Position({2, 5}));

    // Nothing follows it, so the search wraps around to the "gamma" of the second line.
    QVERIFY(view.find("gamma", LargeFileView::SearchDirection::Forward, Qt::CaseInsensitive));
    QCOMPARE(view.cursorPosition(), LargeFileView::Position({1, 11}));

    // Backward with case, from there: nothing before it, so it wraps to the "Gamma" at the end.
    QVERIFY(view.find("Gamma", LargeFileView::SearchDirection::Backward, Qt::CaseSensitive));
    QCOMPARE(view.selectedText(), QStringLiteral("Gamma"));
    QVERIFY(!view.find("omega", LargeFileView::SearchDirection::Forward, Qt::CaseInsensitive));

    // Select All includes the empty last line after the final line break.
    view.selectAll();
    QCOMPARE(view.selectedText(), QStringLiteral("alpha\n\tbeta gamma\nGamma delta\n"));

    // Ctrl+Home goes back to the start and collapses the selection.
    QTest::keyClick(&view, Qt::Key_Home, Qt::ControlModifier);
    QCOMPARE(view.cursorPosition(), LargeFileView::Position({0, 0}));
    QCOMPARE(view.selectedText(), QString());
}

// Ensures English is a language like the others, with its own translation file, and that this file writes the
// counting messages in the right form: "1 file", "2 files". Before, English had no file and was added to the
// language list by hand, and the messages read "1 file(s)".
void NotepadqqTest::englishTranslationWritesPlurals()
{
    QCOMPARE(Notepadqq::translations().count("en"), 1);

    QTranslator english;
    QVERIFY(english.load(QLocale("en"), "notepadqq", "_", ":/translations"));
    QCoreApplication::installTranslator(&english);
    const auto removeTranslator = qScopeGuard([&english] { QCoreApplication::removeTranslator(&english); });

    const auto translate = [](const char* context, const char* source, int count) {
        return QCoreApplication::translate(context, source, nullptr, count);
    };
    QCOMPARE(translate("EditorNS::BannerIndentationDetected", "Use %n space(s)", 1), QString("Use 1 space"));
    QCOMPARE(translate("EditorNS::BannerIndentationDetected", "Use %n space(s)", 4), QString("Use 4 spaces"));
    QCOMPARE(translate("AdvancedSearchDock", "Replacing was unsuccessful for %n file(s):\n", 1),
        QString("Replacing was unsuccessful for 1 file:\n"));
    QCOMPARE(translate("QObject", "This will replace %n selected match(es) with \"%1\". Continue?", 3),
        QString("This will replace 3 selected matches with \"%1\". Continue?"));
    // The search results keep %1 for the padded count; the count only picks the form.
    QCOMPARE(translate("QObject", "<b>%1</b> result(s) for:   '<b>%2</b>'", 1),
        QString("<b>%1</b> result for:   '<b>%2</b>'"));
}

// Ensures a file created with "Save As" shows up in the recent documents. Before the fix only opening a file added
// it, so a new file appeared there only after it had been closed and opened again.
void NotepadqqTest::savingNewFileAddsItToRecentDocuments()
{
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QUrl url = QUrl::fromLocalFile(directory.filePath("created.txt"));
    const auto window = std::make_unique<MainWindow>(QStringList());
    window->setAttribute(Qt::WA_DeleteOnClose, false);
    EditorTabWidget* tabWidget = window->topEditorContainer()->currentTabWidget();
    EditorNS::Editor* editor = window->currentEditor();
    auto typing = editor->setValue("new file\n");
    QVERIFY(waitUntil([&typing] { return typing.isFulfilled(); }, kEditorPageTimeoutMs));

    const std::optional<int> result =
        answerOf(window->getDocEngine()->saveDocument(tabWidget, tabWidget->indexOf(editor), url));

    QCOMPARE(result.value_or(-1), static_cast<int>(DocEngine::saveFileResult_Saved));
    const QList<QVariant> recent = NqqSettings::getInstance().General.getRecentDocuments();
    QVERIFY(!recent.isEmpty());
    QCOMPARE(recent.first().toUrl(), url);
}

// Ensures the Julia mode no longer hangs the editor page on ",00,". CodeMirror 5.48.4 looped forever there, and the
// editor stopped reacting; CodeMirror 5.65.21 fixes it.
void NotepadqqTest::juliaModeDoesNotHang()
{
    const auto window = std::make_unique<MainWindow>(QStringList());
    window->setAttribute(Qt::WA_DeleteOnClose, false);
    EditorNS::Editor* editor = window->currentEditor();
    QVERIFY(waitForEditorPage(editor));
    QCOMPARE(evaluateInEditor(editor, "CodeMirror.version"), QString("5.65.21"));
    editor->setLanguage("julia");
    auto typing = editor->setValue("x = [1,00,2]\n");
    QVERIFY(waitUntil([&typing] { return typing.isFulfilled(); }, 10000));

    // A hanging page does not answer at all.
    QCOMPARE(
        evaluateInEditor(editor, "String(document.querySelectorAll('.CodeMirror-line').length > 0)"), QString("true"));
}

/** Value of SearchMode::Regex, as the editor page expects it (src/ui/include/Search/searchhelpers.h). */
static const QString kRegexSearchMode = QStringLiteral("3");

/** Modifiers the search dialog sends for a case-sensitive search: "m" makes ^ and $ match at every line. */
static const QString kMultilineModifiers = QStringLiteral("m");

/** Regex searches that match empty text, or text whose context lies outside the match, and their replacements. */
static void addZeroLengthReplaceRows()
{
    QTest::addColumn<QString>("text");
    QTest::addColumn<QString>("pattern");
    QTest::addColumn<QString>("replacement");
    QTest::addColumn<int>("matches");
    QTest::addColumn<QString>("expected");

    QTest::newRow("line start") << "a\nb" << "^" << "> " << 2 << "> a\n> b";
    QTest::newRow("line end") << "a\nb" << "$" << ";" << 2 << "a;\nb;";
    QTest::newRow("lookahead") << "axbx" << "(?=x)" << "-" << 2 << "a-xb-x";
    QTest::newRow("empty line") << "a\n\nb" << "^$" << "-" << 1 << "a\n-\nb";
    QTest::newRow("group in lookbehind") << "ab ab" << "(?<=(a))b" << "[\\1]" << 2 << "a[a] a[a]";
}

void NotepadqqTest::replaceAllHandlesZeroLengthMatches_data()
{ addZeroLengthReplaceRows(); }

// Ensures "Replace All" inserts at empty matches such as ^, $ and lookarounds instead of overwriting the character
// after them, and resolves groups captured outside the replaced text.
void NotepadqqTest::replaceAllHandlesZeroLengthMatches()
{
    QFETCH(QString, text);
    QFETCH(QString, pattern);
    QFETCH(QString, replacement);
    QFETCH(int, matches);
    QFETCH(QString, expected);

    const auto window = std::make_unique<MainWindow>(QStringList());
    window->setAttribute(Qt::WA_DeleteOnClose, false);
    EditorNS::Editor* editor = window->currentEditor();
    QVERIFY(waitForEditorPage(editor));
    auto typing = editor->setValue(text);
    QVERIFY(waitUntil([&typing] { return typing.isFulfilled(); }, kEditorPageTimeoutMs));

    const QVariantList data = {pattern, kMultilineModifiers, replacement, kRegexSearchMode};
    const std::optional<QVariant> count =
        answerOf(editor->asyncSendMessageWithResultP("C_FUN_REPLACE_ALL", QVariant::fromValue(data)));
    QVERIFY(count.has_value());
    QCOMPARE(count->toInt(), matches);
    QCOMPARE(valueOf(editor), expected);
}

void NotepadqqTest::replaceStepsThroughZeroLengthMatches_data()
{ addZeroLengthReplaceRows(); }

// Ensures the "Replace" button, pressed once per match, replaces empty matches one after the other. Before the fix
// it replaced only selected text, so an empty match was found again and again and never replaced.
void NotepadqqTest::replaceStepsThroughZeroLengthMatches()
{
    QFETCH(QString, text);
    QFETCH(QString, pattern);
    QFETCH(QString, replacement);
    QFETCH(int, matches);
    QFETCH(QString, expected);

    const auto window = std::make_unique<MainWindow>(QStringList());
    window->setAttribute(Qt::WA_DeleteOnClose, false);
    EditorNS::Editor* editor = window->currentEditor();
    QVERIFY(waitForEditorPage(editor));
    auto typing = editor->setValue(text);
    QVERIFY(waitUntil([&typing] { return typing.isFulfilled(); }, kEditorPageTimeoutMs));
    editor->setCursorPosition(0, 0);

    // As the dialog does it: "Find" selects the first match, and each "Replace" replaces it and finds the next one.
    const QVariantList search = {pattern, kMultilineModifiers, true};
    QVERIFY(answerOf(editor->asyncSendMessageWithResultP("C_FUN_SEARCH", QVariant::fromValue(search))).has_value());
    const QVariantList replace = {pattern, kMultilineModifiers, true, replacement, kRegexSearchMode};
    for (int step = 0; step < matches; ++step) {
        QVERIFY(
            answerOf(editor->asyncSendMessageWithResultP("C_FUN_REPLACE", QVariant::fromValue(replace))).has_value());
    }
    QCOMPARE(valueOf(editor), expected);
}

// Ensures "Find Next" and "Find Previous" move from one empty match to the next, wrapping around at the ends, instead
// of finding the match at the cursor again and again.
void NotepadqqTest::findNextMovesPastEmptyMatches()
{
    const auto window = std::make_unique<MainWindow>(QStringList());
    window->setAttribute(Qt::WA_DeleteOnClose, false);
    EditorNS::Editor* editor = window->currentEditor();
    QVERIFY(waitForEditorPage(editor));
    auto typing = editor->setValue("a\nb\nc");
    QVERIFY(waitUntil([&typing] { return typing.isFulfilled(); }, kEditorPageTimeoutMs));
    editor->setCursorPosition(0, 0);

    const auto cursorLinesAfterSearching = [editor](bool forward) {
        const QVariantList search = {QStringLiteral("^"), kMultilineModifiers, forward};
        QStringList lines;
        for (int step = 0; step < 4; ++step) {
            answerOf(editor->asyncSendMessageWithResultP("C_FUN_SEARCH", QVariant::fromValue(search)));
            lines << evaluateInEditor(editor, "String(editor.getCursor().line)");
        }
        return lines;
    };
    QCOMPARE(cursorLinesAfterSearching(true), QStringList({"0", "1", "2", "0"}));
    QCOMPARE(cursorLinesAfterSearching(false), QStringList({"2", "1", "0", "2"}));
}

/** How long a test waits to be sure that something does not happen. */
static constexpr int kNoReactionWaitMs = 2000;

/** Key code of the letter D in a browser key event. */
static constexpr int kKeyCodeD = 68;

/** Key code of the letter U in a browser key event. */
static constexpr int kKeyCodeU = 85;

// Presses what Qt calls Ctrl, and the given key, in the editor page, as CodeMirror sees a key press. On macOS Qt's
// Ctrl is the Command key, which the browser reports as metaKey.
static void pressCtrlKeyInEditor(EditorNS::Editor* editor, int keyCode)
{
#ifdef Q_OS_MACOS
    const QString modifier = "metaKey";
#else
    const QString modifier = "ctrlKey";
#endif
    evaluateInEditor(editor,
        QString("editor.triggerOnKeyDown({type: 'keydown', keyCode: %1, %2: true,"
                " preventDefault: function () {}, stopPropagation: function () {}}); 'done'")
            .arg(keyCode)
            .arg(modifier));
}

// Ensures keys that Qt WebEngine hands to the editor page first, such as Ctrl+U and Ctrl+D on Linux, run the action
// they are configured for. Before the fix CodeMirror's own bindings ran instead: Ctrl+U undid the selection instead of
// converting it to lower case, and Ctrl+D duplicated the line whatever action it was configured for.
void NotepadqqTest::editorKeysRunTheConfiguredActions()
{
    const auto window = std::make_unique<MainWindow>(QStringList());
    window->setAttribute(Qt::WA_DeleteOnClose, false);
    EditorNS::Editor* editor = window->currentEditor();
    QVERIFY(waitForEditorPage(editor));
    auto typing = editor->setValue("ABC");
    QVERIFY(waitUntil([&typing] { return typing.isFulfilled(); }, kEditorPageTimeoutMs));
    evaluateInEditor(editor, "editor.execCommand('selectAll'); 'done'");

    pressCtrlKeyInEditor(editor, kKeyCodeU);
    QVERIFY(waitUntil([editor] { return valueOf(editor) == "abc"; }, kEditorPageTimeoutMs));

    // Ctrl+D now converts to upper case, and duplicating a line has moved elsewhere.
    auto* upperCase = window->findChild<QAction*>("actionUPPERCASE");
    auto* duplicateLine = window->findChild<QAction*>("actionDuplicate_Line");
    QVERIFY(upperCase && duplicateLine);
    duplicateLine->setShortcut(QKeySequence("Ctrl+Shift+D"));
    upperCase->setShortcut(QKeySequence("Ctrl+D"));
    evaluateInEditor(editor, "editor.execCommand('selectAll'); 'done'");

    pressCtrlKeyInEditor(editor, kKeyCodeD);
    QVERIFY(waitUntil([editor] { return valueOf(editor) == "ABC"; }, kEditorPageTimeoutMs));

    // The page only gets back what it was given: "Select All" stays with the page, so its key runs no action.
    evaluateInEditor(
        editor, "editor.setCursor({line: 0, ch: 0}); UiDriver.sendMessage('J_EVT_SHORTCUT', 'Ctrl+A'); 'x'");
    QVERIFY(!waitUntil([editor] { return evaluateInEditor(editor, "String(editor.somethingSelected())") == "true"; },
        kNoReactionWaitMs));
}

void NotepadqqTest::selectedWordHighlightsWholeWords_data()
{
    QTest::addColumn<QString>("line");
    QTest::addColumn<int>("wordLength");
    QTest::addColumn<int>("highlights");

    QTest::newRow("not inside other words") << "cat concat cat" << 3 << 2;
    QTest::newRow("word with umlauts") << QString::fromUtf8("Größe xGröße Größe") << 5 << 2;
}

// Ensures selecting a word highlights the other occurrences of that whole word, also for words with letters beyond
// ASCII. Before the fix "cat" was highlighted inside "concat" too, and "Größe" was not taken for a word at all.
void NotepadqqTest::selectedWordHighlightsWholeWords()
{
    QFETCH(QString, line);
    QFETCH(int, wordLength);
    QFETCH(int, highlights);

    const auto window = std::make_unique<MainWindow>(QStringList());
    window->setAttribute(Qt::WA_DeleteOnClose, false);
    EditorNS::Editor* editor = window->currentEditor();
    QVERIFY(waitForEditorPage(editor));
    auto typing = editor->setValue(line);
    QVERIFY(waitUntil([&typing] { return typing.isFulfilled(); }, kEditorPageTimeoutMs));

    // The highlighter works only in a focused editor, which the hidden test window is not on every Qt version.
    evaluateInEditor(editor, "CodeMirror.signal(editor, 'focus', editor); 'done'");
    // The test window renders only the first line, so the sample is a single line.
    evaluateInEditor(
        editor, QString("editor.setSelection({line: 0, ch: 0}, {line: 0, ch: %1}); 'done'").arg(wordLength));
    // A hidden page does not always redraw after the overlay changes, so the count redraws first.
    const QString countHighlights =
        "editor.refresh();"
        "String(document.querySelectorAll('.CodeMirror-line .cm-selectedHighlight').length)";
    QVERIFY(waitUntil([&] { return evaluateInEditor(editor, countHighlights) == QString::number(highlights); },
        kEditorPageTimeoutMs));
}

// Ensures the About dialog grows with its texts. Before the fix it had a fixed size with absolutely placed widgets, so
// a long version string or a long translation was cut off.
void NotepadqqTest::aboutDialogFitsLongTexts()
{
    const QString version = QApplication::applicationVersion();
    QApplication::setApplicationVersion("2.0.0-beta+git20261209.104e234-built-by-a-distribution-with-a-long-suffix");
    frmAbout dialog;
    QApplication::setApplicationVersion(version);
    // As long as a translation of "License" may be.
    auto* license = dialog.findChild<QPushButton*>("btnLicense");
    QVERIFY(license);
    license->setText("Lizenzbedingungen der GNU General Public License anzeigen");

    // Without a layout the widgets keep their fixed places, which is what the checks below catch.
    dialog.ensurePolished();
    if (dialog.layout())
        dialog.layout()->activate();
    for (const char* name : {"lblName", "lblVersion", "lblWebsite", "lblContributors", "btnLicense", "pushButton"}) {
        auto* widget = dialog.findChild<QWidget*>(name);
        QVERIFY2(widget, name);
        QVERIFY2(widget->width() >= widget->sizeHint().width(), name);
        QVERIFY2(dialog.rect().contains(widget->mapTo(&dialog, widget->rect().bottomRight())), name);
    }
}

// Ensures the search window is a dialog of the main window, which tiling window managers float instead of tiling, and
// that closing it gives the focus back to the current editor. Before the fix it was a plain top-level window, and after
// Esc the main window could be left without focus, so Ctrl+F went nowhere.
void NotepadqqTest::searchWindowIsDialogAndReturnsFocus()
{
    const auto window = std::make_unique<MainWindow>(QStringList());
    window->setAttribute(Qt::WA_DeleteOnClose, false);
    EditorNS::Editor* editor = window->currentEditor();
    QVERIFY(editor);

    frmSearchReplace form(window->topEditorContainer(), window.get());
    QCOMPARE(form.windowType(), Qt::Dialog);

    // Builds and hides the window without ever putting it on screen.
    form.setAttribute(Qt::WA_DontShowOnScreen);
    form.show(frmSearchReplace::TabSearch);
    window->menuBar()->setFocus();
    QTest::keyClick(&form, Qt::Key_Escape);
    QVERIFY(form.isHidden());

    QWidget* focused = window->focusWidget();
    QVERIFY(focused == editor || editor->isAncestorOf(focused));
}

void NotepadqqTest::indentFoldKeepsTrailingComments_data()
{
    QTest::addColumn<QString>("code");
    QTest::addColumn<int>("lastFoldedLine");

    QTest::newRow("indented comment ends the block") << "def f():\n    x = 1\n    # done\ny = 2\n" << 2;
    QTest::newRow("comment between blocks stays out") << "def f():\n    x = 1\n# about y\ny = 2\n" << 1;
    QTest::newRow("comment inside the block") << "def f():\n    # first\n    x = 1\ny = 2\n" << 2;
}

// Ensures folding an indented block, as in Python, also hides the comment lines indented like the block at its end.
// Before the fix comment lines did not count, so a trailing comment stayed visible below the folded block.
void NotepadqqTest::indentFoldKeepsTrailingComments()
{
    QFETCH(QString, code);
    QFETCH(int, lastFoldedLine);

    const auto window = std::make_unique<MainWindow>(QStringList());
    window->setAttribute(Qt::WA_DeleteOnClose, false);
    EditorNS::Editor* editor = window->currentEditor();
    QVERIFY(waitForEditorPage(editor));
    editor->setLanguage("python");
    auto typing = editor->setValue(code);
    QVERIFY(waitUntil([&typing] { return typing.isFulfilled(); }, kEditorPageTimeoutMs));

    QCOMPARE(evaluateInEditor(editor, "String(CodeMirror.fold.indent(editor, CodeMirror.Pos(0, 0)).to.line)"),
        QString::number(lastFoldedLine));
}

void NotepadqqTest::selectAllCountsEveryMatch_data()
{
    QTest::addColumn<QString>("pattern");
    QTest::addColumn<int>("matches");

    QTest::newRow("letter") << "b" << 3;
    QTest::newRow("line start") << "^" << 2;
}

// Ensures "Select All" in the search dialog selects every match and returns, in either editor engine. The dialog
// sends the modifiers without "g"; before the fix the Monaco page then ran RegExp.exec() from the start forever.
void NotepadqqTest::selectAllCountsEveryMatch()
{
    QFETCH(QString, pattern);
    QFETCH(int, matches);

    const auto window = std::make_unique<MainWindow>(QStringList());
    window->setAttribute(Qt::WA_DeleteOnClose, false);
    EditorNS::Editor* editor = window->currentEditor();
    QVERIFY(waitForEditorPage(editor));
    auto typing = editor->setValue("abcb\nbad");
    QVERIFY(waitUntil([&typing] { return typing.isFulfilled(); }, kEditorPageTimeoutMs));

    const QVariantList data = {pattern, QStringLiteral("m")};
    const std::optional<QVariant> count =
        answerOf(editor->asyncSendMessageWithResultP("C_FUN_SEARCH_SELECT_ALL", QVariant::fromValue(data)));
    QVERIFY(count.has_value());
    QCOMPARE(count->toInt(), matches);
}

// Ensures a file opened by a relative path is found among the open tabs by its absolute path, and the other way
// round. Before the fix the path was made absolute but then not used for the comparison.
void NotepadqqTest::openEditorIsFoundByRelativePath()
{
    const auto window = std::make_unique<MainWindow>(QStringList());
    window->setAttribute(Qt::WA_DeleteOnClose, false);
    EditorTabWidget* tabWidget = window->topEditorContainer()->currentTabWidget();
    const QString absolute = QDir::current().absoluteFilePath("notes.txt");
    tabWidget->editor(0)->setFilePath(QUrl::fromLocalFile(absolute));

    QCOMPARE(tabWidget->findOpenEditorByUrl(QUrl::fromLocalFile("notes.txt")), 0);
    QCOMPARE(tabWidget->findOpenEditorByUrl(QUrl::fromLocalFile("./sub/../notes.txt")), 0);

    tabWidget->editor(0)->setFilePath(QUrl::fromLocalFile("notes.txt"));
    QCOMPARE(tabWidget->findOpenEditorByUrl(QUrl::fromLocalFile(absolute)), 0);
}

void NotepadqqTest::commentActionsToggleComments_data()
{
    QTest::addColumn<QString>("language");
    QTest::addColumn<QString>("action");
    QTest::addColumn<QString>("text");
    QTest::addColumn<QString>("commented");

    QTest::newRow("JavaScript lines") << "javascript" << "actionToggle_Comment" << "a = 1;\nb = 2;"
                                      << "// a = 1;\n// b = 2;";
    QTest::newRow("Python lines") << "python" << "actionToggle_Comment" << "a = 1\nb = 2" << "# a = 1\n# b = 2";
    QTest::newRow("CSS block") << "css" << "actionToggle_Block_Comment" << "a { color: red; }"
                               << "/* a { color: red; } */";
    QTest::newRow("JavaScript block") << "javascript" << "actionToggle_Block_Comment" << "f(a, b);" << "/* f(a, b); */";
}

// Ensures "Toggle Comment" and "Toggle Block Comment" comment out the selection in the document's language, and that
// running them again restores the text.
void NotepadqqTest::commentActionsToggleComments()
{
    QFETCH(QString, language);
    QFETCH(QString, action);
    QFETCH(QString, text);
    QFETCH(QString, commented);

    const auto window = std::make_unique<MainWindow>(QStringList());
    window->setAttribute(Qt::WA_DeleteOnClose, false);
    EditorNS::Editor* editor = window->currentEditor();
    QVERIFY(waitForEditorPage(editor));
    editor->setLanguage(language);
    auto typing = editor->setValue(text);
    QVERIFY(waitUntil([&typing] { return typing.isFulfilled(); }, kEditorPageTimeoutMs));
    auto* toggle = window->findChild<QAction*>(action);
    QVERIFY(toggle);

    QVERIFY(answerOf(editor->asyncSendMessageWithResultP("C_CMD_SELECT_ALL")).has_value());
    toggle->trigger();
    QVERIFY(waitUntil([&] { return valueOf(editor) == commented; }, kEditorPageTimeoutMs));

    QVERIFY(answerOf(editor->asyncSendMessageWithResultP("C_CMD_SELECT_ALL")).has_value());
    toggle->trigger();
    QVERIFY(waitUntil([&] { return valueOf(editor) == text; }, kEditorPageTimeoutMs));
}

// Ensures the cursor in a tag marks that tag and its partner, as brackets are. Before, tags were not matched.
void NotepadqqTest::cursorInTagMarksItsPartner()
{
    const auto window = std::make_unique<MainWindow>(QStringList());
    window->setAttribute(Qt::WA_DeleteOnClose, false);
    EditorNS::Editor* editor = window->currentEditor();
    QVERIFY(waitForEditorPage(editor));
    editor->setLanguage("html");
    auto typing = editor->setValue("<p><b>x</b></p>");
    QVERIFY(waitUntil([&typing] { return typing.isFulfilled(); }, kEditorPageTimeoutMs));

    editor->setCursorPosition(0, 4);
    const QString markedTags =
        "editor.getAllMarks().filter(function (mark) {"
        " return mark.className === 'CodeMirror-matchingtag'; })"
        ".map(function (mark) { var r = mark.find(); return editor.getRange(r.from, r.to); })"
        ".join(' ')";
    QVERIFY(waitUntil([&] { return evaluateInEditor(editor, markedTags) == "<b> </b>"; }, kEditorPageTimeoutMs));
}

/** Character code of "(" in a browser key event. */
static constexpr int kCharCodeOpenParenthesis = 40;

// Types a character in the editor page, as CodeMirror sees a key press.
static void typeCharacterInEditor(EditorNS::Editor* editor, int charCode)
{
    evaluateInEditor(editor,
        QString("editor.triggerOnKeyPress({type: 'keypress', charCode: %1, keyCode: %1,"
                " target: editor.getInputField(), preventDefault: function () {}, stopPropagation: function () {}});"
                " 'done'")
            .arg(charCode));
}

// Ensures selecting a lot of text does not copy all of it into CodeMirror's hidden input, which blocked the page for
// seconds and took gigabytes (#144), and that copying, cutting and typing still work on the whole selection. A short
// selection stays in the input as before; the desktop takes it from there, for example for the middle mouse button.
void NotepadqqTest::longSelectionStaysOutOfTheInput()
{
#ifdef NQQ_USE_MONACO
    QSKIP("Only CodeMirror has such an input");
#else
    const auto window = std::make_unique<MainWindow>(QStringList());
    window->setAttribute(Qt::WA_DeleteOnClose, false);
    EditorNS::Editor* editor = window->currentEditor();
    QVERIFY(waitForEditorPage(editor));
    const QString text = QStringLiteral("a line with an umlaut: ä\n").repeated(20000);
    QVERIFY(waitUntil([set = editor->setValue(text)] { return !set.isPending(); }, kEditorPageTimeoutMs));

    // CodeMirror uses the input only while the editor has the focus, which a hidden window never gets.
    evaluateInEditor(editor, "editor.state.focused = true; ''");
    evaluateInEditor(editor, "editor.setSelection({line: 0, ch: 0}, {line: 2, ch: 0}); ''");
    QCOMPARE(evaluateInEditor(editor, "editor.getInputField().value"), text.left(2 * 25));
    evaluateInEditor(editor, "editor.execCommand('selectAll'); ''");
    QCOMPARE(evaluateInEditor(editor, "editor.getInputField().value"), QString("-"));

    // What the browser's own Copy and Cut do, with a clipboard of the test's own.
    const QString clipboardEvent = QStringLiteral(
        "(function(type) {"
        "    var event = new ClipboardEvent(type, {clipboardData: new DataTransfer(), bubbles: true, cancelable: "
        "true});"
        "    editor.getInputField().dispatchEvent(event);"
        "    return event.clipboardData.getData('text/plain');"
        "})('%1')");
    QCOMPARE(evaluateInEditor(editor, clipboardEvent.arg("copy")), text);
    QCOMPARE(valueOf(editor), text);
    QCOMPARE(evaluateInEditor(editor, clipboardEvent.arg("cut")), text);
    QCOMPARE(valueOf(editor), QString());
    evaluateInEditor(editor, "editor.undo(); ''");
    QCOMPARE(valueOf(editor), text);

    // Typing arrives in the input in place of the character that stands for the selection.
    evaluateInEditor(editor, "editor.execCommand('selectAll'); ''");
    evaluateInEditor(editor, "editor.getInputField().value = 'x'; editor.display.input.poll(); ''");
    QCOMPARE(valueOf(editor), QString("x"));
#endif
}

// Ensures typing an opening bracket with text selected wraps the selection in the pair and keeps it selected, and
// that without a selection no closing bracket is added. Before, the bracket replaced the selected text.
void NotepadqqTest::typingBracketSurroundsSelection()
{
    const auto window = std::make_unique<MainWindow>(QStringList());
    window->setAttribute(Qt::WA_DeleteOnClose, false);
    EditorNS::Editor* editor = window->currentEditor();
    QVERIFY(waitForEditorPage(editor));
    auto typing = editor->setValue("a word here");
    QVERIFY(waitUntil([&typing] { return typing.isFulfilled(); }, kEditorPageTimeoutMs));

    editor->setSelection(0, 2, 0, 6);
    QVERIFY(
        waitUntil([&] { return evaluateInEditor(editor, "editor.getSelection()") == "word"; }, kEditorPageTimeoutMs));
    typeCharacterInEditor(editor, kCharCodeOpenParenthesis);
    QCOMPARE(valueOf(editor), QString("a (word) here"));
    QCOMPARE(evaluateInEditor(editor, "editor.getSelection()"), QString("word"));

    editor->setCursorPosition(0, 0);
    QVERIFY(waitUntil([&] { return evaluateInEditor(editor, "String(editor.somethingSelected())") == "false"; },
        kEditorPageTimeoutMs));
    typeCharacterInEditor(editor, kCharCodeOpenParenthesis);
    QCOMPARE(valueOf(editor), QString("a (word) here"));
}

// Ensures "Show Column Ruler" shows and hides the ruler at the configured columns and remembers the choice, and that
// new columns from the preferences reach an open editor.
void NotepadqqTest::columnRulerFollowsMenuAndPreferences()
{
    NqqSettings& settings = NqqSettings::getInstance();
    const QString savedColumns = settings.Appearance.getColumnRulers();
    const bool savedVisible = settings.General.getShowColumnRulers();
    settings.Appearance.setColumnRulers("80");
    settings.General.setShowColumnRulers(false);

    const auto window = std::make_unique<MainWindow>(QStringList());
    window->setAttribute(Qt::WA_DeleteOnClose, false);
    EditorNS::Editor* editor = window->currentEditor();
    QVERIFY(waitForEditorPage(editor));
    auto* toggle = window->findChild<QAction*>("actionShow_Column_Ruler");
    QVERIFY(toggle);
    const QString rulers =
        "JSON.stringify((editor.getOption('rulers') || []).map(function (ruler) { return ruler.column; }))";
    const auto rulersBecome = [&](const QString& expected) {
        return waitUntil([&] { return evaluateInEditor(editor, rulers) == expected; }, kEditorPageTimeoutMs);
    };
    QVERIFY(rulersBecome("[]"));

    toggle->setChecked(true);
    QVERIFY(rulersBecome("[80]"));
    QVERIFY(settings.General.getShowColumnRulers());

    settings.Appearance.setColumnRulers("72, 100");
    window->applyColumnRulerSettings();
    QVERIFY(rulersBecome("[72,100]"));

    toggle->setChecked(false);
    QVERIFY(rulersBecome("[]"));
    QVERIFY(!settings.General.getShowColumnRulers());

    settings.Appearance.setColumnRulers(savedColumns);
    settings.General.setShowColumnRulers(savedVisible);
}

void NotepadqqTest::markdownInlineHtmlEndsWithItsTag_data()
{
    QTest::addColumn<QString>("text");
    QTest::addColumn<int>("line");
    QTest::addColumn<QString>("hasTags");

    // A generic type such as ILogger<T> in running text is an inline tag; the following lines are Markdown again.
    QTest::newRow("generic in text") << "Logging via ILogger<T>.\n\nCheck-In < 24h. Lazy (Chat)." << 2 << "false";
    QTest::newRow("generic in a table") << "| a | ILogger<T> |\n| b | Check-In < 24h. Lazy |" << 1 << "false";
    // An HTML block at the start of a line still spans its lines.
    QTest::newRow("HTML block") << "<div>\n<span>x</span>\n</div>" << 1 << "true";
}

// Ensures inline HTML in Markdown ends with its tag. Before the fix, an unclosed tag in running text, such as the
// <T> of ILogger<T>, kept the rest of the document in HTML mode, and a later "<" turned everything after it into
// tag attributes.
void NotepadqqTest::markdownInlineHtmlEndsWithItsTag()
{
    QFETCH(QString, text);
    QFETCH(int, line);
    QFETCH(QString, hasTags);

    const auto window = std::make_unique<MainWindow>(QStringList());
    window->setAttribute(Qt::WA_DeleteOnClose, false);
    EditorNS::Editor* editor = window->currentEditor();
    QVERIFY(waitForEditorPage(editor));
    editor->setLanguage("markdown");
    auto typing = editor->setValue(text);
    QVERIFY(waitUntil([&typing] { return typing.isFulfilled(); }, kEditorPageTimeoutMs));

    const QString tagsOnLine = QString(
        "String(editor.getLineTokens(%1).some(function (token) {"
        " return /\\b(tag|attribute)\\b/.test(token.type || ''); }))")
                                   .arg(line);
    QCOMPARE(evaluateInEditor(editor, tagsOnLine), hasTags);
}

void NotepadqqTest::multipleSelectionActionsSelect_data()
{
    QTest::addColumn<QString>("text");
    QTest::addColumn<QList<int>>("selection");
    QTest::addColumn<QStringList>("actions");
    QTest::addColumn<QString>("selections");

    const QString lines = "abc\nabcd\nab";
    QTest::newRow("cursors below") << lines << QList<int>({0, 2, 0, 2})
                                   << QStringList({"actionAdd_Cursor_Below", "actionAdd_Cursor_Below"})
                                   << "0:2-0:2;1:2-1:2;2:2-2:2";
    QTest::newRow("cursor above") << lines << QList<int>({2, 1, 2, 1}) << QStringList({"actionAdd_Cursor_Above"})
                                  << "1:1-1:1;2:1-2:1";
    // The shorter last line gets a cursor at its end.
    QTest::newRow("column selection") << lines << QList<int>({0, 1, 0, 1})
                                      << QStringList({"actionExtend_Column_Selection_Right",
                                             "actionExtend_Column_Selection_Right",
                                             "actionExtend_Column_Selection_Down",
                                             "actionExtend_Column_Selection_Down"})
                                      << "0:1-0:3;1:1-1:3;2:1-2:2";
    QTest::newRow("column selection to the left")
        << lines << QList<int>({0, 3, 0, 3})
        << QStringList({"actionExtend_Column_Selection_Left", "actionExtend_Column_Selection_Down"})
        << "0:2-0:3;1:2-1:3";
    // A tab is 4 columns wide: column 4 is after the tab on the first line and after four spaces on the second.
    QTest::newRow("column selection over a tab")
        << "\tx\n    y" << QList<int>({0, 1, 0, 1})
        << QStringList({"actionExtend_Column_Selection_Down", "actionExtend_Column_Selection_Right"})
        << "0:1-0:2;1:4-1:5";
    QTest::newRow("split into lines") << lines << QList<int>({0, 1, 2, 1})
                                      << QStringList({"actionSplit_Selection_into_Lines"}) << "0:1-0:3;1:0-1:4;2:0-2:1";
    QTest::newRow("next occurrence") << "foo bar foo foo" << QList<int>({0, 1, 0, 1})
                                     << QStringList({"actionSelect_Next_Occurrence", "actionSelect_Next_Occurrence"})
                                     << "0:0-0:3;0:8-0:11";
    QTest::newRow("all occurrences") << "foo bar foo foo" << QList<int>({0, 1, 0, 1})
                                     << QStringList({"actionSelect_All_Occurrences"}) << "0:0-0:3;0:8-0:11;0:12-0:15";
}

// Ensures the actions of Edit → Multiple Selections leave the expected selections: cursors added above and below,
// a column selection that keeps its columns over tabs and short lines, a selection split into lines, and the next
// or all occurrences of the word at the cursor.
void NotepadqqTest::multipleSelectionActionsSelect()
{
    QFETCH(QString, text);
    QFETCH(QList<int>, selection);
    QFETCH(QStringList, actions);
    QFETCH(QString, selections);

    const auto window = std::make_unique<MainWindow>(QStringList());
    window->setAttribute(Qt::WA_DeleteOnClose, false);
    EditorNS::Editor* editor = window->currentEditor();
    QVERIFY(waitForEditorPage(editor));
    auto typing = editor->setValue(text);
    QVERIFY(waitUntil([&typing] { return typing.isFulfilled(); }, kEditorPageTimeoutMs));

    const QString describeSelections =
        "editor.listSelections().map(function (range) {"
        " var from = range.from(), to = range.to();"
        " return from.line + ':' + from.ch + '-' + to.line + ':' + to.ch; }).join(';')";
    editor->setSelection(selection[0], selection[1], selection[2], selection[3]);
    const QString start =
        QString("%1:%2-%3:%4").arg(selection[0]).arg(selection[1]).arg(selection[2]).arg(selection[3]);
    QVERIFY(waitUntil([&] { return evaluateInEditor(editor, describeSelections) == start; }, kEditorPageTimeoutMs));

    for (const QString& name : actions) {
        auto* action = window->findChild<QAction*>(name);
        QVERIFY2(action, qPrintable(name));
        action->trigger();
    }
    QString actual;
    QVERIFY2(waitUntil(
                 [&] {
                     actual = evaluateInEditor(editor, describeSelections);
                     return actual == selections;
                 },
                 kEditorPageTimeoutMs),
        qPrintable(actual));
}

// Ensures Search → Bookmarks works: Toggle Bookmark on the cursor line, Next and Previous wrapping around the
// document, bookmarks moving down with a line inserted above them, and Clear All Bookmarks. On the CodeMirror page
// also the mouse: a click left of the line numbers toggles a bookmark, a click on a line number selects the line,
// dragging extends the selection by whole lines, and Shift+click extends it to the clicked line.
void NotepadqqTest::bookmarksFollowActionsEditsAndClicks()
{
    const auto window = std::make_unique<MainWindow>(QStringList());
    window->setAttribute(Qt::WA_DeleteOnClose, false);
    EditorNS::Editor* editor = window->currentEditor();
    QVERIFY(waitForEditorPage(editor));
    auto typing = editor->setValue("zero\none\ntwo\nthree\nfour");
    QVERIFY(waitUntil([&typing] { return typing.isFulfilled(); }, kEditorPageTimeoutMs));

    const auto triggerAction = [&window](const char* name) {
        auto* action = window->findChild<QAction*>(name);
        if (action != nullptr)
            action->trigger();
        return action != nullptr;
    };
    const auto bookmarks = [editor] { return answerOf(editor->bookmarksP()).value_or(QList<int>({-1})); };
    const auto cursorLine = [editor] {
        return answerOf(editor->cursorPositionP()).value_or(CursorPosition(-1, 0)).first;
    };

    // Bookmarks on lines 1 and 3, set where the cursor is.
    editor->setCursorPosition(1, 2);
    QVERIFY(triggerAction("actionToggle_Bookmark"));
    editor->setCursorPosition(3, 0);
    QVERIFY(triggerAction("actionToggle_Bookmark"));
    QCOMPARE(bookmarks(), QList<int>({1, 3}));

    // From line 3, "next" wraps to line 1; "previous" from line 1 wraps back to line 3.
    const QList<std::pair<const char*, int>> jumps = {{"actionNext_Bookmark", 1},
        {"actionNext_Bookmark", 3},
        {"actionPrevious_Bookmark", 1},
        {"actionPrevious_Bookmark", 3}};
    for (const auto& [action, line] : jumps) {
        QVERIFY(triggerAction(action));
        QCOMPARE(cursorLine(), line);
    }

    // Toggling again removes the bookmark of the cursor line.
    QVERIFY(triggerAction("actionToggle_Bookmark"));
    QCOMPARE(bookmarks(), QList<int>({1}));
    QVERIFY(triggerAction("actionToggle_Bookmark"));

    // A line inserted at the top moves both bookmarks down with their lines.
#ifdef NQQ_USE_MONACO
    evaluateInEditor(editor, "editor.executeEdits('test', [{range: new monaco.Range(1, 1, 1, 1), text: 'new\\n'}])");
#else
    evaluateInEditor(editor, "editor.replaceRange('new\\n', CodeMirror.Pos(0, 0))");
#endif
    QCOMPARE(bookmarks(), QList<int>({2, 4}));

#ifndef NQQ_USE_MONACO
    // CodeMirror reports a click in a gutter as "gutterClick"; the page tells the gutters apart by name.
    const auto clickGutter = [editor](const char* gutter, int line, bool shift) {
        evaluateInEditor(editor,
            QString("CodeMirror.signal(editor, 'gutterClick', editor, %1, '%2', {button: 0, shiftKey: %3})")
                .arg(line)
                .arg(gutter)
                .arg(shift ? "true" : "false"));
    };
    const QString describeSelection =
        "var range = editor.listSelections()[0];"
        "range.from().line + ':' + range.from().ch + '-' + range.to().line + ':' +"
        "range.to().ch";

    clickGutter("nqq-bookmarks", 0, false);
    QCOMPARE(bookmarks(), QList<int>({0, 2, 4}));

    // Pressing on line 1's number and dragging up to line 0 selects both lines.
    clickGutter("CodeMirror-linenumbers", 1, false);
    QCOMPARE(evaluateInEditor(editor, describeSelection), QString("1:0-2:0"));
    evaluateInEditor(editor,
        "var lineZeroY = editor.charCoords(CodeMirror.Pos(0, 0), 'window').top + 2;"
        "document.dispatchEvent(new MouseEvent('mousemove', {clientY: lineZeroY}));"
        "document.dispatchEvent(new MouseEvent('mouseup'));");
    QCOMPARE(evaluateInEditor(editor, describeSelection), QString("0:0-2:0"));

    // Shift+click on line 3's number extends the selection from line 1, where the drag started, to line 3.
    clickGutter("CodeMirror-linenumbers", 3, true);
    evaluateInEditor(editor, "document.dispatchEvent(new MouseEvent('mouseup'))");
    QCOMPARE(evaluateInEditor(editor, describeSelection), QString("1:0-4:0"));
#endif

    QVERIFY(triggerAction("actionClear_All_Bookmarks"));
    QCOMPARE(bookmarks(), QList<int>());
}

// Ensures spell checking underlines the misspelled words of a document and nothing that looks like code: camelCase,
// capitals, digits and underscores are left alone. The context menu finds the word under the mouse, a suggestion
// replaces it, "Add to Dictionary" makes another one correct at once, and switching off removes the underlines.
// View → Spelling Language lists the dictionary and switches the current document to it.
void NotepadqqTest::spellCheckUnderlinesAndCorrects()
{
    NqqSettings& settings = NqqSettings::getInstance();
    const bool savedSpellCheck = settings.General.getSpellCheck();
    const QString savedLanguage = settings.General.getSpellCheckLanguage();
    // Choosing a language switches checking on for new documents; later tests expect it off again.
    const auto restoreSettings = qScopeGuard([&] {
        settings.General.setSpellCheck(savedSpellCheck);
        settings.General.setSpellCheckLanguage(savedLanguage);
    });
    const auto window = std::make_unique<MainWindow>(QStringList());
    window->setAttribute(Qt::WA_DeleteOnClose, false);
    EditorNS::Editor* editor = window->currentEditor();
    QVERIFY(waitForEditorPage(editor));
    auto typing = editor->setValue("Hello wrld and camelCase HTTP x1 snake_case teh wrld");
    QVERIFY(waitUntil([&typing] { return typing.isFulfilled(); }, kEditorPageTimeoutMs));

    // The menu lists the test dictionary; choosing it switches checking on for this document.
    auto* language = window->findChild<QAction*>("xx_TEST");
    QVERIFY(language);
    language->trigger();
    QVERIFY(editor->isSpellCheckEnabled());
    QCOMPARE(editor->spellCheckLanguage(), QString("xx_TEST"));
    QVERIFY(window->findChild<QAction*>("actionSpell_Check")->isChecked());

#ifdef NQQ_USE_MONACO
    // A hidden window does not draw Monaco's lines, so the decorations themselves are read.
    const QString underlined =
        "spellDecorations.getRanges().map(function (range) {"
        " return editor.getModel().getValueInRange(range); }).join(',')";
#else
    // The test window has no height, so CodeMirror redraws, and runs the overlay, only when asked to.
    const QString underlined =
        "editor.refresh(); Array.from(document.querySelectorAll('.cm-spell-error'))"
        ".map(function (e) { return e.textContent; }).join(',')";
#endif
    QString actual;
    QVERIFY2(waitUntil(
                 [&] {
                     actual = evaluateInEditor(editor, underlined);
                     return actual == "wrld,teh,wrld";
                 },
                 kEditorPageTimeoutMs),
        qPrintable(actual));

    QVERIFY(SpellChecker::shared().suggestions("xx_TEST", "wrld", 5).contains("world"));

#ifndef NQQ_USE_MONACO
    // The context menu asks for the word under the mouse: a point inside the first "wrld", in window coordinates.
    const QStringList point = evaluateInEditor(
        editor, "var c = editor.charCoords(CodeMirror.Pos(0, 8), 'window'); [c.left, c.top + 2].join(',')")
                                  .split(',');
    QCOMPARE(point.size(), 2);
    const auto word = answerOf(editor->misspelledWordAtP(QPointF(point[0].toDouble(), point[1].toDouble())));
    QVERIFY(word.has_value());
    QCOMPARE(word->word, QString("wrld"));
    QCOMPARE(QList<int>({word->fromLine, word->fromColumn, word->toLine, word->toColumn}), QList<int>({0, 6, 0, 10}));

    // A point on a correct word finds nothing.
    const QStringList onHello = evaluateInEditor(
        editor, "var c = editor.charCoords(CodeMirror.Pos(0, 2), 'window'); [c.left, c.top + 2].join(',')")
                                    .split(',');
    QCOMPARE(
        answerOf(editor->misspelledWordAtP(QPointF(onHello[0].toDouble(), onHello[1].toDouble())))->word, QString());

    editor->replaceWord(*word, "world");
    QVERIFY(waitUntil([editor] { return valueOf(editor) == "Hello world and camelCase HTTP x1 snake_case teh wrld"; },
        kEditorPageTimeoutMs));
#endif

    // "Add to Dictionary" (the personal list lives in the test's settings directory) clears every underline of it.
    QVERIFY(SpellChecker::shared().addToPersonalDictionary("teh"));
    QVERIFY2(waitUntil(
                 [&] {
                     actual = evaluateInEditor(editor, underlined);
                     return !actual.contains("teh") && actual.contains("wrld");
                 },
                 kEditorPageTimeoutMs),
        qPrintable(actual));

    window->findChild<QAction*>("actionSpell_Check")->trigger();
    QVERIFY(!editor->isSpellCheckEnabled());
    QVERIFY(waitUntil([&] { return evaluateInEditor(editor, underlined).isEmpty(); }, kEditorPageTimeoutMs));
}

// Titles of the tabs of a tab widget, in their order.
static QStringList tabTitlesOf(EditorTabWidget* tabWidget)
{
    QStringList titles;
    for (int tab = 0; tab < tabWidget->count(); ++tab)
        titles.append(tabWidget->tabText(tab));
    return titles;
}

// Opens files of a directory in a window's current tab widget and waits until they are loaded.
static bool openFilesIn(MainWindow* window, const QTemporaryDir& directory, const QStringList& names)
{
    QList<QUrl> urls;
    for (const QString& name : names) {
        QFile file(directory.filePath(name));
        if (!file.open(QIODevice::WriteOnly))
            return false;
        file.write(name.toUtf8());
        urls.append(QUrl::fromLocalFile(file.fileName()));
    }
    EditorTabWidget* tabWidget = window->topEditorContainer()->currentTabWidget();
    auto loading = window->getDocEngine()->getDocumentLoader().setUrls(urls).setTabWidget(tabWidget).execute();
    return waitUntil([&loading] { return loading.isFulfilled(); }, kEditorPageTimeoutMs) &&
           waitUntil([tabWidget, &names] { return tabTitlesOf(tabWidget) == names; }, kEditorPageTimeoutMs);
}

// Ensures "Reopen Closed Tab" opens the files of closed tabs again, the last closed first, and does nothing once
// there are none left.
void NotepadqqTest::reopenClosedTabBringsFilesBack()
{
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const auto window = std::make_unique<MainWindow>(QStringList());
    window->setAttribute(Qt::WA_DeleteOnClose, false);
    QVERIFY(openFilesIn(window.get(), directory, {"a.txt", "b.txt", "c.txt"}));
    EditorTabWidget* tabWidget = window->topEditorContainer()->currentTabWidget();
    auto* reopen = window->findChild<QAction*>("actionReopen_Closed_Tab");
    QVERIFY(reopen);

    // As the close button of the tab does it.
    for (const QString& name : {QStringLiteral("a.txt"), QStringLiteral("b.txt")}) {
        emit tabWidget->tabCloseRequested(static_cast<int>(tabTitlesOf(tabWidget).indexOf(name)));
        QVERIFY(waitUntil([tabWidget, &name] { return !tabTitlesOf(tabWidget).contains(name); }, kEditorPageTimeoutMs));
    }
    QCOMPARE(tabTitlesOf(tabWidget), QStringList({"c.txt"}));

    reopen->trigger();
    QVERIFY(waitUntil(
        [tabWidget] { return tabTitlesOf(tabWidget) == QStringList({"c.txt", "b.txt"}); }, kEditorPageTimeoutMs));
    reopen->trigger();
    QVERIFY(waitUntil([tabWidget] { return tabTitlesOf(tabWidget) == QStringList({"c.txt", "b.txt", "a.txt"}); },
        kEditorPageTimeoutMs));

    reopen->trigger();
    QTest::qWait(kNoReactionWaitMs);
    QCOMPARE(tabTitlesOf(tabWidget), QStringList({"c.txt", "b.txt", "a.txt"}));
}

// Ensures "Move Tab Left/Right" move the current tab one place, keep it current, and stop at the ends.
void NotepadqqTest::moveTabActionsReorderTabs()
{
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const auto window = std::make_unique<MainWindow>(QStringList());
    window->setAttribute(Qt::WA_DeleteOnClose, false);
    QVERIFY(openFilesIn(window.get(), directory, {"a.txt", "b.txt", "c.txt"}));
    EditorTabWidget* tabWidget = window->topEditorContainer()->currentTabWidget();
    auto* left = window->findChild<QAction*>("actionMove_Tab_Left");
    auto* right = window->findChild<QAction*>("actionMove_Tab_Right");
    QVERIFY(left && right);
    tabWidget->setCurrentIndex(1);

    right->trigger();
    QCOMPARE(tabTitlesOf(tabWidget), QStringList({"a.txt", "c.txt", "b.txt"}));
    QCOMPARE(tabWidget->tabText(tabWidget->currentIndex()), QString("b.txt"));
    right->trigger();
    QCOMPARE(tabTitlesOf(tabWidget), QStringList({"a.txt", "c.txt", "b.txt"}));

    left->trigger();
    left->trigger();
    QCOMPARE(tabTitlesOf(tabWidget), QStringList({"b.txt", "a.txt", "c.txt"}));
    QCOMPARE(tabWidget->tabText(tabWidget->currentIndex()), QString("b.txt"));
    left->trigger();
    QCOMPARE(tabTitlesOf(tabWidget), QStringList({"b.txt", "a.txt", "c.txt"}));
}

// Ensures "Format JSON" indents the whole document when nothing is selected, and "Format XML" only the selection, both
// with the document's indentation.
void NotepadqqTest::formatActionsIndentDocumentOrSelection()
{
    const auto window = std::make_unique<MainWindow>(QStringList());
    window->setAttribute(Qt::WA_DeleteOnClose, false);
    EditorNS::Editor* editor = window->currentEditor();
    QVERIFY(waitForEditorPage(editor));
    auto* formatJson = window->findChild<QAction*>("actionFormat_JSON");
    auto* formatXml = window->findChild<QAction*>("actionFormat_XML");
    QVERIFY(formatJson && formatXml);

    auto typing = editor->setValue(R"({"b":1,"a":[true]})");
    QVERIFY(waitUntil([&typing] { return typing.isFulfilled(); }, kEditorPageTimeoutMs));
    editor->setCustomIndentationMode(false, 2);
    formatJson->trigger();
    QVERIFY(waitUntil(
        [editor] { return valueOf(editor) == "{\n  \"b\": 1,\n  \"a\": [\n    true\n  ]\n}"; }, kEditorPageTimeoutMs));

    auto retyping = editor->setValue("keep <this>\n<a><b/></a>");
    QVERIFY(waitUntil([&retyping] { return retyping.isFulfilled(); }, kEditorPageTimeoutMs));
    editor->setSelection(1, 0, 1, 11);
    formatXml->trigger();
    QVERIFY(waitUntil([editor] { return valueOf(editor) == "keep <this>\n<a>\n  <b/>\n</a>"; }, kEditorPageTimeoutMs));
}

// Ensures the search window starts with the search mode and options it had last, and stores each change at once.
void NotepadqqTest::searchWindowRemembersItsOptions()
{
    NqqSettings& settings = NqqSettings::getInstance();
    const int savedMode = settings.Search.getMode();
    const bool savedCase = settings.Search.getMatchCase();
    const bool savedWord = settings.Search.getMatchWholeWord();
    const bool savedAdvanced = settings.Search.getShowAdvancedOptions();
    settings.Search.setMode(static_cast<int>(SearchHelpers::SearchMode::Regex));
    settings.Search.setMatchCase(true);
    settings.Search.setMatchWholeWord(false);
    settings.Search.setShowAdvancedOptions(true);

    const auto window = std::make_unique<MainWindow>(QStringList());
    window->setAttribute(Qt::WA_DeleteOnClose, false);
    {
        frmSearchReplace form(window->topEditorContainer(), window.get());
        QVERIFY(form.findChild<QRadioButton*>("radSearchWithRegex")->isChecked());
        QVERIFY(form.findChild<QCheckBox*>("chkMatchCase")->isChecked());
        QVERIFY(form.findChild<QCheckBox*>("chkShowAdvanced")->isChecked());

        form.findChild<QRadioButton*>("radSearchPlainText")->setChecked(true);
        form.findChild<QCheckBox*>("chkMatchWholeWord")->setChecked(true);
        form.findChild<QCheckBox*>("chkMatchCase")->setChecked(false);
        form.findChild<QCheckBox*>("chkShowAdvanced")->setChecked(false);
    }

    frmSearchReplace next(window->topEditorContainer(), window.get());
    QVERIFY(next.findChild<QRadioButton*>("radSearchPlainText")->isChecked());
    QVERIFY(next.findChild<QCheckBox*>("chkMatchWholeWord")->isChecked());
    QVERIFY(!next.findChild<QCheckBox*>("chkMatchCase")->isChecked());
    QVERIFY(!next.findChild<QCheckBox*>("chkShowAdvanced")->isChecked());

    settings.Search.setMode(savedMode);
    settings.Search.setMatchCase(savedCase);
    settings.Search.setMatchWholeWord(savedWord);
    settings.Search.setShowAdvancedOptions(savedAdvanced);
}

// Ensures "Show Status Bar" and "Show Tab Bar" hide and show their bars, the tab bar in every view, also one split off
// while it is hidden, and remember the choice.
void NotepadqqTest::statusBarAndTabBarCanBeHidden()
{
    NqqSettings& settings = NqqSettings::getInstance();
    const auto window = std::make_unique<MainWindow>(QStringList());
    window->setAttribute(Qt::WA_DeleteOnClose, false);
    auto* statusBarAction = window->findChild<QAction*>("actionShow_Statusbar");
    auto* tabBarAction = window->findChild<QAction*>("actionShow_Tabbar");
    QVERIFY(statusBarAction && tabBarAction);
    QVERIFY(statusBarAction->isChecked() && tabBarAction->isChecked());
    TopEditorContainer* container = window->topEditorContainer();

    statusBarAction->setChecked(false);
    tabBarAction->setChecked(false);
    QVERIFY(window->statusBar()->isHidden());
    QVERIFY(container->tabWidget(0)->tabBar()->isHidden());
    QVERIFY(container->addTabWidget()->tabBar()->isHidden());
    QVERIFY(!settings.MainWindow.getStatusBarVisible());
    QVERIFY(!settings.MainWindow.getTabBarVisible());

    statusBarAction->setChecked(true);
    tabBarAction->setChecked(true);
    QVERIFY(!window->statusBar()->isHidden());
    QVERIFY(!container->tabWidget(0)->tabBar()->isHidden());
    QVERIFY(!container->tabWidget(1)->tabBar()->isHidden());
    QVERIFY(settings.MainWindow.getStatusBarVisible());
    QVERIFY(settings.MainWindow.getTabBarVisible());
}

// Ensures a hidden menu bar can be found again: the context menu of the toolbar and the status bar offers all bars,
// and hiding the menu bar says in the status bar which shortcut brings it back.
void NotepadqqTest::hiddenMenuBarCanBeBroughtBack()
{
    const auto window = std::make_unique<MainWindow>(QStringList());
    window->setAttribute(Qt::WA_DeleteOnClose, false);
    auto* menuBarAction = window->findChild<QAction*>("actionShow_Menubar");
    QVERIFY(menuBarAction);

    const std::unique_ptr<QMenu> contextMenu(window->createPopupMenu());
    QVERIFY(contextMenu);
    QStringList offered;
    for (const QAction* action : contextMenu->actions())
        offered.append(action->objectName());
    for (const char* name : {"actionShow_Menubar", "actionShow_Toolbar", "actionShow_Statusbar", "actionShow_Tabbar"})
        QVERIFY2(offered.contains(name), qPrintable(offered.join(", ")));

    menuBarAction->setChecked(false);
    const QString hint = window->statusBar()->currentMessage();
    menuBarAction->setChecked(true);
    QVERIFY2(hint.contains(menuBarAction->shortcut().toString(QKeySequence::NativeText)), qPrintable(hint));
}

// Appends text to a file on disk, as another program would.
static bool appendToFile(const QString& path, const QByteArray& text)
{
    QFile file(path);
    if (!file.open(QIODevice::Append))
        return false;
    return file.write(text) == text.size();
}

void NotepadqqTest::changedFileIsReloadedAutomatically_data()
{
    QTest::addColumn<int>("cursorLine");
    QTest::addColumn<int>("cursorLineAfter");

    // "one\ntwo\n" has three lines, the last one empty; appending a line makes it four.
    QTest::newRow("cursor at the end follows it") << 2 << 3;
    QTest::newRow("cursor elsewhere stays") << 0 << 0;
}

// Ensures that, with "Reload files changed on disk automatically" on, a file another program appends to is reloaded
// without asking, and that the cursor follows the end of the file if it was on the last line, as with tail -f.
void NotepadqqTest::changedFileIsReloadedAutomatically()
{
    QFETCH(int, cursorLine);
    QFETCH(int, cursorLineAfter);

    NqqSettings& settings = NqqSettings::getInstance();
    const bool savedReload = settings.General.getReloadChangedFiles();
    settings.General.setReloadChangedFiles(true);
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const auto window = std::make_unique<MainWindow>(QStringList());
    window->setAttribute(Qt::WA_DeleteOnClose, false);
    QVERIFY(openFilesIn(window.get(), directory, {"log.txt"}));
    EditorNS::Editor* editor = window->topEditorContainer()->currentTabWidget()->editor(0);
    const QString path = directory.filePath("log.txt");
    QVERIFY(appendToFile(path, "\none\ntwo\n"));
    QVERIFY(waitUntil([editor] { return valueOf(editor) == "log.txt\none\ntwo\n"; }, kEditorPageTimeoutMs));
    // The cursor was on the only, and so the last, line: it follows the end of this first change too.
    QVERIFY(waitUntil([&] { return answerOf(editor->cursorPositionP())->first == 3; }, kEditorPageTimeoutMs));

    editor->setCursorPosition(cursorLine + 1, 0);
    QVERIFY(
        waitUntil([&] { return answerOf(editor->cursorPositionP())->first == cursorLine + 1; }, kEditorPageTimeoutMs));
    QVERIFY(appendToFile(path, "three\n"));
    QVERIFY(waitUntil([editor] { return valueOf(editor) == "log.txt\none\ntwo\nthree\n"; }, kEditorPageTimeoutMs));
    QVERIFY(waitUntil(
        [&] { return answerOf(editor->cursorPositionP())->first == cursorLineAfter + 1; }, kEditorPageTimeoutMs));
    QVERIFY(answerOf(editor->isCleanP()).value_or(false));
    QVERIFY(editor->findChild<QWidget*>("filechanged") == nullptr);

    settings.General.setReloadChangedFiles(savedReload);
}

// Ensures a tab with unsaved changes is not reloaded automatically: it gets the bar that asks, and keeps its text.
void NotepadqqTest::changedFileWithUnsavedChangesAsks()
{
    NqqSettings& settings = NqqSettings::getInstance();
    const bool savedReload = settings.General.getReloadChangedFiles();
    settings.General.setReloadChangedFiles(true);
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const auto window = std::make_unique<MainWindow>(QStringList());
    window->setAttribute(Qt::WA_DeleteOnClose, false);
    QVERIFY(openFilesIn(window.get(), directory, {"notes.txt"}));
    EditorNS::Editor* editor = window->topEditorContainer()->currentTabWidget()->editor(0);
    auto typing = editor->setValue("my unsaved text");
    QVERIFY(waitUntil([&typing] { return typing.isFulfilled(); }, kEditorPageTimeoutMs));

    QVERIFY(appendToFile(directory.filePath("notes.txt"), "\nchanged elsewhere"));
    QVERIFY(
        waitUntil([editor] { return editor->findChild<QWidget*>("filechanged") != nullptr; }, kEditorPageTimeoutMs));
    QCOMPARE(valueOf(editor), QString("my unsaved text"));

    settings.General.setReloadChangedFiles(savedReload);
}

void NotepadqqTest::searchInSelectionLimitsMatches_data()
{
    QTest::addColumn<QString>("message");
    QTest::addColumn<bool>("inSelection");
    QTest::addColumn<int>("count");
    QTest::addColumn<QString>("text");

    // The selection covers the first two lines; the third line has a fifth "a".
    const QString text = "a b a\na c a\na";
    QTest::newRow("count everywhere") << "C_FUN_COUNT_MATCHES" << false << 5 << text;
    QTest::newRow("count in selection") << "C_FUN_COUNT_MATCHES" << true << 4 << text;
    QTest::newRow("select all in selection") << "C_FUN_SEARCH_SELECT_ALL" << true << 4 << text;
    QTest::newRow("replace all in selection") << "C_FUN_REPLACE_ALL" << true << 4 << "x b x\nx c x\na";
    QTest::newRow("replace all everywhere") << "C_FUN_REPLACE_ALL" << false << 5 << "x b x\nx c x\nx";
}

// Ensures "In selection" limits counting, selecting and replacing all matches to the selected text, and that without
// it the whole document counts.
void NotepadqqTest::searchInSelectionLimitsMatches()
{
    QFETCH(QString, message);
    QFETCH(bool, inSelection);
    QFETCH(int, count);
    QFETCH(QString, text);

    const auto window = std::make_unique<MainWindow>(QStringList());
    window->setAttribute(Qt::WA_DeleteOnClose, false);
    EditorNS::Editor* editor = window->currentEditor();
    QVERIFY(waitForEditorPage(editor));
    auto typing = editor->setValue("a b a\na c a\na");
    QVERIFY(waitUntil([&typing] { return typing.isFulfilled(); }, kEditorPageTimeoutMs));
    editor->setSelection(0, 0, 1, 5);
    QVERIFY(waitUntil(
        [&] { return evaluateInEditor(editor, "editor.getSelection()") == "a b a\na c a"; }, kEditorPageTimeoutMs));

    QVariantList data = {QStringLiteral("a"), kMultilineModifiers};
    if (message == "C_FUN_REPLACE_ALL")
        data << QStringLiteral("x") << QStringLiteral("1");
    data << inSelection;
    const std::optional<QVariant> answer =
        answerOf(editor->asyncSendMessageWithResultP(message, QVariant::fromValue(data)));
    QVERIFY(answer.has_value());
    QCOMPARE(answer->toInt(), count);
    QCOMPARE(valueOf(editor), text);
    if (message == "C_FUN_SEARCH_SELECT_ALL")
        QCOMPARE(evaluateInEditor(editor, "String(editor.listSelections().length)"), QString::number(count));
}

// Ensures the search window says in its status line how many matches there are, when a search wraps around the end
// of the document, and when it finds nothing.
void NotepadqqTest::searchWindowReportsWhatHappened()
{
    const auto window = std::make_unique<MainWindow>(QStringList());
    window->setAttribute(Qt::WA_DeleteOnClose, false);
    EditorNS::Editor* editor = window->currentEditor();
    QVERIFY(waitForEditorPage(editor));
    auto typing = editor->setValue("a b a");
    QVERIFY(waitUntil([&typing] { return typing.isFulfilled(); }, kEditorPageTimeoutMs));

    frmSearchReplace form(window->topEditorContainer(), window.get());
    auto* status = form.findChild<QLabel*>("lblStatus");
    auto* count = form.findChild<QPushButton*>("btnCount");
    auto* findNext = form.findChild<QPushButton*>("btnFindNext");
    QVERIFY(status && count && findNext);
    const auto statusBecomes = [status](const QString& text) {
        return waitUntil([status, &text] { return status->text() == text; }, kEditorPageTimeoutMs);
    };

    form.setSearchText("a");
    count->click();
    QVERIFY2(statusBecomes("Matches: 2"), qPrintable(status->text()));

    editor->setCursorPosition(0, 5);
    QVERIFY(waitUntil([&] { return answerOf(editor->cursorPositionP())->second == 5; }, kEditorPageTimeoutMs));
    findNext->click();
    QVERIFY2(statusBecomes("Reached the end of the document, continued from the start."), qPrintable(status->text()));

    form.setSearchText("zzz");
    findNext->click();
    QVERIFY2(statusBecomes("No match."), qPrintable(status->text()));
}

void NotepadqqTest::languageIsFoundByPath_data()
{
    QTest::addColumn<QString>("path");
    QTest::addColumn<QString>("language");

    QTest::newRow("nginx by name") << "/etc/nginx/nginx.conf" << "nginx";
    QTest::newRow("nginx by folder") << "/srv/app/docker/nginx/default.conf" << "nginx";
    QTest::newRow("nginx site without extension") << "/etc/nginx/sites-available/example" << "nginx";
    QTest::newRow("Apache by folder") << "/etc/apache2/sites-available/000-default.conf" << "apache";
    QTest::newRow("Apache httpd") << "/etc/httpd/conf/httpd.conf" << "apache";
    QTest::newRow(".htaccess") << "/var/www/html/.htaccess" << "apache";
    QTest::newRow("extension wins over folder") << "/srv/nginx/README.md" << "markdown";
    QTest::newRow("Vue") << "src/App.vue" << "vue";
    QTest::newRow("GLSL") << "shaders/light.frag" << "glsl";
    QTest::newRow("HLSL") << "shaders/post.hlsl" << "hlsl";
    QTest::newRow("Batch") << "build.bat" << "batch";
    QTest::newRow("Batch in capitals") << "SETUP.CMD" << "batch";
    QTest::newRow("Nix") << "default.nix" << "nix";
    QTest::newRow("GDScript") << "player.gd" << "gdscript";
    QTest::newRow("NEON") << "phpstan.neon" << "neon";
    QTest::newRow("YAML template") << "config/services.yaml.dist" << "yaml";
    QTest::newRow("XML template") << "phpunit.xml.dist" << "xml";
    QTest::newRow("two-part extension") << "config.cmake.in" << "cmake";
    QTest::newRow("last extension") << "jquery.min.js" << "javascript";
    QTest::newRow("unknown") << "data.zzz" << "";
}

// Ensures a file's language is found by its name, its extension, the extension before a template suffix such as
// .dist, and, for configuration files named just .conf or nothing, by the folder they are in.
void NotepadqqTest::languageIsFoundByPath()
{
    QFETCH(QString, path);
    QFETCH(QString, language);

    const EditorNS::Language* found = EditorNS::LanguageService::getInstance().lookupByPath(path);
    QCOMPARE(found ? found->id : QString(), language);
}

void NotepadqqTest::languageIsFoundByFirstLine_data()
{
    QTest::addColumn<QString>("text");
    QTest::addColumn<QString>("language");

    QTest::newRow("Apache section, not XML") << "<VirtualHost *:80>\n    ServerName a.example\n" << "apache";
    QTest::newRow("nginx server block") << "server {\n    listen 80;\n}\n" << "nginx";
    QTest::newRow("XML") << "<?xml version=\"1.0\"?>\n<a/>\n" << "xml";
}

// Ensures a configuration file without a telling name is recognised by its first line, and an Apache section is not
// taken for XML.
void NotepadqqTest::languageIsFoundByFirstLine()
{
    QFETCH(QString, text);
    QFETCH(QString, language);

    const EditorNS::Language* found = EditorNS::LanguageService::getInstance().lookupByContent(text);
    QCOMPARE(found ? found->id : QString(), language);
}

void NotepadqqTest::newLanguagesAreHighlighted_data()
{
    QTest::addColumn<QString>("language");
    QTest::addColumn<QString>("text");
    QTest::addColumn<int>("line");
    QTest::addColumn<int>("column");
    QTest::addColumn<QString>("tokenType");

    const QString apache = "# virtual host\n<VirtualHost *:80>\n    ServerName example.org\n</VirtualHost>";
    QTest::newRow("Apache comment") << "apache" << apache << 0 << 2 << "comment";
    QTest::newRow("Apache section") << "apache" << apache << 1 << 2 << "tag";
    QTest::newRow("Apache directive") << "apache" << apache << 2 << 6 << "keyword";
    const QString batch = "@echo off\nrem a note\nset X=%PATH%";
    QTest::newRow("Batch command") << "batch" << batch << 0 << 2 << "builtin";
    QTest::newRow("Batch comment") << "batch" << batch << 1 << 1 << "comment";
    QTest::newRow("Batch variable") << "batch" << batch << 2 << 8 << "variable-2";
    const QString nix = "let x = \"a ${y}\"; in x";
    QTest::newRow("Nix keyword") << "nix" << nix << 0 << 1 << "keyword";
    // getTokenTypeAt() gives the token before a position: column 5 is the end of the one-letter name "x".
    QTest::newRow("Nix binding") << "nix" << nix << 0 << 5 << "def";
    QTest::newRow("Nix interpolation") << "nix" << nix << 0 << 12 << "variable-2";
    const QString gdscript = "func _ready():\n\tvar x = 1";
    QTest::newRow("GDScript func") << "gdscript" << gdscript << 0 << 1 << "keyword";
    QTest::newRow("GDScript var") << "gdscript" << gdscript << 1 << 2 << "keyword";
    QTest::newRow("GLSL type") << "glsl" << "uniform vec3 color;" << 0 << 9 << "type";
    const QString hlsl = "float4 main() : SV_Target { return saturate(x); }";
    QTest::newRow("HLSL type") << "hlsl" << hlsl << 0 << 2 << "type";
    QTest::newRow("HLSL intrinsic") << "hlsl" << hlsl << 0 << 36 << "builtin";
    const QString vue = "<template><div/></template>\n<script>\nlet a = 1;\n</script>";
    QTest::newRow("Vue template") << "vue" << vue << 0 << 2 << "tag";
    QTest::newRow("Vue script") << "vue" << vue << 2 << 1 << "keyword";
    QTest::newRow("NEON key") << "neon" << "parameters:\n    level: 5" << 1 << 6 << "atom";
}

// Ensures each newly supported language is highlighted: a sample gives the expected token type at a position.
void NotepadqqTest::newLanguagesAreHighlighted()
{
    QFETCH(QString, language);
    QFETCH(QString, text);
    QFETCH(int, line);
    QFETCH(int, column);
    QFETCH(QString, tokenType);

    const auto window = std::make_unique<MainWindow>(QStringList());
    window->setAttribute(Qt::WA_DeleteOnClose, false);
    EditorNS::Editor* editor = window->currentEditor();
    QVERIFY(waitForEditorPage(editor));
    editor->setLanguage(language);
    auto typing = editor->setValue(text);
    QVERIFY(waitUntil([&typing] { return typing.isFulfilled(); }, kEditorPageTimeoutMs));
    // setValue() may pick a language by the first line; the test is about the one set here.
    editor->setLanguage(language);

    const QString type = QString("String(editor.getTokenTypeAt(CodeMirror.Pos(%1, %2)) || '')").arg(line).arg(column);
    QString actual;
    QVERIFY2(waitUntil(
                 [&] {
                     actual = evaluateInEditor(editor, type);
                     return actual.split(' ').contains(tokenType);
                 },
                 kEditorPageTimeoutMs),
        qPrintable(actual));
}

// Ensures a file under an .editorconfig opens with its indentation and line length, and is saved with trailing white
// space trimmed, a final line break, and its line endings.
void NotepadqqTest::editorConfigAppliesWhenOpeningAndSaving()
{
    NqqSettings& settings = NqqSettings::getInstance();
    const bool savedRulers = settings.General.getShowColumnRulers();
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    QFile config(directory.filePath(".editorconfig"));
    QVERIFY(config.open(QIODevice::WriteOnly));
    config.write(
        "root = true\n[*.txt]\nindent_style = space\nindent_size = 3\ntrim_trailing_whitespace = true\n"
        "insert_final_newline = true\nend_of_line = crlf\nmax_line_length = 72\n");
    config.close();

    const auto window = std::make_unique<MainWindow>(QStringList());
    window->setAttribute(Qt::WA_DeleteOnClose, false);
    QVERIFY(openFilesIn(window.get(), directory, {"notes.txt"}));
    EditorNS::Editor* editor = window->topEditorContainer()->currentTabWidget()->editor(0);
    QVERIFY(waitUntil(
        [editor] {
            const std::optional<EditorNS::IndentationMode> mode = answerOf(editor->indentationModeP());
            return mode && !mode->useTabs && mode->size == 3;
        },
        kEditorPageTimeoutMs));

    window->findChild<QAction*>("actionShow_Column_Ruler")->setChecked(true);
    const QString rulers =
        "JSON.stringify((editor.getOption('rulers') || []).map(function (ruler) { return ruler.column; }))";
    QVERIFY(waitUntil([editor, &rulers] { return evaluateInEditor(editor, rulers) == "[72]"; }, kEditorPageTimeoutMs));

    auto typing = editor->setValue("first line  \nsecond line\t");
    QVERIFY(waitUntil([&typing] { return typing.isFulfilled(); }, kEditorPageTimeoutMs));
    window->findChild<QAction*>("actionSave")->trigger();
    const QString path = directory.filePath("notes.txt");
    QVERIFY(waitUntil(
        [&path] {
            QFile saved(path);
            return saved.open(QIODevice::ReadOnly) && saved.readAll() == "first line\r\nsecond line\r\n";
        },
        kEditorPageTimeoutMs));
    // Saving marks the document clean only once the page has confirmed that nothing was typed meanwhile, which
    // can be after the file is written.
    QVERIFY(waitUntil([editor] { return answerOf(editor->isCleanP()).value_or(false); }, kEditorPageTimeoutMs));

    settings.General.setShowColumnRulers(savedRulers);
}

// Ensures "Clone to Other View" shows a document in the other view, linked: edits in either view reach the other,
// also several at once; the language and the clean state after saving follow; the session keeps only the original;
// and closing the clone asks nothing, leaves the original as an ordinary editor and keeps watching the file.
// Before, the menu entry was hidden and did nothing (notepadqq/notepadqq#711).
void NotepadqqTest::clonedDocumentStaysInSync()
{
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const auto window = std::make_unique<MainWindow>(QStringList());
    window->setAttribute(Qt::WA_DeleteOnClose, false);
    QVERIFY(openFilesIn(window.get(), directory, {"shared.txt"}));
    TopEditorContainer* container = window->topEditorContainer();
    EditorTabWidget* firstView = container->currentTabWidget();
    EditorNS::Editor* original = firstView->currentEditor();
    QVERIFY(waitForEditorPage(original));
    QVERIFY(settled(original->setValue("one\ntwo\n")));
    QVERIFY(settled(original->markClean()));

    window->findChild<QAction*>("actionClone_to_Other_View")->trigger();
    // An edit while the clone starts: whether it lands before or after the original's text is taken, the clone
    // must end up with it.
    auto* originalView = original->findChild<QWebEngineView*>();
    QVERIFY(originalView);
#ifdef NQQ_USE_MONACO
    originalView->page()->runJavaScript(
        "editor.executeEdits('test', [{range: new monaco.Range(1, 1, 1, 1), text: 'Z'}])");
#else
    originalView->page()->runJavaScript("editor.replaceRange('Z', CodeMirror.Pos(0, 0))");
#endif
    QVERIFY(waitUntil([container] { return container->count() == 2; }, kEditorPageTimeoutMs));
    EditorTabWidget* otherView =
        container->tabWidget(0) == firstView ? container->tabWidget(1) : container->tabWidget(0);
    EditorNS::Editor* clone = otherView->editor(0);
    QVERIFY(waitUntil([&] { return original->linkedEditor() == clone; }, kEditorPageTimeoutMs));
    QVERIFY(clone->isClone());
    QVERIFY(!original->isClone());
    QCOMPARE(clone->filePath(), original->filePath());
    QVERIFY(waitUntil([clone] { return valueOf(clone) == "Zone\ntwo\n"; }, kEditorPageTimeoutMs));
    QCOMPARE(valueOf(original), QString("Zone\ntwo\n"));

    // Two edits in one operation of the original, then one in the clone.
#ifdef NQQ_USE_MONACO
    evaluateInEditor(original,
        "editor.executeEdits('test', [{range: new monaco.Range(1, 1, 1, 1), text: 'X'},"
        " {range: new monaco.Range(2, 1, 2, 1), text: 'Y'}]); 'done'");
    evaluateInEditor(
        clone, "editor.executeEdits('test', [{range: new monaco.Range(3, 1, 3, 1), text: 'end'}]); 'done'");
#else
    evaluateInEditor(original,
        "editor.operation(function () { editor.replaceRange('X', CodeMirror.Pos(0, 0));"
        " editor.replaceRange('Y', CodeMirror.Pos(1, 0)); }); 'done'");
    evaluateInEditor(clone, "editor.replaceRange('end', CodeMirror.Pos(2, 0)); 'done'");
#endif
    const QString expected = "XZone\nYtwo\nend";
    QVERIFY(
        waitUntil([&] { return valueOf(original) == expected && valueOf(clone) == expected; }, kEditorPageTimeoutMs));

    original->setLanguage("markdown");
    QCOMPARE(clone->getLanguage()->id, QString("markdown"));

    // Saving from the clone writes the file and leaves both views clean.
    QCOMPARE(answerOf(window->getDocEngine()->saveDocument(otherView, 0)).value_or(-1),
        static_cast<int>(DocEngine::saveFileResult_Saved));
    QFile saved(directory.filePath("shared.txt"));
    QVERIFY(saved.open(QIODevice::ReadOnly));
    QCOMPARE(saved.readAll(), expected.toUtf8());
    QVERIFY(waitUntil([&] { return answerOf(original->isCleanP()).value_or(false); }, kEditorPageTimeoutMs));
    QVERIFY(answerOf(clone->isCleanP()).value_or(false));

    QTemporaryDir sessionDirectory;
    QVERIFY(sessionDirectory.isValid());
    const QString sessionPath = sessionDirectory.filePath("session.xml");
    QVERIFY(answerOf(
        Sessions::saveSession(window->getDocEngine(), container, sessionPath, sessionDirectory.filePath("cache")))
            .value_or(false));
    QFile session(sessionPath);
    QVERIFY(session.open(QIODevice::ReadOnly));
    QCOMPARE(session.readAll().count("<Tab "), 1);

    // A file changed by another program is reloaded into the original, and the clone follows.
    NqqSettings& settings = NqqSettings::getInstance();
    const bool savedReload = settings.General.getReloadChangedFiles();
    const auto restoreReload = qScopeGuard([&] { settings.General.setReloadChangedFiles(savedReload); });
    settings.General.setReloadChangedFiles(true);
    QVERIFY(createFileWithBytes(directory.filePath("shared.txt"), "changed elsewhere\n"));
    QVERIFY(QMetaObject::invokeMethod(
        window->getDocEngine(), "documentChanged", Q_ARG(QString, directory.filePath("shared.txt"))));
    QVERIFY(waitUntil([clone] { return valueOf(clone) == "changed elsewhere\n"; }, kEditorPageTimeoutMs));
    QCOMPARE(valueOf(original), QString("changed elsewhere\n"));

    // Closing the clone, as its close button does, asks nothing; the original stays and keeps watching the file.
    QPointer<EditorNS::Editor> guardedClone = clone;
    emit otherView->tabCloseRequested(0);
    QVERIFY(waitUntil([&guardedClone] { return guardedClone.isNull(); }, kEditorPageTimeoutMs));
    QVERIFY(original->linkedEditor() == nullptr);
    QVERIFY(!original->isClone());
    QVERIFY(window->getDocEngine()->isMonitored(original));
}

// Ensures Markdown headers, quotes, links, code, bold and italic text stand out from plain text in every bundled theme.
// Before the fix most themes styled none of the Markdown classes, so a Markdown file was nearly plain text.
void NotepadqqTest::markdownStandsOutInEveryTheme()
{
    const auto window = std::make_unique<MainWindow>(QStringList());
    window->setAttribute(Qt::WA_DeleteOnClose, false);
    EditorNS::Editor* editor = window->currentEditor();
    QVERIFY(waitForEditorPage(editor));
    editor->setLanguage("markdown");
    QCOMPARE(evaluateInEditor(editor, "CodeMirror.resolveMode('text/x-markdown').name"), QString("gfm"));

    // Each sample on a line of its own: the test window is never shown, and the page renders only the first line.
    const QList<QPair<QString, QString>> samples = {{"# Heading", "header"},
        {"> quoted", "quote"},
        {"[link](http://example.org)", "link"},
        {"`code`", "comment"},
        {"**bold**", "strong"},
        {"*italic*", "em"}};
    // Coloured, or bold / italic / underlined for those three, or styled by the theme itself, which always wins.
    const QString standsOut =
        "(function (cls) {"
        " var wrapper = document.querySelector('.CodeMirror');"
        " var token = wrapper.querySelector('.CodeMirror-line .cm-' + cls);"
        " if (!token) return 'missing';"
        " var style = getComputedStyle(token);"
        " if (style.color !== getComputedStyle(wrapper).color) return 'yes';"
        " if (cls === 'strong' && parseInt(style.fontWeight) >= 600) return 'yes';"
        " if (cls === 'em' && style.fontStyle === 'italic') return 'yes';"
        " if (cls === 'link' && style.textDecorationLine.indexOf('underline') >= 0) return 'yes';"
        " var themes = wrapper.className.split(' ').filter(function (c) { return c.indexOf('cm-s-') === 0; });"
        " var own = new RegExp('\\\\.cm-' + cls + '\\\\b');"
        " for (var i = 0; i < document.styleSheets.length; i++) {"
        "  var rules; try { rules = document.styleSheets[i].cssRules; } catch (e) { continue; }"
        "  for (var j = 0; j < rules.length; j++) {"
        "   var selector = rules[j].selectorText || '';"
        "   if (own.test(selector) && themes.some(function (t) { return selector.indexOf('.' + t) >= 0; }))"
        "    return 'yes';"
        "  }"
        " }"
        " return 'no';"
        "})('%1')";
    QStringList plain;
    for (const EditorNS::Editor::Theme& theme : editor->themes()) {
        QCOMPARE(evaluateInEditor(editor,
                     "document.querySelector('.CodeMirror').style.removeProperty('--nqq-md-header'); 'cleared'"),
            QString("cleared"));
        editor->setTheme(theme);
        QVERIFY(waitUntil(
            [editor] {
                return evaluateInEditor(
                           editor, "document.querySelector('.CodeMirror').style.getPropertyValue('--nqq-md-header')")
                           .size() > 0;
            },
            10000));
        for (const auto& sample : samples) {
            auto typing = editor->setValue(sample.first);
            QVERIFY(waitUntil([&typing] { return typing.isFulfilled(); }, kEditorPageTimeoutMs));
            const QString result = evaluateInEditor(editor, standsOut.arg(sample.second));
            if (result != "yes")
                plain.append(theme.name + ": " + sample.second + " " + result);
        }
    }
    QVERIFY2(plain.isEmpty(), qPrintable(plain.join(", ")));
}

// Ensures "Show Indent Guide" and "Show Wrap Symbol" reach the editor page. Before the fix both menu entries had no
// handler at all, so ticking them changed nothing.
void NotepadqqTest::indentGuidesAndWrapSymbolCanBeShown()
{
    const auto window = std::make_unique<MainWindow>(QStringList());
    window->setAttribute(Qt::WA_DeleteOnClose, false);
    EditorNS::Editor* editor = window->currentEditor();
    QVERIFY(waitForEditorPage(editor));
    // The test window is never shown, so the page renders only the first line: it holds three indentation levels.
    auto typing = editor->setValue("\t        one\ntwo\n");
    QVERIFY(waitUntil([&typing] { return typing.isFulfilled(); }, kEditorPageTimeoutMs));
    const QString guides = "String(document.querySelectorAll('.cm-indent-guide').length)";

    window->findChild<QAction*>("actionShow_Indent_Guide")->setChecked(true);
    QVERIFY(waitUntil([&] { return evaluateInEditor(editor, guides) == "3"; }, 5000));
    window->findChild<QAction*>("actionShow_Indent_Guide")->setChecked(false);
    QVERIFY(waitUntil([&] { return evaluateInEditor(editor, guides) == "0"; }, 5000));

    const QString wrapSymbol =
        "(function () {"
        " var wrapper = document.querySelector('.CodeMirror');"
        " return String(wrapper.classList.contains('nqq-wrap-symbol') &&"
        "  parseFloat(wrapper.style.getPropertyValue('--nqq-line-height')) > 0);"
        "})()";
    window->findChild<QAction*>("actionShow_Wrap_Symbol")->setChecked(true);
    QVERIFY(waitUntil([&] { return evaluateInEditor(editor, wrapSymbol) == "true"; }, 5000));
    window->findChild<QAction*>("actionShow_Wrap_Symbol")->setChecked(false);
    QVERIFY(waitUntil([&] { return evaluateInEditor(editor, wrapSymbol) == "false"; }, 5000));
}

// Ensures the editor measures itself again after the font changed. Before the fix it kept the gutter width and line
// heights it had measured for the old font, so with a larger font the line numbers covered the text. The test window
// is never shown and the page renders no line numbers there, so the test checks the new measurement itself.
void NotepadqqTest::changingFontRefreshesEditor()
{
    constexpr int largeFontSize = 40;
    const auto window = std::make_unique<MainWindow>(QStringList());
    window->setAttribute(Qt::WA_DeleteOnClose, false);
    EditorNS::Editor* editor = window->currentEditor();
    QVERIFY(waitForEditorPage(editor));
    const QString countRefreshes =
        "window.nqqTestRefreshes = 0;"
        " var refresh = editor.refresh.bind(editor);"
        " editor.refresh = function () { window.nqqTestRefreshes++; refresh(); };"
        " 'counting'";
    QCOMPARE(evaluateInEditor(editor, countRefreshes), QString("counting"));

    editor->setFont(QString(), largeFontSize, 0);

    QVERIFY(waitUntil(
        [editor] { return evaluateInEditor(editor, "String(window.nqqTestRefreshes > 0)") == "true"; }, 5000));
}

// Ensures the encoding chosen for "Save as UTF-8" is UTF-8 whenever UTF-8 can represent the text, and UTF-16 with a
// byte order mark only for text that not even UTF-8 can represent, such as an unpaired surrogate.
void NotepadqqTest::unicodeFallbackPrefersUtf8()
{
    const DocEngine::UnicodeEncoding ordinary = DocEngine::unicodeEncodingFor("Preis: 5 € 漢字");
    QCOMPARE(QByteArray(ordinary.codec->name()), QByteArray("UTF-8"));
    QVERIFY(!ordinary.bom);

    const QString unpairedSurrogate = QString("a") + QChar(0xD800) + QString("b");
    const DocEngine::UnicodeEncoding fallback = DocEngine::unicodeEncodingFor(unpairedSurrogate);
    QVERIFY(DocEngine::isUtf16Codec(fallback.codec));
    QVERIFY(fallback.bom);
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

// Directories in the backup directory that hold a window backup, by name.
static QStringList windowBackupsIn(const QString& backupPath)
{
    QStringList backups;
    for (const QString& windowDir : QDir(backupPath).entryList(QStringList("window_*"), QDir::Dirs)) {
        if (QFileInfo::exists(QDir(backupPath).filePath(windowDir + "/window.xml")))
            backups.append(windowDir);
    }
    return backups;
}

// Leaves the backup of a window with unsaved text in the given directory, as the autosave leaves it behind when
// Notepadqq crashes; false if it could not be written.
static bool leaveCrashedWindowBackup(const QString& windowDir, const QString& text)
{
    const auto crashed = std::make_unique<MainWindow>(QStringList());
    crashed->setAttribute(Qt::WA_DeleteOnClose, false);
    auto typing = crashed->currentEditor()->setValue(text);
    if (!waitUntil([&typing] { return typing.isFulfilled(); }, kEditorPageTimeoutMs))
        return false;
    return answerOf(Sessions::saveSession(
                        crashed->getDocEngine(), crashed->topEditorContainer(), windowDir + "/window.xml", windowDir))
        .value_or(false);
}

// Answers the question whether to recover unsaved changes with the given button.
static void answerRecovery(QTimer& timer, QMessageBox::StandardButton answer)
{
    QObject::connect(&timer, &QTimer::timeout, &timer, [answer] {
        auto* box = qobject_cast<QMessageBox*>(QApplication::activeModalWidget());
        if (box != nullptr && box->isVisible() && box->button(answer) != nullptr)
            box->button(answer)->click();
    });
    timer.start(10);
}

// Texts of all documents of a window, once none of them is loading any more; empty if loading did not end in time.
static QStringList documentTextsOf(MainWindow* window)
{
    QList<QPointer<EditorNS::Editor>> editors;
    window->topEditorContainer()->forEachEditor([&editors](int, int, EditorTabWidget*, EditorNS::Editor* editor) {
        editors.append(editor);
        return true;
    });
    const auto loading = [&editors] {
        return std::any_of(editors.begin(), editors.end(), [](const QPointer<EditorNS::Editor>& editor) {
            const EditorNS::Editor* alive = editor.data();
            return alive != nullptr && alive->isLoading;
        });
    };
    if (!waitUntil([&loading] { return !loading(); }, kEditorPageTimeoutMs))
        return {};

    QStringList texts;
    for (const QPointer<EditorNS::Editor>& editor : editors) {
        if (editor)
            texts.append(valueOf(editor));
    }
    return texts;
}

// The windows that were opened since the given list of windows was taken. restoreFromBackup() shows them; they are
// hidden again because Qt Quick 6.4 crashes rendering a visible web view on the offscreen platform.
static QList<MainWindow*> windowsOpenedSince(const QList<MainWindow*>& before)
{
    QList<MainWindow*> opened;
    for (MainWindow* window : MainWindow::instances()) {
        if (!before.contains(window)) {
            window->hide();
            opened.append(window);
        }
    }
    return opened;
}

// Ensures a second crash restores every window once, with its last text. Before the fix the backups a start restored
// from stayed next to the backups of the restored windows, so every further crash doubled the windows and brought
// back old text.
void NotepadqqTest::crashRecoveryRestoresEachWindowOnce()
{
    const QString backupPath = PersistentCache::backupDirPath();
    QDir(backupPath).removeRecursively();
    const QString crashedDir = QDir(backupPath).filePath("window_1");
    QVERIFY(leaveCrashedWindowBackup(crashedDir, "text before the crash"));

    // The first start after the crash restores the window and backs it up under its own name.
    QList<MainWindow*> before = MainWindow::instances();
    QTimer answerer;
    answerRecovery(answerer, QMessageBox::Yes);
    QVERIFY(BackupService::restoreFromBackup());
    QList<MainWindow*> restored = windowsOpenedSince(before);
    const auto closeRestored = qScopeGuard([&restored] { qDeleteAll(restored); });
    QCOMPARE(restored.size(), 1);

    BackupService::enableAutosave(1);
    const auto stopAutosave = qScopeGuard([] {
        BackupService::resume();
        BackupService::disableAutosave();
    });
    // The backup the window came from goes once the window has a complete backup of its own.
    QVERIFY(waitUntil([&] { return !QFileInfo::exists(crashedDir) && windowBackupsIn(backupPath).size() == 1; },
        kEditorPageTimeoutMs));

    // A second crash: the next start finds only the backup of the restored window.
    BackupService::pause();
    before = MainWindow::instances();
    QVERIFY(BackupService::restoreFromBackup());
    const QList<MainWindow*> restoredAgain = windowsOpenedSince(before);
    restored.append(restoredAgain);
    QCOMPARE(restoredAgain.size(), 1);
    const QStringList texts = documentTextsOf(restoredAgain.first());
    QVERIFY2(texts.contains("text before the crash"), qPrintable(texts.join(" | ")));
}

// Ensures the session cache keeps every character of an unsaved document and gives it back its encoding. Before the
// fix the cache was written in the document's encoding, so "€" in an ISO-8859-1 document came back as "?".
void NotepadqqTest::sessionCacheKeepsCharactersOfLegacyEncoding()
{
    const QString text = "Preis: 5 € – Ärger\n";
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString sessionPath = directory.filePath("session.xml");
    const QString cacheDir = directory.filePath("tabCache");
    {
        const auto window = std::make_unique<MainWindow>(QStringList());
        window->setAttribute(Qt::WA_DeleteOnClose, false);
        EditorNS::Editor* editor = window->currentEditor();
        editor->setCodec(QTextCodec::codecForName("ISO-8859-1"));
        auto typing = editor->setValue(text);
        QVERIFY(waitUntil([&typing] { return typing.isFulfilled(); }, kEditorPageTimeoutMs));
        QVERIFY(
            answerOf(Sessions::saveSession(window->getDocEngine(), window->topEditorContainer(), sessionPath, cacheDir))
                .value_or(false));
    }
    const QStringList cacheFiles = cacheFilePathsIn(sessionPath);
    QCOMPARE(cacheFiles.size(), 1);
    QCOMPARE(fileText(cacheFiles.first()), text);

    const auto restored = std::make_unique<MainWindow>(QStringList());
    restored->setAttribute(Qt::WA_DeleteOnClose, false);
    QCOMPARE(Sessions::loadSession(restored->getDocEngine(), restored->topEditorContainer(), sessionPath),
        Sessions::LoadResult::Loaded);
    QVERIFY2(documentTextsOf(restored.get()).contains(text), "the restored document lost characters");
    QByteArray codec;
    restored->topEditorContainer()->forEachEditor([&codec](int, int, EditorTabWidget*, EditorNS::Editor* editor) {
        if (!editor->filePath().isEmpty() || editor->codec() == nullptr)
            return true;
        codec = editor->codec()->name();
        return codec != "UTF-8";
    });
    QCOMPARE(codec, QByteArray("ISO-8859-1"));
}

// Ensures an untitled document keeps its tab name across a restart. Before the fix the session gave every untitled
// tab a new name, so "new 3" came back as "new 2" next to the start-up tab "new 1".
void NotepadqqTest::restoredUntitledTabKeepsItsName()
{
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString sessionPath = directory.filePath("session.xml");
    const QString cacheDir = directory.filePath("tabCache");
    {
        const auto window = std::make_unique<MainWindow>(QStringList());
        window->setAttribute(Qt::WA_DeleteOnClose, false);
        EditorTabWidget* tabWidget = window->topEditorContainer()->currentTabWidget();
        const int tab = window->getDocEngine()->addNewDocument("new 3", true, tabWidget);
        auto typing = tabWidget->editor(tab)->setValue("third document");
        QVERIFY(waitUntil([&typing] { return typing.isFulfilled(); }, kEditorPageTimeoutMs));
        QVERIFY(
            answerOf(Sessions::saveSession(window->getDocEngine(), window->topEditorContainer(), sessionPath, cacheDir))
                .value_or(false));
    }

    const auto restored = std::make_unique<MainWindow>(QStringList());
    restored->setAttribute(Qt::WA_DeleteOnClose, false);
    QCOMPARE(Sessions::loadSession(restored->getDocEngine(), restored->topEditorContainer(), sessionPath),
        Sessions::LoadResult::Loaded);
    QVERIFY(documentTextsOf(restored.get()).contains("third document"));
    QStringList titles;
    restored->topEditorContainer()->forEachEditor(
        [&titles](int, int tab, EditorTabWidget* tabWidget, EditorNS::Editor*) {
            titles.append(tabWidget->tabText(tab));
            return true;
        });
    QVERIFY2(titles.contains("new 3"), qPrintable(titles.join(", ")));
}

// Ensures a restored session loads only the page of its active tab; the others load theirs when first shown. Saving
// the session meanwhile keeps their cursor, bookmarks and spell checking without loading them. Before, every tab of the
// session loaded its page at once, and with about 100 tabs many pages never became ready (#37).
void NotepadqqTest::restoredSessionLoadsBackgroundTabsOnFirstShow()
{
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    QList<QUrl> files;
    for (const QString& name :
        {QStringLiteral("active.txt"), QStringLiteral("second.txt"), QStringLiteral("third.txt")}) {
        QFile file(directory.filePath(name));
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(QString("%1\nline two\nline three\n").arg(name).toUtf8());
        file.close();
        files.append(QUrl::fromLocalFile(file.fileName()));
    }
    const QString sessionPath = directory.filePath("session.xml");
    const QString cacheDir = directory.filePath("tabCache");
    {
        const auto window = std::make_unique<MainWindow>(QStringList());
        window->setAttribute(Qt::WA_DeleteOnClose, false);
        EditorTabWidget* tabWidget = window->topEditorContainer()->currentTabWidget();
        auto loading = window->getDocEngine()->getDocumentLoader().setUrls(files).setTabWidget(tabWidget).execute();
        QVERIFY(waitUntil([&loading] { return loading.isFulfilled(); }, kEditorPageTimeoutMs));
        EditorNS::Editor* third = tabWidget->editor(tabWidget->count() - 1);
        third->setCursorPosition(2, 4);
        third->setBookmarks({0, 2});
        third->setSpellCheck(true, "xx_TEST");
        QCOMPARE(answerOf(third->cursorPositionP()), std::optional<CursorPosition>(CursorPosition(2, 4)));
        QCOMPARE(answerOf(third->bookmarksP()), std::optional<QList<int>>({0, 2}));
        tabWidget->setCurrentIndex(0);
        QVERIFY(
            answerOf(Sessions::saveSession(window->getDocEngine(), window->topEditorContainer(), sessionPath, cacheDir))
                .value_or(false));
    }

    const auto restored = std::make_unique<MainWindow>(QStringList());
    restored->setAttribute(Qt::WA_DeleteOnClose, false);
    QCOMPARE(Sessions::loadSession(restored->getDocEngine(), restored->topEditorContainer(), sessionPath),
        Sessions::LoadResult::Loaded);
    // The window's empty first tab closes once its page has said it is unchanged.
    EditorTabWidget* restoredTabs = restored->topEditorContainer()->currentTabWidget();
    QVERIFY(waitUntil([restoredTabs] { return restoredTabs->count() == 3; }, kEditorPageTimeoutMs));
    QMap<QString, EditorNS::Editor*> editors;
    restored->topEditorContainer()->forEachEditor(
        [&editors](int, int tab, EditorTabWidget* tabWidget, EditorNS::Editor* editor) {
            editors.insert(tabWidget->tabText(tab), editor);
            return true;
        });
    QCOMPARE(editors.keys(), QStringList({"active.txt", "second.txt", "third.txt"}));
    QVERIFY(waitUntil(
        [&editors] { return std::none_of(editors.begin(), editors.end(), [](auto* e) { return e->isLoading; }); },
        kEditorPageTimeoutMs));
    QVERIFY(!editors["active.txt"]->isPageDeferred());
    QVERIFY(editors["second.txt"]->isPageDeferred());
    QVERIFY(editors["third.txt"]->isPageDeferred());

    // Saving asks every tab for its state; the background tabs answer without loading their page.
    QVERIFY(answerOf(Sessions::saveSession(restored->getDocEngine(),
                         restored->topEditorContainer(),
                         directory.filePath("again.xml"),
                         directory.filePath("againCache")))
            .value_or(false));
    QVERIFY(editors["third.txt"]->isPageDeferred());
    QCOMPARE(answerOf(editors["third.txt"]->cursorPositionP()), std::optional<CursorPosition>(CursorPosition(2, 4)));
    QCOMPARE(answerOf(editors["third.txt"]->bookmarksP()), std::optional<QList<int>>({0, 2}));
    QVERIFY(editors["third.txt"]->isSpellCheckEnabled());
    QCOMPARE(editors["third.txt"]->spellCheckLanguage(), QString("xx_TEST"));
    QVERIFY(!editors["second.txt"]->isSpellCheckEnabled());

    // Showing the tab loads its page, which gets the text and the cursor the session had.
    QShowEvent show;
    QCoreApplication::sendEvent(editors["third.txt"], &show);
    QVERIFY(!editors["third.txt"]->isPageDeferred());
    QVERIFY(waitForEditorPage(editors["third.txt"]));
    QVERIFY(waitUntil(
        [&editors] {
            return evaluateInEditor(editors["third.txt"], "editor.getValue()") == "third.txt\nline two\nline three\n";
        },
        kEditorPageTimeoutMs));
    QCOMPARE(evaluateInEditor(editors["third.txt"], "editor.getCursor().line + ',' + editor.getCursor().ch"),
        QString("2,4"));
    QCOMPARE(evaluateInEditor(editors["third.txt"], "bookmarkedLines().join(',')"), QString("0,2"));
    QVERIFY(editors["second.txt"]->isPageDeferred());
}

/** Short enough for a test, and far below the 10 seconds an editor page has to answer. */
static constexpr std::chrono::milliseconds kTestSaveTimeLimit{1000};

/** Longest the guard may take with that limit; an unanswered request alone takes 10 seconds. */
static constexpr qint64 kTestQuitDeadlineMs = 5000;

// Ensures SIGTERM ends Notepadqq within the save time limit even if an editor page does not answer. Before, it
// waited for the page, up to 2 minutes for one that never became ready, and systemd killed it after 90 seconds.
void NotepadqqTest::shutdownQuitsWhenAPageDoesNotAnswer()
{
    NqqSettings::getInstance().General.setRememberTabsOnExit(true);
    const auto window = std::make_unique<MainWindow>(QStringList());
    window->setAttribute(Qt::WA_DeleteOnClose, false);
    QCOMPARE(MainWindow::instances().size(), 1);
    EditorNS::Editor* editor = window->currentEditor();
    QVERIFY(waitForEditorPage(editor));
    // A page without the editor answers nothing.
    editor->findChild<QWebEngineView*>()->setUrl(QUrl("about:blank"));

    bool quit = false;
    ShutdownGuard guard([&quit] { quit = true; }, kTestSaveTimeLimit);
    QElapsedTimer elapsed;
    elapsed.start();
    QCOMPARE(::raise(SIGTERM), 0);
    QVERIFY(waitUntil([&quit] { return quit; }, kEditorPageTimeoutMs));
    QVERIFY2(elapsed.elapsed() < kTestQuitDeadlineMs, qPrintable(QString::number(elapsed.elapsed())));
}

// Ensures answering "No" to the recovery question discards the backups. Before the fix they stayed, and the next
// crash brought the declined text back together with the new one.
void NotepadqqTest::decliningCrashRecoveryDiscardsBackups()
{
    const QString backupPath = PersistentCache::backupDirPath();
    QDir(backupPath).removeRecursively();
    QVERIFY(leaveCrashedWindowBackup(QDir(backupPath).filePath("window_1"), "declined text"));

    const QList<MainWindow*> before = MainWindow::instances();
    QTimer answerer;
    answerRecovery(answerer, QMessageBox::No);

    QVERIFY(!BackupService::restoreFromBackup());
    QVERIFY(windowsOpenedSince(before).isEmpty());
    QVERIFY(!QDir(backupPath).exists());
}

// Ensures a backup that cannot be loaded neither replaces the saved session nor gets lost. Before the fix the recovery
// counted as done as soon as a backup directory existed: an empty window opened instead of the saved session, and its
// next save deleted the session's cached tabs, while the unreadable backup went at the next proper shutdown.
void NotepadqqTest::unreadableBackupIsKeptNotRestored()
{
    const QString backupPath = PersistentCache::backupDirPath();
    QDir(backupPath).removeRecursively();
    // A window that crashed while its backup was written: the cached text is there, window.xml is not.
    const QString brokenDir = QDir(backupPath).filePath("window_1");
    QVERIFY(QDir().mkpath(brokenDir));
    QFile cached(brokenDir + "/new 1.txt");
    QVERIFY(cached.open(QIODevice::WriteOnly));
    cached.write("text in a broken backup");
    cached.close();
    const QDir configDir = QFileInfo(backupPath).dir();
    const auto removeKept = qScopeGuard([&configDir] {
        for (const QString& kept : configDir.entryList(QStringList("unreadableBackup-*"), QDir::Dirs))
            QDir(configDir.filePath(kept)).removeRecursively();
    });

    // Answers the recovery question with "Yes" and acknowledges the warning that follows.
    QStringList boxTexts;
    QTimer answerer;
    connect(&answerer, &QTimer::timeout, this, [&boxTexts] {
        auto* box = qobject_cast<QMessageBox*>(QApplication::activeModalWidget());
        if (box == nullptr || !box->isVisible())
            return;
        boxTexts.append(box->text());
        QAbstractButton* button =
            box->button(QMessageBox::Yes) ? box->button(QMessageBox::Yes) : box->button(QMessageBox::Ok);
        if (button != nullptr)
            button->click();
    });
    answerer.start(10);
    const QList<MainWindow*> before = MainWindow::instances();

    QVERIFY(!BackupService::restoreFromBackup());

    const QList<MainWindow*> opened = windowsOpenedSince(before);
    qDeleteAll(opened);
    QVERIFY(opened.isEmpty());
    QCOMPARE(boxTexts.size(), 2);
    QVERIFY(!QFileInfo::exists(brokenDir));
    const QStringList kept = configDir.entryList(QStringList("unreadableBackup-*"), QDir::Dirs);
    QCOMPARE(kept.size(), 1);
    QCOMPARE(fileText(configDir.filePath(kept.first() + "/window_1/new 1.txt")), QString("text in a broken backup"));
}

// Ensures a SIGTERM, as systemd sends it on logout and shutdown, saves the session of the only window before Notepadqq
// quits. Before the fix the process just ended, and only an older autosave backup was left.
void NotepadqqTest::terminationSignalSavesSession()
{
    QFile::remove(PersistentCache::cacheSessionPath());
    QDir(PersistentCache::cacheDirPath()).removeRecursively();
    NqqSettings::getInstance().General.setRememberTabsOnExit(true);
    {
        const auto window = std::make_unique<MainWindow>(QStringList());
        window->setAttribute(Qt::WA_DeleteOnClose, false);
        QCOMPARE(MainWindow::instances().size(), 1);
        auto typing = window->currentEditor()->setValue("text at logout");
        QVERIFY(waitUntil([&typing] { return typing.isFulfilled(); }, kEditorPageTimeoutMs));

        bool quit = false;
        ShutdownGuard guard([&quit] { quit = true; });
        QCOMPARE(::raise(SIGTERM), 0);
        QVERIFY(waitUntil([&quit] { return quit; }, kEditorPageTimeoutMs));
    }

    const QStringList cacheFiles = cacheFilePathsIn(PersistentCache::cacheSessionPath());
    QCOMPARE(cacheFiles.size(), 1);
    QCOMPARE(fileText(cacheFiles.first()), QString("text at logout"));
}

// Ensures a SIGTERM with several windows backs up every one of them and keeps the backups for the next start, which
// then offers to recover them. A session holds one window only.
void NotepadqqTest::terminationSignalBacksUpEveryWindow()
{
    const QString backupPath = PersistentCache::backupDirPath();
    QDir(backupPath).removeRecursively();
    const auto first = std::make_unique<MainWindow>(QStringList());
    first->setAttribute(Qt::WA_DeleteOnClose, false);
    const auto second = std::make_unique<MainWindow>(QStringList());
    second->setAttribute(Qt::WA_DeleteOnClose, false);
    auto typingFirst = first->currentEditor()->setValue("first window");
    auto typingSecond = second->currentEditor()->setValue("second window");
    QVERIFY(waitUntil([&] { return typingFirst.isFulfilled() && typingSecond.isFulfilled(); }, kEditorPageTimeoutMs));

    bool quit = false;
    ShutdownGuard guard([&quit] { quit = true; });
    QCOMPARE(::raise(SIGTERM), 0);
    QVERIFY(waitUntil([&quit] { return quit; }, kEditorPageTimeoutMs));

    QCOMPARE(windowBackupsIn(backupPath).size(), 2);
    QVERIFY(BackupService::isKeptForRecovery());
    BackupService::clearBackupData();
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

// Finds a tool button of the search dock by its text; nullptr if the dock has none.
static QToolButton* searchDockButton(QDockWidget* dockWidget, const QString& text)
{
    for (QToolButton* button : dockWidget->findChildren<QToolButton*>()) {
        if (button->text() == text)
            return button;
    }
    return nullptr;
}

// Ensures "Replace Selected" in the search dock replaces the matches in an open document. The dock replaces once the
// editor page has handed over the text, instead of reading it with a blocking call.
void NotepadqqTest::replacingInOpenDocumentsReplacesMatches()
{
    const auto window = std::make_unique<MainWindow>(QStringList());
    window->setAttribute(Qt::WA_DeleteOnClose, false);
    EditorNS::Editor* editor = window->currentEditor();
    QVERIFY(settled(editor->setValue("needle one\nneedle two\n")));

    auto* dock = window->findChild<AdvancedSearchDock*>();
    QVERIFY(dock != nullptr);
    QDockWidget* dockWidget = dock->getDockWidget();
    SearchConfig config;
    config.searchString = "needle";
    config.searchScope = SearchConfig::ScopeCurrentDocument;
    config.targetWindow = window.get();
    dock->startSearch(config);

    // The dock shows the result tree of the new search; it is filled once the editor page has answered.
    QTRY_VERIFY_WITH_TIMEOUT(qobject_cast<QTreeWidget*>(dockWidget->widget()) != nullptr &&
                                 qobject_cast<QTreeWidget*>(dockWidget->widget())->topLevelItemCount() > 0,
        kEditorPageTimeoutMs);

    QToolButton* replaceOptions = searchDockButton(dockWidget, "Replace Options");
    QVERIFY(replaceOptions != nullptr);
    replaceOptions->setChecked(true);
    QComboBox* replaceText = findReplaceTextField(dockWidget);
    QVERIFY(replaceText != nullptr);
    replaceText->setCurrentText("pin");
    QToolButton* replaceSelected = searchDockButton(dockWidget, "Replace Selected");
    QVERIFY(replaceSelected != nullptr);

    // Every message box is accepted and recorded: the confirmation is expected, and a warning about documents that
    // were not modified makes the test fail instead of blocking it. The texts are recorded, not the titles, which
    // macOS does not show and Qt reports as empty there.
    QStringList boxTexts;
    QTimer acceptBoxes;
    connect(&acceptBoxes, &QTimer::timeout, this, [&boxTexts] {
        if (auto* box = qobject_cast<QMessageBox*>(QApplication::activeModalWidget())) {
            boxTexts.append(box->text());
            box->button(QMessageBox::Ok)->click();
        }
    });
    acceptBoxes.start(10);
    replaceSelected->click();

    QTRY_COMPARE_WITH_TIMEOUT(valueOf(editor), QString("pin one\npin two\n"), kEditorPageTimeoutMs);
    acceptBoxes.stop();
    QCOMPARE(boxTexts, QStringList({"This will replace 2 selected matches with \"pin\". Continue?"}));
}

// Writes an extension for the Node.js runtime into the directory. Its main script is never read: the fake runtime of
// installFakeNodeRuntime() stands in for Node.js.
static bool writeNodeExtension(const QTemporaryDir& directory)
{
    QFile manifest(directory.filePath("nqq-manifest.json"));
    if (!manifest.open(QIODevice::WriteOnly))
        return false;
    return manifest.write(R"({"name":"test extension","runtime":"nodejs","main":"index.js"})") > 0;
}

// Writes a shell script that stands in for Node.js and makes it the configured runtime. Like Node.js 18 and later, it
// rejects --harmony-proxies with exit code 9; otherwise it runs the commands in @p body.
static bool installFakeNodeRuntime(const QTemporaryDir& directory, const QByteArray& body)
{
    const QString path = directory.filePath("fake-node");
    QFile script(path);
    if (!script.open(QIODevice::WriteOnly))
        return false;
    script.write(
        "#!/bin/sh\n"
        "for arg in \"$@\"; do\n"
        "  if [ \"$arg\" = \"--harmony-proxies\" ]; then\n"
        "    echo 'node: bad option: --harmony-proxies' >&2\n"
        "    exit 9\n"
        "  fi\n"
        "done\n" +
        body);
    script.close();
    script.setPermissions(QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
    NqqSettings::getInstance().Extensions.setRuntimeNodeJS(path);
    return true;
}

// Ensures an extension starts with the Node.js versions distributions ship today. Before the fix every extension was
// started with --harmony-proxies, which Node.js 18 and later reject with exit code 9, so no extension ever ran.
void NotepadqqTest::extensionStartsWithCurrentNodeOptions()
{
    QTemporaryDir runtimeDirectory;
    QTemporaryDir extensionDirectory;
    QVERIFY(runtimeDirectory.isValid() && extensionDirectory.isValid());
    const auto resetRuntime = qScopeGuard([] { NqqSettings::getInstance().Extensions.setRuntimeNodeJS(QString()); });
    QVERIFY(writeNodeExtension(extensionDirectory));
    // The runtime notes which script it was asked to run, then keeps running, as an extension does.
    QVERIFY(installFakeNodeRuntime(runtimeDirectory, "echo \"$1\" > started\nexec sleep 60\n"));

    const auto extension = std::make_unique<Extensions::Extension>(extensionDirectory.path(), "test-socket");

    const QString started = extensionDirectory.filePath("started");
    QTRY_VERIFY_WITH_TIMEOUT(QFile::exists(started), 10000);
    QFile startedFile(started);
    QVERIFY(startedFile.open(QIODevice::ReadOnly));
    QCOMPARE(startedFile.readAll().trimmed(), QByteArray("index.js"));
}

// Ensures an extension whose runtime exits is reported. Before the fix only a runtime that failed to start or crashed
// was reported, so the exit code 9 of the rejected option went unnoticed.
void NotepadqqTest::extensionReportsRuntimeThatExits()
{
    QTemporaryDir runtimeDirectory;
    QTemporaryDir extensionDirectory;
    QVERIFY(runtimeDirectory.isValid() && extensionDirectory.isValid());
    const auto resetRuntime = qScopeGuard([] { NqqSettings::getInstance().Extensions.setRuntimeNodeJS(QString()); });
    QVERIFY(writeNodeExtension(extensionDirectory));
    QVERIFY(installFakeNodeRuntime(runtimeDirectory, "exit 3\n"));

    QTest::ignoreMessage(QtWarningMsg, "Failed to load test extension: the runtime exited with code 3");
    const auto extension = std::make_unique<Extensions::Extension>(extensionDirectory.path(), "test-socket");
    auto* process = extension->findChild<QProcess*>();
    QVERIFY(process != nullptr);

    // QProcess emits finished() right after it enters NotRunning, so the warning has been written by then.
    QTRY_COMPARE_WITH_TIMEOUT(process->state(), QProcess::NotRunning, 10000);
}

// Writes a stand-in for pkexec into the directory: the tests must never reach the real one, which would ask for a
// password on the desktop. @p body runs with the command line pkexec got.
static QString writeFakePkexec(const QTemporaryDir& directory, const QByteArray& body)
{
    const QString path = directory.filePath("pkexec");
    QFile script(path);
    if (!script.open(QIODevice::WriteOnly))
        return QString();
    script.write("#!/bin/sh\n" + body);
    script.close();
    script.setPermissions(QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
    return path;
}

// The body of a pkexec stand-in that succeeds: it records its arguments, takes a second like a password dialog would,
// makes the target writable as root could write it, names the calling user like pkexec does, and runs the command.
static QByteArray copyingPkexecBody(const QTemporaryDir& directory)
{
    return "printf '%s\\n' \"$@\" > '" + directory.filePath("arguments").toUtf8() +
           "'\n"
           "sleep 1\n"
           "for target; do :; done\n"
           "chmod u+w \"$target\"\n"
           "export PKEXEC_UID=\"$(id -u)\"\n"
           "exec \"$@\"\n";
}

// Answers the message boxes of a save: the first one with "Retry as Root", every further one with "Abort". Their texts
// are recorded, so a test can check that no further box came up.
static void answerWriteErrors(QTimer& timer, QStringList& texts)
{
    QObject::connect(&timer, &QTimer::timeout, &timer, [&texts] {
        auto* box = qobject_cast<QMessageBox*>(QApplication::activeModalWidget());
        if (box == nullptr || !box->isVisible())
            return;
        texts.append(box->text());
        const QString answer = texts.size() == 1 ? "Retry as Root" : "Abort";
        for (QAbstractButton* button : box->buttons()) {
            if (button->text() == answer) {
                button->click();
                return;
            }
        }
        box->reject();
    });
    timer.start(10);
}

// A read-only file opened in a window, with new text typed into it, ready to be saved as root.
struct ProtectedDocument {
    std::unique_ptr<MainWindow> window;
    EditorNS::Editor* editor = nullptr;
    QUrl url;
};

// Opens a read-only file, types new text and puts a pkexec stand-in first in PATH. @p pkexecBody is its script.
static ProtectedDocument openProtectedDocument(
    const QTemporaryDir& directory, const QTemporaryDir& binDirectory, const QByteArray& pkexecBody)
{
    ProtectedDocument document;
    const QString pkexec = writeFakePkexec(binDirectory, pkexecBody);
    qputenv("PATH", binDirectory.path().toLocal8Bit() + ':' + qgetenv("PATH"));
    if (pkexec.isEmpty() || QStandardPaths::findExecutable("pkexec") != pkexec)
        return document;

    document.url = writeTextFile(directory, "protected.txt", "old text\n");
    if (document.url.isEmpty() || !QFile::setPermissions(document.url.toLocalFile(), QFile::ReadOwner))
        return document;

    document.window = std::make_unique<MainWindow>(QStringList());
    document.window->setAttribute(Qt::WA_DeleteOnClose, false);
    document.editor = openFile(document.window.get(), document.url);
    if (document.editor == nullptr)
        return document;
    auto typing = document.editor->setValue("new text\n");
    if (!waitUntil([&typing] { return !typing.isPending(); }, kEditorPageTimeoutMs) || !typing.isFulfilled())
        document.editor = nullptr;
    return document;
}

// Starts saving a document of its window, as File > Save does for a file that already has a name.
static QtPromise::QPromise<int> saveDocumentOf(const ProtectedDocument& document)
{
    EditorTabWidget* tabWidget = document.window->topEditorContainer()->currentTabWidget();
    return document.window->getDocEngine()->saveDocument(tabWidget, tabWidget->indexOf(document.editor));
}

// Ensures saving as root runs pkexec without blocking the window, through the helper of Notepadqq's own polkit action.
// Before the fix the GUI thread waited for pkexec with waitForFinished(-1), so the window froze while the password
// dialog was open, and pkexec ran a bare cp.
void NotepadqqTest::savingAsRootDoesNotBlockTheWindow()
{
#if !defined(Q_OS_UNIX) || defined(Q_OS_MACOS)
    QSKIP("Notepadqq uses pkexec only on Unix systems other than macOS");
#else
    QTemporaryDir directory;
    QTemporaryDir binDirectory;
    QVERIFY(directory.isValid() && binDirectory.isValid());
    const QByteArray path = qgetenv("PATH");
    const auto restorePath = qScopeGuard([&path] { qputenv("PATH", path); });
    const ProtectedDocument document = openProtectedDocument(directory, binDirectory, copyingPkexecBody(binDirectory));
    QVERIFY(document.editor != nullptr);

    QStringList boxes;
    QTimer answerer;
    answerWriteErrors(answerer, boxes);
    // A timer ticking every 50 ms shows whether the event loop kept running while pkexec took its second.
    QElapsedTimer clock;
    qint64 lastTick = 0;
    qint64 longestGap = 0;
    QTimer ticker;
    connect(&ticker, &QTimer::timeout, this, [&] {
        longestGap = std::max(longestGap, clock.elapsed() - lastTick);
        lastTick = clock.elapsed();
    });
    clock.start();
    ticker.start(50);

    const std::optional<int> result = answerOf(saveDocumentOf(document));
    ticker.stop();

    QCOMPARE(result.value_or(-1), static_cast<int>(DocEngine::saveFileResult_Saved));
    QCOMPARE(fileText(document.url.toLocalFile()), QString("new text\n"));
    QCOMPARE(boxes.size(), 1);
    QVERIFY2(longestGap < 700, qPrintable(QString("The event loop stood still for %1 ms").arg(longestGap)));

    // pkexec got: notepadqq-save-as-root <prepared file> <target>
    const QStringList arguments = fileText(binDirectory.filePath("arguments")).split('\n', Qt::SkipEmptyParts);
    QCOMPARE(arguments.size(), 3);
    QVERIFY(arguments.at(0).endsWith("/notepadqq-save-as-root"));
    QCOMPARE(arguments.at(2), QFileInfo(document.url.toLocalFile()).canonicalFilePath());
    QTRY_VERIFY_WITH_TIMEOUT(isCleanOf(document.editor), kEditorPageTimeoutMs);
#endif
}

// Ensures dismissing the authentication dialog cancels the save quietly. pkexec exits with 126 then; before the fix
// that counted as a failed write, and the error dialog came up again.
void NotepadqqTest::dismissingRootAuthenticationCancelsSave()
{
#if !defined(Q_OS_UNIX) || defined(Q_OS_MACOS)
    QSKIP("Notepadqq uses pkexec only on Unix systems other than macOS");
#else
    QTemporaryDir directory;
    QTemporaryDir binDirectory;
    QVERIFY(directory.isValid() && binDirectory.isValid());
    const QByteArray path = qgetenv("PATH");
    const auto restorePath = qScopeGuard([&path] { qputenv("PATH", path); });
    const ProtectedDocument document = openProtectedDocument(directory, binDirectory, "exit 126\n");
    QVERIFY(document.editor != nullptr);

    QStringList boxes;
    QTimer answerer;
    answerWriteErrors(answerer, boxes);

    const std::optional<int> result = answerOf(saveDocumentOf(document));

    QCOMPARE(result.value_or(-1), static_cast<int>(DocEngine::saveFileResult_Canceled));
    QCOMPARE(boxes.size(), 1);
    QCOMPARE(fileText(document.url.toLocalFile()), QString("old text\n"));
    QVERIFY(!isCleanOf(document.editor));
#endif
}

// Ensures text typed while the password dialog is open keeps the document dirty. Saving as root no longer blocks the
// window, so the user can type meanwhile; that text is not in the file and must not be marked as saved.
void NotepadqqTest::editingWhileSavingAsRootKeepsDocumentDirty()
{
#if !defined(Q_OS_UNIX) || defined(Q_OS_MACOS)
    QSKIP("Notepadqq uses pkexec only on Unix systems other than macOS");
#else
    QTemporaryDir directory;
    QTemporaryDir binDirectory;
    QVERIFY(directory.isValid() && binDirectory.isValid());
    const QByteArray path = qgetenv("PATH");
    const auto restorePath = qScopeGuard([&path] { qputenv("PATH", path); });
    const ProtectedDocument document = openProtectedDocument(directory, binDirectory, copyingPkexecBody(binDirectory));
    QVERIFY(document.editor != nullptr);

    QStringList boxes;
    QTimer answerer;
    answerWriteErrors(answerer, boxes);
    // Types as soon as pkexec runs, i.e. while the password dialog would be open; pkexec writes its arguments first.
    QPointer<EditorNS::Editor> editor = document.editor;
    const QString pkexecStarted = binDirectory.filePath("arguments");
    QTimer typist;
    connect(&typist, &QTimer::timeout, this, [&typist, editor, pkexecStarted] {
        if (!QFile::exists(pkexecStarted))
            return;
        typist.stop();
        if (editor)
            editor->setValue("newer text\n");
    });
    typist.start(20);

    const std::optional<int> result = answerOf(saveDocumentOf(document));

    QCOMPARE(result.value_or(-1), static_cast<int>(DocEngine::saveFileResult_Saved));
    QCOMPARE(fileText(document.url.toLocalFile()), QString("new text\n"));
    // The page answers in order: once this generation arrives, the check after saving has been answered as well.
    QVERIFY(answerOf(document.editor->getHistoryGeneration()).has_value());
    QVERIFY(!isCleanOf(document.editor));
    QCOMPARE(valueOf(document.editor), QString("newer text\n"));
#endif
}

// Ensures content shown in the editor page cannot replace the page. Before the fix a link, for example one in rendered
// math, loaded any address into the editor's web view, and that page stayed connected to Notepadqq through the web
// channel, so it could read and answer the editor's requests.
void NotepadqqTest::editorPageDoesNotFollowLinks()
{
    const auto window = std::make_unique<MainWindow>(QStringList());
    window->setAttribute(Qt::WA_DeleteOnClose, false);
    EditorNS::Editor* editor = window->currentEditor();
    QVERIFY(waitForEditorPage(editor));
    auto* view = editor->findChild<QWebEngineView*>();
    QVERIFY(view != nullptr);
    const QUrl editorPage = view->url();

    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    QFile otherPage(directory.filePath("other.html"));
    QVERIFY(otherPage.open(QIODevice::WriteOnly));
    otherPage.write("<html><body>Not the editor</body></html>");
    otherPage.close();
    QSignalSpy urlChanges(view, &QWebEngineView::urlChanged);

    // Clicks a link the way a user clicks one in rendered math.
    const QString click =
        "var link = document.createElement('a'); link.href = '%1'; document.body.appendChild(link);"
        " link.click(); 'clicked'";
    QCOMPARE(
        evaluateInEditor(editor, click.arg(QUrl::fromLocalFile(otherPage.fileName()).toString())), QString("clicked"));

    // A navigation that goes ahead changes the address within milliseconds. Qt reports loadStarted even for a
    // navigation that is refused afterwards, so only the address tells.
    QVERIFY(!waitUntil([&urlChanges] { return !urlChanges.isEmpty(); }, 2000));
    QCOMPARE(view->url(), editorPage);
    QVERIFY(waitForEditorPage(editor));
}

// Ensures the editor page is not refused its own address when that address contains "..". On macOS, and on Linux for
// an installed build, the page lives below "<program dir>/../…"; Chromium navigates to the resolved path, and before
// the fix the comparison refused it, so the editor stayed empty.
void NotepadqqTest::editorPageAcceptsItsResolvedAddress()
{
    EditorNS::EditorPage page(QUrl("file:///usr/bin/../share/notepadqq/editor/index.html?themeName=default"), nullptr);

    QVERIFY(page.acceptNavigationRequest(QUrl("file:///usr/share/notepadqq/editor/index.html?themeName=default"),
        QWebEnginePage::NavigationTypeTyped,
        true));
    QVERIFY(!page.acceptNavigationRequest(
        QUrl("file:///usr/share/notepadqq/other.html"), QWebEnginePage::NavigationTypeLinkClicked, true));
}

// Ensures rendered math cannot carry script links. File content in comments is rendered with MathJax, and \href
// took any address before the fix, including javascript: ones that run in the editor page when clicked.
void NotepadqqTest::mathRenderingDropsScriptLinks()
{
    // MathJax loads its extensions and fonts the first time math is rendered.
    constexpr int mathTimeoutMs = 60000;
    const auto window = std::make_unique<MainWindow>(QStringList());
    window->setAttribute(Qt::WA_DeleteOnClose, false);
    EditorNS::Editor* editor = window->currentEditor();
    QVERIFY(waitForEditorPage(editor));
    editor->setLanguage("c");
    auto typing =
        editor->setValue("// $\\href{javascript:void(0)}{unsafe}$ and $\\href{https://example.org/}{safe}$\n");
    QVERIFY(waitUntil([&typing] { return typing.isFulfilled(); }, kEditorPageTimeoutMs));

    editor->setMathEnabled(true);

    // The safe link proves that the formulas were rendered; only then does the missing unsafe one mean anything.
    const QString links =
        "Array.prototype.map.call(document.querySelectorAll('a[href]'),"
        " function (link) { return link.getAttribute('href'); }).join(' ')";
    QString rendered;
    QVERIFY(waitUntil(
        [&] {
            rendered = evaluateInEditor(editor, links);
            return rendered.contains("https://example.org/");
        },
        mathTimeoutMs));
    QVERIFY2(!rendered.contains("javascript:"), qPrintable(rendered));
}

// Ensures math is rendered in Markdown text only, not in code: a fenced block in a language, an indented block or
// inline code. Since Markdown highlights fenced code in its own language (#66), text such as "$SAVE" && cp "$VOLUME"
// in a Bash block was taken for a formula, and MathJax showed "Misplaced &".
void NotepadqqTest::mathSkipsMarkdownCode()
{
    // MathJax loads its extensions and fonts the first time math is rendered.
    constexpr int mathTimeoutMs = 60000;
    const auto window = std::make_unique<MainWindow>(QStringList());
    window->setAttribute(Qt::WA_DeleteOnClose, false);
    EditorNS::Editor* editor = window->currentEditor();
    QVERIFY(waitForEditorPage(editor));
    editor->setLanguage("markdown");
    auto typing = editor->setValue(
        "Text $x^2$ here.\n"
        "```bash\n"
        "mkdir \"$SAVE\" && cp -a \"$VOLUME/x\" \"$SAVE\"\n"
        "```\n"
        "\n"
        "    echo $HOME && echo $PATH\n"
        "\n"
        "Run `echo $A && echo $B` now.\n");
    QVERIFY(waitUntil([&typing] { return typing.isFulfilled(); }, kEditorPageTimeoutMs));

    editor->setMathEnabled(true);

    // Lines that carry a math mark of the renderer; the formula on line 0 proves that rendering ran.
    const QString mathLines =
        "editor.getAllMarks().filter(function (mark) { return mark.xMathState !== undefined; })"
        ".map(function (mark) { return mark.find().from.line; }).join(',')";
    QString lines;
    QVERIFY(waitUntil(
        [&] {
            lines = evaluateInEditor(editor, mathLines);
            return lines.split(',').contains("0");
        },
        mathTimeoutMs));
    QCOMPARE(lines, QString("0"));
}

// Ensures a tab whose editor page cannot be loaded says so and can reload the page. Before, the tab stayed empty and
// did not react, without any message.
void NotepadqqTest::failedEditorPageShowsBannerUntilReloaded()
{
    // A fresh editor page can take long to load (QtWebEngine 6.4, sanitizers).
    constexpr int pageTimeoutMs = 120000;
    const auto window = std::make_unique<MainWindow>(QStringList());
    window->setAttribute(Qt::WA_DeleteOnClose, false);
    EditorNS::Editor* editor = window->currentEditor();
    QVERIFY(waitForEditorPage(editor));
    auto* watch = editor->findChild<EditorNS::EditorPageWatch*>();
    QVERIFY(watch != nullptr);

    // Reports a page that could not be loaded, as in a broken installation. Pointing the view at a missing file no
    // longer works for this: the editor page refuses to navigate anywhere else, and only on Linux does Qt then report
    // a failed load.
    watch->pageLoaded(false);
    QVERIFY(editor->findChild<QWidget*>("editorpagefailed") != nullptr);

    QPushButton* reload = nullptr;
    for (QPushButton* button : editor->findChild<QWidget*>("editorpagefailed")->findChildren<QPushButton*>()) {
        if (button->text() == "Reload")
            reload = button;
    }
    QVERIFY(reload != nullptr);
    reload->click();

    // The editor page loads again and reports that it is ready, which removes the banner.
    QTRY_VERIFY_WITH_TIMEOUT(editor->findChild<QWidget*>("editorpagefailed") == nullptr, pageTimeoutMs);
}

// Ensures a crashed editor renderer is reported, and "Reload" gives the tab the file's text from disk again. Before the
// fix the tab just stayed blank without notice. The test reports the crash with Qt's own signal instead of crashing a
// renderer: a real crash would leave a crash report on the machine.
void NotepadqqTest::crashedRendererReloadsFileFromDisk()
{
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QUrl url = writeTextFile(directory, "on-disk.txt", "text on disk\n");
    QVERIFY(!url.isEmpty());
    const auto window = std::make_unique<MainWindow>(QStringList());
    window->setAttribute(Qt::WA_DeleteOnClose, false);
    EditorTabWidget* tabWidget = window->topEditorContainer()->currentTabWidget();
    const auto loads =
        window->getDocEngine()->getDocumentLoader().setUrl(url).setTabWidget(tabWidget).executeInBackground();
    QCOMPARE(loads.size(), 1);
    auto loaded = loads.first().second;
    QVERIFY(waitUntil([&loaded] { return loaded.isFulfilled(); }, kEditorPageTimeoutMs));
    EditorNS::Editor* editor = loads.first().first;
    auto typing = editor->setValue("unsaved change\n");
    QVERIFY(waitUntil([&typing] { return typing.isFulfilled(); }, kEditorPageTimeoutMs));
    auto* view = editor->findChild<QWebEngineView*>();
    QVERIFY(view != nullptr);

    emit view->page()->renderProcessTerminated(QWebEnginePage::CrashedTerminationStatus, 1);

    QWidget* banner = editor->findChild<QWidget*>("editorcrashed");
    QVERIFY(banner != nullptr);
    QPushButton* reload = nullptr;
    for (QPushButton* button : banner->findChildren<QPushButton*>()) {
        if (button->text() == "Reload")
            reload = button;
    }
    QVERIFY(reload != nullptr);
    reload->click();

    QVERIFY(waitUntil([editor] { return valueOf(editor) == "text on disk\n"; }, kEditorPageTimeoutMs));
    QVERIFY(editor->findChild<QWidget*>("editorcrashed") == nullptr);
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

void NotepadqqTest::installDialogRejectsBrokenManifest_data()
{
    QTest::addColumn<QByteArray>("readManifest");
    QTest::addColumn<QString>("reason");

    QTest::newRow("unreadable package") << QByteArray("exit 1") << "could not be read";
    QTest::newRow("invalid JSON") << QByteArray("echo 'this is not json'") << "is not valid JSON";
    QTest::newRow("no JSON object") << QByteArray("echo '[1, 2]'") << "is not a JSON object";
    QTest::newRow("no unique name") << QByteArray("echo '{\"name\":\"Fake\",\"runtime\":\"nodejs\"}'")
                                    << "has no \"name\" or no \"unique_name\"";
}

// Ensures the install dialog says why an extension package cannot be installed and does not offer to install it.
// Before the fix a manifest that could not be read or parsed only reached the log, and the dialog showed empty fields
// with "Install" still enabled.
void NotepadqqTest::installDialogRejectsBrokenManifest()
{
    QFETCH(QByteArray, readManifest);
    QFETCH(QString, reason);
    // The manifest is read by a Node.js script that runs in the extension tools directory.
    if (!QDir(Notepadqq::extensionToolsPath()).exists())
        QSKIP("The extension tools are not built");

    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString fakeNode = directory.filePath("fake-node");
    QFile script(fakeNode);
    QVERIFY(script.open(QIODevice::WriteOnly));
    script.write("#!/bin/sh\ncase \"$1\" in\nreadmanifest.js) " + readManifest + " ;;\nesac\n");
    script.close();
    QVERIFY(script.setPermissions(QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner));
    NqqSettings& settings = NqqSettings::getInstance();
    settings.Extensions.setRuntimeNodeJS(fakeNode);
    const auto resetRuntime = qScopeGuard([&settings] { settings.Extensions.setRuntimeNodeJS(QString()); });

    Extensions::InstallExtension dialog(directory.filePath("extension.nqqext"));

    QVERIFY(!dialog.findChild<QPushButton*>("btnInstall")->isEnabled());
    QCOMPARE(dialog.findChild<QLabel*>("lblName")->text(), QString("This extension cannot be installed."));
    QVERIFY2(dialog.findChild<QLabel*>("lblDescription")->text().contains(reason),
        qPrintable(dialog.findChild<QLabel*>("lblDescription")->text()));
}

// Finds the button with the given text in a banner; nullptr if there is none.
static QPushButton* bannerButton(QWidget* banner, const QString& text)
{
    for (QPushButton* button : banner->findChildren<QPushButton*>()) {
        if (button->text() == text)
            return button;
    }
    return nullptr;
}

// Ensures problems with extensions are shown: a window opened after an extension failed shows a banner, and the
// extensions page of the preferences lists the problem. Before, the failure only reached the log.
void NotepadqqTest::extensionProblemsShowBannerAndList()
{
    Extensions::ExtensionProblems& problems = Extensions::ExtensionProblems::instance();
    problems.clear();
    const auto forget = qScopeGuard([&problems] { problems.clear(); });
    problems.report("Fake extension", "unable to read nqq-manifest.json");

    const auto window = std::make_unique<MainWindow>(QStringList());
    window->setAttribute(Qt::WA_DeleteOnClose, false);
    QWidget* banner = window->currentEditor()->findChild<QWidget*>("extensionproblems");
    QVERIFY(banner != nullptr);

    frmPreferences preferences(window->topEditorContainer(), window.get());
    preferences.selectExtensionsPage();
    auto* list = preferences.findChild<QListWidget*>("listExtensionProblems");
    QVERIFY(list != nullptr);
    QVERIFY(!preferences.findChild<QGroupBox*>("groupExtensionProblems")->isHidden());
    QCOMPARE(list->count(), 1);
    QCOMPARE(list->item(0)->text(), QString("Fake extension: unable to read nqq-manifest.json"));

    QPushButton* ignore = bannerButton(banner, "Ignore");
    QVERIFY(ignore != nullptr);
    ignore->click();
    QTRY_VERIFY(window->currentEditor()->findChild<QWidget*>("extensionproblems") == nullptr);
}

// Ensures a problem that comes in while a window is open, e.g. a runtime that crashes later, shows the banner too.
void NotepadqqTest::extensionProblemReportedLaterShowsBanner()
{
    Extensions::ExtensionProblems& problems = Extensions::ExtensionProblems::instance();
    problems.clear();
    const auto forget = qScopeGuard([&problems] { problems.clear(); });
    const auto window = std::make_unique<MainWindow>(QStringList());
    window->setAttribute(Qt::WA_DeleteOnClose, false);
    QVERIFY(window->currentEditor()->findChild<QWidget*>("extensionproblems") == nullptr);

    problems.report("Fake extension", "Its runtime crashed.");

    QVERIFY(window->currentEditor()->findChild<QWidget*>("extensionproblems") != nullptr);
}

void NotepadqqTest::runtimeCheckReportsUnusableNode_data()
{
    QTest::addColumn<QByteArray>("answer");
    QTest::addColumn<QString>("reason");

    QTest::newRow("too old") << QByteArray("echo v16.20.2") << "Version 16 is too old";
    QTest::newRow("does not run") << QByteArray("exit 1") << "It does not run";
}

// Ensures the runtime check reports a Node.js that is too old or does not run. The preferences named versions from
// 2013 as supported, and nothing told the user when the runtime could not work.
void NotepadqqTest::runtimeCheckReportsUnusableNode()
{
    QFETCH(QByteArray, answer);
    QFETCH(QString, reason);
    Extensions::ExtensionProblems& problems = Extensions::ExtensionProblems::instance();
    problems.clear();
    const auto forget = qScopeGuard([&problems] { problems.clear(); });

    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString fakeNode = directory.filePath("fake-node");
    QFile script(fakeNode);
    QVERIFY(script.open(QIODevice::WriteOnly));
    script.write("#!/bin/sh\n" + answer + "\n");
    script.close();
    QVERIFY(script.setPermissions(QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner));
    NqqSettings& settings = NqqSettings::getInstance();
    settings.Extensions.setRuntimeNodeJS(fakeNode);
    const auto resetRuntime = qScopeGuard([&settings] { settings.Extensions.setRuntimeNodeJS(QString()); });

    Extensions::ExtensionsLoader::checkRuntimeVersion();

    QTRY_COMPARE(problems.problems().size(), 1);
    QCOMPARE(problems.problems().first().subject, QString("Node.js"));
    QVERIFY2(problems.problems().first().reason.startsWith(reason), qPrintable(problems.problems().first().reason));
}

// Ensures Notepadqq hands the helper the real path. The helper refuses symbolic links, so a document opened through a
// linked directory could otherwise not be saved as root: neither an existing file nor a new one.
void NotepadqqTest::rootCopyCommandResolvesLinksForHelper()
{
#if !defined(NQQ_SAVE_AS_ROOT_HELPER)
    QSKIP("The helper exists only on Unix systems other than macOS");
#else
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString base = QFileInfo(directory.path()).canonicalFilePath();
    const QString real = base + "/real";
    QVERIFY(QDir().mkdir(real));
    QFile existingFile(real + "/existing");
    QVERIFY(existingFile.open(QIODevice::WriteOnly));
    existingFile.close();
    const QString linked = base + "/linked";
    QVERIFY(QFile::link(real, linked));
    const QString helper = QStringLiteral(NQQ_SAVE_AS_ROOT_HELPER);

    const QStringList existing = DocEngine::rootCopyCommand("/source", linked + "/existing");
    const QStringList missing = DocEngine::rootCopyCommand("/source", linked + "/missing");

    QCOMPARE(existing, QStringList({helper, "/source", real + "/existing"}));
    QCOMPARE(missing, QStringList({helper, "/source", real + "/missing"}));
#endif
}

// Restores the file dialog settings whatever the test does with them.
class FileDialogSettingsGuard {
public:
    FileDialogSettingsGuard()
        : m_native(NqqSettings::getInstance().General.getUseNativeFilePicker())
        , m_hidden(NqqSettings::getInstance().General.getShowHiddenFiles())
    {
    }
    ~FileDialogSettingsGuard()
    {
        NqqSettings::getInstance().General.setUseNativeFilePicker(m_native);
        NqqSettings::getInstance().General.setShowHiddenFiles(m_hidden);
    }

private:
    const bool m_native;
    const bool m_hidden;
};

// The dialog filter must gain QDir::Hidden only when the user asked for hidden files.
void NotepadqqTest::hiddenFilesSettingDrivesDialogFilter()
{
    FileDialogSettingsGuard guard;
    NqqSettings::getInstance().General.setUseNativeFilePicker(false);

    NqqSettings::getInstance().General.setShowHiddenFiles(false);
    QFileDialog withoutHidden;
    NqqFileDialog::applySettings(withoutHidden);
    QVERIFY(!withoutHidden.filter().testFlag(QDir::Hidden));

    NqqSettings::getInstance().General.setShowHiddenFiles(true);
    QFileDialog withHidden;
    NqqFileDialog::applySettings(withHidden);
    QVERIFY(withHidden.filter().testFlag(QDir::Hidden));
}

// A native dialog ignores QDir::Hidden, so asking for hidden files has to force Qt's own dialog.
void NotepadqqTest::showingHiddenFilesGivesUpTheNativeDialog()
{
    FileDialogSettingsGuard guard;
    NqqSettings::getInstance().General.setUseNativeFilePicker(true);

    NqqSettings::getInstance().General.setShowHiddenFiles(false);
    QFileDialog nativeDialog;
    NqqFileDialog::applySettings(nativeDialog);
    QVERIFY(!nativeDialog.testOption(QFileDialog::DontUseNativeDialog));

    NqqSettings::getInstance().General.setShowHiddenFiles(true);
    QFileDialog forcedQtDialog;
    NqqFileDialog::applySettings(forcedQtDialog);
    QVERIFY(forcedQtDialog.testOption(QFileDialog::DontUseNativeDialog));
    QVERIFY(forcedQtDialog.filter().testFlag(QDir::Hidden));
}

// "Open Folder" enumerates the directory itself: dot files must follow the same setting.
void NotepadqqTest::entryFiltersRevealDotFiles()
{
    FileDialogSettingsGuard guard;

    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    for (const QString& name : {QStringLiteral("visible.txt"), QStringLiteral(".hidden.txt")}) {
        QFile file(QDir(directory.path()).filePath(name));
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.close();
    }

    NqqSettings::getInstance().General.setShowHiddenFiles(false);
    QCOMPARE(QDir(directory.path()).entryList(QStringList(), NqqFileDialog::entryFilters(QDir::Files)),
        QStringList({"visible.txt"}));

    NqqSettings::getInstance().General.setShowHiddenFiles(true);
    QCOMPARE(QDir(directory.path()).entryList(QStringList(), NqqFileDialog::entryFilters(QDir::Files)),
        QStringList({".hidden.txt", "visible.txt"}));
}

// QFileDialog::setFilter() only reaches the file system model once the widgets exist, so assert
// on the model that actually populates the list rather than on the dialog options.
void NotepadqqTest::forcedQtDialogActuallyListsHiddenEntries()
{
    FileDialogSettingsGuard guard;
    NqqSettings::getInstance().General.setUseNativeFilePicker(true);
    NqqSettings::getInstance().General.setShowHiddenFiles(true);

    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    QFile hidden(QDir(directory.path()).filePath(".hidden.txt"));
    QVERIFY(hidden.open(QIODevice::WriteOnly));
    hidden.close();

    QFileDialog dialog;
    dialog.setAcceptMode(QFileDialog::AcceptOpen);
    dialog.setFileMode(QFileDialog::ExistingFiles);
    dialog.setDirectory(directory.path());
    NqqFileDialog::applySettings(dialog);

    // Builds the widget hierarchy without ever putting the dialog on screen.
    dialog.setAttribute(Qt::WA_DontShowOnScreen);
    dialog.show();

    auto* model = dialog.findChild<QFileSystemModel*>();
    QVERIFY(model);
    QVERIFY(model->filter().testFlag(QDir::Hidden));

    const QModelIndex root = model->index(directory.path());
    QTRY_COMPARE(model->rowCount(root), 1);
    QCOMPARE(model->index(0, 0, root).data(Qt::DisplayRole).toString(), QStringLiteral(".hidden.txt"));

    dialog.hide();
}

// Ensures hidden files are off unless the user turns them on: showing them gives up the desktop's own file dialog.
void NotepadqqTest::hiddenFilesAreOffByDefault()
{
    FileDialogSettingsGuard guard;
    NqqSettings::getInstance().General.setUseNativeFilePicker(true);

    QVERIFY(!NqqSettings::getInstance().General.resetShowHiddenFiles());
    QFileDialog dialog;
    NqqFileDialog::applySettings(dialog);
    QVERIFY(!dialog.testOption(QFileDialog::DontUseNativeDialog));
}

QTEST_MAIN(NotepadqqTest)

#include "tst_notepadqqtest.moc"

// Ensures macros record what is done in the editor and play it back the same way: keys that move the cursor or
// select, typed text, and a menu command triggered meanwhile, in order, so that the command runs on the selection
// the keys made. A command the page triggered for a key already recorded is not recorded twice. The macro runs once
// and until the end of the file, and can be saved, renamed and deleted; a shortcut in use is refused. Before, the
// macro actions were hidden and did nothing (notepadqq/notepadqq#101).
void NotepadqqTest::macrosRecordAndPlayBack()
{
    const auto window = std::make_unique<MainWindow>(QStringList());
    window->setAttribute(Qt::WA_DeleteOnClose, false);
    auto* macros = window->findChild<MacroController*>();
    QVERIFY(macros);
    EditorNS::Editor* editor = window->currentEditor();
    QVERIFY(waitForEditorPage(editor));
    const auto reset = [editor] {
        auto typing = editor->setValue("alpha\nbeta\ngamma");
        editor->setCursorPosition(0, 0);
        return waitUntil([&typing] { return typing.isFulfilled(); }, kEditorPageTimeoutMs) &&
               answerOf(editor->cursorPositionP()) == std::optional<CursorPosition>(CursorPosition(0, 0));
    };
    QVERIFY(reset());
    auto* upperCase = window->findChild<QAction*>("actionUPPERCASE");
    QVERIFY(upperCase);

    // Recording: End, "!", Shift+Home, UPPERCASE, End, Down, as the editor page reports keys and the menu triggers.
    // End leaves the selection first: in CodeMirror, Down on a selection only collapses it.
    window->findChild<QAction*>("action_Start_Recording")->trigger();
    QVERIFY(macros->isRecording());
    emit editor->keyPressedInPage(Qt::Key_End, Qt::NoModifier, QString());
    emit editor->keyPressedInPage(Qt::Key_Exclam, Qt::ShiftModifier, "!");
    emit editor->keyPressedInPage(Qt::Key_Shift, Qt::ShiftModifier, QString());
    emit editor->keyPressedInPage(Qt::Key_Home, Qt::ShiftModifier, QString());
    upperCase->trigger();
    // As if the page had handed a key back: that key is recorded, so the action must not be.
    upperCase->setProperty(EditorUiController::kTriggeredByPageProperty, true);
    upperCase->trigger();
    upperCase->setProperty(EditorUiController::kTriggeredByPageProperty, false);
    emit editor->keyPressedInPage(Qt::Key_End, Qt::NoModifier, QString());
    emit editor->keyPressedInPage(Qt::Key_Down, Qt::NoModifier, QString());
    window->findChild<QAction*>("action_Start_Recording")->trigger();
    QVERIFY(!macros->isRecording());

    const QList<MacroStep> expectedSteps = {*MacroStep::fromKey(Qt::Key_End, Qt::NoModifier, QString()),
        MacroStep::fromText("!"),
        *MacroStep::fromKey(Qt::Key_Home, Qt::ShiftModifier, QString()),
        MacroStep::fromCommand("actionUPPERCASE"),
        *MacroStep::fromKey(Qt::Key_End, Qt::NoModifier, QString()),
        *MacroStep::fromKey(Qt::Key_Down, Qt::NoModifier, QString())};
    QCOMPARE(macros->recordedMacro().steps, expectedSteps);

    // Playback runs on a fresh text: the command upper-cases the selection the keys made, then the cursor moves on.
    QVERIFY(reset());
    window->findChild<QAction*>("action_Playback")->trigger();
    QVERIFY(waitUntil([editor] { return valueOf(editor) == "ALPHA!\nbeta\ngamma"; }, kEditorPageTimeoutMs));
    QVERIFY(
        waitUntil([editor] { return answerOf(editor->cursorPositionP()).value_or(CursorPosition(-1, 0)).first == 1; },
            kEditorPageTimeoutMs));

    // Until the end of the file: one run per line, and the last line only once.
    QVERIFY(reset());
    QCOMPARE(answerOf(macros->playUntilEndOfFile(macros->recordedMacro())), std::optional<int>(3));
    QCOMPARE(valueOf(editor), QString("ALPHA!\nBETA!\nGAMMA!"));

    // Saving, with a shortcut in use refused; renaming; deleting.
    Macro shout = macros->recordedMacro();
    shout.name = "Shout";
    shout.shortcut = upperCase->shortcut();
    QVERIFY(!upperCase->shortcut().isEmpty());
    QVERIFY(!macros->saveMacro(shout).isEmpty());
    shout.shortcut = QKeySequence("Ctrl+Alt+Shift+F12");
    QCOMPARE(macros->saveMacro(shout), QString());
    QCOMPARE(macros->savedMacros().size(), 1);
    QCOMPARE(macros->savedMacros().first().steps, expectedSteps);
    const auto menuEntries = [&window] {
        QStringList names;
        for (QAction* action : window->findChild<QMenu*>("menu_Macro")->actions()) {
            if (action->property(MacroController::kSavedMacroProperty).toBool())
                names.append(action->text() + "|" + action->shortcut().toString(QKeySequence::PortableText));
        }
        return names;
    };
    QCOMPARE(menuEntries(), QStringList({"Shout|Ctrl+Alt+Shift+F12"}));
    QVERIFY(!window->getActions().contains(window->findChild<QMenu*>("menu_Macro")->actions().last()));

    Macro renamed;
    renamed.name = "Yell";
    QCOMPARE(macros->updateMacro("Shout", renamed), QString());
    QCOMPARE(menuEntries(), QStringList({"Yell|"}));
    macros->removeMacro("Yell");
    QCOMPARE(menuEntries(), QStringList());
    QVERIFY(macros->savedMacros().isEmpty());
}

void NotepadqqTest::lineOperationsJoinAndMoveLines_data()
{
    QTest::addColumn<QString>("text");
    QTest::addColumn<QList<int>>("selection");
    QTest::addColumn<QString>("action");
    QTest::addColumn<QString>("expected");
    QTest::addColumn<QString>("selections");

    QTest::newRow("join selection") << "a\n  b  \nc\nd" << QList<int>({0, 0, 2, 1}) << "actionJoin_Lines"
                                    << "a b c\nd" << "0:5-0:5";
    QTest::newRow("join keeps indentation") << "  first\n second" << QList<int>({0, 2, 0, 2}) << "actionJoin_Lines"
                                            << "  first second" << "0:14-0:14";
    QTest::newRow("join drops empty lines") << "x\n\n  \ny" << QList<int>({0, 0, 3, 1}) << "actionJoin_Lines" << "x y"
                                            << "0:3-0:3";
    QTest::newRow("join on the last line") << "a\nb" << QList<int>({1, 0, 1, 0}) << "actionJoin_Lines" << "a\nb"
                                           << "1:0-1:0";
    QTest::newRow("move block down") << "1\n2\n3\n4" << QList<int>({0, 0, 1, 1}) << "actionMove_Line_Down"
                                     << "3\n1\n2\n4" << "1:0-2:1";
    QTest::newRow("move block up") << "1\n2\n3\n4" << QList<int>({2, 0, 3, 1}) << "actionMove_Line_Up"
                                   << "1\n3\n4\n2" << "1:0-2:1";
    QTest::newRow("move up at the top") << "1\n2\n3" << QList<int>({0, 0, 1, 1}) << "actionMove_Line_Up" << "1\n2\n3"
                                        << "0:0-1:1";
    // The line the selection ends at the start of stays.
    QTest::newRow("selection to a line start") << "1\n2\n3" << QList<int>({0, 0, 1, 0}) << "actionMove_Line_Down"
                                               << "2\n1\n3" << "1:0-2:0";
}

// Ensures Join Lines and Move Line Up/Down work on whole selected lines, as in Notepad++: joining keeps the first
// line's indentation, puts one space where lines meet and drops empty lines; moving takes every line the selection
// covers, but not a line it ends at the start of, and the selection moves along. Before, Join Lines did not exist
// (notepadqq/notepadqq#1110) and moving took only the cursor's line (notepadqq/notepadqq#1021).
void NotepadqqTest::lineOperationsJoinAndMoveLines()
{
#ifdef NQQ_USE_MONACO
    QSKIP("The Monaco page uses Monaco's own commands for these");
#endif
    QFETCH(QString, text);
    QFETCH(QList<int>, selection);
    QFETCH(QString, action);
    QFETCH(QString, expected);
    QFETCH(QString, selections);

    const auto window = std::make_unique<MainWindow>(QStringList());
    window->setAttribute(Qt::WA_DeleteOnClose, false);
    EditorNS::Editor* editor = window->currentEditor();
    QVERIFY(waitForEditorPage(editor));
    QVERIFY(settled(editor->setValue(text)));
    editor->setSelection(selection[0], selection[1], selection[2], selection[3]);

    auto* menuAction = window->findChild<QAction*>(action);
    QVERIFY(menuAction);
    menuAction->trigger();
    const QString describeSelections =
        "editor.listSelections().map(function (range) {"
        " var from = range.from(), to = range.to();"
        " return from.line + ':' + from.ch + '-' + to.line + ':' + to.ch; }).join(';')";
    QString actual;
    QVERIFY2(waitUntil(
                 [&] {
                     actual = valueOf(editor) + "|" + evaluateInEditor(editor, describeSelections);
                     return actual == expected + "|" + selections;
                 },
                 kEditorPageTimeoutMs),
        qPrintable(actual));
}

// Ensures Scroll Line Down and Up move the view by one line each and leave the cursor where it is, as Ctrl+Down and
// Ctrl+Up do in Notepad++ (notepadqq/notepadqq#946, notepadqq/notepadqq#444).
void NotepadqqTest::scrollLineKeepsTheCursor()
{
    const auto window = std::make_unique<MainWindow>(QStringList());
    window->setAttribute(Qt::WA_DeleteOnClose, false);
    EditorNS::Editor* editor = window->currentEditor();
    QVERIFY(waitForEditorPage(editor));
    QStringList lines;
    for (int line = 0; line < 200; ++line)
        lines.append(QString("line %1").arg(line));
    QVERIFY(settled(editor->setValue(lines.join('\n'))));
    editor->setCursorPosition(0, 2);
    editor->setScrollPosition(0, 0);
#ifndef NQQ_USE_MONACO
    // A hidden test window has no size on some systems (Fedora 45): CodeMirror then has no viewport to scroll.
    if (evaluateInEditor(editor, "String(editor.getScrollInfo().clientHeight)").toInt() <= 0)
        QSKIP("The hidden test window has no size here, so the editor cannot scroll");
#endif

#ifdef NQQ_USE_MONACO
    const double lineHeight =
        evaluateInEditor(editor, "String(editor.getOption(monaco.editor.EditorOption.lineHeight))").toDouble();
#else
    const double lineHeight = evaluateInEditor(editor, "String(editor.defaultTextHeight())").toDouble();
#endif
    QVERIFY(lineHeight > 0);
    const auto scrollTop = [editor] { return answerOf(editor->scrollPositionP()).value_or(qMakePair(0, -1)).second; };
    QVERIFY(waitUntil([&] { return scrollTop() == 0; }, kEditorPageTimeoutMs));

    // Three lines down and one up: two lines in all. The line height can be fractional, and the browser keeps the
    // scroll position in whole pixels: up to one pixel per step is lost.
    for (int i = 0; i < 3; ++i)
        window->findChild<QAction*>("actionScroll_Line_Down")->trigger();
    window->findChild<QAction*>("actionScroll_Line_Up")->trigger();
    int scrolled = 0;
    QVERIFY2(waitUntil(
                 [&] {
                     scrolled = scrollTop();
                     return qAbs(scrolled - 2 * lineHeight) <= 4;
                 },
                 kEditorPageTimeoutMs),
        qPrintable(QString("%1 vs %2").arg(scrolled).arg(lineHeight)));
    QCOMPARE(answerOf(editor->cursorPositionP()), std::optional<CursorPosition>(CursorPosition(0, 2)));
}
