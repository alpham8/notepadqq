#ifndef EDITOR_H
#define EDITOR_H

#include "include/EditorNS/asyncrequesttracker.h"
#include "include/EditorNS/customqwebview.h"
#include "include/EditorNS/deferredpagestate.h"
#include "include/EditorNS/editor_properties.h"
#include "include/EditorNS/editorpagewatch.h"
#include "include/EditorNS/languageservice.h"
#include "include/uithemepalette.h"

#include <QKeySequence>
#include <QObject>
#include <QPageLayout>
#include <QPointer>
#include <QVBoxLayout>
#include <QVariant>
#include <QWebEnginePage>
#include <QWheelEvent>
#include <QtCore5Compat/QTextCodec>
#include <QtPromise>

#include <deque>
#include <functional>
#include <memory>
#include <utility>

#include <optional>

#ifdef NQQ_CPP_CORRECTNESS_TESTS
class EditorCorrectnessAccess;
#endif

class EditorTabWidget;

class LargeFileView;

namespace EditorNS {

/**
 * @brief An Object injectable into the javascript page, that allows
 *        the javascript code to send messages to an Editor object.
 *        It also allows the js instance to retrieve message data information.
 *
 * Note that this class is only needed for the current Editor
 * implementation, that uses QWebView.
 */
class JsToCppProxy : public QObject {
    Q_OBJECT

private:
    QVariant m_msgData;

public:
    JsToCppProxy(QObject* parent)
        : QObject(parent)
    {
    }

    Q_INVOKABLE void receiveMessage(QString msg, QVariant data) { emit messageReceived(msg, data); }

signals:
    /**
     * @brief A JavaScript message has been received.
     * @param msg Message type
     * @param data Message data
     */
    void messageReceived(QString msg, QVariant data);

    void messageReceivedByJs(QString msg, QVariant data);
};

/**
 * @brief Provides a JavaScript CodeMirror instance.
 *
 * Ownership: an Editor in a tab or layout is owned and destroyed by Qt's parent-child
 * hierarchy. Callers receive non-owning Editor pointers and must use QPointer when a
 * reference crosses an asynchronous boundary. The preload buffer owns only unattached
 * editors until takeNewEditor() transfers them to a Qt parent.
 *
 * Communication works by sending messages to the javascript Editor using
 * the sendMessage() method. On the other side, when a javascript event
 * occurs, the messageReceived() signal will be emitted.
 *
 * In addition to messageReceived(), other signals could be emitted at the
 * same time, for example currentLineChanged(). This is simply for
 * convenience, so that the user of this class doesn't need to manually parse
 * the arguments for pre-defined messages.
 *
 */
class Editor : public QWidget {
    Q_OBJECT
public:
    struct Theme {
        QString name;
        QString path;
        Theme(const QString& name = "default", const QString& path = "")
        {
            this->name = name;
            this->path = path;
        }
    };

    /** When an editor loads its page. */
    enum class PageLoad {
        Immediately, ///< While the editor is created: new tabs, files the user opens, the preload buffer.
        OnFirstShow  ///< When the editor is first shown or needs its page: the background tabs of a session.
    };

    explicit Editor(const Theme& theme, QWidget* parent = nullptr);
    explicit Editor(QWidget* parent = nullptr);

    /**
     * @brief Creates an editor with the current theme that loads its page as given.
     * @param pageLoad When to load the page. Until it is ready, a deferred editor keeps the commands for it and
     *                 answers the common questions itself; see DeferredPageState.
     * @param parent Qt parent.
     */
    explicit Editor(PageLoad pageLoad, QWidget* parent = nullptr);

    /**
     * @brief Whether the editor has not started loading its page yet; see PageLoad::OnFirstShow.
     * @return True until the editor is shown, or something asked a question only the page can answer.
     */
    bool isPageDeferred() const;

    /**
     * @brief Loads the page of an editor created with PageLoad::OnFirstShow, and hands it the commands recorded
     *        so far. Does nothing for an editor whose page is loading or loaded.
     */
    void loadDeferredPage();

    /**
     * @brief Releases a preloaded editor for immediate adoption by a Qt widget parent.
     *
     * The caller transfers ownership to Qt by adding the widget to a layout or tab widget.
     */
    static Editor* takeNewEditor();

