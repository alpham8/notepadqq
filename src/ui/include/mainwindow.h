#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include "docengine.h"
#include "include/Extensions/extension.h"
#include "include/Search/advancedsearchdock.h"
#include "include/Search/frmsearchreplace.h"
#include "include/nqqsettings.h"
#include "include/topeditorcontainer.h"

#include "QtPrintSupport/QPrinter"
#include <QCloseEvent>
#include <QLabel>
#include <QMainWindow>
#include <QPointer>
#include <QtPromise>

namespace Ui {
class MainWindow;
}

class WindowUiController;
class DocumentController;
class EditorUiController;
class MacroController;

class MainWindow : public QMainWindow {
    Q_OBJECT

    friend class WindowUiController;
    friend class DocumentController;
    friend class EditorUiController;

public:
    /**
     * @brief The context menu of the toolbar and the status bar: the bars that can be shown or hidden, so that a
     *        hidden menu bar can be found again, and the dock widgets.
     * @return A new menu the caller owns.
     */
    QMenu* createPopupMenu() override;

    explicit MainWindow(const QString& workingDirectory, const QStringList& arguments, QWidget* parent = nullptr);
    explicit MainWindow(const QStringList& arguments, QWidget* parent = nullptr);
    ~MainWindow();

    static QList<MainWindow*> instances();
    static MainWindow* lastActiveInstance();

    /**
     * Describes the result of a tab closing process.
     */
    enum tabCloseResult {
        tabCloseResult_Saved /** The tab was closed and the file was saved */
        ,
        tabCloseResult_NotSaved /** The tab was closed and the file wasn't saved */
        ,
        tabCloseResult_AlreadySaved /** The tab was closed and the file was already saved */
        ,
        tabCloseResult_Canceled /** The close process was canceled */
    };

    /**
     * Reasons for asking to save changes
     */
    enum askToSaveChangesReason {
        askToSaveChangesReason_tabClosing /** The tab is closing */
        ,
        askToSaveChangesReason_generic /** Generic reason */
    };

    TopEditorContainer* topEditorContainer();

    void removeTabWidgetIfEmpty(EditorTabWidget* tabWidget);

    void openCommandLineProvidedUrls(const QString& workingDirectory, const QStringList& arguments);

    Editor* currentEditor();
    QAction* addExtensionMenuItem(QString extensionId, QString text);
    void showExtensionsMenu(bool show);

    /** Gives every editor of the window the column rulers as the settings now have them; after the preferences. */
    void applyColumnRulerSettings();

    /**
     * @brief getDefaultToolBarString
     * @return Returns a string with all default toolbar actions and separators, split by a '|'
     */
    QString getDefaultToolBarString() const;

    QToolBar* getToolBar() const;
    QList<QAction*> getActions() const;
    QList<const QMenu*> getMenus() const;

    // Creates or re-creates the window's main tool bar.
    void loadToolBar();

    DocEngine* getDocEngine() const;
    void generateRunMenu();
    void configurePostSessionUserInterface();
public slots:
    void refreshEditorUiInfo(Editor* editor);
    void refreshEditorUiCursorInfo(QMap<QString, QVariant> data);

protected:
    void closeEvent(QCloseEvent* event) override;
    void dragEnterEvent(QDragEnterEvent* e) override;
    void dropEvent(QDropEvent* e) override;
    void keyPressEvent(QKeyEvent* ev) override;
    void changeEvent(QEvent* e) override;

private slots:
    void runCommand();
    void modifyRunCommands();
    void searchDockItemInteracted(const DocResult& doc, const MatchResult* result, SearchUserInteraction type);
    void on_actionNew_triggered();
    void on_customTabContextMenuRequested(QPoint point, EditorTabWidget* tabWidget, int tabIndex);
    void on_actionMove_to_Other_View_triggered();

