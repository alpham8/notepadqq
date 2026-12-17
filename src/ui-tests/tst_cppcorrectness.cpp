#include "include/EditorNS/asyncrequesttracker.h"
#include "include/EditorNS/defer.h"
#include "include/EditorNS/deferredpagestate.h"
#include "include/EditorNS/editor.h"
#include "include/EditorNS/editorpagewatch.h"
#include "include/EditorNS/valueblocks.h"
#include "include/Extensions/extension.h"
#include "include/Extensions/extensionproblems.h"
#include "include/Extensions/runtimeversion.h"
#include "include/Search/filereplacer.h"
#include "include/Search/filesearcher.h"
#include "include/Search/searchhelpers.h"
#include "include/Search/searchstring.h"
#include "include/columnrulers.h"
#include "include/commandlineopenruntime.h"
#include "include/dbusactivation.h"
#include "include/docengine.h"
#include "include/documentcontroller.h"
#include "include/documentformatter.h"
#include "include/editorconfig.h"
#include "include/editoruicontroller.h"
#include "include/largefiledocument.h"
#include "include/localcommunication.h"
#include "include/localsockethelpers.h"
#include "include/macro.h"
#include "include/mixedutf8.h"
#include "include/notepadqq.h"
#include "include/printoutput.h"
#include "include/printportal.h"
#include "include/spellchecker.h"
#include "include/uithemepalette.h"

#include <QDBusConnection>
#include <QDBusContext>
#include <QDBusMessage>
#include <QDBusObjectPath>
#include <QDBusServer>
#include <QDBusUnixFileDescriptor>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QIODevice>
#include <QLocalServer>
#include <QLocalSocket>
#include <QPointer>
#include <QProcess>
#include <QProcessEnvironment>
#include <QRegularExpression>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTextCodec>
#include <QThread>
#include <QTimer>
#include <QtTest>

#if defined(NQQ_SAVE_AS_ROOT_HELPER)
#include <sys/stat.h>
#include <unistd.h>
#endif

#include <atomic>
#include <chrono>
#include <future>
#include <memory>
#include <stdexcept>
#include <thread>
#include <type_traits>
#include <vector>

#include <optional>

using namespace std::chrono_literals;

// Supplies a deterministic invalid runtime so Extension can be tested without launching Node.js.
QString Notepadqq::nodejsPath()
{ return QStringLiteral("/definitely-not-a-node-runtime"); }

// Emits controllable editor-readiness events for deferred-send seam tests.
class EditorReadyEmitter : public QObject {
    Q_OBJECT
public:
    // Delivers the synthetic readiness event to any still-connected request.
    void becomeReady() { emit ready(); }

signals:
    // Notifies deferred requests that the synthetic editor is ready to receive messages.
    void ready();
};

// Test-only friend that exercises the private Editor/tracker seam without expanding Editor's public API.
class EditorCorrectnessAccess {
public:
    struct OneWayDispatchResult {
        int queuedMessageCount = 0;
        int queuedAfterReadyNotification = 0;
        int queuedAfterFlush = 0;
        QStringList deliveredMessages;
        QVariantList deliveredPayloads;
    };

    // Uses the same registration helper as Editor's QtPromise overload.
    static QtPromise::QPromise<QVariant> registerPromise(
        EditorNS::AsyncRequestTracker& tracker, unsigned int id, const QString& message)
    { return EditorNS::Editor::registerAsyncPromise(tracker, id, message); }

    // Uses the complete registration/defer/emission seam shared with Editor's QtPromise overload.
    static QtPromise::QPromise<QVariant> sendPromise(EditorNS::AsyncRequestTracker& tracker,
        unsigned int id,
        const QString& message,
        bool ready,
        std::function<void()> emitRequest,
        std::function<QMetaObject::Connection(std::function<void()>)> deferRequest)
    {
        return EditorNS::Editor::registerPromiseAndSend(
            tracker, id, message, ready, std::move(emitRequest), std::move(deferRequest));
    }

    // Routes a synthetic wire reply through the same parser and tracker resolution helper as Editor.
    static bool receiveReply(EditorNS::AsyncRequestTracker& tracker, const QString& wireMessage, const QVariant& data)
    { return EditorNS::Editor::resolveAsyncReply(tracker, wireMessage, data).has_value(); }

    // Exercises the one-way bridge queue without constructing a QWebEngine-backed Editor.
    static OneWayDispatchResult queueOneWayMessagesUntilReadyTransitionCompletes()
    {
        std::deque<EditorNS::Editor::QueuedOneWayMessage> pending;
        OneWayDispatchResult result;
        bool deferOneWayMessages = true;
        const auto deliver = [&result](const QString& message, const QVariant& payload) {
            result.deliveredMessages.append(message);
            result.deliveredPayloads.append(payload);
        };

        EditorNS::Editor::sendOrQueueOneWayMessage(false, pending, QStringLiteral("C_CMD_BEFORE_READY"), 1, deliver);
        result.queuedMessageCount = static_cast<int>(pending.size());

        EditorNS::Editor::notifyReadyAndFlushOneWayMessages(
            pending,
            [&] {
                EditorNS::Editor::sendOrQueueOneWayMessage(
                    !deferOneWayMessages, pending, QStringLiteral("C_CMD_DURING_READY"), 2, deliver);
                result.queuedAfterReadyNotification = static_cast<int>(pending.size());
            },
            deliver);
        result.queuedAfterFlush = static_cast<int>(pending.size());

        deferOneWayMessages = false;
        EditorNS::Editor::sendOrQueueOneWayMessage(
            !deferOneWayMessages, pending, QStringLiteral("C_CMD_AFTER_READY"), 3, deliver);
        return result;
    }
};

DocEngine::DecodedText DocEngine::readToString(QFile* file)
{
    DecodedText decoded;
    if (!file->open(QIODevice::ReadOnly)) {
        decoded.error = true;
        return decoded;
    }

    decoded.text = QString::fromUtf8(file->readAll());
    file->close(); // Like the real implementation, so the same QFile can be written afterwards.
    return decoded;
}

// Writes UTF-8 without the codec and BOM handling of the real DocEngine, which these tests do not need.
bool DocEngine::writeFromString(QIODevice* io, const DecodedText& write)
{
    if (!io->open(QIODevice::WriteOnly))
        return false;

    const QByteArray data = write.text.toUtf8();
    const bool isWritten = io->write(data) == data.size();
    io->close();
    return isWritten;
}

class CppCorrectnessTest : public QObject {
    Q_OBJECT

private Q_SLOTS:
    void asyncRequestTrackerResolvesMatchingReplyOnce();
    void asyncRequestTrackerRejectsMissingReplyAfterTimeout();
    void asyncRequestTrackerRejectsPendingPromisesOnDestruction();
    void asyncRequestTrackerRejectsAllInRequestOrder();
    void editorRegistersAsyncRequestBeforeEmission();
    void editorSyntheticReplyClearsRegisteredRequest();
    void editorTrackerDestructionLeavesNoLiveTimeoutTimers();
    void editorDoesNotEmitTimedOutPromiseWhenReadyLate();
    void editorPromiseWaitsForReadyBeyondReplyTimeout();
    void editorReplyGivesLaterRequestsMoreTime();
    void editorPromiseGivesUpWhenPageNeverGetsReady();
    void editorQueuesOneWayMessagesUntilReadyTransitionCompletes();
    void editorPageWatchReportsPageThatNeverGetsReady();
    void editorPageWatchReportsFailedLoadOnceAndRecovery();
    void editorPageWatchAcceptsPageReadyInTime();
    void deferredCallbackIsDiscardedWhenContextIsDestroyed();
    void cancellationRequestsInterruptionAndStopsFilesystemSearch();
    void fileReplacerStopsAfterCancelFromAnotherThread();
    void searchPlainText_handlesContentEndingInLf();
    void searchResultDetectsChangedContent();
    void deferredPageStateStandsInForThePage();
    void deferredPageStateKeepsBookmarks();
    void deferredPageStateJoinsValueBlocks();
    void mixedUtf8KeepsEveryCharacter_data();
    void mixedUtf8KeepsEveryCharacter();
    void mixedUtf8IsToldFromOlderEncodings_data();
    void mixedUtf8IsToldFromOlderEncodings();
    void valueBlocksRejoinTheText_data();
    void valueBlocksRejoinTheText();
    void largeFileDocumentIndexesLines();
    void largeFileDocumentReadsAcrossBlocks();
    void largeFileDocumentFinds();
    void largeFileDocumentSurvivesAShorterFile();
    void columnRulersKeepValidColumns_data();
    void columnRulersKeepValidColumns();
    void formatJsonIndentsAndKeepsOrder_data();
    void formatJsonIndentsAndKeepsOrder();
    void formatXmlIndentsElements_data();
    void formatXmlIndentsElements();
    void formattersReportWhereTextIsInvalid();
    void editorConfigPropertiesAreMapped();
    void editorConfigIsReadForAFile_data();
    void editorConfigIsReadForAFile();
    void spellCheckerFindsInstalledDictionaries();
    void spellCheckerChecksAndSuggests();
    void spellCheckerKeepsPersonalWords();
    void printPortalReadsThePageSetup();
    void printPortalPreparesAndPrints();
    void printPortalReportsCancelAndFailure();
    void macroStepsComeFromKeys_data();
    void macroStepsComeFromKeys();
    void macroKeysReachThePageAsTheBrowserNamesThem();
    void macrosSurviveTheSettings();
    void malformedEditorConfigIsIgnored();
    void unescapeKeepsUnknownEscapes_data();
    void unescapeKeepsUnknownEscapes();
    void regexReplacementKeepsBackReferences_data();
    void regexReplacementKeepsBackReferences();
    void dbusActivationHandsCommandLineToRunningInstance();
    void dbusActivationFindsNoRunningInstance();
    void dbusActivationLetsOnlyOneInstanceRegister();
    void dbusActivationIgnoresEmptyCommandLine();
    void localSocketProbeDoesNotLeakFailedConnection();
    void localSocketDeletesAcceptedPeerAfterDisconnect();
    void localCommunicationRoundTripsMessage();
    void localCommunicationGivesUpWhenPeerDisconnectsMidHeader();
    void localCommunicationGivesUpWhenMessageStaysIncomplete();
    void localCommunicationWaitsForBodyArrivingLater();
    void localCommunicationLeavesIncompleteMessageUnread();
    void localCommunicationRejectsInvalidHeader();
    void printOutputWritesPrivateFiles();
    void printOutputRemovesItsFiles();
    void privateServerNameUsesUserRuntimeDirectory();
    void listenPrivatelyRestrictsSocketToOwner();
    void listenPrivatelyReplacesStaleSocket();
    void listenPrivatelyReportsFailure();
    void extensionOwnsRuntimeProcessForImmediateDestruction();
    void extensionProblemsKeepReportsInOrder();
    void nodeMajorVersionReadsNodeOutput_data();
    void nodeMajorVersionReadsNodeOutput();
    void saveAsRootHelperOverwritesTargetInPlace();
    void saveAsRootHelperCreatesMissingTarget();
    void saveAsRootHelperRefusesSymbolicLinks();
    void saveAsRootHelperRefusesDirectoryOthersCanWrite();
    void saveAsRootHelperRefusesSourceOfAnotherUser();
    void saveAsRootHelperRunsOnlyThroughPkexec();
    void commandLineOpenContinuesOnlyAfterLoadingCompletes();
    void commandLineOpenDiscardsContinuationWhenOwnerIsDestroyed();
    void documentControllerHasExpectedConstructionContract();
    void editorUiControllerHasExpectedConstructionContract();
    void linePositions_data();
    void linePositions();
    void themePaletteUsesEditorColorsOnDarkTheme();
    void themePaletteDarkensControlsOnLightTheme();
    void themePaletteSetsEveryRole();
    void themePaletteFallsBackWithoutSelectionAndLink();
    void themePaletteRaisesLowContrastText_data();
    void themePaletteRaisesLowContrastText();
    void themeContrastRatioMatchesWcag();
    void themeColorSchemeCarriesThemeColorsForKde();
};

// Guards the extracted controller's QObject, collaborator-constructor, and non-copyable API shape.
void CppCorrectnessTest::documentControllerHasExpectedConstructionContract()
{
    QVERIFY((std::is_base_of_v<QObject, DocumentController>));
    QVERIFY((std::is_constructible_v<DocumentController, MainWindow&, DocEngine&, TopEditorContainer&, NqqSettings&>));
    QVERIFY((!std::is_copy_constructible_v<DocumentController>));
}

// Guards the editor UI controller's QObject, collaborator-constructor, and non-copyable API shape.
void CppCorrectnessTest::editorUiControllerHasExpectedConstructionContract()
{
    QVERIFY((std::is_base_of_v<QObject, EditorUiController>));
    QVERIFY((std::is_constructible_v<EditorUiController,
        MainWindow&,
        Ui::MainWindow&,
        DocEngine&,
        TopEditorContainer&,
        NqqSettings&>));
    QVERIFY((!std::is_copy_constructible_v<EditorUiController>));
}

// Guards the bridge dispatch against invoking an Editor callback after the Editor is destroyed.
void CppCorrectnessTest::deferredCallbackIsDiscardedWhenContextIsDestroyed()
{
    bool called = false;
    auto* context = new QObject;

    EditorNS::deferToObject(context, [&] { called = true; });
    delete context;

    QCoreApplication::processEvents();
    QVERIFY(!called);
}

// Ensures a failed single-instance probe does not leave a socket child behind.
void CppCorrectnessTest::localSocketProbeDoesNotLeakFailedConnection()
{
    QObject owner;
    const qsizetype before = owner.findChildren<QLocalSocket*>().size();
    QVERIFY(LocalSocketHelpers::probe(
                &owner, QStringLiteral("nqq-nonexistent-socket"), [](QLocalSocket*) { return false; }) == nullptr);
    QCOMPARE(owner.findChildren<QLocalSocket*>().size(), before);
}

// Ensures accepted server sockets are released automatically when their peer disconnects.
void CppCorrectnessTest::localSocketDeletesAcceptedPeerAfterDisconnect()
{
    auto* accepted = new QLocalSocket;
    QPointer<QLocalSocket> observed = accepted;
    LocalSocketHelpers::deleteOnDisconnect(accepted);
    QVERIFY(QMetaObject::invokeMethod(accepted, "disconnected", Qt::DirectConnection));
    QTRY_VERIFY(observed.isNull());
}

// Connects a client to a fresh local server in the calling thread and keeps both ends for one test.
class LocalSocketPair {
public:
    // Listens on a unique name and accepts the client; false if any step fails.
    bool open()
    {
        static int counter = 0;
        const QString name = QStringLiteral("nqq-test-%1-%2").arg(QCoreApplication::applicationPid()).arg(++counter);
        QLocalServer::removeServer(name);
        if (!m_server.listen(name))
            return false;
        m_client.connectToServer(name);
        if (!m_client.waitForConnected(1000) || !m_server.waitForNewConnection(1000))
            return false;
        m_accepted = m_server.nextPendingConnection();
        return m_accepted != nullptr;
    }

    // Writes raw bytes from the client side and waits until they have left the client.
    bool clientWrites(const QByteArray& bytes)
    {
        m_client.write(bytes);
        return m_client.waitForBytesWritten(1000);
    }

    QLocalSocket& client() { return m_client; }
    QLocalSocket& accepted() { return *m_accepted; }

private:
    QLocalServer m_server;
    QLocalSocket m_client;
    QLocalSocket* m_accepted = nullptr; // Owned by m_server.
};

// Ensures a message sent with LocalCommunication arrives unchanged on the other end.
void CppCorrectnessTest::localCommunicationRoundTripsMessage()
{
    LocalSocketPair sockets;
    QVERIFY(sockets.open());

    QVERIFY(LocalCommunication::send(QStringLiteral("NEW_CLIENT"), &sockets.client()));
    QVERIFY(sockets.client().waitForBytesWritten(1000));

    QCOMPARE(LocalCommunication::receive(&sockets.accepted(), 1000), QStringLiteral("NEW_CLIENT"));
}

