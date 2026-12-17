#ifndef DOCENGINE_H
#define DOCENGINE_H

#include "editortabwidget.h"
#include "topeditorcontainer.h"

#include <QDateTime>
#include <QFile>
#include <QFileSystemWatcher>
#include <QHash>
#include <QMessageBox>
#include <QObject>
#include <QPointer>
#include <QUrl>

#include <memory>

/**
 * @brief Provides methods for managing documents
 *
 * This class is responsible for reading files, monitoring
 * file changes, text encoding, etc.
 */
class DocEngine : public QObject {
    Q_OBJECT
public:
    explicit DocEngine(TopEditorContainer* topEditorContainer, QObject* parent = nullptr);
    ~DocEngine();

    struct DecodedText {
        QString text;
        QTextCodec* codec = nullptr;
        bool bom = false;
        bool error = false;
        QByteArray strayEncoding; ///< Encoding of the bytes that were no UTF-8 in a mixed file; else empty.
    };

    enum FileSizeAction { FileSizeActionAsk, FileSizeActionYesToAll, FileSizeActionNoToAll };

    enum ReloadAction {
        ReloadActionDont, // Don't reload documents, instead just focus them
        ReloadActionAsk,  // Ask user to reload if it would cause unsaved changes to be discarded
        ReloadActionDo    // Always reload documents
    };

    /**
     * @brief The DocumentLoader struct is an aggregation of all possible arguments for document loading.
     *        Only setTabWidget and setUrl(s) are necessary settings. All others have sensible defaults.
     *        Create new instances of this class using DocEngine::getDocumentLoader()
     */
    struct DocumentLoader {
        // Set the URL(s) of files to be loaded
        DocumentLoader& setUrl(const QUrl& url)
        {
            this->urls << url;
            return *this;
        }
        DocumentLoader& setUrls(const QList<QUrl>& newUrls)
        {
            this->urls = newUrls;
            return *this;
        }

        // Set how files should be handled that trigger a file-size warning.
        DocumentLoader& setFileSizeWarning(FileSizeAction fsa)
        {
            fileSizeAction = fsa;
            return *this;
        }

        // If true, the documents' parent directory will be remembered as the last opened dir.
        DocumentLoader& setRememberLastDir(bool rld)
        {
            rememberLastDir = rld;
            return *this;
        }

        // Set if document has Byte Order Marks set
        DocumentLoader& setBOM(bool setBom)
        {
            bom = setBom;
            return *this;
        }

        // Sets the TextCodec to decode the file as.
        DocumentLoader& setTextCodec(QTextCodec* codec)
        {
            textCodec = codec;
            return *this;
        }

        // Set the TabWidget the documents should be loaded into
        DocumentLoader& setTabWidget(EditorTabWidget* tw)
        {
            tabWidget = tw;
            return *this;
        }

        // Determines how already opened documents should be treated.
        DocumentLoader& setReloadAction(ReloadAction reload)
        {
            reloadAction = reload;
            return *this;
        }

        // Index of the URL that must be loaded with highest priority, for example because
        // it will be the one with user focus. With constants ALL_MINIMUM_PRIORITY and
        // ALL_MAXIMUM_PRIORITY, all URLs will be loaded with the same low or high priority.
        // This parameter has effect only for background executions (i.e. executeInBackground()).
        DocumentLoader& setPriorityIdx(int idx)
        {
            priorityIdx = idx;
            return *this;
        }

        // Set whether, after an Editor has been created and his content has been loaded,
        // the document loader should take care of things like assigning a file path to the
        // editor, setting the syntax highlighting, enabling monitoring and so on.
        // If not nullptr, runs the specified function to allow manual initialization instead
        // of the internal one. Note that, in case of a document reload, the internal
        // initialization is used regardless of this parameter. Similarly, this parameter
        // is ignored for non-background executions (i.e. execute()).
        // This is useful for example in case of loading tabs from a session, where in some
        // cases a fake file path (different from the data source) must be assigned to the
        // Editor during its loading.
        //
        // If this function is called, it will be called asynchronously. However, the function
        // itself must be synchronous so that the DocumentLoader knows when to emit the
        // DocumentLoaded event.
        DocumentLoader& setManualEditorInitialization(std::function<void(Editor* editor, const QUrl& url)> f)
        {
            manualEditorInitialization = f;
            return *this;
        }