    /** Shows the current document in the other view too; see DocumentController::cloneToOtherView(). */
    void on_actionClone_to_Other_View_triggered();
    void on_actionOpen_triggered();
    void on_actionOpen_Folder_triggered();
    void on_tabCloseRequested(EditorTabWidget* tabWidget, int tab);
    void on_actionSave_triggered();
    void on_actionSave_as_triggered();
    void on_actionSave_a_Copy_As_triggered();
    void on_actionCopy_triggered();
    void on_actionPaste_triggered();
    void on_actionCut_triggered();
    void on_actionBegin_End_Select_triggered();
    void on_currentEditorChanged(EditorTabWidget* tabWidget, int tab);
    void on_editorAdded(EditorTabWidget* tabWidget, int tab);
    void on_cursorActivity(QMap<QString, QVariant> data);
    void on_actionDelete_triggered();
    void on_actionSelect_All_triggered();
    void on_actionSet_RTL_triggered();
    void on_actionSet_LTR_triggered();
    void on_actionAbout_Notepadqq_triggered();
    void on_actionAbout_Qt_triggered();
    void on_actionUndo_triggered();
    void on_actionRedo_triggered();
    void on_actionExit_triggered();
    void on_actionSearch_triggered();
    void setCurrentEditorLanguage(QString language);
    void on_actionCurrent_Full_File_Path_to_Clipboard_triggered();
    void on_actionCurrent_Filename_to_Clipboard_triggered();
    void on_actionCurrent_Directory_Path_to_Clipboard_triggered();
    void on_actionPreferences_triggered();
    void on_actionClose_triggered();
    void on_actionClose_All_triggered();
    void on_actionReplace_triggered();
    void on_actionPlain_text_triggered();
    void on_currentLanguageChanged(Editor* sender, QString, QString);
    void on_actionRestore_Default_Zoom_triggered();
    void on_actionZoom_In_triggered();
    void on_actionZoom_Out_triggered();
    void on_editorMouseWheel(EditorTabWidget* tabWidget, int tab, QWheelEvent* ev);
    void on_actionUPPERCASE_triggered();
    void on_actionLowercase_triggered();
    void on_actionClose_All_BUT_Current_Document_triggered();
    void on_actionCloseLeft_triggered();
    void on_actionCloseRight_triggered();
    void on_actionSave_All_triggered();
    void on_bannerRemoved(QWidget* banner);
    void on_actionReload_from_Disk_triggered();
    void on_actionFind_Next_triggered();
    void on_actionFind_Previous_triggered();
    void on_actionRename_triggered();
    void on_actionWord_wrap_toggled(bool on);
    void on_actionEmpty_Recent_Files_List_triggered();
    void on_actionOpen_All_Recent_Files_triggered();
    void on_actionUNIX_Format_triggered();
    void on_actionWindows_Format_triggered();
    void on_actionMac_Format_triggered();
    void on_actionUTF_8_triggered();
    void on_actionUTF_8_without_BOM_triggered();
    void on_actionUTF_16BE_triggered();
    void on_actionUTF_16LE_triggered();
    void on_actionInterpret_as_UTF_8_triggered();
    void on_actionInterpret_as_UTF_8_without_BOM_triggered();
    void on_actionInterpret_as_UTF_16BE_UCS_2_Big_Endian_triggered();
    void on_actionInterpret_as_UTF_16LE_UCS_2_Little_Endian_triggered();
    void on_actionShow_Tabs_triggered(bool on);
    void on_actionConvert_to_triggered();
    void on_actionIndentation_Default_Settings_triggered();
    void on_actionIndentation_Custom_triggered();
    void on_actionReload_File_Interpreted_As_triggered();
    void on_actionInterpret_As_triggered();
    void on_actionPrint_triggered();
    void on_actionOpen_a_New_Window_triggered();
    void on_actionOpen_in_New_Window_triggered();
    void on_actionMove_to_New_Window_triggered();
    void on_actionOpen_file_triggered();
    void on_actionOpen_in_another_window_triggered();
    void on_tabBarDoubleClicked(EditorTabWidget* tabWidget, int tab);
    void on_actionFind_in_Files_triggered();
    void on_actionDelete_Line_triggered();
    void on_actionDuplicate_Line_triggered();
    void on_actionMove_Line_Up_triggered();
    void on_actionMove_Line_Down_triggered();
    void on_actionTranspose_Line_triggered();

    /** Joins the selected lines, or the current line and the next one; see the page's C_CMD_JOIN_LINES. */
    void on_actionJoin_Lines_triggered();

    /** Scrolls the view by one line without moving the cursor, as Ctrl+Up and Ctrl+Down do in Notepad++. */
    void on_actionScroll_Line_Up_triggered();
    void on_actionScroll_Line_Down_triggered();

    /** Extends the column (block) selection, which keeps its columns from line to line; see the page's command. */
    void on_actionExtend_Column_Selection_Up_triggered();
    void on_actionExtend_Column_Selection_Down_triggered();
    void on_actionExtend_Column_Selection_Left_triggered();
    void on_actionExtend_Column_Selection_Right_triggered();