    static void invalidateEditorBuffer();

    /**
     * @brief Just a flag that is used for marking editors that are still loading,
     * meaning for example that the Editor has been created but we still need
     * to load the file contents or setup the syntax highlighting.
     */
    bool isLoading = false;

    /**
     * @brief Adds a new Editor to the internal buffer used by takeNewEditor().
     *        You might want to call this method e.g. as soon as the application
     *        starts (so that an Editor is ready as soon as it gets required),
     *        or when the application is idle.
     * @param howMany specifies how many Editors to add
     * @return
     */
    static void addEditorToBuffer(const int howMany = 1);

    /**
     * @brief Give focus to the editor, so that the user can start
     *        typing. Note that calling won't automatically switch to
     *        the tab where the editor is. Use EditorTabWidget::setCurrentIndex()
     *        and TopEditorContainer::setFocus() for that.
     */
    Q_INVOKABLE void setFocus();

    /**
     * @brief Remove the focus from the editor.
     *
     * @param widgetOnly only clear the focus on the actual widget
     */
    Q_INVOKABLE void clearFocus();

    /**
     * @brief Set the file name associated with this editor
     * @param filename full path of the file
     */
    Q_INVOKABLE void setFilePath(const QUrl& filename);

    /**
     * @brief Get the file name associated with this editor
     * @return
     */
    Q_INVOKABLE QUrl filePath() const;

    Q_INVOKABLE bool fileOnDiskChanged() const;
    Q_INVOKABLE void setFileOnDiskChanged(bool fileOnDiskChanged);

    enum class SelectMode { Before, After, Selected };

    void insertBanner(QWidget* banner);
    void removeBanner(QWidget* banner);
    void removeBanner(QString objectName);

    // Lower-level message wrappers:
    QtPromise::QPromise<bool> isCleanP();
    Q_INVOKABLE QtPromise::QPromise<void> markClean();
    Q_INVOKABLE QtPromise::QPromise<void> markDirty();

    /**
     * @brief Returns an integer that denotes the editor's history state. Making changes to
     *        the contents increments the integer while reverting changes decrements it again.
     */
    Q_INVOKABLE QtPromise::QPromise<int> getHistoryGeneration();

    /**
     * @brief Set the language to use for the editor.
     *        It automatically adjusts tab settings from
     *        the default configuration for the specified language.
     * @param language Language id
     */
    Q_INVOKABLE void setLanguage(const Language* language);
    Q_INVOKABLE void setLanguage(const QString& language);
    Q_INVOKABLE void setLanguageFromFilePath(const QString& filePath);
    Q_INVOKABLE void setLanguageFromFilePath();
    Q_INVOKABLE QtPromise::QPromise<void> setValue(const QString& value);

    /**
     * @brief Asks the editor page for its text without waiting for the answer.
     * @return Settles with the text, lines separated by "\n"; rejected if the page does not answer in time or the
     *         editor is destroyed first.
     */
    QtPromise::QPromise<QString> valueP();

    /**
     * @brief Set custom indentation settings which may be different
     *        from the default tab settings associated with the current
     *        language.
     *        If this method is called, further calls to setLanguage()
     *        will NOT modify these tab settings. Use
     *        clearCustomIndentationMode() to reset to default settings.
     * @param useTabs
     * @param size Size of an indentation. If 0, keeps the current one.
     */
    void setCustomIndentationMode(const bool useTabs, const int size);
    void setCustomIndentationMode(const bool useTabs);
    void clearCustomIndentationMode();
    bool isUsingCustomIndentationMode() const;

    Q_INVOKABLE void setSmartIndent(bool enabled);
    Q_INVOKABLE qreal zoomFactor() const;
    Q_INVOKABLE void setZoomFactor(const qreal& factor);
    Q_INVOKABLE void setSelectionsText(const QStringList& texts, SelectMode mode);
    Q_INVOKABLE void setSelectionsText(const QStringList& texts);
    const Language* getLanguage() { return m_currentLanguage; }
    Q_INVOKABLE void setLineWrap(const bool wrap);
    Q_INVOKABLE void setEOLVisible(const bool showeol);
    Q_INVOKABLE void setWhitespaceVisible(const bool showspace);

