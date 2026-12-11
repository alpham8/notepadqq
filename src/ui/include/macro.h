#ifndef MACRO_H
#define MACRO_H

#include <QKeySequence>
#include <QList>
#include <QString>
#include <QVariant>

#include <optional>

/**
 * @brief One step of a macro: typed text, a key, or a menu command.
 *
 * Steps are recorded from what the user does in the editor and played back through the editor page (text and keys)
 * or by triggering the action again (commands).
 */
struct MacroStep {
    /** What a step does. */
    enum class Kind {
        Text,    ///< Types text, as typing it would.
        Key,     ///< Presses a key that types nothing: a cursor or editing key, or a key with Ctrl, Alt or Meta.
        Command, ///< Triggers a menu action, by its object name.
    };

    Kind kind = Kind::Text;
    QString text;                    ///< Text to type; for Kind::Text.
    int key = 0;                     ///< Qt::Key; for Kind::Key.
    Qt::KeyboardModifiers modifiers; ///< Modifiers of the key; for Kind::Key.
    QString command;                 ///< Object name of the action; for Kind::Command.

    /**
     * @brief The step a key press in the editor records.
     * @param key Qt::Key of the event.
     * @param modifiers Its modifiers.
     * @param text The text it types, as QKeyEvent::text() has it.
     * @return A Text step for printable text without Ctrl or Meta (AltGr, which some platforms report as Ctrl+Alt,
     *         counts as typing), a Key step otherwise; nothing for a modifier key on its own.
     */
    static std::optional<MacroStep> fromKey(int key, Qt::KeyboardModifiers modifiers, const QString& text);

    /** A step that types text, such as a text committed by an input method. */
    static MacroStep fromText(const QString& text);

    /** A step that triggers the action with this object name. */
    static MacroStep fromCommand(const QString& command);

    /**
     * @brief How the editor page gets a Text or Key step (C_FUN_PLAY_KEY).
     * @return {text} for Text steps; for Key steps {keyCode, key, ctrl, shift, alt, meta}, with the browser's key
     *         code and key name. Qt's Ctrl is the Command key on macOS, so ctrl and meta swap there, as in the
     *         browser.
     */
    QVariantMap pagePayload() const;

    /** The step as settings store it; see fromVariant(). */
    QVariantMap toVariant() const;

    /**
     * @brief A step read back from the settings.
     * @param value What toVariant() wrote.
     * @return The step; nothing if the value is not a step, such as one written by a later version.
     */
    static std::optional<MacroStep> fromVariant(const QVariant& value);

    bool operator==(const MacroStep& other) const;
};

/**
 * @brief A recorded macro: its steps, and for a saved one its name and shortcut.
 */
struct Macro {
    QString name;          ///< Name in the Macro menu; empty for the macro just recorded.
    QKeySequence shortcut; ///< Shortcut that plays it; empty if none.
    QList<MacroStep> steps;

    /** The macro as settings store it; see fromVariant(). */
    QVariantMap toVariant() const;

    /**
     * @brief A macro read back from the settings.
     * @param value What toVariant() wrote.
     * @return The macro without the steps it does not understand; nothing if it has no name.
     */
    static std::optional<Macro> fromVariant(const QVariant& value);
};

#endif // MACRO_H
