#include "include/EditorNS/editor.h"
#include "include/editoruicontroller.h"
#include "include/mainwindow.h"
#include "include/notepadqq.h"

#include <QCloseEvent>
#include <QPointer>
#include <QSettings>
#include <QString>
#include <QTemporaryDir>
#include <QWebEnginePage>
#include <QWebEngineView>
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
    void editorFontKeepsNamesWithQuotes_data();
    void editorFontKeepsNamesWithQuotes();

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

// Runs JavaScript in the editor page and returns the result as a string, or a null string if it did not answer
// in time. The result lives in shared state, so a late answer cannot write to a finished test.
static QString evaluateInEditor(EditorNS::Editor* editor, const QString& script)
{
    auto* view = editor->findChild<QWebEngineView*>();
    if (view == nullptr)
        return QString();

    auto result = std::make_shared<std::pair<bool, QString>>(false, QString());
    view->page()->runJavaScript(script, [result](const QVariant& value) { *result = {true, value.toString()}; });
    if (!QTest::qWaitFor([&result] { return result->first; }, 5000))
        return QString();
    return result->second;
}

// Waits until the editor page has created its editor. The page reports J_EVT_READY in the same step, so a
// request sent afterwards is not held back. A request sent earlier waits for that report, but is dropped after
// the ten seconds request timeout, which a fresh editor page can exceed while loading under the sanitizers
// (about 40 seconds with QtWebEngine 6.4 and AddressSanitizer).
static bool waitForEditorPage(EditorNS::Editor* editor)
{
    const QString script = "String(document.querySelector('.CodeMirror, .monaco-editor') !== null)";
    return QTest::qWaitFor([editor, &script] { return evaluateInEditor(editor, script) == "true"; }, 120000);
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

QTEST_MAIN(NotepadqqTest)

#include "tst_notepadqqtest.moc"
