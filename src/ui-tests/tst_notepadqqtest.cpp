#include "include/EditorNS/editor.h"
#include "include/docengine.h"
#include "include/editoruicontroller.h"
#include "include/mainwindow.h"
#include "include/notepadqq.h"

#include <QCloseEvent>
#include <QFile>
#include <QFileInfo>
#include <QPointer>
#include <QSettings>
#include <QString>
#include <QTemporaryDir>
#include <QtTest>

#include <memory>

#ifdef Q_OS_UNIX
#include <sys/resource.h>

#include <csignal>
#endif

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
    void writeFromStringReportsFullDisk();
    void writeKeepsOriginalWhenWritingFails();
    void writeKeepsSymlinkAndPermissions();
    void writeFallsBackToDirectWriteInReadOnlyDirectory();
    void saveKeepsWatchingTheReplacedFile();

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

// Ensures that a save which fails half way leaves the previous file content intact. A file size limit makes
// every write beyond 4 KiB fail, like a disk that fills up during the save. Before the fix the file was
// truncated first and then written in place, so it ended up holding only the first 4 KiB of the new text.
void NotepadqqTest::writeKeepsOriginalWhenWritingFails()
{
#ifndef Q_OS_UNIX
    QSKIP("Needs RLIMIT_FSIZE");
#else
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString path = directory.filePath("document.txt");
    const QByteArray original("original content\n");
    QVERIFY(createFileWithBytes(path, original));

    // unique_ptr also deletes the window when a QVERIFY returns early; a leaked window crashes Qt at exit.
    auto window = std::make_unique<MainWindow>(QStringList());
    window->setAttribute(Qt::WA_DeleteOnClose, false);
    window->currentEditor()->setValue(QString(64 * 1024, QLatin1Char('x')));

    // Exceeding the limit raises SIGXFSZ, which would end the test process; ignored, write() fails with EFBIG.
    rlimit previousLimit{};
    QCOMPARE(getrlimit(RLIMIT_FSIZE, &previousLimit), 0);
    const auto previousHandler = std::signal(SIGXFSZ, SIG_IGN);
    rlimit smallLimit = previousLimit;
    smallLimit.rlim_cur = 4096;
    QCOMPARE(setrlimit(RLIMIT_FSIZE, &smallLimit), 0);

    const bool written = window->getDocEngine()->write(QUrl::fromLocalFile(path), window->currentEditor());

    setrlimit(RLIMIT_FSIZE, &previousLimit);
    std::signal(SIGXFSZ, previousHandler);
    window.reset();

    QVERIFY(!written);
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
    window->currentEditor()->setValue("new content");
    const bool written = window->getDocEngine()->write(QUrl::fromLocalFile(link), window->currentEditor());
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
    window->currentEditor()->setValue("new content");
    const bool written = window->getDocEngine()->write(QUrl::fromLocalFile(path), window->currentEditor());
    window.reset();
    QFile::setPermissions(subdirectory, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);

    QVERIFY(written);
    QCOMPARE(readBytes(path), QByteArray("new content"));
}

// Ensures that saving, which now replaces the file with a new one, neither reports the own save as an external
// change nor stops noticing real external changes afterwards.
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
    editor->setValue("first");
    QCOMPARE(docEngine->saveDocument(tabWidget, tab, QUrl::fromLocalFile(path)), DocEngine::saveFileResult_Saved);
    editor->setValue("second");
    QCOMPARE(docEngine->saveDocument(tabWidget, tab), DocEngine::saveFileResult_Saved);
    QCOMPARE(readBytes(path), QByteArray("second"));

    QTest::qWait(500);
    QVERIFY2(!editor->fileOnDiskChanged(), "the own save must not count as an external change");

    QVERIFY(createFileWithBytes(path, "changed by another program"));
    QTRY_VERIFY_WITH_TIMEOUT(editor->fileOnDiskChanged(), 5000);
}

QTEST_MAIN(NotepadqqTest)

#include "tst_notepadqqtest.moc"
