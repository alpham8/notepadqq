#include "include/EditorNS/editor.h"
#include "include/Extensions/installextension.h"
#include "include/editoruicontroller.h"
#include "include/mainwindow.h"
#include "include/notepadqq.h"
#include "include/nqqsettings.h"

#include <QApplication>
#include <QCloseEvent>
#include <QDir>
#include <QFile>
#include <QMessageBox>
#include <QPointer>
#include <QPushButton>
#include <QSettings>
#include <QString>
#include <QTemporaryDir>
#include <QTimer>
#include <QtTest>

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
    void installDialogReportsInstallerThatCannotStart();
    void installDialogReportsCrashedInstaller();
    void installDialogAcceptsSuccessfulInstall();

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

QTEST_MAIN(NotepadqqTest)

#include "tst_notepadqqtest.moc"