// Ensures a peer that disconnects in the middle of the size header cannot make the receiver spin forever.
// Before the fix the header loop never ended, because read() and waitForReadyRead() both return at once
// on a closed socket.
void CppCorrectnessTest::localCommunicationGivesUpWhenPeerDisconnectsMidHeader()
{
    LocalSocketPair sockets;
    QVERIFY(sockets.open());
    QVERIFY(sockets.clientWrites("00"));
    sockets.client().disconnectFromServer();

    QElapsedTimer timer;
    timer.start();
    // The generous timeout proves that the disconnect, not the timeout, ends the wait.
    QCOMPARE(LocalCommunication::receiveRaw(&sockets.accepted(), 5000), QByteArray());
    QVERIFY2(timer.elapsed() < 2000, "receiveRaw() should return as soon as the peer is gone");
}

// Ensures a connected peer that never completes its message only blocks the receiver until the timeout.
void CppCorrectnessTest::localCommunicationGivesUpWhenMessageStaysIncomplete()
{
    LocalSocketPair sockets;
    QVERIFY(sockets.open());
    // Announces 5 bytes but sends only 2 and keeps the connection open.
    QVERIFY(sockets.clientWrites("000005he"));

    QElapsedTimer timer;
    timer.start();
    QCOMPARE(LocalCommunication::receiveRaw(&sockets.accepted(), 300), QByteArray());
    QVERIFY(timer.elapsed() >= 250);
    QVERIFY(timer.elapsed() < 2000);
}

// Ensures the receiver waits for a body that arrives in two parts instead of busy-looping on an empty buffer.
// Before the fix the body loop called read() without waiting, so the second part was never fetched.
void CppCorrectnessTest::localCommunicationWaitsForBodyArrivingLater()
{
    static int counter = 0;
    const QString name = QStringLiteral("nqq-test-split-%1-%2").arg(QCoreApplication::applicationPid()).arg(++counter);
    QLocalServer::removeServer(name);
    QLocalServer server;
    QVERIFY(server.listen(name));

    // The writer needs its own thread: the receiver blocks in waitForReadyRead() while the second part is sent.
    std::thread writer([name] {
        QLocalSocket client;
        client.connectToServer(name);
        if (!client.waitForConnected(1000))
            return;
        client.write("000005he");
        client.waitForBytesWritten(1000);
        std::this_thread::sleep_for(300ms);
        client.write("llo");
        client.waitForBytesWritten(1000);
        // Stay connected until the receiver had time to read everything.
        std::this_thread::sleep_for(500ms);
    });

    QByteArray received;
    if (server.waitForNewConnection(2000))
        received = LocalCommunication::receiveRaw(server.nextPendingConnection(), 3000);
    writer.join();

    QCOMPARE(received, QByteArray("hello"));
}

// Ensures the non-blocking reader consumes nothing until the whole message is there, then returns it.
void CppCorrectnessTest::localCommunicationLeavesIncompleteMessageUnread()
{
    LocalSocketPair sockets;
    QVERIFY(sockets.open());
    QVERIFY(sockets.clientWrites("000005he"));
    // QTRY_COMPARE runs the event loop, which lets the accepted socket fetch the bytes.
    QTRY_COMPARE(sockets.accepted().bytesAvailable(), 8);

    QByteArray message("unchanged");
    QCOMPARE(LocalCommunication::readAvailableMessage(&sockets.accepted(), &message),
        LocalCommunication::ReceiveStatus::Incomplete);
    QCOMPARE(message, QByteArray("unchanged"));
    QCOMPARE(sockets.accepted().bytesAvailable(), 8);

    QVERIFY(sockets.clientWrites("llo"));
    QCOMPARE(LocalCommunication::receiveRaw(&sockets.accepted(), 1000), QByteArray("hello"));
}

// Ensures a header that is not a message size is reported, so the server can drop the connection.
void CppCorrectnessTest::localCommunicationRejectsInvalidHeader()
{
    LocalSocketPair sockets;
    QVERIFY(sockets.open());
    QVERIFY(sockets.clientWrites("abcdef"));
    QTRY_COMPARE(sockets.accepted().bytesAvailable(), 6);

    QByteArray message;
    QCOMPARE(LocalCommunication::readAvailableMessage(&sockets.accepted(), &message),
        LocalCommunication::ReceiveStatus::Invalid);
}

// Permission bits that give anyone but the owner access.
static const QFile::Permissions kNonOwnerPermissions =
    QFile::ReadGroup | QFile::WriteGroup | QFile::ExeGroup | QFile::ReadOther | QFile::WriteOther | QFile::ExeOther;

// Ensures the PDF handed to the viewer when printing is private to the user. Before the fix it was written
// directly to /tmp with the default umask (usually 0644), readable by every local user, and never deleted.
void CppCorrectnessTest::printOutputWritesPrivateFiles()
{
    PrintOutput output;
    const QByteArray pdf("%PDF-1.4 printed document");

    const QString first = output.writePdf(pdf);
    const QString second = output.writePdf(pdf);

    QVERIFY(!first.isEmpty());
    QVERIFY(first != second);
    QVERIFY2(QFileInfo(first).absolutePath() != QFileInfo(QDir::tempPath()).absoluteFilePath(),
        "the file must not lie directly in the shared temp directory");
    QCOMPARE(QFile::permissions(first) & kNonOwnerPermissions, QFile::Permissions());
    QCOMPARE(QFile::permissions(output.directoryPath()) & kNonOwnerPermissions, QFile::Permissions());

    // The viewer opens files asynchronously, so earlier files stay until the PrintOutput is gone.
    QFile file(first);
    QVERIFY(file.open(QIODevice::ReadOnly));
    QCOMPARE(file.readAll(), pdf);
    QVERIFY(QFile::exists(second));
}

// Ensures the printed files are deleted together with their PrintOutput, which the application keeps until exit.
void CppCorrectnessTest::printOutputRemovesItsFiles()
{
    QString file;
    QString directory;
    {
        PrintOutput output;
        file = output.writePdf("%PDF-1.4");
        directory = output.directoryPath();
        QVERIFY(QFile::exists(file));
    }

    QVERIFY(!QFile::exists(file));
    QVERIFY(!QDir(directory).exists());
}

// Ensures local server sockets are created in the user's private runtime directory instead of the shared temp
// directory, where another user could create a socket with the same, predictable name first and receive the
// arguments of every Notepadqq started afterwards.
void CppCorrectnessTest::privateServerNameUsesUserRuntimeDirectory()
{
#ifdef Q_OS_WIN
    QSKIP("Local servers are named pipes on Windows");
#else
    const QString runtimeDirectory = QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation);
    QVERIFY(!runtimeDirectory.isEmpty());

    QCOMPARE(LocalSocketHelpers::privateServerName("nqq-test"), QDir(runtimeDirectory).filePath("nqq-test"));
    QVERIFY(!LocalSocketHelpers::privateServerName("nqq-test").startsWith(QDir::tempPath() + "/nqq-test"));

    const QFile::Permissions groupOrOther =
        QFile::ReadGroup | QFile::WriteGroup | QFile::ExeGroup | QFile::ReadOther | QFile::WriteOther | QFile::ExeOther;
    QCOMPARE(QFile::permissions(runtimeDirectory) & groupOrOther, QFile::Permissions());
#endif
}

// Ensures the socket itself is restricted to the owner and still accepts the owner's connections.
void CppCorrectnessTest::listenPrivatelyRestrictsSocketToOwner()
{
#ifdef Q_OS_WIN
    QSKIP("Local servers are named pipes on Windows");
#else
    const QString name =
        LocalSocketHelpers::privateServerName(QString("nqq-test-private-%1").arg(QCoreApplication::applicationPid()));
    QLocalServer server;
    QVERIFY(LocalSocketHelpers::listenPrivately(&server, name));

    const QFile::Permissions groupOrOther =
        QFile::ReadGroup | QFile::WriteGroup | QFile::ExeGroup | QFile::ReadOther | QFile::WriteOther | QFile::ExeOther;
    QCOMPARE(QFile::permissions(server.fullServerName()) & groupOrOther, QFile::Permissions());

    QLocalSocket client;
    client.connectToServer(name);
    QVERIFY(client.waitForConnected(1000));
#endif
}

// Ensures a socket file left behind by a crashed instance does not keep the server from starting.
void CppCorrectnessTest::listenPrivatelyReplacesStaleSocket()
{
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString name = directory.filePath("stale-socket");
    QFile stale(name);
    QVERIFY(stale.open(QIODevice::WriteOnly));
    stale.close();

    QLocalServer server;
    QVERIFY(LocalSocketHelpers::listenPrivately(&server, name));
}

// Ensures a server that cannot listen is reported instead of failing silently, as SingleApplication used to.
void CppCorrectnessTest::listenPrivatelyReportsFailure()
{
    QLocalServer server;
    QTest::ignoreMessage(QtWarningMsg, QRegularExpression("Cannot listen on local socket"));
    QVERIFY(!LocalSocketHelpers::listenPrivately(&server, "/nonexistent-directory/nqq-test-socket"));
}

// Ensures an extension owns its runtime process even when shutdown stops the event loop.
void CppCorrectnessTest::extensionOwnsRuntimeProcessForImmediateDestruction()
{
    QTemporaryDir extensionDir;
    QVERIFY(extensionDir.isValid());
    QFile manifest(extensionDir.filePath(QStringLiteral("nqq-manifest.json")));
    QVERIFY(manifest.open(QIODevice::WriteOnly));
    manifest.write(R"({"name":"test extension","runtime":"nodejs","main":"index.js"})");
    manifest.close();

    auto* extension = new Extensions::Extension(extensionDir.path(), QStringLiteral("test-socket"));
    const QList<QProcess*> processes = extension->findChildren<QProcess*>();
    QCOMPARE(processes.size(), 1);
    QPointer<QProcess> process = processes.constFirst();

    delete extension;
    QVERIFY(process.isNull());
}

// Ensures command-line follow-up work is deferred until document loading has completed.
// Ensures problems with extensions are kept in the order they came in and announced one by one, so that a window
// opened later still sees the problems of extensions that failed before it existed.
void CppCorrectnessTest::extensionProblemsKeepReportsInOrder()
{
    Extensions::ExtensionProblems& problems = Extensions::ExtensionProblems::instance();
    problems.clear();
    QSignalSpy reported(&problems, &Extensions::ExtensionProblems::reported);

    problems.report("first", "broken manifest");
    problems.report("Node.js", "too old");

    QCOMPARE(reported.size(), 2);
    QCOMPARE(problems.problems().size(), 2);
    QCOMPARE(problems.problems().at(0).subject, QString("first"));
    QCOMPARE(problems.problems().at(1).reason, QString("too old"));
    problems.clear();
    QVERIFY(problems.problems().isEmpty());
}

void CppCorrectnessTest::nodeMajorVersionReadsNodeOutput_data()
{
    QTest::addColumn<QString>("output");
    QTest::addColumn<int>("major");

    // -1 stands for "no Node.js version".
    QTest::newRow("Node 18 with newline") << "v18.19.1\n" << 18;
    QTest::newRow("Node 26") << "v26.13.1" << 26;
    QTest::newRow("Node 16, too old") << "v16.20.2\n" << 16;
    QTest::newRow("Node 0.12, the old numbering") << "v0.12.18" << 0;
    QTest::newRow("empty") << "" << -1;
    QTest::newRow("an error message") << "node: bad option: --version" << -1;
}

// Ensures the version check understands "node --version", including the 0.x releases the preferences used to name,
// and tells a version apart from anything else the program printed.
void CppCorrectnessTest::nodeMajorVersionReadsNodeOutput()
{
    QFETCH(QString, output);
    QFETCH(int, major);

    QCOMPARE(Extensions::RuntimeVersion::nodeMajorVersion(output).value_or(-1), major);
}

#if defined(NQQ_SAVE_AS_ROOT_HELPER)
// Exit code and error output of one run of the save-as-root helper; exit code -1 if it did not finish normally.
struct SaveHelperRun {
    int exitCode = -1;
    QString error;
};

// Runs the save-as-root helper from the build tree as the tests' own user. pkexec would run it as root and name the
// calling user in PKEXEC_UID; @p callingUser takes that place, and an empty one leaves the variable unset.
static SaveHelperRun runSaveAsRootHelper(const QStringList& arguments, const QString& callingUser)
{
    QProcess process;
    QProcessEnvironment environment = QProcessEnvironment::systemEnvironment();
    environment.remove("PKEXEC_UID");
    if (!callingUser.isEmpty())
        environment.insert("PKEXEC_UID", callingUser);
    process.setProcessEnvironment(environment);
    process.start(QStringLiteral(NQQ_SAVE_AS_ROOT_HELPER), arguments);
    if (!process.waitForFinished(10000) || process.exitStatus() != QProcess::NormalExit)
        return {};
    return {process.exitCode(), QString::fromUtf8(process.readAllStandardError())};
}

// The user id of the tests, as pkexec would put it into PKEXEC_UID.
static QString ownUser()
{ return QString::number(::getuid()); }

// Writes a file with the given content; false if that failed.
static bool writeHelperFile(const QString& path, const QByteArray& content)
{
    QFile file(path);
    return file.open(QIODevice::WriteOnly) && file.write(content) == content.size();
}

// Path of a file in a temporary directory, without symbolic links, as Notepadqq passes it to the helper.
static QString helperPath(const QTemporaryDir& directory, const QString& name)
{ return QFileInfo(directory.path()).canonicalFilePath() + "/" + name; }

// Reads a whole file; empty if it cannot be read.
static QByteArray readHelperFile(const QString& path)
{
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}
#endif

// Ensures the helper replaces the content of an existing target and keeps the file itself, i.e. its inode, owner and
// mode, as saving an existing file should.
void CppCorrectnessTest::saveAsRootHelperOverwritesTargetInPlace()
{
#if !defined(NQQ_SAVE_AS_ROOT_HELPER)
    QSKIP("The helper exists only on Unix systems other than macOS");
#else
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString source = helperPath(directory, "source");
    const QString target = helperPath(directory, "target");
    QVERIFY(writeHelperFile(source, "new text\n"));
    QVERIFY(writeHelperFile(target, "old text that is longer\n"));
    struct stat before = {};
    QCOMPARE(::stat(QFile::encodeName(target).constData(), &before), 0);

    const SaveHelperRun run = runSaveAsRootHelper({source, target}, ownUser());

    QVERIFY2(run.exitCode == 0, qPrintable(run.error));
    QCOMPARE(readHelperFile(target), QByteArray("new text\n"));
    struct stat after = {};
    QCOMPARE(::stat(QFile::encodeName(target).constData(), &after), 0);
    QCOMPARE(after.st_ino, before.st_ino);
#endif
}

// Ensures the helper can save a file that does not exist yet.
void CppCorrectnessTest::saveAsRootHelperCreatesMissingTarget()
{
#if !defined(NQQ_SAVE_AS_ROOT_HELPER)
    QSKIP("The helper exists only on Unix systems other than macOS");
#else
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString source = helperPath(directory, "source");
    const QString target = helperPath(directory, "new-file");
    QVERIFY(writeHelperFile(source, "new text\n"));

    const SaveHelperRun run = runSaveAsRootHelper({source, target}, ownUser());

    QVERIFY2(run.exitCode == 0, qPrintable(run.error));
    QCOMPARE(readHelperFile(target), QByteArray("new text\n"));
#endif
}

// Ensures the helper follows no symbolic link, neither at the target nor in a directory on its way: as root, a link
// swapped in by someone else could point at any file. Notepadqq resolves real links before it calls the helper.
void CppCorrectnessTest::saveAsRootHelperRefusesSymbolicLinks()
{
#if !defined(NQQ_SAVE_AS_ROOT_HELPER)
    QSKIP("The helper exists only on Unix systems other than macOS");
#else
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString source = helperPath(directory, "source");
    const QString victim = helperPath(directory, "victim");
    const QString link = helperPath(directory, "link");
    QVERIFY(writeHelperFile(source, "new text\n"));
    QVERIFY(writeHelperFile(victim, "keep me\n"));
    QVERIFY(QFile::link(victim, link));

    const QString linkedDirectory = helperPath(directory, "linked");
    QVERIFY(QFile::link(directory.path(), linkedDirectory));

    QCOMPARE(runSaveAsRootHelper({source, link}, ownUser()).exitCode, 1);
    QCOMPARE(runSaveAsRootHelper({source, linkedDirectory + "/victim"}, ownUser()).exitCode, 1);
    QCOMPARE(readHelperFile(victim), QByteArray("keep me\n"));
#endif
}

