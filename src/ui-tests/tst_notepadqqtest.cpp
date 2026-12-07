#include "include/EditorNS/editor.h"
#include "include/Extensions/installextension.h"
#include "include/editoruicontroller.h"
#include "include/mainwindow.h"
#include "include/notepadqq.h"
#include "include/nqqsettings.h"

#include <QCloseEvent>
#include <QDir>
#include <QFile>
#include <QLabel>
#include <QPointer>
#include <QPushButton>
#include <QScopeGuard>
#include <QSettings>
#include <QString>
#include <QTemporaryDir>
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
    void installDialogRejectsBrokenManifest_data();
    void installDialogRejectsBrokenManifest();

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

QTEST_MAIN(NotepadqqTest)

#include "tst_notepadqqtest.moc"