        /**
         * @brief Sets when the editors of new tabs load their page; for background executions only.
         * @param load Editor::PageLoad::OnFirstShow for tabs that are not shown yet, such as the background tabs of
         *             a session: they neither become the current tab nor take the focus.
         */
        DocumentLoader& setPageLoad(Editor::PageLoad load)
        {
            pageLoad = load;
            return *this;
        }

        /**
         * @brief execute Runs the load operation.
         */
        QtPromise::QPromise<void> execute()
        {
            Q_ASSERT(tabWidget != nullptr);
            return docEngine.loadDocuments(*this);
        }

        QList<std::pair<Editor*, QtPromise::QPromise<Editor*>>> executeInBackground()
        {
            Q_ASSERT(tabWidget != nullptr);
            return docEngine.loadDocumentsInBackground(*this);
        }

        static constexpr int ALL_MINIMUM_PRIORITY = -1;
        static constexpr int ALL_MAXIMUM_PRIORITY = -2;

        // See here for the arguments' default values
        QList<QUrl> urls;
        EditorTabWidget* tabWidget = nullptr;
        QTextCodec* textCodec = nullptr;
        ReloadAction reloadAction = ReloadActionAsk;
        bool rememberLastDir = true;
        bool bom = false;
        FileSizeAction fileSizeAction = FileSizeActionAsk;
        int priorityIdx = ALL_MAXIMUM_PRIORITY;
        std::function<void(Editor* editor, const QUrl& url)> manualEditorInitialization = nullptr;
        Editor::PageLoad pageLoad = Editor::PageLoad::Immediately;

    private:
        friend class DocEngine;
        DocumentLoader(DocEngine& eng)
            : docEngine(eng)
        {
        }
        DocEngine& docEngine;
    };

    /**
     * @brief getDocumentLoader Creates a new DocumentLoader with this DocEngine as its parent.
     *        Use this object to load or reload documents.
     */
    DocumentLoader getDocumentLoader() { return DocumentLoader(*this); }

    /**
     * Describes the result of a save process.
     * For example, if the user cancels the save dialog, \p saveFileResult_Canceled is returned.
     */
    enum saveFileResult {
        saveFileResult_Saved,   /** The file was saved  */
        saveFileResult_Canceled /** The save process was canceled */
    };

    /**
     * @brief Saves a document to the file system.
     * @param tabWidget tabWidget where the document is
     * @param tab tab of the tabWidget that identifies the document
     * @param outFileName Where to save the file. If it's an empty url,
     *                    then the file name is the same as the current
     *                    file name of the document.
     * @param copy If true, do not change the file name of the document to the
     *             new path. Just save a copy.
     * @return Settles with a saveFileResult once the file is written or the user gave up; never rejected. The text
     *         is taken from the editor page first, without waiting, so this settles a little later.
     */
    QtPromise::QPromise<int> saveDocument(
        EditorTabWidget* tabWidget, int tab, QUrl outFileName = QUrl(), bool copy = false);

    /**
     * @brief Takes the text of an editor as it is written to disk: with the document's line endings, codec and BOM.
     * @param editor Editor whose page is asked for the text.
     * @return Settles with the content; rejected if the page does not answer in time or the editor is destroyed.
     */
    static QtPromise::QPromise<DecodedText> contentOf(Editor* editor);