// Ensures the helper refuses a target in a directory that others can write to, where they could swap the target for
// a link between the check and the write. KTextEditor had this hole as CVE-2018-10361.
void CppCorrectnessTest::saveAsRootHelperRefusesDirectoryOthersCanWrite()
{
#if !defined(NQQ_SAVE_AS_ROOT_HELPER)
    QSKIP("The helper exists only on Unix systems other than macOS");
#else
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString source = helperPath(directory, "source");
    QVERIFY(writeHelperFile(source, "new text\n"));
    const QString shared = helperPath(directory, "shared");
    QVERIFY(QDir().mkdir(shared));
    const QFile::Permissions everyone = QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner | QFile::ReadGroup |
                                        QFile::WriteGroup | QFile::ExeGroup | QFile::ReadOther | QFile::WriteOther |
                                        QFile::ExeOther;
    QVERIFY(QFile::setPermissions(shared, everyone));
    const QString target = shared + "/target";
    QVERIFY(writeHelperFile(target, "old text\n"));

    const SaveHelperRun run = runSaveAsRootHelper({source, target}, ownUser());

    QCOMPARE(run.exitCode, 1);
    QCOMPARE(readHelperFile(target), QByteArray("old text\n"));
#endif
}

// Ensures the helper only copies a file of the calling user, so that it cannot be used to copy a file of root, such
// as /etc/shadow, into a file the user can read.
void CppCorrectnessTest::saveAsRootHelperRefusesSourceOfAnotherUser()
{
#if !defined(NQQ_SAVE_AS_ROOT_HELPER)
    QSKIP("The helper exists only on Unix systems other than macOS");
#else
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString source = helperPath(directory, "source");
    const QString target = helperPath(directory, "target");
    QVERIFY(writeHelperFile(source, "new text\n"));
    QVERIFY(writeHelperFile(target, "old text\n"));

    // The source belongs to the tests' user; claiming another calling user makes it someone else's file.
    const SaveHelperRun run = runSaveAsRootHelper({source, target}, QString::number(::getuid() + 1));

    QCOMPARE(run.exitCode, 1);
    QCOMPARE(readHelperFile(target), QByteArray("old text\n"));
#endif
}

// Ensures the helper refuses to run without pkexec, which names the calling user, and refuses relative paths.
void CppCorrectnessTest::saveAsRootHelperRunsOnlyThroughPkexec()
{
#if !defined(NQQ_SAVE_AS_ROOT_HELPER)
    QSKIP("The helper exists only on Unix systems other than macOS");
#else
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString source = helperPath(directory, "source");
    const QString target = helperPath(directory, "target");
    QVERIFY(writeHelperFile(source, "new text\n"));
    QVERIFY(writeHelperFile(target, "old text\n"));

    QCOMPARE(runSaveAsRootHelper({source, target}, QString()).exitCode, 1);
    QCOMPARE(runSaveAsRootHelper({"source", "target"}, ownUser()).exitCode, 1);
    QCOMPARE(readHelperFile(target), QByteArray("old text\n"));
#endif
}

void CppCorrectnessTest::commandLineOpenContinuesOnlyAfterLoadingCompletes()
{
    std::optional<QtPromise::QPromiseResolve<void>> resolve;
    auto loading =
        QtPromise::QPromise<void>([&resolve](const QtPromise::QPromiseResolve<void>& resolver) { resolve = resolver; });
    QObject owner;
    bool continued = false;

    CommandLineOpenRuntime::continueAfterLoading(loading, &owner, [&] { continued = true; });
    QVERIFY(!continued);

    (*resolve)();
    QTRY_VERIFY(continued);
}

// Ensures a closing window discards command-line follow-up work before document loading completes.
void CppCorrectnessTest::commandLineOpenDiscardsContinuationWhenOwnerIsDestroyed()
{
    std::optional<QtPromise::QPromiseResolve<void>> resolve;
    auto loading =
        QtPromise::QPromise<void>([&resolve](const QtPromise::QPromiseResolve<void>& resolver) { resolve = resolver; });
    auto* owner = new QObject;
    bool continued = false;

    CommandLineOpenRuntime::continueAfterLoading(loading, owner, [&] { continued = true; });
    delete owner;
    (*resolve)();

    QCoreApplication::processEvents();
    QVERIFY(!continued);
}

// Guards against emitting a bridge request before its completion is registered.
void CppCorrectnessTest::editorRegistersAsyncRequestBeforeEmission()
{
    EditorNS::AsyncRequestTracker tracker(this, 100ms);
    bool emitted = false;
    auto promise = EditorCorrectnessAccess::sendPromise(tracker,
        23,
        QStringLiteral("C_FUN_ORDER"),
        true,
        [&] {
            QCOMPARE(tracker.pendingCount(), 1);
            emitted = true;
        },
        {});
    Q_UNUSED(promise);

    QVERIFY(emitted);
    QVERIFY(tracker.resolve(23, QVariant()));
}

// Guards the Editor reply parser-to-tracker resolution seam.
void CppCorrectnessTest::editorSyntheticReplyClearsRegisteredRequest()
{
    EditorNS::AsyncRequestTracker tracker(this, 100ms);
    QVariant resolvedValue;
    auto promise = EditorCorrectnessAccess::registerPromise(tracker, 24, QStringLiteral("C_FUN_REPLY"));
    promise.then([&](const QVariant& value) { resolvedValue = value; });

    QVERIFY(EditorCorrectnessAccess::receiveReply(
        tracker, QStringLiteral("[ASYNC_REPLY]C_FUN_REPLY[ID=24]"), QStringLiteral("synthetic")));

    QCOMPARE(tracker.pendingCount(), 0);
    QTRY_COMPARE(resolvedValue, QVariant(QStringLiteral("synthetic")));
}

// Guards tracker timer ownership when the Editor-equivalent parent is destroyed.
void CppCorrectnessTest::editorTrackerDestructionLeavesNoLiveTimeoutTimers()
{
    auto* owner = new QObject;
    auto* tracker = new EditorNS::AsyncRequestTracker(owner, 100ms);
    auto promise = EditorCorrectnessAccess::registerPromise(*tracker, 25, QStringLiteral("C_FUN_DESTROY_TIMER"));
    promise.fail([](const std::runtime_error&) { return QVariant(); });

    const QList<QTimer*> timers = tracker->findChildren<QTimer*>();
    QCOMPARE(timers.size(), 1);
    QPointer<QTimer> timer = timers.constFirst();

    delete owner;

    QVERIFY(timer.isNull());
}

// Guards against executing a deferred command after its promise has timed out.
void CppCorrectnessTest::editorDoesNotEmitTimedOutPromiseWhenReadyLate()
{
    EditorNS::AsyncRequestTracker tracker(this, 20ms);
    EditorReadyEmitter readyEmitter;
    bool emitted = false;

    auto promise = EditorCorrectnessAccess::sendPromise(
        tracker,
        26,
        QStringLiteral("C_CMD_LATE_PROMISE"),
        false,
        [&] { emitted = true; },
        [&](std::function<void()> request) {
            return connect(&readyEmitter, &EditorReadyEmitter::ready, this, std::move(request));
        });
    promise.fail([](const std::runtime_error&) { return QVariant(); });

    QTRY_COMPARE_WITH_TIMEOUT(tracker.pendingCount(), 0, 250);
    readyEmitter.becomeReady();
    QCoreApplication::processEvents();
    QVERIFY(!emitted);
}

// Ensures a request that waits for the editor page is not dropped after the reply timeout. Before the fix the
// timeout ran from registration, so a page that took longer than ten seconds to load lost C_CMD_SET_FONT,
// C_CMD_SET_LANGUAGE and every other command sent before it was ready.
void CppCorrectnessTest::editorPromiseWaitsForReadyBeyondReplyTimeout()
{
    EditorNS::AsyncRequestTracker tracker(this, 20ms, 5s);
    EditorReadyEmitter readyEmitter;
    bool emitted = false;
    bool rejected = false;

    auto promise = EditorCorrectnessAccess::sendPromise(
        tracker,
        28,
        QStringLiteral("C_CMD_SLOW_PAGE"),
        false,
        [&] { emitted = true; },
        [&](std::function<void()> request) {
            return connect(&readyEmitter, &EditorReadyEmitter::ready, this, std::move(request));
        });
    promise.fail([&](const std::runtime_error&) {
        rejected = true;
        return QVariant();
    });

    // Five times the reply timeout: the request is still waiting for the page.
    QTest::qWait(100);
    QCOMPARE(tracker.pendingCount(), 1);
    QVERIFY(!rejected);

    readyEmitter.becomeReady();
    QVERIFY(emitted);

    // Once sent, the page gets the reply timeout again and not what is left of the ready timeout: without an
    // answer the request ends after 20 ms, long before the five seconds would be over.
    QTRY_VERIFY_WITH_TIMEOUT(rejected, 1000);
    QCOMPARE(tracker.pendingCount(), 0);
}

// Ensures a page that works through many requests is not taken for a hanging one: each answer gives the requests sent
// after it the full time again. A request sent before the answered one gets no more time, because the page answers in
// order and will not come back to it. A request that waits for the page to load keeps its longer limit (#141).
void CppCorrectnessTest::editorReplyGivesLaterRequestsMoreTime()
{
    EditorNS::AsyncRequestTracker tracker(this, 2s, 60s);
    QList<unsigned int> rejected;
    const auto request = [&](unsigned int id) {
        EditorCorrectnessAccess::registerPromise(tracker, id, QStringLiteral("C_CMD_BLOCK"))
            .fail([&rejected, id](const std::runtime_error&) {
                rejected.append(id);
                return QVariant();
            });
    };
    for (unsigned int id = 1; id <= 5; ++id)
        request(id);

    EditorReadyEmitter readyEmitter;
    auto waiting = EditorCorrectnessAccess::sendPromise(
        tracker,
        6,
        QStringLiteral("C_CMD_WAITING"),
        false,
        [] {},
        [&](std::function<void()> send) {
            return connect(&readyEmitter, &EditorReadyEmitter::ready, this, std::move(send));
        });

    // Request 1 is never answered; 2, 3 and 4 are, each 0.8 s after the one before. At the last answer 2.4 s have
    // passed, more than the limit of two seconds.
    for (unsigned int id = 2; id <= 4; ++id) {
        QTest::qWait(800);
        QVERIFY(tracker.resolve(id, QVariant()));
    }
    QCoreApplication::processEvents();
    QCOMPARE(rejected, QList<unsigned int>{1});

    // Nothing answers any more: request 5 ends after its own two seconds, the one that was not sent yet stays.
    QTRY_COMPARE_WITH_TIMEOUT(rejected, (QList<unsigned int>{1, 5}), 20000);
    QCOMPARE(tracker.pendingCount(), 1);
    QVERIFY(waiting.isPending());
    QVERIFY(tracker.resolve(6, QVariant()));
}

// Ensures a request still ends if the editor page never becomes ready, e.g. after a JavaScript error, so that
// nothing waits forever.
void CppCorrectnessTest::editorPromiseGivesUpWhenPageNeverGetsReady()
{
    EditorNS::AsyncRequestTracker tracker(this, 20ms, 1s);
    EditorReadyEmitter readyEmitter;
    bool emitted = false;
    bool rejected = false;

    auto promise = EditorCorrectnessAccess::sendPromise(
        tracker,
        29,
        QStringLiteral("C_CMD_PAGE_NEVER_READY"),
        false,
        [&] { emitted = true; },
        [&](std::function<void()> request) {
            return connect(&readyEmitter, &EditorReadyEmitter::ready, this, std::move(request));
        });
    promise.fail([&](const std::runtime_error&) {
        rejected = true;
        return QVariant();
    });

    // The reply timeout alone would have ended the request by now.
    QTest::qWait(100);
    QVERIFY(!rejected);

    QTRY_VERIFY_WITH_TIMEOUT(rejected, 5000);
    QCOMPARE(tracker.pendingCount(), 0);

    // A page that becomes ready after all must not receive the abandoned request.
    readyEmitter.becomeReady();
    QCoreApplication::processEvents();
    QVERIFY(!emitted);
}

// Guards legacy one-way commands against blocking on WebEngine startup while retaining their payload.
void CppCorrectnessTest::editorQueuesOneWayMessagesUntilReadyTransitionCompletes()
{
    const auto result = EditorCorrectnessAccess::queueOneWayMessagesUntilReadyTransitionCompletes();

    QCOMPARE(result.queuedMessageCount, 1);
    QCOMPARE(result.queuedAfterReadyNotification, 2);
    QCOMPARE(result.queuedAfterFlush, 0);
    const QStringList expectedMessages{QStringLiteral("C_CMD_BEFORE_READY"),
        QStringLiteral("C_CMD_DURING_READY"),
        QStringLiteral("C_CMD_AFTER_READY")};
    const QVariantList expectedPayloads{QVariant(1), QVariant(2), QVariant(3)};
    QCOMPARE(result.deliveredMessages, expectedMessages);
    QCOMPARE(result.deliveredPayloads, expectedPayloads);
}

// Guards single settlement and late-duplicate rejection.
void CppCorrectnessTest::asyncRequestTrackerResolvesMatchingReplyOnce()
{
    EditorNS::AsyncRequestTracker tracker(this, 100ms);
    int resolutionCount = 0;
    QVariant resolvedValue;

    auto promise = QtPromise::QPromise<QVariant>(
        [&](const QtPromise::QPromiseResolve<QVariant>& resolve, const QtPromise::QPromiseReject<QVariant>& reject) {
            tracker.trackPromise(17, QStringLiteral("C_FUN_TEST"), resolve, reject);
        });
    promise.then([&](const QVariant& value) {
        ++resolutionCount;
        resolvedValue = value;
    });

    QVERIFY(tracker.resolve(17, QStringLiteral("reply")));
    QTRY_COMPARE(resolutionCount, 1);
    QCOMPARE(resolvedValue, QVariant(QStringLiteral("reply")));
    QCOMPARE(tracker.pendingCount(), 0);
    QVERIFY(!tracker.resolve(17, QStringLiteral("duplicate")));
    QCoreApplication::processEvents();
    QCOMPARE(resolutionCount, 1);
}

// Guards bounded QtPromise rejection and record removal when no reply arrives.
void CppCorrectnessTest::asyncRequestTrackerRejectsMissingReplyAfterTimeout()
{
    EditorNS::AsyncRequestTracker tracker(this, 20ms);
    bool rejected = false;

    auto promise = QtPromise::QPromise<QVariant>(
        [&](const QtPromise::QPromiseResolve<QVariant>& resolve, const QtPromise::QPromiseReject<QVariant>& reject) {
            tracker.trackPromise(18, QStringLiteral("C_FUN_TIMEOUT"), resolve, reject);
        });
    promise.fail([&](const std::runtime_error&) {
        rejected = true;
        return QVariant();
    });

    QTRY_COMPARE_WITH_TIMEOUT(tracker.pendingCount(), 0, 250);
    QTRY_VERIFY_WITH_TIMEOUT(rejected, 250);
}

// Guards teardown rejection of pending QtPromise requests.
void CppCorrectnessTest::asyncRequestTrackerRejectsPendingPromisesOnDestruction()
{
    bool rejected = false;
    auto* tracker = new EditorNS::AsyncRequestTracker(this, 100ms);

    auto promise = QtPromise::QPromise<QVariant>(
        [&](const QtPromise::QPromiseResolve<QVariant>& resolve, const QtPromise::QPromiseReject<QVariant>& reject) {
            tracker->trackPromise(19, QStringLiteral("C_FUN_DESTROY"), resolve, reject);
        });
    promise.fail([&](const std::runtime_error&) {
        rejected = true;
        return QVariant();
    });

    QCOMPARE(tracker->pendingCount(), 1);
    delete tracker;
    QTRY_VERIFY_WITH_TIMEOUT(rejected, 250);
}

