#include "include/EditorNS/editor.h"
#include "include/Extensions/extension.h"
#include "include/editoruicontroller.h"
#include "include/mainwindow.h"
#include "include/notepadqq.h"
#include "include/nqqsettings.h"

#include <QCloseEvent>
#include <QFile>
#include <QPointer>
#include <QProcess>
#include <QScopeGuard>
#include <QSettings>
#include <QString>
#include <QTemporaryDir>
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
    void extensionStartsWithCurrentNodeOptions();
    void extensionReportsRuntimeThatExits();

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

QTEST_MAIN(NotepadqqTest)

#include "tst_notepadqqtest.moc"
