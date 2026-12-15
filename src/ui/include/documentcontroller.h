#ifndef DOCUMENTCONTROLLER_H
#define DOCUMENTCONTROLLER_H

#include <QList>
#include <QObject>
#include <QPointer>
#include <QString>
#include <QStringList>
#include <QUrl>
#include <QtPromise>

#include <functional>
#include <memory>

class DocEngine;
class EditorTabWidget;
class MainWindow;
class NqqSettings;
class QDragEnterEvent;
class QDropEvent;
class TopEditorContainer;

namespace EditorNS {
class Editor;
}

/**
 * Coordinates the document lifecycle for one MainWindow.
 *
 * MainWindow owns this QObject through Qt parent ownership. The engine, editor
 * container, settings, generated UI, and actions remain owned elsewhere and
 * are referenced non-owningly.
 */
class DocumentController : public QObject {
public:
    /**
     * Creates a controller for @p window using non-owning references to its
     * document engine, editor container, and settings.
     */
    DocumentController(
        MainWindow& window, DocEngine& docEngine, TopEditorContainer& editorContainer, NqqSettings& settings);

    /// Opens paths supplied on the command line and applies an optional cursor position after loading.
    void openCommandLineProvidedUrls(const QString& workingDirectory, const QStringList& arguments);

    /// Accepts a drag operation when it carries URLs.
    void handleDragEnter(QDragEnterEvent* event);

    /// Opens URLs dropped on the main window.
    void handleDrop(QDropEvent* event);

    /// Opens URLs dropped on an editor, or on the active view when @p sourceEditor is null.
    void openDroppedUrls(QList<QUrl> urls, EditorNS::Editor* sourceEditor = nullptr);

    /**
     * @brief Shows a document in the other view too ("Clone to Other View"); the two editors stay linked, see
     *        EditorNS::Editor::linkedEditor(). A document that already has a clone shows that one instead.
     * @param tabWidget View of the document.
     * @param tab Tab of the document in that view.
     * @return Settles once the clone holds the text; rejected if the document's page does not answer.
     */
    QtPromise::QPromise<void> cloneToOtherView(EditorTabWidget* tabWidget, int tab);

    /**
     * @brief Loads the file of a large file viewer into the editor, after the user confirmed that this takes memory;
     *        later reloads keep it in the editor.
     * @param editor Editor that shows the large file viewer.
     */
    void openLargeFileForEditing(EditorNS::Editor* editor);

    /**
     * @brief Tells the user that a document shown in the large file viewer is read-only, if it is.
     * @param editor The document's editor.
     * @return True if it is read-only, so that the caller does not change or save it.
     */
    bool refuseLargeFileViewer(EditorNS::Editor* editor);

    /// Shows the file picker and opens the selected documents.
    void openFiles();

    /// Shows the folder picker and opens its non-hidden, non-backup files.
    void openFolder();

    /**
     * @brief Saves cached session data or checks all documents before the window closes.
     * @return Settles with true once the window may close, or with false if the user chose to keep it open.
     *         Saving the session asks every editor page for its state, so this settles a little later.
     */
    QtPromise::QPromise<bool> prepareToClose();

    /**
     * @brief Closes one tab using the requested removal and prompting policy.
     * @param remove Whether to remove the tab; false only asks about and saves unsaved changes.
     * @param force Whether to close without asking about unsaved changes.
     * @return Settles with a MainWindow::tabCloseResult once the tab is closed or the user cancelled; never
     *         rejected. The editor page is asked whether the document has unsaved changes, so this settles later.
     */
    QtPromise::QPromise<int> closeTab(EditorTabWidget* tabWidget, int tab, bool remove, bool force);

    /// Closes one tab, prompting for unsaved changes when needed; see the other overload.
    QtPromise::QPromise<int> closeTab(EditorTabWidget* tabWidget, int tab);

    /**
     * @brief Saves a document, prompting for a path when it has none.
     * @return Settles with a DocEngine::saveFileResult; never rejected.
     */
    QtPromise::QPromise<int> save(EditorTabWidget* tabWidget, int tab);

    /**
     * @brief Saves a document to a selected path, optionally leaving the original association unchanged.
     * @return Settles with a DocEngine::saveFileResult; never rejected.
     */
    QtPromise::QPromise<int> saveAs(EditorTabWidget* tabWidget, int tab, bool copy);

    /// Closes every document after confirming all unsaved changes.
    void closeAll();

    /// Closes every document except the active one.
    void closeAllExceptCurrent();

    /// Closes every document to the left of the active tab.
    void closeLeft();

    /// Closes every document to the right of the active tab.
    void closeRight();

    /// Saves all dirty documents until one save is cancelled.
    void saveAll();

    /// Handles a document becoming changed or removed on disk.
    void fileOnDiskChanged(EditorTabWidget* tabWidget, int tab, bool removed);

    /**
     * @brief Gives an editor page that was loaded again after its renderer crashed the text of its file, read from
     *        disk. A document without a file, or whose file is gone, stays empty.
     * @param editor Editor whose page was loaded again.
     */
    void restoreDocumentAfterCrash(EditorNS::Editor* editor);

    /// Clears disk-change UI after a successful save and puts the file at the top of the recent documents.
    void documentSaved(EditorTabWidget* tabWidget, int tab);