    /**
     * @brief Shows or hides a thin line at the start of every indentation level.
     * @param visible Whether to show the lines.
     */
    Q_INVOKABLE void setIndentGuidesVisible(bool visible);

    /**
     * @brief Shows or hides a return arrow at the end of every wrapped line but the last; only visible with word wrap.
     * @param visible Whether to show the arrows.
     */
    Q_INVOKABLE void setWrapSymbolVisible(bool visible);

    /**
     * @brief Draws a thin vertical line at each of the columns, or none.
     * @param columns Columns counted from 1, as ColumnRulers::parse() returns them; empty hides the rulers.
     */
    void setColumnRulers(const QList<int>& columns);

    /**
     * @brief The line length the document's .editorconfig asks for (max_line_length); the column ruler of this
     *        editor goes there instead of the columns of the preferences.
     * @return Columns, or 0 if no .editorconfig sets one.
     */
    int maxLineLength() const;

    /**
     * @brief Sets the line length from the document's .editorconfig; see maxLineLength().
     * @param columns Columns, or 0 for none.
     */
    void setMaxLineLength(int columns);

    /**
     * @brief Hands the keys of the application's shortcuts to the editor page. Qt WebEngine gives text editing keys
     *        such as Ctrl+U and Ctrl+D to the page before any shortcut sees them; the page passes these keys back with
     *        shortcutPressed() instead of running its own command for them.
     * @param shortcuts Key sequences of the actions. Sequences of more than one key combination and keys the page
     *                  cannot name (punctuation, whose key codes depend on the keyboard layout) are left out.
     */
    void setForwardedShortcuts(const QList<QKeySequence>& shortcuts);
    Q_INVOKABLE void setMathEnabled(const bool enabled);

    /**
     * @brief Asks the editor page for the cursor position without waiting for the answer.
     * @return Settles with a <line, column> pair; rejected if the page does not answer in time or the editor is
     *         destroyed first.
     */
    QtPromise::QPromise<QPair<int, int>> cursorPositionP();
    void setCursorPosition(const int line, const int column);
    void setCursorPosition(const QPair<int, int>& position);
    void setCursorPosition(const Cursor& cursor);

    /**
     * @brief Tells the editor that mainwindow needs an update on the contents,
     *        selection, and cursor position of the current document
     */
    void requestDocumentInfo();

    /**
     * @brief Asks the editor page for its scroll position without waiting for the answer.
     * @return Settles with a <left, top> pair, or with <0, 0> if the page sent something else; rejected if the
     *         page does not answer in time or the editor is destroyed first.
     */
    QtPromise::QPromise<QPair<int, int>> scrollPositionP();
    void setScrollPosition(const int left, const int top);
    void setScrollPosition(const QPair<int, int>& position);

    /** The bookmark commands of Search → Bookmarks. */
    enum class BookmarkCommand {
        Toggle,   ///< Sets or removes the bookmark on the cursor line.
        Next,     ///< Moves the cursor to the next bookmarked line, wrapping to the first.
        Previous, ///< Moves the cursor to the previous bookmarked line, wrapping to the last.
        ClearAll, ///< Removes all bookmarks.
    };

    /**
     * @brief Runs a bookmark command. Unlike sendMessage(), it does not load a deferred page: the deferred state
     *        follows the command, so that a session saved meanwhile has the right bookmarks.
     * @param command What to do.
     */
    void runBookmarkCommand(BookmarkCommand command);

    /**
     * @brief Asks the editor page for the bookmarked lines without waiting for the answer.
     * @return Settles with the 0-based line numbers in ascending order, empty if there are none; rejected if the page
     *         does not answer in time or the editor is destroyed first.
     */
    QtPromise::QPromise<QList<int>> bookmarksP();

    /**
     * @brief Replaces the document's bookmarks, as when a session or a reloaded file gives them back.
     * @param lines 0-based line numbers; lines past the end of the document are left out.
     */
    void setBookmarks(const QList<int>& lines);