// Ensures rejectAll() settles pending requests in the order of their IDs, i.e. in the order they were sent.
// QHash iterates in an order that depends on a hash seed chosen at random for every process, so before the
// fix the order changed from run to run.
void CppCorrectnessTest::asyncRequestTrackerRejectsAllInRequestOrder()
{
    constexpr unsigned int requestCount = 20;
    EditorNS::AsyncRequestTracker tracker(this, 10s);
    QList<unsigned int> rejectedIds;
    QList<QtPromise::QPromise<QVariant>> promises;

    for (unsigned int id = 1; id <= requestCount; ++id) {
        auto promise = QtPromise::QPromise<QVariant>([&tracker, id](const QtPromise::QPromiseResolve<QVariant>& resolve,
                                                         const QtPromise::QPromiseReject<QVariant>& reject) {
            tracker.trackPromise(id, QStringLiteral("C_FUN_ORDER"), resolve, reject);
        });
        // Rejection handlers run from the event loop, in the order the promises were rejected.
        promises.append(promise.fail([&rejectedIds, id](const std::runtime_error&) {
            rejectedIds.append(id);
            return QVariant();
        }));
    }

    tracker.rejectAll();

    QList<unsigned int> expectedIds;
    for (unsigned int id = 1; id <= requestCount; ++id)
        expectedIds.append(id);
    QTRY_COMPARE_WITH_TIMEOUT(rejectedIds.size(), expectedIds.size(), 250);
    QCOMPARE(rejectedIds, expectedIds);
}

// Ensures a page that loads but never reports J_EVT_READY, e.g. after a script error, is reported once the ready
// timeout has passed. Before, such a tab stayed empty without any message.
void CppCorrectnessTest::editorPageWatchReportsPageThatNeverGetsReady()
{
    EditorNS::EditorPageWatch watch(20ms, this);
    QSignalSpy failures(&watch, &EditorNS::EditorPageWatch::failed);

    watch.pageLoading();
    watch.pageLoaded(true);

    QTRY_COMPARE_WITH_TIMEOUT(failures.size(), 1, 1000);
    QCOMPARE(failures.first().first().value<EditorNS::EditorPageWatch::Failure>(),
        EditorNS::EditorPageWatch::Failure::NotReadyInTime);
    QVERIFY(watch.hasFailed());
}

// Ensures a page that cannot be loaded is reported at once and only once, and that a reload that becomes ready ends
// the failure, so that the banner goes away.
void CppCorrectnessTest::editorPageWatchReportsFailedLoadOnceAndRecovery()
{
    EditorNS::EditorPageWatch watch(20ms, this);
    QSignalSpy failures(&watch, &EditorNS::EditorPageWatch::failed);
    QSignalSpy recoveries(&watch, &EditorNS::EditorPageWatch::recovered);

    watch.pageLoading();
    watch.pageLoaded(false);
    QCOMPARE(failures.size(), 1);
    QCOMPARE(failures.first().first().value<EditorNS::EditorPageWatch::Failure>(),
        EditorNS::EditorPageWatch::Failure::LoadFailed);

    // The ready timeout passes as well, but the failure is reported only once.
    QTest::qWait(60);
    QCOMPARE(failures.size(), 1);

    // The user reloads; the page loads and becomes ready.
    watch.pageLoading();
    watch.pageLoaded(true);
    watch.pageReady();
    QCOMPARE(recoveries.size(), 1);
    QVERIFY(!watch.hasFailed());
    QTest::qWait(60);
    QCOMPARE(failures.size(), 1);
}

// Ensures a page that becomes ready in time is never reported, even after the ready timeout has passed.
void CppCorrectnessTest::editorPageWatchAcceptsPageReadyInTime()
{
    EditorNS::EditorPageWatch watch(20ms, this);
    QSignalSpy failures(&watch, &EditorNS::EditorPageWatch::failed);
    QSignalSpy recoveries(&watch, &EditorNS::EditorPageWatch::recovered);

    watch.pageLoading();
    watch.pageLoaded(true);
    watch.pageReady();
    QTest::qWait(60);

    QCOMPARE(failures.size(), 0);
    QCOMPARE(recoveries.size(), 0);
    QVERIFY(!watch.hasFailed());
}

void CppCorrectnessTest::cancellationRequestsInterruptionAndStopsFilesystemSearch()
{
    SearchConfig config;
    config.searchScope = SearchConfig::ScopeFileSystem;

    QTemporaryDir temporaryDirectory;
    QVERIFY(temporaryDirectory.isValid());

    const QByteArray fileContents = QByteArrayLiteral("searchable text\n") + QByteArray(64 * 1024, 'x');
    for (int fileIndex = 0; fileIndex < 200; ++fileIndex) {
        QFile file(temporaryDirectory.filePath(QStringLiteral("file-%1.txt").arg(fileIndex)));
        QVERIFY(file.open(QIODevice::WriteOnly));
        QCOMPARE(file.write(fileContents), qint64(fileContents.size()));
    }

    config.directory = temporaryDirectory.path();
    config.filePattern = QStringLiteral("*.txt");
    config.searchString = QStringLiteral("searchable");

    FileSearcher* searcher = FileSearcher::prepareAsyncSearch(config);
    searcher->start();
    QTRY_VERIFY_WITH_TIMEOUT(searcher->isRunning(), 1000);
    searcher->cancel();
    QVERIFY(searcher->isInterruptionRequested());
    QVERIFY(searcher->wait(2000));
    QVERIFY(searcher->getResult().results.size() < 200);
    delete searcher;
}

// Ensures cancel(), called from the GUI thread while the replacer runs, stops it before the next file. cancel()
// used to set a plain bool that the worker thread read without synchronization, a data race; it now uses
// QThread's interruption flag like FileSearcher.
void CppCorrectnessTest::fileReplacerStopsAfterCancelFromAnotherThread()
{
    QTemporaryDir directory;
    QVERIFY(directory.isValid());

    constexpr int fileCount = 30;
    SearchConfig config;
    config.searchString = QStringLiteral("foo");
    SearchResult searchResult;
    for (int i = 0; i < fileCount; ++i) {
        const QString path = directory.filePath(QStringLiteral("file-%1.txt").arg(i));
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write("foo\n");
        DocResult matches = FileSearcher::searchPlainText(config, QStringLiteral("foo\n"));
        matches.docType = DocResult::TypeFile;
        matches.fileName = path;
        searchResult.results.append(matches);
    }

    FileReplacer replacer(searchResult, QStringLiteral("bar"));

    // resultProgress() is emitted from the worker thread after every 10th file. A direct connection holds the
    // worker there until the GUI thread has called cancel(), so the cancellation lands while the thread runs.
    std::promise<void> progressReported;
    std::future<void> progressFuture = progressReported.get_future();
    std::promise<void> cancelled;
    std::shared_future<void> cancelledFuture = cancelled.get_future().share();
    std::atomic<bool> isFirstProgress{true};
    connect(
        &replacer,
        &FileReplacer::resultProgress,
        &replacer,
        [&](int, int) {
            if (!isFirstProgress.exchange(false))
                return;
            progressReported.set_value();
            cancelledFuture.wait();
        },
        Qt::DirectConnection);

    replacer.start();
    QCOMPARE(progressFuture.wait_for(10s), std::future_status::ready);
    replacer.cancel();
    cancelled.set_value();
    QVERIFY(replacer.wait(10000));

    // Files 1-10 were processed (the 10th after the progress signal); the remaining 20 must be untouched. Only
    // untouched files are counted, so the check does not depend on the replacement itself.
    int untouchedFiles = 0;
    for (int i = 0; i < fileCount; ++i) {
        QFile file(directory.filePath(QStringLiteral("file-%1.txt").arg(i)));
        QVERIFY(file.open(QIODevice::ReadOnly));
        untouchedFiles += file.readAll() == "foo\n" ? 1 : 0;
    }
    QCOMPARE(untouchedFiles, fileCount - 10);
}

void CppCorrectnessTest::searchPlainText_handlesContentEndingInLf()
{
    SearchConfig config;
    config.searchString = "needle";

    const DocResult result = FileSearcher::searchPlainText(config, "needle\n");

    QCOMPARE(result.results.size(), 1);
    QCOMPARE(result.results.constFirst().lineNumber, 1);
}

// Ensures a search result notices when the searched text changed, so replace does not use stale positions.
void CppCorrectnessTest::unescapeKeepsUnknownEscapes_data()
{
    QTest::addColumn<QString>("typed");
    QTest::addColumn<QString>("expected");

    QTest::newRow("control characters") << "a\\tb\\nc" << "a\tb\nc";
    QTest::newRow("escaped backslash") << "C:\\\\dir" << "C:\\dir";
    QTest::newRow("code points") << "\\x41\\u00e9" << QString("A") + QChar(0xE9);
    QTest::newRow("unknown escape keeps its character") << "\\1 and \\q" << "\\1 and \\q";
    QTest::newRow("backslash at the end") << "end\\" << "end\\";
    QTest::newRow("short code point stays") << "\\x4" << "\\x4";
}

// Ensures "special characters" replacements keep what they do not understand. Before the fix an unknown escape lost
// the character after the backslash ("\1" became "\"), and a backslash at the very end read past the string.
void CppCorrectnessTest::unescapeKeepsUnknownEscapes()
{
    QFETCH(QString, typed);
    QFETCH(QString, expected);

    QCOMPARE(SearchString::unescape(typed), expected);
}

void CppCorrectnessTest::regexReplacementKeepsBackReferences_data()
{
    QTest::addColumn<QString>("typed");
    QTest::addColumn<QString>("expected");

    QTest::newRow("new line between groups") << "\\1\\n\\2" << "\\1\n\\2";
    QTest::newRow("tab") << "a\\tb" << "a\tb";
    QTest::newRow("escaped backslash stays") << "\\\\1" << "\\\\1";
    QTest::newRow("plain text") << "pin" << "pin";
}

// Ensures "\n" and "\t" in a regular expression replacement become line breaks and tabs, while back references such
// as "\1" stay for the editor page to resolve. Before the fix regex replacements were not unescaped at all.
void CppCorrectnessTest::regexReplacementKeepsBackReferences()
{
    QFETCH(QString, typed);
    QFETCH(QString, expected);

    QCOMPARE(SearchString::unescapeRegexReplacement(typed), expected);
}

void CppCorrectnessTest::searchResultDetectsChangedContent()
{
    SearchConfig config;
    config.searchString = QStringLiteral("foo");
    config.searchMode = SearchConfig::ModePlainText;
    const QString searched = QStringLiteral("foo bar foo");

    const DocResult plain = FileSearcher::searchPlainText(config, searched);
    QVERIFY(plain.isUpToDateWith(searched));
    // Same length and the same matches, but a different character in between still counts as a change.
    QVERIFY(!plain.isUpToDateWith(QStringLiteral("foo baz foo")));
    QVERIFY(!plain.isUpToDateWith(QStringLiteral("x foo bar foo")));

    const DocResult regex = FileSearcher::searchRegExp(QRegularExpression(QStringLiteral("f(o+)")), searched);
    QVERIFY(regex.isUpToDateWith(searched));
    QVERIFY(!regex.isUpToDateWith(QStringLiteral("foo bar fo")));
}

// A bus name for one D-Bus test, unique to this process, so that no test reaches a real Notepadqq on the session bus.
static QString testServiceName(const QString& test)
{ return QStringLiteral("com.notepadqq.NotepadqqTest.p%1.%2").arg(QCoreApplication::applicationPid()).arg(test); }

// A connection of its own to the session bus; the tests use two, one per simulated process.
static QDBusConnection testConnection(const QString& name)
{ return QDBusConnection::connectToBus(QDBusConnection::SessionBus, name); }

// Plays the running Notepadqq: a DBusActivation on a thread of its own. sendToRunningInstance() waits without an event
// loop, so in a single test process only a second thread can answer, just as another process would.
class RunningInstance {
public:
    RunningInstance(const QDBusConnection& connection, const QString& serviceName)
        : activation(new DBusActivation(connection, serviceName))
    {
    }

    ~RunningInstance()
    {
        // The instance belongs to its thread once started; it has to be deleted there.
        if (!thread.isRunning()) {
            delete activation;
            return;
        }
        QMetaObject::invokeMethod(activation, [this] { delete activation; }, Qt::BlockingQueuedConnection);
        thread.quit();
        thread.wait();
    }

    // Registers the instance and starts answering calls on its thread.
    bool start()
    {
        if (!activation->registerInstance())
            return false;
        activation->moveToThread(&thread);
        thread.start();
        return true;
    }

    DBusActivation* activation;
    QThread thread;
};

// Ensures a newly started process hands its command line to the running instance over the session bus and does not
// need the local socket. Before, the D-Bus path existed but was never compiled.
void CppCorrectnessTest::dbusActivationHandsCommandLineToRunningInstance()
{
    if (!QDBusConnection::sessionBus().isConnected())
        QSKIP("No D-Bus session bus");
    const QString serviceName = testServiceName("Handover");
    QDBusConnection primaryConnection = testConnection("nqq-test-handover-primary");
    QDBusConnection clientConnection = testConnection("nqq-test-handover-client");

    QStringList receivedDirectories;
    QList<QStringList> receivedCommandLines;
    {
        RunningInstance running(primaryConnection, serviceName);
        // The signal is emitted on the instance's thread; queue it to this one, where the lists live.
        connect(
            running.activation,
            &DBusActivation::receivedArguments,
            this,
            [&](const QString& workingDirectory, const QStringList& arguments) {
                receivedDirectories.append(workingDirectory);
                receivedCommandLines.append(arguments);
            },
            Qt::QueuedConnection);
        QVERIFY(running.start());

        DBusActivation client(clientConnection, serviceName);
        QVERIFY(client.sendToRunningInstance("/home/user/projects", {"notepadqq", "notes.txt"}));
        QTRY_COMPARE(receivedCommandLines.size(), 1);
    }

    QCOMPARE(receivedDirectories, QStringList({"/home/user/projects"}));
    QCOMPARE(receivedCommandLines.first(), QStringList({"notepadqq", "notes.txt"}));
    QDBusConnection::disconnectFromBus("nqq-test-handover-primary");
    QDBusConnection::disconnectFromBus("nqq-test-handover-client");
}

// Ensures a process finds out at once that no instance runs, so that it becomes the running instance itself.
void CppCorrectnessTest::dbusActivationFindsNoRunningInstance()
{
    if (!QDBusConnection::sessionBus().isConnected())
        QSKIP("No D-Bus session bus");
    QDBusConnection clientConnection = testConnection("nqq-test-none-client");

    DBusActivation client(clientConnection, testServiceName("Nobody"));
    QElapsedTimer elapsed;
    elapsed.start();

    QVERIFY(!client.sendToRunningInstance("/tmp", {"notepadqq"}));
    // The bus answers at once that the name has no owner; the five seconds for a busy instance do not apply.
    QVERIFY(elapsed.elapsed() < 2000);
    QDBusConnection::disconnectFromBus("nqq-test-none-client");
}

// Ensures only one process can become the running instance; the second one falls back to handing over its command
// line.
void CppCorrectnessTest::dbusActivationLetsOnlyOneInstanceRegister()
{
    if (!QDBusConnection::sessionBus().isConnected())
        QSKIP("No D-Bus session bus");
    const QString serviceName = testServiceName("Twice");
    QDBusConnection firstConnection = testConnection("nqq-test-twice-first");
    QDBusConnection secondConnection = testConnection("nqq-test-twice-second");

    DBusActivation first(firstConnection, serviceName);
    DBusActivation second(secondConnection, serviceName);

    QVERIFY(first.registerInstance());
    QVERIFY(!second.registerInstance());
    QDBusConnection::disconnectFromBus("nqq-test-twice-first");
    QDBusConnection::disconnectFromBus("nqq-test-twice-second");
}

// Ensures a call without a command line, which no Notepadqq process sends, opens nothing.
void CppCorrectnessTest::dbusActivationIgnoresEmptyCommandLine()
{
    DBusActivation activation(QDBusConnection(QStringLiteral("nqq-test-not-connected")), testServiceName("Empty"));
    int received = 0;
    connect(&activation, &DBusActivation::receivedArguments, this, [&received] { ++received; });

    QTest::ignoreMessage(QtWarningMsg, "Ignored a D-Bus activation without a command line.");
    activation.receive("/tmp", {});

    QCOMPARE(received, 0);
}

