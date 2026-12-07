#include "include/EditorNS/editor.h"
#include "include/Extensions/extensionproblems.h"
#include "include/Extensions/extensionsloader.h"
#include "include/editoruicontroller.h"
#include "include/frmpreferences.h"
#include "include/mainwindow.h"
#include "include/notepadqq.h"
#include "include/nqqsettings.h"

#include <QCloseEvent>
#include <QFile>
#include <QGroupBox>
#include <QListWidget>
#include <QPointer>
#include <QPushButton>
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
    void extensionProblemsShowBannerAndList();
    void extensionProblemReportedLaterShowsBanner();
    void runtimeCheckReportsUnusableNode_data();
    void runtimeCheckReportsUnusableNode();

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

QTEST_MAIN(NotepadqqTest)

#include "tst_notepadqqtest.moc"