    /**
     * @brief Makes this new, empty editor a second view of another editor's document ("Clone to Other View"): it
     *        takes the document's file, encoding, line endings, language, indentation, spell checking, text and
     *        clean state, and from then on the two editors are linked, see linkedEditor().
     *
     * Edits the original makes while the clone starts are not lost: the original reports its edits from the moment
     * its text is taken.
     * @param original The editor whose document to show; it must not be linked yet.
     * @return Settles once the two are linked; rejected if either is destroyed or the original page does not answer.
     */
    QtPromise::QPromise<void> cloneFrom(Editor* original);

    /**
     * @brief The other view of this document, while there is one. Linked editors pass each other their edits, and
     *        changes of the file path, encoding, BOM, line endings, language and clean state.
     * @return The partner; null if this editor is not linked, or no longer, once the partner is gone.
     */
    Editor* linkedEditor() const;

    /** Whether this editor was created as the clone of a linked pair; a session keeps only the original. */
    bool isClone() const;

    /**
     * @brief Plays one step of a macro in the page: types its text or presses its key.
     * @param payload The step as MacroStep::pagePayload() gives it.
     * @return Settles with the shortcut of an application action the key stands for, in portable text, which the
     *         caller has to trigger; empty if the page handled the key itself.
     */
    QtPromise::QPromise<QString> playMacroStepP(const QVariantMap& payload);

    /** Whether a request to the page is still waiting for its answer; macro playback waits until none is. */
    bool hasPendingRequests() const;

    /**
     * @brief Shows a file read-only in the large file viewer instead of the editor page: only the lines on screen are
     *        read, so files of hundreds of megabytes open quickly. A bar says why and offers to open the file for
     *        editing (largeFileEditingRequested()). The editor page stays empty and is not loaded meanwhile.
     * @param path Local path of the file.
     * @param codec Encoding of the file; one in which \n is a single byte.
     * @param skipBytes Bytes of a byte order mark at the start.
     * @return False if the file cannot be read; the editor stays as it was.
     */
    bool openLargeFileViewer(const QString& path, QTextCodec* codec, qint64 skipBytes);

    /** Shows the editor page again instead of the large file viewer; see openLargeFileViewer(). */
    void closeLargeFileViewer();

    /** Whether the large file viewer shows the file; the editor page then holds no text. */
    bool isLargeFileViewer() const;

    /** The large file viewer; null unless isLargeFileViewer(). */
    LargeFileView* largeFileView() const;

    /**
     * @brief Shows a bar that says that the file mixes UTF-8 with another encoding and becomes UTF-8 when saved. A bar
     *        from loading the file before is removed.
     * @param strayEncoding Name of the other encoding; empty if the file is not mixed, which shows no bar.
     */
    void showMixedEncodingBanner(const QByteArray& strayEncoding);

    /**
     * @brief Whether a large file may open in the viewer; the user turns this off for a file with "Open for
     *        Editing", so that reloading it loads it into the editor.
     */
    void setLargeFileViewerAllowed(bool allowed);
    bool isLargeFileViewerAllowed() const;

    /** A misspelled word of the document, as the page reports it for the context menu. */
    struct MisspelledWord {
        QString word; ///< The word; empty if there is none.
        int fromLine = 0;
        int fromColumn = 0;
        int toLine = 0;
        int toColumn = 0;
    };

    /**
     * @brief Switches spell checking of this document. The page then underlines misspelled words of the lines it
     *        shows, checked with SpellChecker::shared().
     * @param enabled Whether to check.
     * @param language Dictionary to check with, such as "en_US"; checking stays off without one.
     */
    void setSpellCheck(bool enabled, const QString& language);

    /** Whether spell checking is switched on for this document; see setSpellCheck(). */
    bool isSpellCheckEnabled() const;

    /** The dictionary this document is checked with; empty if none was set. */
    QString spellCheckLanguage() const;

    /**
     * @brief Asks the page for the misspelled word at a point, for the context menu.
     * @param pagePoint Point in the page's CSS pixels, relative to the editor view.
     * @return Settles with the word and its range; the word is empty if there is none there or checking is off.
     */
    QtPromise::QPromise<MisspelledWord> misspelledWordAtP(const QPointF& pagePoint);