    /** Adds a cursor on the line above or below the cursors, at the same column. */
    void on_actionAdd_Cursor_Above_triggered();
    void on_actionAdd_Cursor_Below_triggered();

    /** Replaces a selection over several lines by one selection on each of these lines. */
    void on_actionSplit_Selection_into_Lines_triggered();

    /** Selects the word at the cursor, then adds the next occurrence of the selected text each time. */
    void on_actionSelect_Next_Occurrence_triggered();

    /** Selects every occurrence of the word at the cursor or of the selected text. */
    void on_actionSelect_All_Occurrences_triggered();

    /** Indents the selected JSON, or the whole document, with the document's indentation. */
    void on_actionFormat_JSON_triggered();

    /** Indents the selected XML, or the whole document, with the document's indentation. */
    void on_actionFormat_XML_triggered();

    /** Comments out the selected lines, or the current one, in the document's language, or uncomments them. */
    void on_actionToggle_Comment_triggered();

    /** Wraps the selection, or the current line, in a block comment of the document's language, or removes it. */
    void on_actionToggle_Block_Comment_triggered();
    void on_actionTrim_Trailing_Space_triggered();
    void on_actionTrim_Leading_Space_triggered();
    void on_actionTrim_Leading_and_Trailing_Space_triggered();
    void on_actionEOL_to_Space_triggered();
    void on_actionTAB_to_Space_triggered();
    void on_actionSpace_to_TAB_All_triggered();
    void on_actionSpace_to_TAB_Leading_triggered();
    void on_editorUrlsDropped(QList<QUrl> urls);
    void on_actionGo_to_Line_triggered();

    /** Sets or removes the bookmark on the cursor line; bookmarks show left of the line numbers. */
    void on_actionToggle_Bookmark_triggered();

    /** Moves the cursor to the next or previous bookmarked line, wrapping around the document. */
    void on_actionNext_Bookmark_triggered();
    void on_actionPrevious_Bookmark_triggered();

    /** Removes all bookmarks of the current document. */
    void on_actionClear_All_Bookmarks_triggered();
    void on_actionInstall_Extension_triggered();
    void on_actionFull_Screen_toggled(bool on);
    void on_actionShow_End_of_Line_triggered(bool on);
    void on_actionShow_All_Characters_toggled(bool on);
    void on_actionShow_Spaces_triggered(bool on);
    void on_actionToggle_Smart_Indent_toggled(bool on);
    void on_actionLoad_Session_triggered();
    void on_actionSave_Session_triggered();
    void on_actionShow_Menubar_toggled(bool arg1);
    void on_actionShow_Toolbar_toggled(bool arg1);

    /** Shows or hides the status bar and remembers the choice. */
    void on_actionShow_Statusbar_toggled(bool on);

    /** Shows or hides the tab bars of all views and remembers the choice. */
    void on_actionShow_Tabbar_toggled(bool on);
    void on_actionMath_Rendering_toggled(bool on);
    void on_actionShow_Indent_Guide_toggled(bool on);
    void on_actionShow_Wrap_Symbol_toggled(bool on);

    /** Shows or hides the column rulers in every editor of the window and remembers the choice. */
    void on_actionShow_Column_Ruler_toggled(bool on);

    /** Switches spell checking of the current document; new documents follow the choice. */
    void on_actionSpell_Check_triggered(bool on);
    void on_actionToggle_To_Former_Tab_triggered();

    /** Opens the file of the tab closed last in this window again. */
    void on_actionReopen_Closed_Tab_triggered();

    /** Moves the current tab one place to the left within its view. */
    void on_actionMove_Tab_Left_triggered();

    /** Moves the current tab one place to the right within its view. */
    void on_actionMove_Tab_Right_triggered();

private:
    /**
     * @brief Prepares the search window for the current selection: a selection over several lines, or several
     *        selections, check "In selection"; a single-line selection becomes the text to search for.
     * @param selections The selected texts of the current editor.
     */
    void prepareSearchWindow(const QStringList& selections);

    /** Where the window is in closing; see closeEvent(). */
    enum class CloseState {
        Open,      ///< Not closing.
        Preparing, ///< Saving the session or checking the documents; further close requests wait for it.
        Ready,     ///< Prepared; the next close request is accepted.
    };

    /**
     * @brief Starts saving the session or checking the documents before the window closes. Closes the window once
     *        that is done, or leaves it open if the user chose so.
     */
    void startPreparingToClose();

