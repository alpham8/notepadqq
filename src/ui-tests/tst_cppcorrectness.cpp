#include "include/EditorNS/asyncrequesttracker.h"
#include "include/EditorNS/defer.h"
#include "include/EditorNS/editor.h"
#include "include/Extensions/extension.h"
#include "include/Search/filesearcher.h"
#include "include/Search/searchhelpers.h"
#include "include/commandlineopenruntime.h"
#include "include/docengine.h"
#include "include/documentcontroller.h"
#include "include/editoruicontroller.h"
#include "include/localsockethelpers.h"
#include "include/notepadqq.h"
#include "include/statsruntime.h"

#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QIODevice>
#include <QLocalServer>
#include <QLocalSocket>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPointer>
#include <QProcess>
#include <QProcessEnvironment>
#include <QTemporaryDir>
#include <QTimer>
#include <QtTest>

#if defined(NQQ_SAVE_AS_ROOT_HELPER)
#include <sys/stat.h>
#include <unistd.h>
#endif

#include <chrono>
#include <memory>
#include <stdexcept>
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

// In-process reply used to deterministically exercise the telemetry cleanup helper.
class FakeReply : public QNetworkReply {
    Q_OBJECT
public:
    explicit FakeReply(QObject* parent, bool finishImmediately)
        : QNetworkReply(parent)
        , m_finishImmediately(finishImmediately)
    {
        open(ReadOnly | Unbuffered);
        setUrl(QUrl(QStringLiteral("http://127.0.0.1/fake")));
        if (m_finishImmediately) {
            QTimer::singleShot(0, this, [this] {
                setFinished(true);
                emit finished();
            });
        }
    }

    void abort() override
    {
        if (isFinished()) {
            return;
        }
        setError(OperationCanceledError, QStringLiteral("aborted"));
        setFinished(true);
        emit finished();
    }

protected:
    qint64 readData(char*, qint64) override { return -1; }

private:
    bool m_finishImmediately = false;
};

// In-process manager that returns either a stalled or an immediately finishing reply.
class FakeManager : public QNetworkAccessManager {
    Q_OBJECT
public:
    explicit FakeManager(bool finishImmediately, QObject* parent = nullptr)
        : QNetworkAccessManager(parent)
        , m_finishImmediately(finishImmediately)
    {
    }

protected:
    QNetworkReply* createRequest(Operation, const QNetworkRequest&, QIODevice*) override
    { return new FakeReply(this, m_finishImmediately); }

private:
    bool m_finishImmediately = false;
};

DocEngine::DecodedText DocEngine::readToString(QFile* file)
{
    DecodedText decoded;
    if (!file->open(QIODevice::ReadOnly)) {
        decoded.error = true;
        return decoded;
    }

    decoded.text = QString::fromUtf8(file->readAll());
    return decoded;
}

class CppCorrectnessTest : public QObject {
    Q_OBJECT

private Q_SLOTS:
    void asyncRequestTrackerResolvesMatchingReplyOnce();
    void asyncRequestTrackerRejectsMissingReplyAfterTimeout();
    void asyncRequestTrackerRejectsPendingPromisesOnDestruction();
    void editorRegistersAsyncRequestBeforeEmission();
    void editorSyntheticReplyClearsRegisteredRequest();
    void editorTrackerDestructionLeavesNoLiveTimeoutTimers();
    void editorDoesNotEmitTimedOutPromiseWhenReadyLate();
    void editorQueuesOneWayMessagesUntilReadyTransitionCompletes();
    void deferredCallbackIsDiscardedWhenContextIsDestroyed();
    void cancellationRequestsInterruptionAndStopsFilesystemSearch();
    void searchPlainText_handlesContentEndingInLf();
    void statsTransmissionDueUsesSeconds();
    void statsPostDeletesFinishedReplies();
    void statsPostAbortsStalledReplies();
    void localSocketProbeDoesNotLeakFailedConnection();
    void localSocketDeletesAcceptedPeerAfterDisconnect();
    void extensionOwnsRuntimeProcessForImmediateDestruction();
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
    const int before = owner.findChildren<QLocalSocket*>().size();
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

void CppCorrectnessTest::searchPlainText_handlesContentEndingInLf()
{
    SearchConfig config;
    config.searchString = "needle";

    const DocResult result = FileSearcher::searchPlainText(config, "needle\n");

    QCOMPARE(result.results.size(), 1);
    QCOMPARE(result.results.constFirst().lineNumber, 1);
}

// Guards the weekly statistics interval against the old milliseconds-vs-seconds mismatch.
void CppCorrectnessTest::statsTransmissionDueUsesSeconds()
{
    QVERIFY(!StatsRuntime::isTransmissionDue(100, 100 + (7 * 24 * 60 * 60) - 1));
    QVERIFY(StatsRuntime::isTransmissionDue(100, 100 + (7 * 24 * 60 * 60)));
}

// Guards the telemetry helper against leaking a normal reply after completion.
void CppCorrectnessTest::statsPostDeletesFinishedReplies()
{
    FakeManager manager(true);
    QNetworkRequest request(QUrl(QStringLiteral("http://127.0.0.1/fake")));
    QPointer<QNetworkReply> reply = StatsRuntime::post(&manager, request, QByteArrayLiteral("{}"), 200ms);
    QVERIFY(reply);
    QTRY_VERIFY_WITH_TIMEOUT(reply.isNull(), 2000);
}

// Guards the telemetry helper against leaving a stalled reply alive indefinitely.
void CppCorrectnessTest::statsPostAbortsStalledReplies()
{
    FakeManager manager(false);
    QNetworkRequest request(QUrl(QStringLiteral("http://127.0.0.1/fake")));
    QPointer<QNetworkReply> reply = StatsRuntime::post(&manager, request, QByteArrayLiteral("{}"), 20ms);
    QVERIFY(reply);
    QTRY_VERIFY_WITH_TIMEOUT(reply.isNull(), 2000);
}

void CppCorrectnessTest::linePositions_data()
{
    QTest::addColumn<QString>("data");
    QTest::addColumn<std::vector<int>>("expected");

    QTest::newRow("empty") << "" << std::vector<int>({0, 0});
    QTest::newRow("no-line-break") << "abc" << std::vector<int>({0, 3});
    QTest::newRow("terminal-lf") << "abc\n" << std::vector<int>({0, 4, 4});
    QTest::newRow("terminal-cr") << "abc\r" << std::vector<int>({0, 4, 4});
    QTest::newRow("crlf") << "a\r\nb" << std::vector<int>({0, 3, 4});
}

void CppCorrectnessTest::linePositions()
{
    QFETCH(QString, data);
    QFETCH(std::vector<int>, expected);

    QCOMPARE(SearchHelpers::linePositions(data), expected);
}

QTEST_GUILESS_MAIN(CppCorrectnessTest)

#include "tst_cppcorrectness.moc"