    /**
     * @brief Replaces a misspelled word, as choosing a suggestion of the context menu does.
     * @param word The word with its range, from misspelledWordAtP().
     * @param replacement Text to put in its place.
     */
    void replaceWord(const MisspelledWord& word, const QString& replacement);

    QString endOfLineSequence() const;
    void setEndOfLineSequence(const QString& endOfLineSequence);

    /**
     * @brief Applies a font family/size to the Editor.
     * @param fontFamily the family to be applied. An empty string or
     *                   nullptr denote no override.
     * @param fontSize the size to be applied. 0 denotes no override.
     */
    void setFont(QString fontFamily, int fontSize, double lineHeight);

    /**
     * @brief Toggles line numbers on/off in the editor
     * @param visible when true, the line numbers will be visible,
     * when false the line numbers will be hidden.
     */
    void setLineNumbersVisible(bool visible);

    QTextCodec* codec() const;

    /**
     * @brief Set the codec for this Editor.
     *        This method does not change the in-memory or on-screen
     *        representation of the document (which is always Unicode).
     *        It serves solely as a way to keep track of the encoding
     *        that needs to be used when the document gets saved.
     * @param codec
     */
    void setCodec(QTextCodec* codec);

    bool bom() const;
    void setBom(bool bom);

    QList<Theme> themes();
    void setTheme(Theme theme);
    static Editor::Theme themeFromName(QString name);

    /**
     * @brief Asks the editor page for its selections without waiting for the answer.
     * @return Settles with the selections, from anchor to head; rejected if the page does not answer in time or the
     *         editor is destroyed first.
     */
    QtPromise::QPromise<QList<Selection>> selectionsP();

    /**
     * @brief Returns the currently selected texts.
     * @return
     */
    Q_INVOKABLE QtPromise::QPromise<QStringList> selectedTexts();

    void setOverwrite(bool overwrite);
    void setTabsVisible(bool visible);

    /**
     * @brief Detect the indentation mode used within the current document.
     * @return a pair whose first element is the document indentation, that is
     *         significative only if the second element ("found") is true.
     */
    QtPromise::QPromise<std::pair<IndentationMode, bool>> detectDocumentIndentation();
    QtPromise::QPromise<IndentationMode> indentationModeP();

    QtPromise::QPromise<QString> getCurrentWord();

    void setSelection(qsizetype fromLine, qsizetype fromCol, qsizetype toLine, qsizetype toCol);

    QtPromise::QPromise<int> lineCount();

private:
    /**
     * @brief Links two editors of one document; see linkedEditor(). The link ends when either is destroyed.
     * @param original The editor that was there first.
     * @param clone The editor created by cloneFrom().
     */
    static void link(Editor* original, Editor* clone);

    /** Ends the link once the partner is gone: this editor is an ordinary one again. */
    void unlink();

    /**
     * @brief Applies a change of the document state to the linked editor too, unless it came from there.
     * @param apply Changes the partner the same way; called with the partner.
     */
    void mirror(const std::function<void(Editor*)>& apply);

    /**
     * @brief Answers the page's J_EVT_SPELL_CHECK_WORDS: checks the words and sends back which are misspelled.
     * @param request {language, words} as the page sends it.
     */
    void checkSpelling(const QVariantMap& request);

    /**
     * @brief Shows the context menu; on a misspelled word with suggestions and "Add to Dictionary" first.
     * @param globalPos Where to show it, in screen coordinates.
     * @param pos The same point in the coordinates of the web view.
     */
    void showContextMenu(const QPoint& globalPos, const QPoint& pos);

    /**
     * @brief Shows the bar above the large file viewer that says why the file is read-only.
     * @param fileSize Size of the file in bytes.
     */
    void showLargeFileBanner(qint64 fileSize);

    /** Shows the standard context menu, with the spelling actions for the word unless it is empty. */
    void popupContextMenu(const QPoint& globalPos, const MisspelledWord& word);

    /** Puts suggestions and "Add to Dictionary" for a misspelled word at the top of a menu. */
    void addSpellingActions(QMenu* menu, const MisspelledWord& word);

