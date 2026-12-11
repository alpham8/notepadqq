#ifndef MACROCONTROLLER_H
#define MACROCONTROLLER_H

#include "include/macro.h"

#include <QList>
#include <QMetaObject>
#include <QObject>
#include <QPointer>
#include <QtPromise>

#include <memory>

class EditorTabWidget;
class EditorUiController;
class MainWindow;
class NqqSettings;
class QAction;
class TopEditorContainer;

namespace EditorNS {
class Editor;
}

namespace Ui {
class MainWindow;
}

/**
 * @brief Records and plays macros, and keeps the saved ones (the Macro menu).
 *
 * Recording happens in Qt: keys pressed in an editor page (see EditorNS::Editor::keyPressedInPage()) and the window's
 * actions triggered meanwhile. Playback goes through the current editor page step by step: each step waits until the
 * editor has answered, so that a command never overtakes the next key. Saved macros live in the settings and appear
 * at the end of the Macro menu, with their shortcuts.
 */
class MacroController : public QObject {
    Q_OBJECT

public:
    /** Property that marks the Macro menu's actions of saved macros; MainWindow::getActions() leaves them out. */
    static constexpr const char* kSavedMacroProperty = "nqqSavedMacro";

    /** Most runs of "Run until the end of the file", against a macro that never reaches it. */
    static constexpr int kMaxRunsUntilEndOfFile = 100000;

    /** Creates the controller over the window's UI, editors and settings; setup() connects it. */
    MacroController(MainWindow& window,
        Ui::MainWindow& ui,
        TopEditorContainer& editorContainer,
        EditorUiController& editorUi,
        NqqSettings& settings);

    /** Connects the Macro menu, the editors already open and those added later, and lists the saved macros. */
    void setup();

    /** Starts recording a new macro; the previous recording is dropped. */
    void startRecording();

    /** Stops recording; the steps recorded become the current macro, see recordedMacro(). */
    void stopRecording();

    /** Whether a macro is being recorded. */
    bool isRecording() const;

    /** The macro recorded last; it has no name and no steps before anything was recorded. */
    const Macro& recordedMacro() const;

    /**
     * @brief Plays a macro in the current editor.
     * @param macro The macro; one without steps does nothing.
     * @param times How often to play it in a row; 0 or less plays it never.
     * @return Settles once the last step has been played.
     */
    QtPromise::QPromise<void> play(const Macro& macro, int times);

    /**
     * @brief Plays a macro again and again until the end of the file: until a run starts and ends on the last line,
     *        a run does not move the cursor, or kMaxRunsUntilEndOfFile runs.
     * @param macro The macro; one without steps does nothing.
     * @return Settles with the number of runs.
     */
    QtPromise::QPromise<int> playUntilEndOfFile(const Macro& macro);

    /** The saved macros, in the order of the Macro menu. */
    QList<Macro> savedMacros() const;

    /**
     * @brief Saves a macro under its name, replacing a saved macro of the same name.
     * @param macro Name, shortcut and steps.
     * @return An empty string on success, else why the macro was not saved (no name, no steps, a shortcut in use).
     */
    QString saveMacro(const Macro& macro);

    /**
     * @brief Renames a saved macro or changes its shortcut.
     * @param name The macro's current name.
     * @param changed The new name and shortcut; its steps are ignored.
     * @return An empty string on success, else why nothing was changed.
     */
    QString updateMacro(const QString& name, const Macro& changed);

    /** Deletes the saved macro of this name, if there is one. */
    void removeMacro(const QString& name);

private:
    /** Records the key presses and committed text of an editor; for each editor of the window. */
    void connectEditor(EditorNS::Editor* editor);

    /** Adds a step to the recording, merging consecutive text into one step. */
    void recordStep(const MacroStep& step);

    /** Records a triggered action, unless the editor page triggered it for a key already recorded. */
    void recordAction(QAction* action);

    /** Plays the steps from index on, one after another. */
    QtPromise::QPromise<void> playSteps(std::shared_ptr<const QList<MacroStep>> steps, int index);

    /** Plays one step in the current editor and waits until the editor has answered. */
    QtPromise::QPromise<void> playStep(const MacroStep& step);

    /** Plays the macro times more times. */
    QtPromise::QPromise<void> playRuns(std::shared_ptr<const QList<MacroStep>> steps, int times);

    /** Plays runs until the end of the file; see playUntilEndOfFile(). runs counts those done so far. */
    QtPromise::QPromise<int> playRunsUntilEndOfFile(std::shared_ptr<const QList<MacroStep>> steps, int runs);

    /**
     * @brief Settles once an editor has had no request waiting for an answer for a few event loop turns, so that
     *        commands that ask the page first and change it afterwards are done; after a few seconds at the latest.
     */
    QtPromise::QPromise<void> waitUntilIdle(EditorNS::Editor* editor);

    /** The editor macros play in: the current editor of the window. */
    EditorNS::Editor* currentEditor() const;

    /**
     * @brief What already uses a shortcut: a menu action or another saved macro.
     * @param shortcut The shortcut; an empty one is never in use.
     * @param ignoredMacro Name of a macro whose own shortcut does not count.
     * @return The name of what uses it; empty if nothing does.
     */
    QString shortcutUser(const QKeySequence& shortcut, const QString& ignoredMacro) const;

    /** Writes the saved macros to the settings and lists them in the Macro menu again. */
    void storeMacros(const QList<Macro>& macros);

    /** Lists the saved macros at the end of the Macro menu. */
    void rebuildMacroMenu();

    /** Enables the Macro menu's actions that make sense now. */
    void updateActions();

    /** Asks for a name and shortcut, and saves the recorded macro. */
    void showSaveDialog();

    /** Asks which macro to run how often, and runs it. */
    void showRunMultipleTimesDialog();

    /** Lets the user rename saved macros, change their shortcuts, or delete them. */
    void showManageDialog();

    MainWindow& m_window;
    Ui::MainWindow& m_ui;
    TopEditorContainer& m_editorContainer;
    EditorUiController& m_editorUi;
    NqqSettings& m_settings;
    Macro m_recorded;
    QList<MacroStep> m_recording;
    bool m_isRecording = false;
    bool m_isPlaying = false;
    QList<QMetaObject::Connection> m_actionConnections;
    QList<QAction*> m_macroMenuActions;
};

#endif // MACROCONTROLLER_H