    /**
     * @brief Applies the .editorconfig of the file a document is saved to: line endings and encoding to the editor,
     *        and trimming trailing white space and a final line break to its text.
     * @param editor Editor of the document.
     * @param outFileName The file the document is saved to; its .editorconfig counts, also for "Save As".
     * @return Settles once the page has made its edits; the text it gives afterwards is the one to write.
     */
    static QtPromise::QPromise<void> applyEditorConfigForSaving(Editor* editor, const QUrl& outFileName);

    void closeDocument(EditorTabWidget* tabWidget, int tab);

    QPair<int, int> findOpenEditorByUrl(const QUrl& filename) const;

    void monitorDocument(Editor* editor);
    void unmonitorDocument(Editor* editor);
    bool isMonitored(Editor* editor);

    int addNewDocument(QString name, bool setFocus, EditorTabWidget* tabWidget);
    /**
     * @brief Decodes the document again with another codec, as if it had been read with that codec.
     * @param editor Editor of the document; may be closed before the editor page answers.
     * @param codec Codec to interpret the document with from now on.
     * @param bom Whether the document has a byte order mark.
     * @return Settles once the text has been converted, or nothing happened because the editor was closed.
     */
    QtPromise::QPromise<void> reinterpretEncoding(Editor* editor, QTextCodec* codec, bool bom);
    static DocEngine::DecodedText readToString(QFile* file);
    static DocEngine::DecodedText readToString(QFile* file, QTextCodec* codec, bool bom);
    /**
     * @brief Encodes the text and writes it to the device, which is opened and then closed (or committed).
     * @param io Device to write to; a QSaveFile is committed, so its target is replaced only after all data
     *           has been written.
     * @param write Text, codec and BOM setting to write.
     * @return true only if every byte reached the device, including the final flush; a full disk or a short
     *         write returns false.
     */
    static bool writeFromString(QIODevice* io, const DecodedText& write);
    static bool isUtf16Codec(const QTextCodec* codec);

    /**
     * @brief Decodes a byte array into a string, trying to guess the best
     *        codec.
     *
     * A BOM wins, then UTF-16 without BOM, then valid UTF-8 (including pure
     * ASCII). Only content that is none of these is handed to uchardet,
     * falling back to windows-1252.
     * @param contents Complete file content, possibly starting with a BOM.
     * @return The decoded text and the codec used; bom is set when the
     *         content started with one.
     */
    static DecodedText decodeText(const QByteArray& contents);

    /**
     * @brief Whether every character of a text can be written in an encoding.
     * @param codec Encoding the text would be written in.
     * @param text Text to check.
     * @return false if writing would replace a character, for example "€" in ISO-8859-1.
     */
    static bool canEncode(const QTextCodec* codec, const QString& text);

    /** A Unicode encoding for a text, with whether to write a byte order mark. */
    struct UnicodeEncoding {
        QTextCodec* codec = nullptr; ///< UTF-8, or UTF-16 if not even UTF-8 can represent the text.
        bool bom = false;            ///< true for UTF-16, so that readers detect the byte order.
    };

    /**
     * @brief The encoding to fall back to for a text its own encoding cannot represent: UTF-8, or UTF-16 if not even
     *        UTF-8 can, for example with an unpaired surrogate.
     * @param text Text to write.
     * @return Codec and byte order mark setting to write the text with.
     */
    static UnicodeEncoding unicodeEncodingFor(const QString& text);

    /**
     * @brief Builds the command that pkexec runs to copy a prepared file over the target as root.
     *
     * If the helper notepadqq-save-as-root is installed, it is used: pkexec then authorizes Notepadqq's own polkit
     * action, whose dialog says that Notepadqq wants to save a file, and the helper checks the paths before it writes.
     * Without it, cp copies the file, and the dialog asks to run cp.
     * @param source File the user owns, with the text to save.
     * @param target File to overwrite. The helper refuses symbolic links, so they are resolved for it: those of the
     *               file, or those of its directory if the file does not exist yet.
     * @return Program and arguments for pkexec; empty if neither the helper nor cp can be found.
     */
    static QStringList rootCopyCommand(const QString& source, const QString& target);