    /**
     * @brief Puts the editor's look back after printToPdf() has printed it: the normal style, the given stylesheet
     *        and background, the configured theme and line wrapping.
     * @param backgroundColor Page background from before printing.
     * @param styleSheet Web view stylesheet from before printing.
     */
    void restoreAfterPrinting(const QColor& backgroundColor, const QString& styleSheet);
    friend class ::EditorTabWidget;
#ifdef NQQ_CPP_CORRECTNESS_TESTS
    friend class ::EditorCorrectnessAccess;
#endif

    /** Loads the editor page, the first time and again from the "Reload" button of a failed page. */
    void loadPage();

    /**
     * @brief Sends a request to the page, or keeps it until the page is ready; see asyncSendMessageWithResultP().
     * @param msg Message name.
     * @param data Payload.
     * @return Settles with the page's reply; rejected if the page does not reply in time.
     */
    QtPromise::QPromise<QVariant> sendToPage(const QString& msg, const QVariant& data);

    /**
     * @brief Tells the user in a banner that the editor page failed, with a "Reload" button. Shows one banner at most.
     * @param failure Whether the page could not be loaded or did not become ready in time.
     */
    void showPageFailedBanner(EditorPageWatch::Failure failure);

    /** Removes the banner of a failed page, once the page has become ready after all. */
    void removePageFailedBanner();

    /**
     * @brief Tells the user that the renderer of the editor page crashed, with a "Reload" button. The text the page
     *        held is gone; nothing reloads by itself, so a renderer that crashes again cannot make a loop.
     * @param status Why the renderer ended; a normal end is not a crash and is ignored.
     */
    void onRenderProcessTerminated(QWebEnginePage::RenderProcessTerminationStatus status, int);

    /** Loads the editor page again after its renderer crashed; requests wait until the new page is ready. */
    void reloadAfterCrash();

    /** Identifies a parsed reply that successfully settled a tracked request. */
    struct ResolvedAsyncReply {
        unsigned int id;
        QString message;
    };

    /** Stores a one-way bridge command until the JavaScript editor is ready to receive it. */
    struct QueuedOneWayMessage {
        QString message;
        QVariant payload;
    };

    /** Emits one already-formatted one-way bridge command to the JavaScript editor. */
    using EmitOneWayMessage = std::function<void(const QString&, const QVariant&)>;

    /**
     * Sends a one-way command immediately when the editor is ready, otherwise retains it in FIFO order.
     * This keeps callers responsive during WebEngine startup without losing commands sent before J_EVT_READY.
     */
    static void sendOrQueueOneWayMessage(bool ready,
        std::deque<QueuedOneWayMessage>& pendingMessages,
        const QString& message,
        const QVariant& payload,
        const EmitOneWayMessage& emitMessage)
    {
        if (ready) {
            emitMessage(message, payload);
            return;
        }

        pendingMessages.push_back({message, payload});
    }

    /** Drains queued one-way commands in FIFO order after the JavaScript editor reports readiness. */
    static void flushQueuedOneWayMessages(
        std::deque<QueuedOneWayMessage>& pendingMessages, const EmitOneWayMessage& emitMessage)
    {
        while (!pendingMessages.empty()) {
            QueuedOneWayMessage message = std::move(pendingMessages.front());
            pendingMessages.pop_front();
            emitMessage(message.message, message.payload);
        }
    }

    /** Notifies request/reply listeners before draining one-way commands queued during editor startup. */
    static void notifyReadyAndFlushOneWayMessages(std::deque<QueuedOneWayMessage>& pendingMessages,
        const std::function<void()>& notifyReady,
        const EmitOneWayMessage& emitMessage)
    {
        notifyReady();
        flushQueuedOneWayMessages(pendingMessages, emitMessage);
    }

    /** Registers the QtPromise with the tracker before the caller emits its bridge request. */
    static QtPromise::QPromise<QVariant> registerAsyncPromise(
        AsyncRequestTracker& tracker, unsigned int id, const QString& message)
    {
        return QtPromise::QPromise<QVariant>(
            [&tracker, id, message](const QtPromise::QPromiseResolve<QVariant>& resolve,
                const QtPromise::QPromiseReject<QVariant>& reject) {
                tracker.trackPromise(id, message, resolve, reject);
            });
    }