void CppCorrectnessTest::linePositions_data()
{
    QTest::addColumn<QString>("data");
    QTest::addColumn<std::vector<qsizetype>>("expected");

    QTest::newRow("empty") << "" << std::vector<qsizetype>({0, 0});
    QTest::newRow("no-line-break") << "abc" << std::vector<qsizetype>({0, 3});
    QTest::newRow("terminal-lf") << "abc\n" << std::vector<qsizetype>({0, 4, 4});
    QTest::newRow("terminal-cr") << "abc\r" << std::vector<qsizetype>({0, 4, 4});
    QTest::newRow("crlf") << "a\r\nb" << std::vector<qsizetype>({0, 3, 4});
}

void CppCorrectnessTest::linePositions()
{
    QFETCH(QString, data);
    QFETCH(std::vector<qsizetype>, expected);

    QCOMPARE(SearchHelpers::linePositions(data), expected);
}

// Guards that a dark editor theme colors window, text and selection, and lifts controls off the background.
void CppCorrectnessTest::themePaletteUsesEditorColorsOnDarkTheme()
{
    const QColor background(40, 40, 40);
    const QColor foreground(235, 219, 178);
    const QColor selection(80, 73, 69);
    const QColor link(250, 189, 47);

    const QPalette palette = UiThemePalette::fromEditorColors({background, foreground, selection, link});

    QCOMPARE(palette.color(QPalette::Window), background);
    QCOMPARE(palette.color(QPalette::Base), background);
    QCOMPARE(palette.color(QPalette::WindowText), foreground);
    QCOMPARE(palette.color(QPalette::ButtonText), foreground);
    QVERIFY(palette.color(QPalette::Button).lightness() > background.lightness());
    QCOMPARE(palette.color(QPalette::Highlight), selection);
#if QT_VERSION >= QT_VERSION_CHECK(6, 6, 0)
    QCOMPARE(palette.color(QPalette::Accent), selection);
#endif
    QCOMPARE(palette.color(QPalette::Link), link);

    const QColor disabledText = palette.color(QPalette::Disabled, QPalette::WindowText);
    QVERIFY(disabledText.lightness() < foreground.lightness());
    QVERIFY(disabledText.lightness() > background.lightness());
}

// Guards that a light editor theme darkens controls instead of lightening them into the white background.
void CppCorrectnessTest::themePaletteDarkensControlsOnLightTheme()
{
    const QColor background(255, 255, 255);
    const QPalette palette = UiThemePalette::fromEditorColors({background, QColor(0, 0, 0), QColor(), QColor()});

    QVERIFY(palette.color(QPalette::Button).lightness() < background.lightness());
}

// Guards that the palette sets every color role itself. A role left unset would be filled in from the desktop
// palette, so the user interface would look different on every desktop instead of following the theme.
void CppCorrectnessTest::themePaletteSetsEveryRole()
{
    const QPalette palette =
        UiThemePalette::fromEditorColors({QColor(40, 33, 28), QColor(157, 155, 151), QColor(), QColor()});

    for (const QPalette::ColorGroup group : {QPalette::Active, QPalette::Inactive, QPalette::Disabled}) {
        for (int role = 0; role < QPalette::NColorRoles; ++role) {
            if (role == QPalette::NoRole) {
                continue;
            }
            QVERIFY2(palette.isBrushSet(group, static_cast<QPalette::ColorRole>(role)),
                qPrintable(QString("group %1, role %2 falls back to the desktop").arg(group).arg(role)));
        }
    }
}

// Guards the fallbacks for an editor that reports no selection or link color: both are derived from the theme's
// own colors instead of the desktop's accent.
void CppCorrectnessTest::themePaletteFallsBackWithoutSelectionAndLink()
{
    const QColor background(40, 40, 40);
    const QColor foreground(235, 219, 178);

    const QPalette palette = UiThemePalette::fromEditorColors({background, foreground, QColor(), QColor()});

    QVERIFY(palette.color(QPalette::Highlight) != background);
    QVERIFY(palette.color(QPalette::Highlight).lightness() > background.lightness());
    QVERIFY(palette.color(QPalette::Highlight).lightness() < foreground.lightness());
    QCOMPARE(palette.color(QPalette::Link), palette.color(QPalette::WindowText));
}

void CppCorrectnessTest::themePaletteRaisesLowContrastText_data()
{
    QTest::addColumn<QColor>("background");
    QTest::addColumn<QColor>("foreground");
    QTest::addColumn<QColor>("selection");
    QTest::addColumn<QColor>("link");

    // Real colors reported by bundled CodeMirror themes. yeti and duotone-dark give the editor a deliberately faint
    // base text color (1.36:1 and 2.72:1), because the code itself is drawn with token colors; their link colors are
    // just as faint. railscasts selects text with a color almost equal to its background (1.02:1). cobalt selects
    // with a mid-tone orange on which neither white nor black text reaches 7:1, so the selection itself must move.
    QTest::newRow("yeti (light)") << QColor(0xec, 0xea, 0xe8) << QColor(0xd1, 0xc9, 0xc0) << QColor(0xdc, 0xd8, 0xd2)
                                  << QColor(0xd1, 0xc9, 0xc0);
    QTest::newRow("duotone-dark (dark)") << QColor(0x2a, 0x27, 0x34) << QColor(0x6c, 0x67, 0x83)
                                         << QColor(0x54, 0x51, 0x67) << QColor(0x6c, 0x67, 0x83);
    QTest::newRow("railscasts (dark)") << QColor(0x2b, 0x2b, 0x2b) << QColor(0xf4, 0xf1, 0xed)
                                       << QColor(0x27, 0x29, 0x35) << QColor(0xb6, 0xb3, 0xeb);
    QTest::newRow("cobalt (dark)") << QColor(0x00, 0x22, 0x40) << QColor(0xff, 0xff, 0xff) << QColor(0xb3, 0x65, 0x39)
                                   << QColor(0x84, 0x5d, 0xc4);
}

// Guards that every text role reaches WCAG AAA (7:1) on the surface it is drawn on, that disabled and placeholder
// text stay readable (3:1) while still looking different from enabled text, and that a selection stands out from
// the background (1.5:1).
void CppCorrectnessTest::themePaletteRaisesLowContrastText()
{
    QFETCH(QColor, background);
    QFETCH(QColor, foreground);
    QFETCH(QColor, selection);
    QFETCH(QColor, link);

    const QPalette palette = UiThemePalette::fromEditorColors({background, foreground, selection, link});
    auto contrast = [&palette](QPalette::ColorRole text, QPalette::ColorRole surface) {
        return UiThemePalette::contrastRatio(palette.color(text), palette.color(surface));
    };

    // The editor background itself must stay untouched: only the colors drawn on it may be corrected.
    QCOMPARE(palette.color(QPalette::Window), background);

    const double minimumText = 7.0;
    QVERIFY(contrast(QPalette::WindowText, QPalette::Window) >= minimumText);
    QVERIFY(contrast(QPalette::ButtonText, QPalette::Button) >= minimumText);
    QVERIFY(contrast(QPalette::Text, QPalette::AlternateBase) >= minimumText);
    QVERIFY(contrast(QPalette::HighlightedText, QPalette::Highlight) >= minimumText);
    QVERIFY(contrast(QPalette::Link, QPalette::Base) >= minimumText);

    // A selected menu entry or list row must be recognisable as such.
    QVERIFY(contrast(QPalette::Highlight, QPalette::Window) >= 1.5);

    // Disabled text: readable, yet visibly weaker than the enabled text.
    const double minimumMuted = 3.0;
    const QColor disabled = palette.color(QPalette::Disabled, QPalette::WindowText);
    const QColor window = palette.color(QPalette::Window);
    QVERIFY(UiThemePalette::contrastRatio(disabled, window) >= minimumMuted);
    QVERIFY(UiThemePalette::contrastRatio(disabled, window) < contrast(QPalette::WindowText, QPalette::Window));
    QVERIFY(contrast(QPalette::PlaceholderText, QPalette::Base) >= minimumMuted);
}

// Guards the WCAG 2 contrast formula against its two reference points: black on white and a color on itself.
void CppCorrectnessTest::themeContrastRatioMatchesWcag()
{
    QCOMPARE(qRound(UiThemePalette::contrastRatio(Qt::black, Qt::white) * 100), 2100);
    QCOMPARE(qRound(UiThemePalette::contrastRatio(Qt::white, Qt::black) * 100), 2100);
    QCOMPARE(UiThemePalette::contrastRatio(QColor(0x9c, 0x8e, 0x78), QColor(0x9c, 0x8e, 0x78)), 1.0);
}

// Guards the KDE color scheme handed to styles like Breeze. Breeze draws hovered menu entries and focus frames with
// the scheme's decoration colors instead of the Qt palette, so without them the desktop's accent color would show up
// in an otherwise themed user interface.
void CppCorrectnessTest::themeColorSchemeCarriesThemeColorsForKde()
{
    const QPalette palette = UiThemePalette::fromEditorColors(
        {QColor(0x28, 0x21, 0x1c), QColor(0x9d, 0x9b, 0x97), QColor(0x36, 0x31, 0x2e), QColor(0x9b, 0x85, 0x9d)});
    auto rgb = [&palette](QPalette::ColorRole role) {
        const QColor color = palette.color(role);
        return QString("%1,%2,%3").arg(color.red()).arg(color.green()).arg(color.blue());
    };

    const QString scheme = UiThemePalette::toKdeColorScheme(palette);

    // Every color set Breeze reads must be present, each with the theme's surface and text color.
    for (const char* set : {"Window", "View", "Button", "Selection", "Tooltip", "Header", "Complementary"}) {
        QVERIFY2(scheme.contains(QString("[Colors:%1]\n").arg(QLatin1String(set))), set);
    }
    QVERIFY(scheme.contains("[Colors:Window]\nBackgroundNormal=" + rgb(QPalette::Window) + "\n"));
    QVERIFY(scheme.contains("ForegroundNormal=" + rgb(QPalette::WindowText) + "\n"));
    QVERIFY(scheme.contains("[Colors:Selection]\nBackgroundNormal=" + rgb(QPalette::Highlight) + "\n"));

    // The decoration colors Breeze uses for hover and focus are the theme's selection, never left to the desktop.
    QCOMPARE(scheme.count("DecorationFocus=" + rgb(QPalette::Highlight) + "\n"), 7);
    QCOMPARE(scheme.count("DecorationHover=" + rgb(QPalette::Highlight) + "\n"), 7);
}

// Ensures the stand-in for a page that is not loaded yet answers like the page after the commands it recorded, and
// hands them over in order, so that the page reaches the same state when it loads.
void CppCorrectnessTest::deferredPageStateStandsInForThePage()
{
    EditorNS::DeferredPageState state;
    QVERIFY(EditorNS::DeferredPageState::isCommand("C_CMD_SET_VALUE"));
    QVERIFY(!EditorNS::DeferredPageState::isCommand("C_FUN_GET_VALUE"));

    // A file as DocEngine loads it: the text, a fresh history, clean; then where the session left the cursor.
    state.record("C_CMD_SET_VALUE", QString("first\r\nsecond\rthird"));
    state.record("C_CMD_CLEAR_HISTORY", QVariant());
    state.record("C_CMD_MARK_CLEAN", QVariant());
    state.record("C_CMD_SET_CURSOR", QVariantList{2, 3});
    state.record("C_CMD_SET_SCROLL_POS", QVariantList{0, 40});
    QCOMPARE(state.answer("C_FUN_GET_VALUE"), std::optional<QVariant>(QString("first\nsecond\nthird")));
    QCOMPARE(state.answer("C_FUN_IS_CLEAN"), std::optional<QVariant>(true));
    QCOMPARE(state.answer("C_FUN_GET_CURSOR"), std::optional<QVariant>(QVariantList{2, 3}));
    QCOMPARE(state.answer("C_FUN_GET_SCROLL_POS"), std::optional<QVariant>(QVariantList{0, 40}));
    QCOMPARE(state.answer("C_FUN_GET_HISTORY_GENERATION"), std::optional<QVariant>(1));

    // A size of 0 keeps the size, as the page does for "indent with tabs" without a width.
    state.record("C_CMD_SET_INDENTATION_MODE", QVariantMap{{"useTabs", false}, {"size", 2}});
    state.record("C_CMD_SET_INDENTATION_MODE", QVariantMap{{"useTabs", true}, {"size", 0}});
    QCOMPARE(state.answer("C_FUN_GET_INDENTATION_MODE"),
        std::optional<QVariant>(QVariantMap({{"useTabs", true}, {"size", 2}})));

    // A cached document is dirty, and changing it is a new history generation.
    state.record("C_CMD_MARK_DIRTY", QVariant());
    QCOMPARE(state.answer("C_FUN_IS_CLEAN"), std::optional<QVariant>(false));
    QCOMPARE(state.answer("C_FUN_GET_HISTORY_GENERATION"), std::optional<QVariant>(2));

    // Only the page knows the selection; the editor has to load it for that.
    QCOMPARE(state.answer("C_FUN_GET_SELECTIONS"), std::optional<QVariant>());

    QStringList replayed;
    for (const EditorNS::DeferredPageState::Command& command : state.takeCommands())
        replayed.append(command.message);
    QCOMPARE(replayed,
        QStringList({"C_CMD_SET_VALUE",
            "C_CMD_CLEAR_HISTORY",
            "C_CMD_MARK_CLEAN",
            "C_CMD_SET_CURSOR",
            "C_CMD_SET_SCROLL_POS",
            "C_CMD_SET_INDENTATION_MODE",
            "C_CMD_SET_INDENTATION_MODE",
            "C_CMD_MARK_DIRTY"}));
    QVERIFY(state.takeCommands().isEmpty());
}

// Ensures the stand-in for a page that is not loaded yet keeps bookmarks as the page does: a session gives them back
// before the tab is shown, F2 and Shift+F2 move the cursor between them with wrapping, and new text drops them.
void CppCorrectnessTest::deferredPageStateKeepsBookmarks()
{
    EditorNS::DeferredPageState state;
    const auto bookmarks = [&state] { return state.answer("C_FUN_GET_BOOKMARKS"); };
    const auto cursor = [&state] { return state.answer("C_FUN_GET_CURSOR"); };

    // Five lines; the session's line 9 lies past the end and its line 3 comes twice, as the page would drop both.
    state.record("C_CMD_SET_VALUE", QString("a\nb\nc\nd\ne"));
    state.record("C_CMD_SET_BOOKMARKS", QVariantList{3, 1, 9, 3});
    QCOMPARE(bookmarks(), std::optional<QVariant>(QVariantList({1, 3})));

    // Toggling on line 4 adds it in order; toggling on line 1 removes that one.
    state.record("C_CMD_SET_CURSOR", QVariantList{4, 0});
    state.record("C_CMD_TOGGLE_BOOKMARK", QVariant());
    QCOMPARE(bookmarks(), std::optional<QVariant>(QVariantList({1, 3, 4})));
    state.record("C_CMD_SET_CURSOR", QVariantList{1, 0});
    state.record("C_CMD_TOGGLE_BOOKMARK", QVariant());
    QCOMPARE(bookmarks(), std::optional<QVariant>(QVariantList({3, 4})));

    // From line 1, "next" goes to 3, then 4, then wraps to 3; "previous" from 3 wraps to 4.
    state.record("C_CMD_NEXT_BOOKMARK", QVariant());
    QCOMPARE(cursor(), std::optional<QVariant>(QVariantList({3, 0})));
    state.record("C_CMD_NEXT_BOOKMARK", QVariant());
    QCOMPARE(cursor(), std::optional<QVariant>(QVariantList({4, 0})));
    state.record("C_CMD_NEXT_BOOKMARK", QVariant());
    QCOMPARE(cursor(), std::optional<QVariant>(QVariantList({3, 0})));
    state.record("C_CMD_PREVIOUS_BOOKMARK", QVariant());
    QCOMPARE(cursor(), std::optional<QVariant>(QVariantList({4, 0})));

    state.record("C_CMD_CLEAR_BOOKMARKS", QVariant());
    QCOMPARE(bookmarks(), std::optional<QVariant>(QVariantList()));

    // Without bookmarks, "next" leaves the cursor where it is; new text starts without bookmarks.
    state.record("C_CMD_NEXT_BOOKMARK", QVariant());
    QCOMPARE(cursor(), std::optional<QVariant>(QVariantList({4, 0})));
    state.record("C_CMD_SET_BOOKMARKS", QVariantList{0});
    state.record("C_CMD_SET_VALUE", QString("new"));
    QCOMPARE(bookmarks(), std::optional<QVariant>(QVariantList()));
}

