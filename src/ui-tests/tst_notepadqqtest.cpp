#include "include/EditorNS/editor.h"
#include "include/Sessions/sessions.h"
#include "include/editoruicontroller.h"
#include "include/mainwindow.h"
#include "include/notepadqq.h"

#include <QCloseEvent>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QPointer>
#include <QSettings>
#include <QString>
#include <QTemporaryDir>
#include <QXmlStreamReader>
#include <QtTest>

#include <memory>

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
    void sessionSaveFailureKeepsPreviousSession();
    void sessionSaveKeepsOnlyCurrentCacheFiles();
    void sessionSaveKeepsSessionFileInsideCacheDirectory();
    void sessionRestoresUnsavedTextFromCache();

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
    QCloseEvent closeEvent;
    QCoreApplication::sendEvent(window, &closeEvent);
    QVERIFY(closeEvent.isAccepted());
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

// Gives the current tab of the window unsaved content, as typed by the user.
static void setUnsavedText(MainWindow* window, const QString& text)
{
    EditorNS::Editor* editor = window->currentEditor();
    editor->setValue(text);
    editor->markDirty();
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
    QVERIFY(Sessions::saveSession(window->getDocEngine(), window->topEditorContainer(), sessionPath, cachePath));
    const QStringList firstCacheFiles = cacheFilePathsIn(sessionPath);
    QCOMPARE(firstCacheFiles.size(), 1);

    // A read-only session file makes the second save fail at its very last step.
    QVERIFY(QFile::setPermissions(sessionPath, QFile::ReadOwner));
    if (QFileInfo(sessionPath).isWritable()) {
        QFile::setPermissions(sessionPath, QFile::ReadOwner | QFile::WriteOwner);
        QSKIP("File permissions are not enforced for this user (root?)");
    }

    setUnsavedText(window.get(), "second unsaved text");
    const bool secondSaveSucceeded =
        Sessions::saveSession(window->getDocEngine(), window->topEditorContainer(), sessionPath, cachePath);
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
    QVERIFY(Sessions::saveSession(window->getDocEngine(), window->topEditorContainer(), sessionPath, cachePath));
    setUnsavedText(window.get(), "second unsaved text");
    QVERIFY(Sessions::saveSession(window->getDocEngine(), window->topEditorContainer(), sessionPath, cachePath));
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
    QVERIFY(Sessions::saveSession(window->getDocEngine(), window->topEditorContainer(), sessionPath, cachePath));
    setUnsavedText(window.get(), "second unsaved text");
    QVERIFY(Sessions::saveSession(window->getDocEngine(), window->topEditorContainer(), sessionPath, cachePath));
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
        found = editor->value() == text;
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
    QVERIFY(Sessions::saveSession(window->getDocEngine(), window->topEditorContainer(), sessionPath, cachePath));
    window.reset();

    const auto restored = std::make_unique<MainWindow>(QStringList());
    restored->setAttribute(Qt::WA_DeleteOnClose, false);
    Sessions::loadSession(restored->getDocEngine(), restored->topEditorContainer(), sessionPath);

    // Session tabs load in the background, so wait until the cached text shows up.
    QTRY_VERIFY_WITH_TIMEOUT(windowShowsText(restored.get(), "restored unsaved text"), 10000);
}

QTEST_MAIN(NotepadqqTest)

#include "tst_notepadqqtest.moc"