    /** Callable that emits one fully formatted bridge request. */
    using EmitAsyncRequest = std::function<void()>;

    /** Callable that connects a bridge request to editor readiness and returns that connection. */
    using DeferAsyncRequest = std::function<QMetaObject::Connection(EmitAsyncRequest)>;

    /**
     * Registers before emitting, and cancels deferred emission if the promise times out first.
     *
     * A request that has to wait for the editor page runs on the tracker's ready timeout; the reply timeout
     * only starts once the request is actually sent, so a slowly loading page does not use it up.
     */
    static QtPromise::QPromise<QVariant> registerPromiseAndSend(AsyncRequestTracker& tracker,
        unsigned int id,
        const QString& message,
        bool ready,
        EmitAsyncRequest emitRequest,
        DeferAsyncRequest deferRequest)
    {
        auto promise = registerAsyncPromise(tracker, id, message);
        if (ready) {
            emitRequest();
            return promise;
        }

        tracker.waitForReady(id);
        auto connection = std::make_shared<QMetaObject::Connection>();
        *connection = deferRequest([connection, &tracker, id, emitRequest = std::move(emitRequest)]() mutable {
            QObject::disconnect(*connection);
            if (tracker.isPending(id)) {
                tracker.startReplyTimeout(id);
                emitRequest();
            }
        });
        promise.fail([connection](const std::runtime_error&) {
            QObject::disconnect(*connection);
            return QVariant();
        });
        return promise;
    }

    /** Parses a wire reply and settles it, ignoring malformed, unknown, or late IDs. */
    static std::optional<ResolvedAsyncReply> resolveAsyncReply(
        AsyncRequestTracker& tracker, const QString& wireMessage, const QVariant& data)
    {
        const QString prefix = QStringLiteral("[ASYNC_REPLY]");
        const QString idPrefix = QStringLiteral("[ID=");
        if (!wireMessage.startsWith(prefix) || !wireMessage.endsWith(QLatin1Char(']')))
            return std::nullopt;

        const qsizetype idStart = wireMessage.lastIndexOf(idPrefix);
        if (idStart < prefix.size())
            return std::nullopt;

        bool validId = false;
        const unsigned int id =
            wireMessage.mid(idStart + idPrefix.size(), wireMessage.size() - idStart - idPrefix.size() - 1)
                .toUInt(&validId);
        if (!validId || !tracker.resolve(id, data))
            return std::nullopt;

        return ResolvedAsyncReply{id, wireMessage.mid(prefix.size(), idStart - prefix.size())};
    }

    // These functions should only be used by EditorTabWidget to manage the tab's title. This works around
    // KDE's habit to automatically modify QTabWidget's tab titles to insert shortcut sequences (like &1).
    QString tabName() const;
    void setTabName(const QString& name);

    static std::deque<std::unique_ptr<Editor>> m_editorBuffer;
    std::deque<QueuedOneWayMessage> m_pendingOneWayMessages;
    QVBoxLayout* m_layout;
    CustomQWebView* m_webView;
    /** URL of the editor page, with the theme and engine as query. */
    QUrl m_pageUrl;
    /** Reports a page that could not be loaded or did not become ready. */
    EditorPageWatch* m_pageWatch = nullptr;
    /** The banner shown while the page has failed; null otherwise. */
    QPointer<QWidget> m_pageFailedBanner;
    QPointer<QWidget> m_crashBanner; ///< Banner about a crashed renderer, while it is shown.
    bool m_rendererCrashed = false;  ///< The renderer crashed and the new page has not reported that it is ready.
    JsToCppProxy* m_jsToCppProxy;
    /** Child-owned tracker that bounds every bridge request. */
    AsyncRequestTracker* m_asyncRequestTracker = nullptr;
    QUrl m_filePath = QUrl();
    QString m_tabName;
    bool m_fileOnDiskChanged = false;
    bool m_loaded = false;
    bool m_deferringOneWayMessages = true;
    /** Stands in for the page until it is ready; null for an editor whose page is ready. */
    std::unique_ptr<DeferredPageState> m_deferredState;
    /** The deferred page has started loading. */
    bool m_deferredPageRequested = false;
    QString m_endOfLineSequence = "\n";
    QTextCodec* m_codec = QTextCodec::codecForName("UTF-8");
    bool m_bom = false;
    bool m_customIndentationMode = false;
    bool m_spellCheckEnabled = false;
    LargeFileView* m_largeFileView = nullptr;
    QWidget* m_largeFileBanner = nullptr;
    QPointer<QWidget> m_mixedEncodingBanner;
    bool m_largeFileViewerAllowed = true;
    QFont m_textFont; ///< Font of the text, from setFont(), for a large file viewer opened later.
    QPointer<Editor> m_linkedEditor;
    bool m_isClone = false;
    /** Set while the partner applies a change to this editor, so that it is not passed back. */
    bool m_mirroring = false;
    /** Set while a clone of this editor starts: edits reported before the link are kept for it. */
    bool m_collectingChanges = false;
    /** Edits reported while a clone starts, in order; handed to the clone when the two are linked. */
    QVariantList m_pendingChanges;
    QString m_spellCheckLanguage;
    int m_maxLineLength = 0;
    const Language* m_currentLanguage = nullptr;