    /// Clears disk-change UI and refreshes the active editor after a reload.
    void documentReloaded(EditorTabWidget* tabWidget, int tab);

    /// Updates recent history and post-load document checks.
    void documentLoaded(EditorTabWidget* tabWidget, int tab, bool wasAlreadyOpened, bool updateRecentDocs);

    /// Reloads the active document from disk with its current encoding.
    void reloadCurrentDocument();

    /**
     * @brief Applies the .editorconfig of an opened file to its editor: the indentation and the line length for the
     *        column ruler. The properties for saving are applied when saving; see DocEngine::saveDocument().
     * @param editor Editor of the file.
     * @return Whether the .editorconfig set the indentation.
     */
    bool applyEditorConfig(EditorNS::Editor* editor);

    /**
     * @brief Opens the file of the tab closed last in this window, skipping files that no longer exist. Each call
     *        goes one tab further back; once there are none left, it does nothing.
     */
    void reopenClosedTab();

    /// Saves the active document under a new name and removes the old local file.
    void renameCurrentDocument();

    /// Clears the recent-document history.
    void clearRecentFiles();

    /// Opens every recent document, after resolving missing-file entries with the user.
    void openAllRecentFiles();

    /// Opens one recent-file entry or removes it when the user declines recreation.
    void openRecentFileEntry(const QUrl& url);

    /// Shows a session picker and loads the selected session.
    void loadSession();

    /// Shows a session picker and saves the current session.
    void saveSession();

    /// Resolves a command-line or search result path relative to the window working directory.
    QUrl stringToUrl(const QString& fileName, const QString& workingDirectory = QString()) const;

private:
    /**
     * @brief Puts a file at the top of the recent documents, once, and keeps the list at its maximum length.
     * @param url File that was opened or saved.
     */
    void addRecentDocument(const QUrl& url);

    /**
     * @brief Persists the current tabs to the recovery cache, allowing retry or ignore on failure.
     * @return Settles with true if the tabs were saved or the user chose to go on without them, false to abort.
     */
    QtPromise::QPromise<bool> saveTabsToCache();

    /**
     * @brief Confirms every dirty tab can be finalized without removing it.
     * @return Settles with false as soon as the user cancels, true once every tab was handled.
     */
    QtPromise::QPromise<bool> finalizeAllTabs();

    /** An open document, identified by its editor: its tab index can change while other tabs close. */
    struct OpenDocument {
        QPointer<EditorTabWidget> tabWidget;
        QPointer<EditorNS::Editor> editor;
    };

    /** A fixed list of documents to work through, shared by the steps of an asynchronous loop. */
    using OpenDocuments = std::shared_ptr<const QList<OpenDocument>>;

    /**
     * @brief Lists the open documents of the window in tab order.
     * @param include Decides for a tab widget, a tab index and its editor whether the document is listed.
     */
    OpenDocuments openDocuments(const std::function<bool(EditorTabWidget*, int, EditorNS::Editor*)>& include) const;

    /**
     * @brief Asks for each document, one after another, whether it may close, and saves it if the user wants.
     *        Nothing is removed. Documents closed in the meantime are skipped.
     * @return Settles with false as soon as the user cancels, true once all were asked.
     */
    QtPromise::QPromise<bool> confirmClosing(OpenDocuments documents, qsizetype next = 0);

    /** Closes the documents without asking, last first. */
    void closeWithoutAsking(const OpenDocuments& documents);

    /**
     * @brief Saves the documents with unsaved changes, one after another, until the user cancels a save.
     * @return Settles once all were handled or a save was cancelled.
     */
    QtPromise::QPromise<void> saveUnsaved(OpenDocuments documents, qsizetype next = 0);

    /**
     * @brief Asks the editor page whether a document has unsaved changes and, if so, the user what to do.
     * @param remove Whether to remove the tab once it may close.
     * @return Settles with a MainWindow::tabCloseResult.
     */
    QtPromise::QPromise<int> askToClose(
        QPointer<EditorTabWidget> tabWidget, QPointer<EditorNS::Editor> editor, bool remove);

    /** Removes the tab of an editor at its current position; does nothing if the tab is gone already. */
    void removeTab(EditorTabWidget* tabWidget, EditorNS::Editor* editor);

    /**
     * @brief Cleans up after closing a tab: deletes an emptied view, or opens a new document or exits when the
     *        last tab is gone.
     * @return @p result, so the step can be the last one of a chain.
     */
    int finishClosingTab(EditorTabWidget* tabWidget, int result);

    /// Prompts whether a dirty tab should be saved, discarded, or kept open.
    int askIfWantToSave(EditorTabWidget* tabWidget, int tab, int reason);

    /// Chooses the existing path or a language-aware default for the save dialog.
    QUrl saveDialogDefaultFileName(EditorTabWidget* tabWidget, int tab) const;

    MainWindow& m_window;
    DocEngine& m_docEngine;
    TopEditorContainer& m_editorContainer;
    NqqSettings& m_settings;
    /** Files of the tabs closed one by one in this window, the last closed at the end; see reopenClosedTab(). */
    QList<QUrl> m_closedFiles;
};

#endif // DOCUMENTCONTROLLER_H