    /**
     * @brief Writes text that was taken from an editor beforehand, so that the editor page need not be asked
     *        again. Used for session caches, whose editors may be closed by the time the files are written.
     *        Writes through QSaveFile: the file is replaced only once all data has been written, so a failed
     *        write leaves the previous content intact. Falls back to writing in place when the directory does
     *        not allow creating the temporary file.
     * @param outFileName Local file to create or overwrite.
     * @param content Text with the document's line endings already applied, plus its codec and BOM setting.
     * @return true if the file was written completely.
     */
    static bool write(QUrl outFileName, const DecodedText& content);

    /**
     * @brief Name for a new, untitled document: "new N" with the lowest number no tab of this window uses.
     * @return The name; numbers of closed tabs are reused, as in Notepad++.
     */
    QString getNewDocumentName() const;

private:
    /** What a save left on disk: enough to recognise the file as long as nobody else has written it since. */
    struct SavedFileStamp {
        QDateTime lastModified;
        qint64 size = 0;
    };

    TopEditorContainer* m_topEditorContainer;
    QFileSystemWatcher* m_fsWatcher;

    /**
     * The files of open documents as their last save left them, by local path. macOS reports a change some time
     * after it happened, so the report of an own save can come once the file is watched again; a report that still
     * finds the file as saved is ignored. Bounded by the open documents: closing one removes its entry.
     */
    QHash<QString, SavedFileStamp> m_savedFiles;

    /** Remembers how the save just made left the file; see m_savedFiles. */
    void rememberSavedFile(const QString& fileName);

    /**
     * @brief Whether the file is still exactly as the last own save left it.
     * @param fileName Local path of the file.
     * @return True for a change report that only tells about the own save; false if the file was written, removed or
     *         never saved by this window.
     */
    bool isUnchangedSinceOwnSave(const QString& fileName) const;

    /**
     * @brief Read a file and puts the content into the provided Editor, clearing
     *        its history and marking it as clean. Tries to automatically
     *        detect the encoding.
     * @param file
     * @param editor
     * @return fulfilled if successful, rejected otherwise
     */
    QtPromise::QPromise<void> read(QFile* file, Editor* editor);
    QtPromise::QPromise<void> read(QFile* file, Editor* editor, QTextCodec* codec, bool bom);
    // FIXME Separate from reload

    /**
     * @brief loadDocuments Responsible for loading or reloading a number of text files.
     * @param docLoader Contains parameters for document loading. See DocumentLoader class for info.
     */
    QtPromise::QPromise<void> loadDocuments(const DocumentLoader& docLoader);

    /**
     * @brief Loads documents in background. Experimental API that needs to be integrated
     * into DocumentLoader.
     * @param docLoader
     * @return
     */
    QList<std::pair<Editor*, QtPromise::QPromise<Editor*>>> loadDocumentsInBackground(const DocumentLoader& docLoader);

    /** What reading a file into an editor ended with, after the user answered any error dialog. */
    enum class ReadOutcome {
        Loaded,     ///< The text is in the editor, its history cleared and the document marked clean.
        Ignored,    ///< Reading failed and the user chose to go on without this file.
        Aborted,    ///< Reading failed and the user chose to stop loading further files.
        EditorGone, ///< The editor or this DocEngine was destroyed before the text arrived.
    };

    /** Everything readWithRetry() needs to read one file and to ask the user if that fails. */
    struct ReadRequest {
        QString fileName;                     ///< Local path of the file to read.
        QPointer<Editor> editor;              ///< Editor that receives the text; may be closed meanwhile.
        QTextCodec* codec = nullptr;          ///< Codec to decode with, or nullptr to detect it.
        bool bom = false;                     ///< Passed on to read().
        QMessageBox::StandardButtons choices; ///< Buttons of the error dialog; Retry reads the file again.
    };

    /** Cursor, scroll position and language of a document being reloaded, restored once the new text is in. */
    struct ReloadState {
        QPair<int, int> scrollPosition;
        QPair<int, int> cursorPosition;
        QList<int> bookmarks;
        const EditorNS::Language* language = nullptr;
    };

