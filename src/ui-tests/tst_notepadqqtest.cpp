#include "include/EditorNS/editor.h"
#include "include/editoruicontroller.h"
#include "include/mainwindow.h"
#include "include/notepadqq.h"
#include "include/nqqrun.h"

#include <QCloseEvent>
#include <QPointer>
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
    void runCommandKeepsEachPlaceholderValueInOneArgument_data();
    void runCommandKeepsEachPlaceholderValueInOneArgument();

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

QTEST_MAIN(NotepadqqTest)

#include "tst_notepadqqtest.moc"