    static QList<MainWindow*> m_instances;
    CloseState m_closeState = CloseState::Open;

    Ui::MainWindow* ui;
    QToolBar* m_mainToolBar = nullptr;
    TopEditorContainer* m_topEditorContainer;
    DocEngine* m_docEngine;
    QMenu* m_tabContextMenu;
    QList<QAction*> m_tabContextMenuActions;
    QLabel* m_sbDocumentInfoLabel;
    QPushButton* m_sbFileFormatBtn;
    QPushButton* m_sbEOLFormatBtn;
    QPushButton* m_sbTextFormatBtn;
    QPushButton* m_sbOvertypeBtn;
    WindowUiController* m_windowUiController = nullptr;
    DocumentController* m_documentController = nullptr;
    EditorUiController* m_editorUiController = nullptr;
    /** Owned by the window (QObject parent). */
    MacroController* m_macroController = nullptr;
    NqqSettings& m_settings;
    frmSearchReplace* m_frmSearchReplace = nullptr;
    QString m_workingDirectory;
    QMap<QSharedPointer<Extensions::Extension>, QMenu*> m_extensionMenus;

    AdvancedSearchDock* m_advSearchDock;
    /** The banner that tells about problems with extensions; null while none is shown. */
    QPointer<QWidget> m_extensionProblemsBanner;

    /**
     * @brief Shows a banner about problems with extensions in the current editor, unless one is shown already or
     *        there are no problems.
     */
    void showExtensionProblemsBanner();

    /** Opens the preferences on the extensions page, where the problems are listed. */
    void showExtensionPreferences();

    /**
     * @brief Removes the specified tab. Doesn't remove the tab if it's the
     *        last tab, it's empty, in an unmodified state and it's not
     *        associated with a file name.
     *        If the document inside the tab is in a modified state, asks
     *        the user to save the changes.
     *        In addition, it ensures that the window won't remain without
     *        any tab opened, and that there won't be any empty EditorTabWidget
     * @param tabWidget
     * @param tab
     * @param remove Set this to false if you want to manually remove the tab from
     *               the tabWidget.
     * @param force Set this to true to close the tab without ever asking the user
     *              to save changes.
     * @return Settles with a tabCloseResult once the tab is closed or the user cancelled.
     */
    QtPromise::QPromise<int> closeTab(EditorTabWidget* tabWidget, int tab, bool remove, bool force);
    QtPromise::QPromise<int> closeTab(EditorTabWidget* tabWidget, int tab);

    /**
     * @brief Save a document. If the document has not an associated path,
     *        open a dialog to ask the user where to save the file.
     * @param tabWidget
     * @param tab
     * @return Settles with a saveFileResult once the file is written or the user cancelled.
     */
    QtPromise::QPromise<int> save(EditorTabWidget* tabWidget, int tab);
    QtPromise::QPromise<int> saveAs(EditorTabWidget* tabWidget, int tab, bool copy);
    void setupLanguagesMenu();

    /**
     * @brief Prints through the desktop's print dialog (see PrintPortal): the document is rendered as a PDF in the
     *        page setup chosen there. Falls back to printThroughPdfViewer() if the portal cannot print here.
     */
    void printThroughPortal();

    /** Asks for the page setup, renders the document as a PDF and opens it in the PDF viewer, to print from there. */
    void printThroughPdfViewer();

    /** This window as the desktop portal names windows: "x11:<id>" on X11, empty elsewhere. */
    QString portalParentWindow() const;
    void updateRecentDocsInMenu();
    void toggleOverwrite();
    void checkIndentationMode(Editor* editor);
    QtPromise::QPromise<QStringList> currentWordOrSelections();
    QtPromise::QPromise<QString> currentWordOrSelection();
    void currentWordOnlineSearch(const QString& searchUrl);

    /**
     * @brief Attempts to open a file from the recent history. Prompts the user if the file does not exist and
     *        removes it from the recent history if applicable.
     * @param url Url of file to open.
     */
    void openRecentFileEntry(QUrl url);

    /**
     * @brief Workaround for this bug: https://bugs.launchpad.net/ubuntu/+source/appmenu-qt5/+bug/1313248
     */
    void fixKeyboardShortcuts();
    void instantiateFrmSearchReplace();
    QUrl stringToUrl(QString fileName, QString workingDirectory = QString());

    /** @brief Initializes dynamic UI from settings. */
    void configureUserInterface();
};

#endif // MAINWINDOW_H