    /**
     * @brief Reads a file into an editor without waiting for the editor page. If reading fails, asks the user
     *        whether to retry.
     * @return Settles once the text is in the editor, the user gave up, or the editor was closed; never rejected.
     */
    QtPromise::QPromise<ReadOutcome> readWithRetry(const ReadRequest& request);

    /**
     * @brief Remembers the view of a document that is about to be reloaded. If asked to, lets the user cancel a
     *        reload that would discard unsaved changes.
     * @param editor Editor of the open document; may be closed while the editor page answers.
     * @param fileName Name shown in the reload dialog.
     * @param askBeforeDiscarding Whether to ask the user when the document has unsaved changes.
     * @param state Receives the scroll and cursor position and the language.
     * @return true to go on with the reload; false if the user cancelled or the editor was closed. Never rejected.
     */
    QtPromise::QPromise<bool> prepareReload(
        QPointer<Editor> editor, const QString& fileName, bool askBeforeDiscarding, std::shared_ptr<ReloadState> state);

    /**
     * @brief Closes the untouched new document of a tab widget that holds just one other tab, so that opening a
     *        file replaces it. Whether the document is untouched is asked from the editor page, so the tab may
     *        close a little later.
     * @param tabWidget Tab widget the file was opened in.
     * @param openedEditor Editor of the opened file; it is never closed.
     */
    void closeUntouchedNewTab(EditorTabWidget* tabWidget, Editor* openedEditor);

    void monitorDocument(const QString& fileName);
    void unmonitorDocument(const QString& fileName);

    /**
     * @brief Decodes a byte array into a string, using the specified codec.
     *
     * Bytes that are no valid UTF-8 are read with an older encoding when the codec is UTF-8, so that they are not lost
     * as U+FFFD; see decodeMixedUtf8().
     * @param contents
     * @param codec
     * @param contentHasBOM Simply copied to the result struct.
     * @return The text; strayEncoding names the older encoding if there were such bytes.
     */
    static DecodedText decodeText(const QByteArray& contents, QTextCodec* codec, bool contentHasBOM);

    /**
     * @brief Finds pkexec, the polkit tool that runs a command as root after asking for authorization. KDE and GNOME
     *        authorize saving as root through polkit as well.
     * @return Absolute path of pkexec, or an empty string where it is missing or not used (macOS, Windows).
     */
    static QString findPkexec();

    /** A save whose text has arrived from the editor page and is about to be written. */
    struct PendingSave {
        QPointer<EditorTabWidget> tabWidget; ///< Tab widget of the document; may be closed meanwhile.
        QPointer<Editor> editor;             ///< Editor of the document; may be closed meanwhile.
        QUrl outFileName;                    ///< Local file to write.
        bool copy = false;                   ///< Whether only a copy is saved; see saveDocument().
        DecodedText content;                 ///< Text to write.
        int historyGeneration = 0;           ///< History generation of the editor before the text was taken.
    };

    /** What the user chose after writing a file failed. */
    enum class WriteErrorChoice { Abort, Retry, RetryAsRoot };

    /** What the user chose for a text that the document's encoding cannot represent completely. */
    enum class UnencodableChoice { SaveAsUtf8, SaveAnyway, Cancel };

    /** How copying a file as root ended. */
    enum class RootCopy { Copied, Dismissed, Failed };

    /**
     * @brief Writes a document whose text has arrived, asking the user what to do if writing fails.
     * @param save The document and its text.
     * @return Settles with a saveFileResult; never rejected. Saving as root settles once pkexec has finished.
     */
    QtPromise::QPromise<int> writeSavedDocument(const PendingSave& save);

    /**
     * @brief Tells the user that a file could not be written and asks how to go on.
     * @param file The file that failed; its name and error are shown.
     * @param canRetryAsRoot Whether to offer "Retry as Root", i.e. whether pkexec is available.
     * @return The user's choice; closing the dialog counts as Abort.
     */
    WriteErrorChoice askAfterWriteError(const QFileDevice& file, bool canRetryAsRoot);

