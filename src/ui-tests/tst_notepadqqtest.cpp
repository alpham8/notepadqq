#include "include/EditorNS/editor.h"
#include "include/editoruicontroller.h"
#include "include/keygrabber.h"
#include "include/mainwindow.h"
#include "include/notepadqq.h"

#include <QCloseEvent>
#include <QMenu>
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
    void keyGrabberReportsFirstConflictInMenuOrder();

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

QTEST_MAIN(NotepadqqTest)

#include "tst_notepadqqtest.moc"
