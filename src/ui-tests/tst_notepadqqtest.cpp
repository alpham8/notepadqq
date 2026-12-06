#include "include/EditorNS/editor.h"
#include "include/editoruicontroller.h"
#include "include/mainwindow.h"
#include "include/notepadqq.h"

#include <QCloseEvent>
#include <QPointer>
#include <QScopeGuard>
#include <QSettings>
#include <QString>
#include <QTemporaryDir>
#include <QWheelEvent>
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
    void ctrlWheelZoomsInFineSteps_data();
    void ctrlWheelZoomsInFineSteps();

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

QTEST_MAIN(NotepadqqTest)

#include "tst_notepadqqtest.moc"
