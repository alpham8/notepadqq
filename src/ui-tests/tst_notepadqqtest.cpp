#include "include/EditorNS/editor.h"
#include "include/docengine.h"
#include "include/editoruicontroller.h"
#include "include/mainwindow.h"
#include "include/notepadqq.h"

#include <QBuffer>
#include <QCloseEvent>
#include <QPointer>
#include <QSettings>
#include <QString>
#include <QTemporaryDir>
#include <QTextCodec>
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
    void writeFromStringWritesUtf8BomOnRequest_data();
    void writeFromStringWritesUtf8BomOnRequest();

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
    // unique_ptr also deletes the window when a QVERIFY returns early; a leaked window crashes Qt at exit.
    const auto window = std::make_unique<MainWindow>(QStringList());
    window->setAttribute(Qt::WA_DeleteOnClose, false);

    QPointer<EditorUiController> controller = editorUiController(window.get());
    QVERIFY(controller);
    EditorNS::Editor* editor = window->currentEditor();
    EditorTabWidget* tabWidget = window->topEditorContainer()->currentTabWidget();
    const int tab = tabWidget->currentIndex();
    QCloseEvent closeEvent;
    QCoreApplication::sendEvent(window.get(), &closeEvent);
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
}

// Ensures direct deletion tears down the controller before MainWindow's QObject destruction phase.
void NotepadqqTest::directWindowDeletionDestroysEditorUiControllerFirst()
{
    auto window = std::make_unique<MainWindow>(QStringList());
    EditorUiController* controller = editorUiController(window.get());
    QVERIFY(controller);

    QStringList destructionOrder;
    connect(controller, &QObject::destroyed, this, [&destructionOrder] { destructionOrder.append("controller"); });
    connect(window.get(), &QObject::destroyed, this, [&destructionOrder] { destructionOrder.append("window"); });

    window.reset();

    QCOMPARE(destructionOrder, QStringList({"controller", "window"}));
}

void NotepadqqTest::writeFromStringWritesUtf8BomOnRequest_data()
{
    QTest::addColumn<QByteArray>("codecName");
    QTest::addColumn<bool>("bom");
    QTest::addColumn<QByteArray>("expected");

    // "ä" followed by a line break, encoded in the codec of the row.
    const QByteArray utf8Bom("\xEF\xBB\xBF");
    QTest::newRow("UTF-8 with BOM") << QByteArray("UTF-8") << true << utf8Bom + "\xC3\xA4\n";
    QTest::newRow("UTF-8 without BOM") << QByteArray("UTF-8") << false << QByteArray("\xC3\xA4\n");
    // Only UTF-8 gets a BOM written by Notepadqq; a single-byte codec has none.
    QTest::newRow("ISO-8859-1 with BOM") << QByteArray("ISO-8859-1") << true << QByteArray("\xE4\n");
}

// Ensures a document saved as "UTF-8 with BOM" starts with exactly the three BOM bytes, followed by the text.
void NotepadqqTest::writeFromStringWritesUtf8BomOnRequest()
{
    QFETCH(QByteArray, codecName);
    QFETCH(bool, bom);
    QFETCH(QByteArray, expected);

    DocEngine::DecodedText text;
    text.text = QString::fromUtf8("\xC3\xA4\n");
    text.codec = QTextCodec::codecForName(codecName);
    text.bom = bom;
    QVERIFY(text.codec != nullptr);

    QBuffer buffer;
    QVERIFY(DocEngine::writeFromString(&buffer, text));
    QCOMPARE(buffer.data(), expected);
}

QTEST_MAIN(NotepadqqTest)

#include "tst_notepadqqtest.moc"