    static bool useMonaco();

    void fullConstructor(const Theme& theme, PageLoad pageLoad);

    QtPromise::QPromise<void> setIndentationMode(const bool useTabs, const int size);
    QtPromise::QPromise<void> setIndentationMode(const Language*);

protected:
    /** Loads a deferred page the first time the editor is shown; see PageLoad::OnFirstShow. */
    void showEvent(QShowEvent* event) override;

private slots:
    void on_proxyMessageReceived(QString msg, QVariant data);

signals:
    void messageReceived(QString msg, QVariant data);
    void asyncReplyReceived(unsigned int id, QString msg, QVariant data);
    void gotFocus();
    void mouseWheel(QWheelEvent* ev);
    void urlsDropped(QList<QUrl> urls);
    void bannerRemoved(QWidget* banner);

    // Pre-interpreted messages:
    void contentChanged();
    void cursorActivity(QMap<QString, QVariant> data);
    void documentInfoRequested(QMap<QString, QVariant> data);
    void cleanChanged(bool isClean);
    void themeColorsChanged(const UiThemePalette::EditorColors& colors);
    void fileNameChanged(const QUrl& oldFileName, const QUrl& newFileName);

    /**
     * @brief The editor finished loading. There should be
     *        no need to use this signal outside this class.
     */
    void editorReady();

    void currentLanguageChanged(QString id, QString name);

    /**
     * @brief The editor page is ready again after its renderer crashed. The page is empty: its settings and, for a
     *        file, its text have to be given to it again.
     */
    void pageRestoredAfterCrash();

    /** The user asked to open the file of the large file viewer for editing. */
    void largeFileEditingRequested();

    /**
     * @brief A key was pressed in the editor page; see CustomQWebView::keyPressed().
     * @param key Qt::Key of the event.
     * @param modifiers Its modifiers.
     * @param text The text it types; empty for keys that type nothing.
     */
    void keyPressedInPage(int key, Qt::KeyboardModifiers modifiers, const QString& text);

    /** An input method committed text in the editor page. */
    void textCommittedInPage(const QString& text);

    /**
     * @brief A key the page was given with setForwardedShortcuts() was pressed in the editor.
     * @param shortcut The key sequence, as the action has it.
     */
    void shortcutPressed(const QKeySequence& shortcut);

public slots:

    // [[deprecated]]
    void sendMessage(const QString msg, const QVariant data);
    // [[deprecated]]
    void sendMessage(const QString msg);

    QtPromise::QPromise<QVariant> asyncSendMessageWithResultP(const QString msg, const QVariant data);
    QtPromise::QPromise<QVariant> asyncSendMessageWithResultP(const QString msg);

    /**
     * @brief Returns the content of the editor layed out in a pdf file that can be directly saved to disk.
     *        This method produces light, vector graphics.
     * @param pageLayout
     * @return
     */
    QtPromise::QPromise<QByteArray> printToPdf(
        const QPageLayout& pageLayout = QPageLayout(QPageSize(QPageSize::A4), QPageLayout::Portrait, QMarginsF()));
};

} // namespace EditorNS

#endif // EDITOR_H