    /**
     * @brief Tells the user that the text has characters its encoding cannot represent, and asks how to save it.
     * @param fileName File that is about to be written.
     * @param codec Encoding of the document.
     * @return The user's choice; closing the dialog counts as Cancel.
     */
    UnencodableChoice askAboutUnencodableText(const QString& fileName, const QTextCodec* codec);

    /**
     * @brief Tells the user that a file is saved as UTF-16 because not even UTF-8 could represent its text.
     * @param fileName File that is about to be written.
     */
    void tellSavedAsUtf16(const QString& fileName);

    /**
     * @brief Saves a document through pkexec, without waiting for it in the GUI thread. The text is written to a
     *        private temporary file first, which root then copies over the target.
     * @param pkexec Path of pkexec, from findPkexec().
     * @param save The document and its text.
     * @return Settles with saveFileResult_Saved once the file is written, with saveFileResult_Canceled if the user
     *         dismissed the authentication or is not authorized, and otherwise asks again what to do.
     */
    QtPromise::QPromise<int> saveAsRoot(const QString& pkexec, const PendingSave& save);

    /**
     * @brief Copies a prepared file over the target as root. Only this single copy runs privileged.
     * @param pkexec Path of pkexec, from findPkexec().
     * @param source File the user owns, with the text to save.
     * @param target File to overwrite.
     * @return Settles once pkexec has finished; never rejected.
     */
    static QtPromise::QPromise<RootCopy> copyAsRoot(
        const QString& pkexec, const QString& source, const QString& target);

    /**
     * @brief Updates the editor after its text was written: file name, language, the disk watch and documentSaved().
     *        The document is marked clean only if it has not changed since its text was taken.
     * @param save The document that was written.
     */
    void finishSavedDocument(const PendingSave& save);

signals:
    /**
     * @brief The monitored file has changed. Remember to call
     *        monitorDocument() again if you want to keep monitoring it.
     * @param tabWidget
     * @param tab
     * @param removed true if the file has been removed from the disk
     */
    void fileOnDiskChanged(EditorTabWidget* tabWidget, int tab, bool removed);

    /**
     * @brief The document has been successfully saved. This event is
     *        not emitted if the document has just been copied to another
     *        location.
     * @param tabWidget
     * @param tab
     */
    void documentSaved(EditorTabWidget* tabWidget, int tab);

    void documentReloaded(EditorTabWidget* tabWidget, int tab);

    /**
     * @brief The document has been successfully loaded.
     * @param tabWidget The TabWidget that contains the loaded doc.
     * @param tab The tab index of the loaded doc.
     * @param wasAlreadyOpened True if the document was only reloaded.
     * @param updateRecentDocuments True if the document should be remembered
     *        as a recently opened file.
     */
    void documentLoaded(EditorTabWidget* tabWidget, int tab, bool wasAlreadyOpened, bool updateRecentDocuments);

private slots:
    void documentChanged(QString fileName);

private:
    /**
     * @brief Tells about a file changed or removed on disk: marks its tab as changed and emits fileOnDiskChanged(),
     *        which shows the bar that asks whether to reload it.
     * @param tabWidget View of the tab.
     * @param editor Editor of the file.
     * @param removed Whether the file no longer exists.
     */
    void reportChangedDocument(EditorTabWidget* tabWidget, Editor* editor, bool removed);

    /**
     * @brief Reloads a file changed on disk without asking, keeping the cursor and scroll position; a cursor on the
     *        last line moves to the new last line. For General/ReloadChangedFiles and tabs without unsaved changes.
     * @param tabWidget View of the tab.
     * @param editor Editor of the file.
     */
    void reloadChangedDocument(EditorTabWidget* tabWidget, Editor* editor);
};

#endif // DOCENGINE_H