// Ensures the stand-in for a page that is not loaded yet puts a large text back together from its blocks, as the page
// does: the blocks of C_CMD_ADD_VALUE_BLOCK come first, C_CMD_SET_VALUE brings the last one.
void CppCorrectnessTest::deferredPageStateJoinsValueBlocks()
{
    EditorNS::DeferredPageState state;
    state.record("C_CMD_ADD_VALUE_BLOCK", QString("first line\n"));
    state.record("C_CMD_ADD_VALUE_BLOCK", QString("second "));
    state.record("C_CMD_SET_VALUE", QString("line"));
    QCOMPARE(state.answer("C_FUN_GET_VALUE"), std::optional<QVariant>(QString("first line\nsecond line")));

    // The next text starts afresh.
    state.record("C_CMD_SET_VALUE", QString("new"));
    QCOMPARE(state.answer("C_FUN_GET_VALUE"), std::optional<QVariant>(QString("new")));
}

// Each row is the content of a file that is UTF-8 except for some bytes of an older encoding, the text a user expects
// to see, and the encoding of those bytes. A single stray character is the hardest case: nothing else in the file
// tells which encoding it is from.
void CppCorrectnessTest::mixedUtf8KeepsEveryCharacter_data()
{
    QTest::addColumn<QByteArray>("contents");
    QTest::addColumn<QString>("expectedText");
    QTest::addColumn<QByteArray>("expectedEncoding");

    const QByteArray windows("windows-1252");
    // Qt has the Mac encoding of Central Europe only with ICU. Mac Roman has the same bytes for the German letters.
    const QTextCodec* centralEurope = QTextCodec::codecForName("MAC-CENTRALEUROPE");
    const QByteArray mac = centralEurope != nullptr ? centralEurope->name() : QByteArray("macintosh");
    const QByteArray utf8 = QByteArray("Pr\xC3\xA4sentation\n");
    const QString utf8Text = QStringLiteral("Präsentation\n");

    QTest::newRow("only UTF-8") << utf8 << utf8Text << QByteArray();
    QTest::newRow("empty") << QByteArray() << QString() << QByteArray();

    // The bytes of the reported file: Notepadqq 2.1.1 took it for a Mac file and saved "für" and "Außerdem" so.
    QTest::newRow("reported file") << utf8 +
                                          "Leistungstests f\x9Fr die Au\xA7"
                                          "erdem bez\x9Fglich\n"
                                   << utf8Text + QStringLiteral("Leistungstests für die Außerdem bezüglich\n") << mac;
    QTest::newRow("mac a umlaut") << utf8 + "ge\x8Andert" << utf8Text + QStringLiteral("geändert") << mac;
    QTest::newRow("mac o umlaut") << utf8 + "sch\x9An" << utf8Text + QStringLiteral("schön") << mac;
    QTest::newRow("mac u umlaut") << utf8 +
                                         "\x9F"
                                         "ber"
                                  << utf8Text + QStringLiteral("über") << mac;
    QTest::newRow("mac sharp s") << utf8 + "Ma\xA7 nehmen" << utf8Text + QStringLiteral("Maß nehmen") << mac;
    QTest::newRow("mac capital A umlaut") << utf8 + "\x80pfel" << utf8Text + QStringLiteral("Äpfel") << mac;
    QTest::newRow("mac capital O umlaut") << utf8 +
                                                 "\x85"
                                                 "ffnen"
                                          << utf8Text + QStringLiteral("Öffnen") << mac;
    QTest::newRow("mac capital U umlaut") << utf8 +
                                                 "\x86"
                                                 "bung"
                                          << utf8Text + QStringLiteral("Übung") << mac;
    QTest::newRow("mac roman a grave") << utf8 + "voil\x88" << utf8Text + QStringLiteral("voilà")
                                       << QByteArray("macintosh");

    QTest::newRow("windows umlauts") << utf8 +
                                            "f\xFCr Stra\xDF"
                                            "e, sch\xF6n ge\xE4ndert \xDC"
                                            "bung"
                                     << utf8Text + QStringLiteral("für Straße, schön geändert Übung") << windows;
    QTest::newRow("windows punctuation") << utf8 +
                                                "\x84Zitat\x93 \x96 don\x92t, 5 \x80, 20\xB0"
                                                "C, usw\x85"
                                         << utf8Text + QStringLiteral("„Zitat“ – don’t, 5 €, 20°C, usw…") << windows;

    // Valid sequences of every length stay, also right next to a stray byte.
    QTest::newRow("long sequences") << QByteArray("\xE2\x82\xAC \xF0\x9F\x98\x80\xFC") << QStringLiteral("€ 😀ü")
                                    << windows;
    // Not UTF-8 although they look like it: an overlong form and half of a surrogate pair. No byte may be dropped.
    QTest::newRow("invalid sequences") << QByteArray("\xC0\xAF \xED\xA0\x80")
                                       << QTextCodec::codecForName("windows-1252")->toUnicode("\xC0\xAF \xED\xA0\x80")
                                       << windows;
    // The file ends in the middle of a character.
    QTest::newRow("cut off") << QByteArray("Stra\xC3") << QStringLiteral("StraÃ") << windows;
    // The byte order mark goes; the same character within the text stays.
    QTest::newRow("byte order mark") << QByteArray(
                                            "\xEF\xBB\xBF"
                                            "f\xFCr\xEF\xBB\xBF.")
                                     << QStringLiteral("für") + QChar(0xFEFF) + QStringLiteral(".") << windows;
}

// Ensures that a file mixing UTF-8 with an older encoding shows every character and loses none (#139).
void CppCorrectnessTest::mixedUtf8KeepsEveryCharacter()
{
    QFETCH(QByteArray, contents);
    QFETCH(QString, expectedText);
    QFETCH(QByteArray, expectedEncoding);

    const MixedUtf8Text decoded = decodeMixedUtf8(contents);

    QCOMPARE(decoded.text, expectedText);
    QCOMPARE(decoded.strayEncoding, expectedEncoding);
}

// Files in an older encoding that contain valid UTF-8 sequences by chance must be read as before; mixed files must be
// recognised whatever encoding was guessed for them. The comments name the sequences that look like UTF-8.
void CppCorrectnessTest::mixedUtf8IsToldFromOlderEncodings_data()
{
    QTest::addColumn<QByteArray>("contents");
    QTest::addColumn<QByteArray>("guess");
    QTest::addColumn<bool>("isMixed");

    const QByteArray mixed(
        "Pr\xC3\xA4sentation\nTests f\x9Fr die Au\xA7"
        "enstelle\n");
    const QByteArray mixedWindows(
        "Pr\xC3\xA4sentation\nM\xFCller pr\xFC"
        "ft die \xDC"
        "bersicht f\xFCr K\xF6ln\n");
    for (const char* guess : {"ISO-8859-1", "ISO-8859-2", "ISO-8859-15", "windows-1250", "windows-1252", "macintosh"}) {
        QTest::addRow("mixed with mac, guess %s", guess) << mixed << QByteArray(guess) << true;
        QTest::addRow("mixed with windows, guess %s", guess) << mixedWindows << QByteArray(guess) << true;
    }

    const auto addOlder = [](const char* name, const char* codecName, const QString& text) {
        QTest::newRow(name) << QTextCodec::codecForName(codecName)->fromUnicode(text) << QByteArray(codecName) << false;
    };
    addOlder("german",
        "windows-1252",
        QStringLiteral("Die Größe der Straße ändert sich. Gruß´ an „Maß… groß»\n")); // ß´, ß…, ß»
    addOlder(
        "french", "windows-1252", QStringLiteral("« LE MARCHÉ » : CAFÉ® déjà FERMÉ…\n")); // É + no-break space, É®, É…
    addOlder("russian", "windows-1251", QStringLiteral("Лёд и Тёма: «ВСЁ ТАСС» ёлка, Пётр.\n")); // Лё, Тё, С»
    addOlder("russian koi8", "KOI8-R", QStringLiteral("её моё всё, ещё ёлка и Пётр\n"));         // её, оё, сё
    addOlder("polish", "ISO-8859-2", QStringLiteral("Zażółć gęślą jaźń, ŁÓDŹ Śląsk\n"));
    addOlder("thai", "TIS-620", QStringLiteral("เรากินข้าวที่บ้าน และเดินเล่น\n")); // เรา, เดิ
    addOlder("chinese", "GB18030", QStringLiteral("这是中文文本，用于测试编码检测。\n"));
    addOlder("japanese", "Shift_JIS", QStringLiteral("これは日本語のテキストです。ｶﾀｶﾅ\n"));
    QTest::newRow("no UTF-8 at all") << QByteArray("f\xFCr\n") << QByteArray("ISO-8859-1") << false;
}

// Ensures that only files mixing UTF-8 with another encoding are read as such (#139).
void CppCorrectnessTest::mixedUtf8IsToldFromOlderEncodings()
{
    QFETCH(QByteArray, contents);
    QFETCH(QByteArray, guess);
    QFETCH(bool, isMixed);

    const QTextCodec* codec = QTextCodec::codecForName(guess);
    if (codec == nullptr)
        QSKIP("Qt was built without this encoding");

    QCOMPARE(isMixedUtf8(contents, *codec), isMixed);
}

void CppCorrectnessTest::valueBlocksRejoinTheText_data()
{
    QTest::addColumn<QString>("text");
    QTest::addColumn<int>("maxBlockSize");
    QTest::addColumn<QStringList>("expected");

    QTest::newRow("empty") << QString() << 10 << QStringList({QString()});
    QTest::newRow("fits") << "short text" << 10 << QStringList({"short text"});
    // A block ends after a line break in its last eighth.
    const QString lineA = QString(75, 'a') + "\n";
    const QString lineB = QString(75, 'b') + "\n";
    QTest::newRow("at line breaks") << lineA + lineB + "ccccc" << 80 << QStringList({lineA, lineB, "ccccc"});
    // A single long line is cut at the limit.
    QTest::newRow("long line") << QString(25, 'x') << 10 << QStringList({QString(10, 'x'), QString(10, 'x'), "xxxxx"});
    // Never between the halves of a surrogate pair: the 😀 moves to the next block whole.
    QTest::newRow("surrogate pair") << QString(9, 'x') + QString::fromUtf8("😀") + "yy" << 10
                                    << QStringList({QString(9, 'x'), QString::fromUtf8("😀") + "yy"});
    // Never between \r and \n, which the page would read as two line breaks.
    QTest::newRow("windows line break") << QString(9, 'x') + "\r\nyyy" << 10
                                        << QStringList({QString(9, 'x'), "\r\nyyy"});
}

// Ensures a document's text is split into blocks that give it back when joined, end at line breaks where they can,
// and never cut a character in two or a Windows line break in half.
void CppCorrectnessTest::valueBlocksRejoinTheText()
{
    QFETCH(QString, text);
    QFETCH(int, maxBlockSize);
    QFETCH(QStringList, expected);

    const QStringList blocks = EditorNS::splitIntoBlocks(text, maxBlockSize);
    QCOMPARE(blocks, expected);
    QCOMPARE(blocks.join(QString()), text);
}

// Writes bytes to a file of a temporary directory and returns its path; empty if it cannot be written.
static QString writeTestFile(const QTemporaryDir& directory, const QString& name, const QByteArray& bytes)
{
    QFile file(directory.filePath(name));
    if (!file.open(QIODevice::WriteOnly) || file.write(bytes) != bytes.size())
        return QString();
    return file.fileName();
}

// Ensures the large file viewer's model finds the lines of a file as the editor would show them: \n and \r\n line
// breaks, an empty last line after a final break, a byte order mark left out, and lines decoded in the file's
// encoding, UTF-8 or Latin-1.
void CppCorrectnessTest::largeFileDocumentIndexesLines()
{
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    QTextCodec* utf8 = QTextCodec::codecForName("UTF-8");

    LargeFileDocument windows;
    QVERIFY(windows.open(writeTestFile(directory,
                             "crlf.txt",
                             "\xEF\xBB\xBF"
                             "first\r\nsecond\r\n"),
        utf8,
        3));
    QCOMPARE(windows.lineCount(), 3);
    QCOMPARE(windows.lineText(0), QString("first"));
    QCOMPARE(windows.lineText(1), QString("second"));
    QCOMPARE(windows.lineText(2), QString());
    QCOMPARE(windows.lineText(3), QString());
    QCOMPARE(windows.lineEnding(), QString("\r\n"));
    QCOMPARE(windows.longestLineBytes(), 7);

    LargeFileDocument latin1;
    QVERIFY(latin1.open(writeTestFile(directory, "latin1.txt", QByteArray("Gr\xF6\xDF") + "e\nT\xFCr"),
        QTextCodec::codecForName("ISO-8859-1"),
        0));
    QCOMPARE(latin1.lineCount(), 2);
    QCOMPARE(latin1.lineText(0), QString::fromUtf8("Größe"));
    QCOMPARE(latin1.lineText(1), QString::fromUtf8("Tür"));
    QCOMPARE(latin1.lineEnding(), QString("\n"));

    QVERIFY(!LargeFileDocument().open(directory.filePath("missing.txt"), utf8, 0));
}

// Ensures lines and line breaks that cross the 4 MB blocks the file is read in are found whole, in a file of about
// 9 MB, and that copying a selection over several lines gives their text.
void CppCorrectnessTest::largeFileDocumentReadsAcrossBlocks()
{
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    QByteArray bytes;
    for (int line = 0; line < 9000; ++line)
        bytes += QByteArray::number(line).rightJustified(6, '0') + QByteArray(994, 'x') + "\r\n";
    bytes += QByteArray(2 * 1024 * 1024, 'y'); // A last line of 2 MB without a line break.

    LargeFileDocument document;
    QVERIFY(document.open(writeTestFile(directory, "big.txt", bytes), QTextCodec::codecForName("UTF-8"), 0));
    QCOMPARE(document.lineCount(), 9001);
    QCOMPARE(document.lineText(4194).left(6), QString("004194"));
    QCOMPARE(document.lineText(4194).size(), 1000);
    QCOMPARE(document.lineText(8999).left(6), QString("008999"));
    QCOMPARE(document.lineText(9000).size(), 2 * 1024 * 1024);
    QCOMPARE(document.longestLineBytes(), 2 * 1024 * 1024);

    QCOMPARE(document.text({1, 998}, {3, 3}), QString("xx\n000002") + QString(994, 'x') + "\n000");
    // The positions may come in either order.
    QCOMPARE(document.text({3, 3}, {1, 998}), document.text({1, 998}, {3, 3}));
}

// Ensures the search finds text forward and backward from a position, also where it crosses a 4 MB block border,
// ignores ASCII case unless told otherwise, and reports where in the decoded line a match starts.
void CppCorrectnessTest::largeFileDocumentFinds()
{
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    QByteArray bytes = QByteArray::fromStdString("Ärger am Anfang\n");
    // "needle" straddles the first 4 MB border: it starts 3 bytes before it.
    bytes += QByteArray(4 * 1024 * 1024 - bytes.size() - 3, 'a') + "needle tail\nlast NEEDLE\n";

    LargeFileDocument document;
    QVERIFY(document.open(writeTestFile(directory, "find.txt", bytes), QTextCodec::codecForName("UTF-8"), 0));
    // The second line starts after the 17 bytes of the first ("Ä" takes two).
    const qsizetype straddling = 4 * 1024 * 1024 - 3 - 17;

    const auto forward =
        document.find("needle", {0, 0}, LargeFileDocument::SearchDirection::Forward, Qt::CaseSensitive);
    QVERIFY(forward.has_value());
    QCOMPARE(*forward, LargeFileDocument::Position({1, straddling}));

    // Case-sensitive, the second one is not found; ignoring case, it is.
    QCOMPARE(
        document.find("needle", {1, straddling + 1}, LargeFileDocument::SearchDirection::Forward, Qt::CaseSensitive),
        std::nullopt);
    QCOMPARE(
        document.find("needle", {1, straddling + 1}, LargeFileDocument::SearchDirection::Forward, Qt::CaseInsensitive),
        std::optional(LargeFileDocument::Position({2, 5})));

    // Backward from the end finds the last one, and from there the one before.
    QCOMPARE(document.find("needle", {3, 0}, LargeFileDocument::SearchDirection::Backward, Qt::CaseInsensitive),
        std::optional(LargeFileDocument::Position({2, 5})));
    QCOMPARE(
        document.find("needle", {2, 5}, LargeFileDocument::SearchDirection::Backward, Qt::CaseInsensitive), forward);

    // The column counts characters of the decoded line: "Ärger" has a two-byte character before "am".
    QCOMPARE(document.find("am", {0, 0}, LargeFileDocument::SearchDirection::Forward, Qt::CaseSensitive),
        std::optional(LargeFileDocument::Position({0, 6})));
    QCOMPARE(document.find("", {0, 0}, LargeFileDocument::SearchDirection::Forward, Qt::CaseSensitive), std::nullopt);
}

// Ensures a file that another program shortens after it was opened yields short or empty lines, not a crash: the
// viewer reads the file and does not map it.
void CppCorrectnessTest::largeFileDocumentSurvivesAShorterFile()
{
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString path = writeTestFile(directory, "shrinking.txt", "one\ntwo\nthree\n");
    LargeFileDocument document;
    QVERIFY(document.open(path, QTextCodec::codecForName("UTF-8"), 0));
    QCOMPARE(document.lineCount(), 4);

    QFile file(path);
    QVERIFY(file.resize(5));
    QCOMPARE(document.lineText(1), QString("t"));
    QCOMPARE(document.lineText(2), QString());
    QCOMPARE(
        document.find("three", {0, 0}, LargeFileDocument::SearchDirection::Forward, Qt::CaseSensitive), std::nullopt);
}

void CppCorrectnessTest::columnRulersKeepValidColumns_data()
{
    QTest::addColumn<QString>("text");
    QTest::addColumn<QList<int>>("columns");
    QTest::addColumn<QString>("formatted");

    QTest::newRow("one") << "80" << QList<int>({80}) << "80";
    QTest::newRow("two, as typed") << " 120 ,80" << QList<int>({120, 80}) << "120, 80";
    QTest::newRow("empty") << "" << QList<int>() << "";
    // Words, zero, negative and too large columns and duplicates are dropped; the rest keeps its order.
    QTest::newRow("invalid entries") << "abc, 0, 72, -5, 72, 5000, 100" << QList<int>({72, 100}) << "72, 100";
}

// Ensures the "Column rulers at" setting keeps the valid columns once, in the order given, so that a typo never
// draws a ruler at a strange place or stops the others from being drawn.
void CppCorrectnessTest::columnRulersKeepValidColumns()
{
    QFETCH(QString, text);
    QFETCH(QList<int>, columns);
    QFETCH(QString, formatted);

    QCOMPARE(ColumnRulers::parse(text), columns);
    QCOMPARE(ColumnRulers::format(columns), formatted);
}

/** Indentation with two spaces, as most JSON is written. */
static EditorNS::IndentationMode twoSpaces()
{
    EditorNS::IndentationMode mode;
    mode.useTabs = false;
    mode.size = 2;
    return mode;
}

/** Indentation with tabs. */
static EditorNS::IndentationMode tabs()
{
    EditorNS::IndentationMode mode;
    mode.useTabs = true;
    return mode;
}

/** The formatted text of a result, or the error message prefixed with "error: ". */
static QString textOf(const DocumentFormatter::FormatResult& result)
{
    if (const auto* text = std::get_if<QString>(&result))
        return *text;
    return "error: " + std::get<DocumentFormatter::FormatError>(result).message;
}

void CppCorrectnessTest::formatJsonIndentsAndKeepsOrder_data()
{
    QTest::addColumn<QString>("json");
    QTest::addColumn<bool>("useTabs");
    QTest::addColumn<QString>("formatted");

    // Keys stay in their order, strings keep braces, commas and colons, empty containers stay short.
    QTest::newRow("nested")
        << R"({"b":1,"a":[1,2.50,{"c":"x, y: {z}"}],"e":{},"f":[ ]})" << false
        << "{\n  \"b\": 1,\n  \"a\": [\n    1,\n    2.50,\n    {\n      \"c\": \"x, y: {z}\"\n    }\n"
           "  ],\n  \"e\": {},\n  \"f\": []\n}";
    QTest::newRow("escaped quote, tabs") << "{ \"q\" : \"a \\\" b\" }\n" << true << "{\n\t\"q\": \"a \\\" b\"\n}\n";
    QTest::newRow("already formatted") << "{\n  \"a\": [\n    true,\n    null\n  ]\n}" << false
                                       << "{\n  \"a\": [\n    true,\n    null\n  ]\n}";
}

// Ensures JSON is indented by depth with the keys in their order and strings and numbers as written. Qt's own
// QJsonDocument would sort the keys and reformat numbers, which a formatter must not do.
void CppCorrectnessTest::formatJsonIndentsAndKeepsOrder()
{
    QFETCH(QString, json);
    QFETCH(bool, useTabs);
    QFETCH(QString, formatted);

    QCOMPARE(textOf(DocumentFormatter::formatJson(json, useTabs ? tabs() : twoSpaces())), formatted);
}

void CppCorrectnessTest::formatXmlIndentsElements_data()
{
    QTest::addColumn<QString>("xml");
    QTest::addColumn<bool>("useTabs");
    QTest::addColumn<QString>("formatted");

    QTest::newRow("fragment") << R"(<a><b x="1">t</b><!-- note --><c/></a>)" << false
                              << "<a>\n  <b x=\"1\">t</b>\n  <!-- note -->\n  <c/>\n</a>";
    // The declaration stays as written: no standalone="no" added, the encoding kept.
    QTest::newRow("declaration, tabs") << "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<a>\n      <b/>\n</a>\n"
                                       << true << "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<a>\n\t<b/>\n</a>\n";
}

// Ensures XML is indented by depth, keeps comments and a declaration it had, and gets no declaration it did not have.
void CppCorrectnessTest::formatXmlIndentsElements()
{
    QFETCH(QString, xml);
    QFETCH(bool, useTabs);
    QFETCH(QString, formatted);

    QCOMPARE(textOf(DocumentFormatter::formatXml(xml, useTabs ? tabs() : twoSpaces())), formatted);
}

// Ensures invalid input gives an error with the line and column of the problem, and no text.
void CppCorrectnessTest::formattersReportWhereTextIsInvalid()
{
    const auto json = DocumentFormatter::formatJson("{\n  \"a\": 1,\n}", twoSpaces());
    const auto* jsonError = std::get_if<DocumentFormatter::FormatError>(&json);
    QVERIFY(jsonError);
    QVERIFY(!jsonError->message.isEmpty());
    QCOMPARE(jsonError->line, 3);

    const auto xml = DocumentFormatter::formatXml("<a>\n  <b>\n</a>", twoSpaces());
    const auto* xmlError = std::get_if<DocumentFormatter::FormatError>(&xml);
    QVERIFY(xmlError);
    QVERIFY(!xmlError->message.isEmpty());
    QCOMPARE(xmlError->line, 3);
}

// Ensures the .editorconfig properties become what Notepadqq uses: tabs or spaces with the right width, line endings,
// codec and BOM, the switches and the line length; "unset" and unknown values leave a property empty.
void CppCorrectnessTest::editorConfigPropertiesAreMapped()
{
    const EditorConfigProperties spaces = EditorConfig::propertiesFromPairs({{"indent_style", "space"},
        {"indent_size", "2"},
        {"end_of_line", "CRLF"},
        {"charset", "utf-8-bom"},
        {"trim_trailing_whitespace", "true"},
        {"insert_final_newline", "false"},
        {"max_line_length", "120"}});
    QCOMPARE(spaces.indentWithTabs, std::optional<bool>(false));
    QCOMPARE(spaces.indentSize, std::optional<int>(2));
    QCOMPARE(spaces.endOfLine, std::optional<QString>("\r\n"));
    QCOMPARE(spaces.codecName, std::optional<QString>("UTF-8"));
    QCOMPARE(spaces.bom, std::optional<bool>(true));
    QCOMPARE(spaces.trimTrailingWhitespace, std::optional<bool>(true));
    QCOMPARE(spaces.insertFinalNewline, std::optional<bool>(false));
    QCOMPARE(spaces.maxLineLength, std::optional<int>(120));
    QVERIFY(spaces.setsIndentation());

    // With tabs, a level is as wide as a tab; "indent_size = tab" means the same.
    const auto tabs = EditorConfig::propertiesFromPairs({{"indent_style", "tab"}, {"tab_width", "8"}});
    QCOMPARE(tabs.indentWithTabs, std::optional<bool>(true));
    QCOMPARE(tabs.indentSize, std::optional<int>(8));
    const auto sizeTab = EditorConfig::propertiesFromPairs({{"indent_size", "tab"}, {"tab_width", "3"}});
    QCOMPARE(sizeTab.indentSize, std::optional<int>(3));

    const auto unset = EditorConfig::propertiesFromPairs(
        {{"indent_style", "unset"}, {"charset", "ebcdic"}, {"end_of_line", "nel"}, {"max_line_length", "off"}});
    QVERIFY(!unset.setsIndentation());
    QVERIFY(!unset.codecName.has_value());
    QVERIFY(!unset.endOfLine.has_value());
    QVERIFY(!unset.maxLineLength.has_value());
}

/** Writes a file, creating its folders; returns whether it worked. */
static bool writeTextFile(const QString& path, const QByteArray& text)
{
    if (!QDir().mkpath(QFileInfo(path).absolutePath()))
        return false;
    QFile file(path);
    return file.open(QIODevice::WriteOnly) && file.write(text) == text.size();
}

void CppCorrectnessTest::editorConfigIsReadForAFile_data()
{
    QTest::addColumn<QString>("file");
    QTest::addColumn<std::optional<bool>>("tabs");
    QTest::addColumn<std::optional<int>>("size");
    QTest::addColumn<std::optional<bool>>("finalNewline");

    QTest::newRow("[*]") << "app.js" << std::optional<bool>(false) << std::optional<int>(2) << std::optional<bool>();
    QTest::newRow("[*.py] overrides") << "tool.py" << std::optional<bool>(false) << std::optional<int>(4)
                                      << std::optional<bool>();
    QTest::newRow("[Makefile]") << "Makefile" << std::optional<bool>(true) << std::optional<int>(8)
                                << std::optional<bool>();
    QTest::newRow("[{*.json,*.yml}] in a subfolder")
        << "config/app.yml" << std::optional<bool>(false) << std::optional<int>(2) << std::optional<bool>(true);
    QTest::newRow("nested .editorconfig")
        << "legacy/old.js" << std::optional<bool>(true) << std::optional<int>(4) << std::optional<bool>();
}

// Ensures the library applies the .editorconfig files of a project to a file: sections by pattern, later sections
// over earlier ones, a nested file over its parent, and nothing above a "root = true".
void CppCorrectnessTest::editorConfigIsReadForAFile()
{
    QFETCH(QString, file);
    QFETCH(std::optional<bool>, tabs);
    QFETCH(std::optional<int>, size);
    QFETCH(std::optional<bool>, finalNewline);

    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    // A .editorconfig above the root one must not count.
    QVERIFY(writeTextFile(directory.filePath(".editorconfig"), "[*]\nindent_size = 7\ninsert_final_newline = false\n"));
    const QString project = directory.filePath("project");
    QVERIFY(writeTextFile(project + "/.editorconfig",
        "root = true\n\n[*]\nindent_style = space\nindent_size = 2\n\n[*.py]\nindent_size = 4\n\n"
        "[Makefile]\nindent_style = tab\ntab_width = 8\n\n[{*.json,*.yml}]\ninsert_final_newline = true\n"));
    QVERIFY(writeTextFile(project + "/legacy/.editorconfig", "[*.js]\nindent_style = tab\nindent_size = 4\n"));

    const EditorConfigProperties properties = EditorConfig::propertiesForFile(project + "/" + file);
    QCOMPARE(properties.indentWithTabs, tabs);
    QCOMPARE(properties.indentSize, size);
    QCOMPARE(properties.insertFinalNewline, finalNewline);
}

// Writes a Hunspell dictionary, <language>.aff and <language>.dic, into a directory. The affix file declares the
// encoding and the letters to try for suggestions; the word list is encoded in that encoding, as Hunspell expects.
static bool writeDictionary(
    const QString& directory, const QString& language, const QByteArray& encoding, const QStringList& words)
{
    QFile affix(QDir(directory).filePath(language + ".aff"));
    QFile list(QDir(directory).filePath(language + ".dic"));
    QTextCodec* codec = QTextCodec::codecForName(encoding);
    if (codec == nullptr || !affix.open(QIODevice::WriteOnly) || !list.open(QIODevice::WriteOnly))
        return false;
    affix.write("SET " + encoding + "\nTRY esianrtolcdugmphbyfvkwz\n");
    list.write(QByteArray::number(words.size()) + "\n");
    for (const QString& word : words)
        list.write(codec->fromUnicode(word) + "\n");
    return true;
}

// Ensures dictionaries are found in the search directories: a language needs both files, the first directory that
// has a language wins, and each language is listed once and sorted. The default language prefers the user's last
// choice and falls back to an installed one.
void CppCorrectnessTest::spellCheckerFindsInstalledDictionaries()
{
    QTemporaryDir first;
    QTemporaryDir second;
    QVERIFY(first.isValid() && second.isValid());
    QVERIFY(writeDictionary(first.path(), "zz_ZZ", "UTF-8", {"zed"}));
    QVERIFY(writeDictionary(second.path(), "zz_ZZ", "UTF-8", {"other"}));
    QVERIFY(writeDictionary(second.path(), "xx_XX", "UTF-8", {"ex"}));
    // A word list without an affix file is no dictionary.
    QFile lonely(QDir(first.path()).filePath("yy_YY.dic"));
    QVERIFY(lonely.open(QIODevice::WriteOnly));
    lonely.close();

    SpellChecker checker({first.path(), second.path(), first.filePath("missing")}, first.filePath("words.txt"));
    QCOMPARE(checker.availableLanguages(), QStringList({"xx_XX", "zz_ZZ"}));
    // zz_ZZ comes from the first directory, which knows "zed" but not "other".
    QVERIFY(checker.isCorrect("zz_ZZ", "zed"));
    QVERIFY(!checker.isCorrect("zz_ZZ", "other"));

    QCOMPARE(checker.defaultLanguage("zz_ZZ"), QString("zz_ZZ"));
    // Neither the system locale nor en_US is installed here, so the first installed language is taken.
    QCOMPARE(checker.defaultLanguage("qq_QQ"), QString("xx_XX"));

    SpellChecker empty({first.filePath("missing")}, first.filePath("words.txt"));
    QCOMPARE(empty.availableLanguages(), QStringList());
    QCOMPARE(empty.defaultLanguage("zz_ZZ"), QString());
}

// Ensures words are checked in the dictionary's own encoding: a UTF-8 and an ISO 8859-1 dictionary both know their
// words with umlauts and reject misspellings; suggestions come back as Qt strings. Words the dictionary cannot even
// represent, and languages without a dictionary, are not flagged.
void CppCorrectnessTest::spellCheckerChecksAndSuggests()
{
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    QVERIFY(writeDictionary(directory.path(), "en_TEST", "UTF-8", {"hello", "world", "straße"}));
    QVERIFY(writeDictionary(directory.path(), "de_TEST", "ISO8859-1", {"Größe", "Tür"}));
    SpellChecker checker({directory.path()}, directory.filePath("words.txt"));

    QVERIFY(checker.isCorrect("en_TEST", "hello"));
    QVERIFY(checker.isCorrect("en_TEST", "straße"));
    QVERIFY(!checker.isCorrect("en_TEST", "helo"));
    QVERIFY(checker.isCorrect("de_TEST", "Größe"));
    QVERIFY(checker.isCorrect("de_TEST", "Tür"));
    QVERIFY(!checker.isCorrect("de_TEST", "Grösse"));
    // ISO 8859-1 has no Cyrillic letters; such a word is left alone rather than flagged.
    QVERIFY(checker.isCorrect("de_TEST", QString::fromUtf8("Привет")));
    QVERIFY(checker.isCorrect("none_NONE", "anything"));

    QVERIFY(checker.suggestions("en_TEST", "helo", 5).contains("hello"));
    // The suggestion comes back from ISO 8859-1 with its umlaut intact.
    QVERIFY(checker.suggestions("de_TEST", QString::fromUtf8("Größa"), 5).contains(QString::fromUtf8("Größe")));
    QCOMPARE(checker.suggestions("en_TEST", "helo", 0), QStringList());
    QCOMPARE(checker.suggestions("none_NONE", "helo", 5), QStringList());
}

// Ensures a word added to the personal list counts as correct at once, in every language, is written to the list
// file, and is known again to a checker started later. Empty input and several words are refused.
void CppCorrectnessTest::spellCheckerKeepsPersonalWords()
{
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    QVERIFY(writeDictionary(directory.path(), "en_TEST", "UTF-8", {"hello"}));
    QVERIFY(writeDictionary(directory.path(), "de_TEST", "ISO8859-1", {"Tür"}));
    // The list lives in a directory that does not exist yet, as on a first start.
    const QString listPath = directory.filePath("config/spelling-words.txt");
    SpellChecker checker({directory.path()}, listPath);
    QVERIFY(!checker.isCorrect("en_TEST", "Notepadqq"));

    QSignalSpy added(&checker, &SpellChecker::personalDictionaryChanged);
    QVERIFY(checker.addToPersonalDictionary(" Notepadqq "));
    QCOMPARE(added.count(), 1);
    QCOMPARE(added.first().first().toString(), QString("Notepadqq"));
    QVERIFY(checker.isCorrect("en_TEST", "Notepadqq"));
    QVERIFY(checker.isCorrect("de_TEST", "Notepadqq"));
    // Adding it again writes nothing more.
    QVERIFY(checker.addToPersonalDictionary("Notepadqq"));

    QVERIFY(!checker.addToPersonalDictionary(""));
    QVERIFY(!checker.addToPersonalDictionary("two words"));

    QFile list(listPath);
    QVERIFY(list.open(QIODevice::ReadOnly));
    QCOMPARE(list.readAll(), QByteArray("Notepadqq\n"));

    SpellChecker later({directory.path()}, listPath);
    QVERIFY(later.isCorrect("en_TEST", "Notepadqq"));
}

void CppCorrectnessTest::macroStepsComeFromKeys_data()
{
    QTest::addColumn<int>("key");
    QTest::addColumn<int>("modifiers");
    QTest::addColumn<QString>("text");
    // "text:…", "key", or "none".
    QTest::addColumn<QString>("expected");

    QTest::newRow("letter") << int(Qt::Key_A) << int(Qt::NoModifier) << "a" << "text:a";
    QTest::newRow("capital") << int(Qt::Key_A) << int(Qt::ShiftModifier) << "A" << "text:A";
    QTest::newRow("umlaut") << int(Qt::Key_Adiaeresis) << int(Qt::NoModifier) << QString::fromUtf8("ä")
                            << QString::fromUtf8("text:ä");
    // AltGr reports Ctrl+Alt on some platforms; it still types a character.
    QTest::newRow("AltGr") << int(Qt::Key_At) << int(Qt::ControlModifier | Qt::AltModifier) << "@" << "text:@";
    QTest::newRow("Ctrl+letter") << int(Qt::Key_U) << int(Qt::ControlModifier) << "\x15" << "key";
    QTest::newRow("Ctrl+Shift+letter") << int(Qt::Key_D) << int(Qt::ControlModifier | Qt::ShiftModifier) << "D"
                                       << "key";
    QTest::newRow("arrow") << int(Qt::Key_Down) << int(Qt::NoModifier) << "" << "key";
    // Return and Backspace carry control characters as text; they are keys.
    QTest::newRow("Return") << int(Qt::Key_Return) << int(Qt::NoModifier) << "\r" << "key";
    QTest::newRow("Backspace") << int(Qt::Key_Backspace) << int(Qt::NoModifier) << "\b" << "key";
    QTest::newRow("Shift alone") << int(Qt::Key_Shift) << int(Qt::ShiftModifier) << "" << "none";
    QTest::newRow("Ctrl alone") << int(Qt::Key_Control) << int(Qt::ControlModifier) << "" << "none";
}

// Ensures key presses become the right macro steps: printable text, also with AltGr, is typed; keys with Ctrl,
// control characters and cursor keys are pressed; a modifier on its own records nothing.
void CppCorrectnessTest::macroStepsComeFromKeys()
{
    QFETCH(int, key);
    QFETCH(int, modifiers);
    QFETCH(QString, text);
    QFETCH(QString, expected);

    const std::optional<MacroStep> step = MacroStep::fromKey(key, Qt::KeyboardModifiers::fromInt(modifiers), text);
    if (expected == "none") {
        QVERIFY(!step.has_value());
        return;
    }
    QVERIFY(step.has_value());
    if (expected == "key") {
        QCOMPARE(step->kind, MacroStep::Kind::Key);
        QCOMPARE(step->key, key);
    } else {
        QCOMPARE(step->kind, MacroStep::Kind::Text);
        QCOMPARE("text:" + step->text, expected);
    }
}

// Ensures the page gets a key the way a browser reports it, so that the editor's own key handling runs: key codes
// and names of letters, cursor and editing keys and punctuation, and the modifiers (Qt's Ctrl is Cmd on macOS).
void CppCorrectnessTest::macroKeysReachThePageAsTheBrowserNamesThem()
{
    const auto payload = [](int key, Qt::KeyboardModifiers modifiers) {
        return MacroStep::fromKey(key, modifiers, QString())->pagePayload();
    };

    const QVariantMap down = payload(Qt::Key_Down, Qt::ShiftModifier);
    QCOMPARE(down.value("keyCode").toInt(), 40);
    QCOMPARE(down.value("key").toString(), QString("ArrowDown"));
    QVERIFY(down.value("shift").toBool());
    QVERIFY(!down.value("ctrl").toBool());

    const QVariantMap ctrlU = payload(Qt::Key_U, Qt::ControlModifier);
    QCOMPARE(ctrlU.value("keyCode").toInt(), 85);
    QCOMPARE(ctrlU.value("key").toString(), QString("u"));
    QCOMPARE(ctrlU.value("code").toString(), QString("KeyU"));
#ifdef Q_OS_MACOS
    QVERIFY(ctrlU.value("meta").toBool());
#else
    QVERIFY(ctrlU.value("ctrl").toBool());
#endif

    QCOMPARE(payload(Qt::Key_Return, Qt::NoModifier).value("keyCode").toInt(), 13);
    QCOMPARE(payload(Qt::Key_Backspace, Qt::NoModifier).value("keyCode").toInt(), 8);
    QCOMPARE(payload(Qt::Key_F5, Qt::NoModifier).value("keyCode").toInt(), 116);
    QCOMPARE(payload(Qt::Key_Slash, Qt::ControlModifier).value("keyCode").toInt(), 191);
    QCOMPARE(payload(Qt::Key_3, Qt::AltModifier).value("code").toString(), QString("Digit3"));

    QCOMPARE(
        MacroStep::fromText(QString::fromUtf8("äb")).pagePayload(), QVariantMap({{"text", QString::fromUtf8("äb")}}));
}

// Ensures a saved macro comes back from the settings as it was: name, shortcut and every kind of step. Steps a later
// version might write are left out, and a macro without a name is no macro.
void CppCorrectnessTest::macrosSurviveTheSettings()
{
    Macro macro;
    macro.name = "Wrap in quotes";
    macro.shortcut = QKeySequence("Ctrl+Alt+Q");
    macro.steps = {MacroStep::fromText("\""),
        *MacroStep::fromKey(Qt::Key_End, Qt::ShiftModifier, QString()),
        MacroStep::fromCommand("actionUPPERCASE")};

    QVariantMap stored = macro.toVariant();
    QVariantList steps = stored.value("steps").toList();
    steps.append(QVariantMap{{"kind", "mouse"}, {"x", 1}});
    stored["steps"] = steps;

    const std::optional<Macro> loaded = Macro::fromVariant(stored);
    QVERIFY(loaded.has_value());
    QCOMPARE(loaded->name, macro.name);
    QCOMPARE(loaded->shortcut, macro.shortcut);
    QCOMPARE(loaded->steps, macro.steps);

    QVERIFY(!Macro::fromVariant(QVariantMap{{"steps", QVariantList()}}).has_value());
}

// Ensures a .editorconfig the library cannot read gives no properties, so that the file opens as without one.
void CppCorrectnessTest::malformedEditorConfigIsIgnored()
{
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    QVERIFY(writeTextFile(directory.filePath(".editorconfig"), "root = true\n[*\nindent_size = 2\n"));
    QTest::ignoreMessage(QtWarningMsg, QRegularExpression("Ignoring the .editorconfig"));

    const EditorConfigProperties properties = EditorConfig::propertiesForFile(directory.filePath("a.txt"));
    QVERIFY(!properties.setsIndentation());
}

/**
 * Plays the desktop's print portal on a private peer-to-peer connection, so that the print tests never reach the
 * session bus or a printer. Each call answers with a request path and sends the request's Response right after, with
 * the response code and results the test set.
 */
class FakePrintPortal : public QObject, protected QDBusContext {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.freedesktop.portal.Print")

public:
    explicit FakePrintPortal(const QDBusConnection& connection)
        : m_connection(connection)
    {
    }

    uint prepareResponse = 0;   ///< Response code of PreparePrint; 1 is cancelled.
    QVariantMap pageSetup;      ///< The page setup the "dialog" returns.
    uint printResponse = 0;     ///< Response code of Print.
    bool failCalls = false;     ///< Answer calls with a D-Bus error instead.
    QVariantMap prepareOptions; ///< What the last PreparePrint got.
    QVariantMap printOptions;   ///< What the last Print got.
    QByteArray printed;         ///< The file the last Print got.

public slots:
    QDBusObjectPath PreparePrint(const QString& /*parentWindow*/,
        const QString& /*title*/,
        const QVariantMap& /*settings*/,
        const QVariantMap& /*pageSetup*/,
        const QVariantMap& options)
    {
        prepareOptions = options;
        if (failCalls) {
            sendErrorReply(QDBusError::Failed, "The fake portal fails");
            return {};
        }
        return respondLater(prepareResponse,
            {{"token", QVariant::fromValue<uint>(kToken)}, {"settings", QVariantMap()}, {"page-setup", pageSetup}});
    }

    QDBusObjectPath Print(const QString& /*parentWindow*/,
        const QString& /*title*/,
        const QDBusUnixFileDescriptor& file,
        const QVariantMap& options)
    {
        printOptions = options;
        QFile pdf;
        if (pdf.open(file.fileDescriptor(), QIODevice::ReadOnly))
            printed = pdf.readAll();
        return respondLater(printResponse, {});
    }

public:
    /** The token the fake dialog hands out. */
    static constexpr uint kToken = 7;

private:
    QDBusObjectPath respondLater(uint response, const QVariantMap& results)
    {
        const QString path = QStringLiteral("/org/freedesktop/portal/desktop/request/peer/r%1").arg(++m_requests);
        QTimer::singleShot(0, this, [this, path, response, results] {
            QDBusMessage signal = QDBusMessage::createSignal(path, "org.freedesktop.portal.Request", "Response");
            signal << response << results;
            m_connection.send(signal);
        });
        return QDBusObjectPath(path);
    }

    QDBusConnection m_connection;
    int m_requests = 0;
};

/** A client connection to a FakePrintPortal over a private D-Bus server; nothing goes over a bus. */
class PeerPrintPortal {
public:
    PeerPrintPortal()
    {
        QObject::connect(&m_server, &QDBusServer::newConnection, [this](const QDBusConnection& connection) {
            fake = std::make_unique<FakePrintPortal>(connection);
            QDBusConnection(connection)
                .registerObject(PrintPortal::kDesktopPath, fake.get(), QDBusConnection::ExportAllSlots);
        });
        m_client = std::make_unique<QDBusConnection>(QDBusConnection::connectToPeer(m_server.address(), kClientName));
    }

    ~PeerPrintPortal() { QDBusConnection::disconnectFromPeer(kClientName); }

    /** Whether the client is connected and the fake is registered. */
    bool isReady() const { return m_client->isConnected() && fake != nullptr; }

    const QDBusConnection& client() const { return *m_client; }

    std::unique_ptr<FakePrintPortal> fake;

private:
    static constexpr const char* kClientName = "print-portal-test";
    QDBusServer m_server;
    std::unique_ptr<QDBusConnection> m_client;
};

/** The value a promise settles with; empty if it was rejected. */
template <typename T> static std::optional<T> settledValue(QtPromise::QPromise<T> promise)
{
    std::optional<T> value;
    promise.then([&value](const T& result) { value = result; }).fail([] {}).wait();
    return value;
}

// Ensures the page setup of the desktop's print dialog becomes the PDF's page layout: paper size and margins in
// millimetres and the orientation; a page setup without paper size falls back to A4.
void CppCorrectnessTest::printPortalReadsThePageSetup()
{
    const QPageLayout a5 = PrintPortal::pageLayoutFrom({{"Width", 148.0},
        {"Height", 210.0},
        {"Orientation", "landscape"},
        {"MarginTop", 10.0},
        {"MarginBottom", 12.0},
        {"MarginLeft", 15.0},
        {"MarginRight", 5.0}});
    QCOMPARE(a5.pageSize().id(), QPageSize::A5);
    QCOMPARE(a5.orientation(), QPageLayout::Landscape);
    QCOMPARE(a5.margins(QPageLayout::Millimeter), QMarginsF(15, 10, 5, 12));

    const QPageLayout fallback = PrintPortal::pageLayoutFrom({});
    QCOMPARE(fallback.pageSize().id(), QPageSize::A4);
    QCOMPARE(fallback.orientation(), QPageLayout::Portrait);
}

// Ensures printing takes the portal's two steps: PreparePrint shows the dialog (modal, with a handle token) and
// returns its page setup and token; Print gets the PDF itself, through a file descriptor, and that token.
void CppCorrectnessTest::printPortalPreparesAndPrints()
{
    PeerPrintPortal peer;
    QTRY_VERIFY(peer.isReady());
    peer.fake->pageSetup = {{"Width", 210.0}, {"Height", 297.0}, {"Orientation", "portrait"}};
    PrintPortal portal(peer.client(), QString());

    const std::optional<PrintPortal::Preparation> prepared = settledValue(portal.prepare("notes.txt", QString()));
    QVERIFY(prepared.has_value());
    QVERIFY(!prepared->cancelled);
    QCOMPARE(prepared->token, FakePrintPortal::kToken);
    QCOMPARE(prepared->pageLayout.pageSize().id(), QPageSize::A4);
    QVERIFY(peer.fake->prepareOptions.value("modal").toBool());
    QVERIFY(!peer.fake->prepareOptions.value("handle_token").toString().isEmpty());

    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString pdfPath = directory.filePath("job.pdf");
    QFile pdf(pdfPath);
    QVERIFY(pdf.open(QIODevice::WriteOnly));
    pdf.write("%PDF-1.4 fake");
    pdf.close();

    QCOMPARE(settledValue(portal.print("notes.txt", pdfPath, prepared->token, QString())), std::optional<bool>(true));
    QCOMPARE(peer.fake->printed, QByteArray("%PDF-1.4 fake"));
    QCOMPARE(peer.fake->printOptions.value("token").toUInt(), FakePrintPortal::kToken);
}

// Ensures a cancelled dialog reports as cancelled rather than failed, so that nothing is printed and no fallback
// starts; and that a portal that fails, or a PDF that cannot be read, rejects, so that the caller can fall back.
void CppCorrectnessTest::printPortalReportsCancelAndFailure()
{
    PeerPrintPortal peer;
    QTRY_VERIFY(peer.isReady());
    PrintPortal portal(peer.client(), QString());

    peer.fake->prepareResponse = 1;
    const std::optional<PrintPortal::Preparation> cancelled = settledValue(portal.prepare("notes.txt", QString()));
    QVERIFY(cancelled.has_value());
    QVERIFY(cancelled->cancelled);

    peer.fake->prepareResponse = 2;
    QVERIFY(!settledValue(portal.prepare("notes.txt", QString())).has_value());

    peer.fake->failCalls = true;
    QVERIFY(!settledValue(portal.prepare("notes.txt", QString())).has_value());

    QVERIFY(!settledValue(portal.print("notes.txt", "/nonexistent/job.pdf", 1, QString())).has_value());
}

QTEST_GUILESS_MAIN(CppCorrectnessTest)

#include "tst_cppcorrectness.moc"
