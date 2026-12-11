#include "include/macro.h"

#include <QHash>

namespace {

/** The browser's keyCode, key and code of a Qt key that types nothing on its own. */
struct BrowserKey {
    int keyCode = 0;
    QString key;
    QString code;
};

const QHash<int, BrowserKey>& namedKeys()
{
    static const QHash<int, BrowserKey> keys{
        {Qt::Key_Backspace, {8, "Backspace", "Backspace"}},
        {Qt::Key_Tab, {9, "Tab", "Tab"}},
        {Qt::Key_Backtab, {9, "Tab", "Tab"}},
        {Qt::Key_Return, {13, "Enter", "Enter"}},
        {Qt::Key_Enter, {13, "Enter", "NumpadEnter"}},
        {Qt::Key_Escape, {27, "Escape", "Escape"}},
        {Qt::Key_Space, {32, " ", "Space"}},
        {Qt::Key_PageUp, {33, "PageUp", "PageUp"}},
        {Qt::Key_PageDown, {34, "PageDown", "PageDown"}},
        {Qt::Key_End, {35, "End", "End"}},
        {Qt::Key_Home, {36, "Home", "Home"}},
        {Qt::Key_Left, {37, "ArrowLeft", "ArrowLeft"}},
        {Qt::Key_Up, {38, "ArrowUp", "ArrowUp"}},
        {Qt::Key_Right, {39, "ArrowRight", "ArrowRight"}},
        {Qt::Key_Down, {40, "ArrowDown", "ArrowDown"}},
        {Qt::Key_Insert, {45, "Insert", "Insert"}},
        {Qt::Key_Delete, {46, "Delete", "Delete"}},
        {Qt::Key_Semicolon, {186, ";", "Semicolon"}},
        {Qt::Key_Equal, {187, "=", "Equal"}},
        {Qt::Key_Comma, {188, ",", "Comma"}},
        {Qt::Key_Minus, {189, "-", "Minus"}},
        {Qt::Key_Period, {190, ".", "Period"}},
        {Qt::Key_Slash, {191, "/", "Slash"}},
        {Qt::Key_QuoteLeft, {192, "`", "Backquote"}},
        {Qt::Key_BracketLeft, {219, "[", "BracketLeft"}},
        {Qt::Key_Backslash, {220, "\\", "Backslash"}},
        {Qt::Key_BracketRight, {221, "]", "BracketRight"}},
        {Qt::Key_Apostrophe, {222, "'", "Quote"}},
    };
    return keys;
}

/** The browser's view of a Qt key; keyCode 0 if the browser has no key for it. */
BrowserKey browserKey(int key)
{
    if (key >= Qt::Key_A && key <= Qt::Key_Z) {
        const QChar letter(key);
        return {key, letter.toLower(), QStringLiteral("Key") + letter};
    }
    if (key >= Qt::Key_0 && key <= Qt::Key_9) {
        const QChar digit(key);
        return {key, digit, QStringLiteral("Digit") + digit};
    }
    if (key >= Qt::Key_F1 && key <= Qt::Key_F24) {
        const QString name = QStringLiteral("F%1").arg(key - Qt::Key_F1 + 1);
        return {112 + key - Qt::Key_F1, name, name};
    }
    return namedKeys().value(key);
}

bool isModifierKey(int key)
{
    switch (key) {
    case Qt::Key_Shift:
    case Qt::Key_Control:
    case Qt::Key_Alt:
    case Qt::Key_AltGr:
    case Qt::Key_Meta:
    case Qt::Key_Super_L:
    case Qt::Key_Super_R:
    case Qt::Key_Hyper_L:
    case Qt::Key_Hyper_R:
    case Qt::Key_CapsLock:
    case Qt::Key_NumLock:
    case Qt::Key_ScrollLock:
        return true;
    default:
        return false;
    }
}

const QString kKindText = QStringLiteral("text");
const QString kKindKey = QStringLiteral("key");
const QString kKindCommand = QStringLiteral("command");

} // namespace

std::optional<MacroStep> MacroStep::fromKey(int key, Qt::KeyboardModifiers modifiers, const QString& text)
{
    if (key == 0 || key == Qt::Key_unknown || isModifierKey(key))
        return std::nullopt;

    const bool withControl = modifiers.testFlag(Qt::ControlModifier) || modifiers.testFlag(Qt::MetaModifier);
    const bool isAltGr = modifiers.testFlag(Qt::ControlModifier) && modifiers.testFlag(Qt::AltModifier);
    const bool typesText = !text.isEmpty() && text.at(0).isPrint() && (!withControl || isAltGr);
    if (typesText)
        return fromText(text);

    MacroStep step;
    step.kind = Kind::Key;
    step.key = key;
    step.modifiers = modifiers & (Qt::ShiftModifier | Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier);
    return step;
}

MacroStep MacroStep::fromText(const QString& text)
{
    MacroStep step;
    step.kind = Kind::Text;
    step.text = text;
    return step;
}

MacroStep MacroStep::fromCommand(const QString& command)
{
    MacroStep step;
    step.kind = Kind::Command;
    step.command = command;
    return step;
}

QVariantMap MacroStep::pagePayload() const
{
    if (kind == Kind::Text)
        return {{"text", text}};

    const BrowserKey browser = browserKey(key);
#ifdef Q_OS_MACOS
    const bool ctrl = modifiers.testFlag(Qt::MetaModifier);
    const bool meta = modifiers.testFlag(Qt::ControlModifier);
#else
    const bool ctrl = modifiers.testFlag(Qt::ControlModifier);
    const bool meta = modifiers.testFlag(Qt::MetaModifier);
#endif
    return {{"keyCode", browser.keyCode},
        {"key", browser.key},
        {"code", browser.code},
        {"ctrl", ctrl},
        {"shift", modifiers.testFlag(Qt::ShiftModifier)},
        {"alt", modifiers.testFlag(Qt::AltModifier)},
        {"meta", meta}};
}

QVariantMap MacroStep::toVariant() const
{
    switch (kind) {
    case Kind::Text:
        return {{"kind", kKindText}, {"text", text}};
    case Kind::Key:
        return {{"kind", kKindKey}, {"key", key}, {"modifiers", static_cast<int>(modifiers.toInt())}};
    case Kind::Command:
        return {{"kind", kKindCommand}, {"command", command}};
    }
    return {};
}

std::optional<MacroStep> MacroStep::fromVariant(const QVariant& value)
{
    const QVariantMap map = value.toMap();
    const QString stepKind = map.value("kind").toString();
    if (stepKind == kKindText && !map.value("text").toString().isEmpty())
        return fromText(map.value("text").toString());
    if (stepKind == kKindCommand && !map.value("command").toString().isEmpty())
        return fromCommand(map.value("command").toString());
    if (stepKind == kKindKey && map.value("key").toInt() != 0) {
        MacroStep step;
        step.kind = Kind::Key;
        step.key = map.value("key").toInt();
        step.modifiers = Qt::KeyboardModifiers::fromInt(map.value("modifiers").toInt());
        return step;
    }
    return std::nullopt;
}

bool MacroStep::operator==(const MacroStep& other) const
{
    return kind == other.kind && text == other.text && key == other.key && modifiers == other.modifiers &&
           command == other.command;
}

QVariantMap Macro::toVariant() const
{
    QVariantList stepList;
    for (const MacroStep& step : steps)
        stepList.append(step.toVariant());
    return {{"name", name}, {"shortcut", shortcut.toString(QKeySequence::PortableText)}, {"steps", stepList}};
}

std::optional<Macro> Macro::fromVariant(const QVariant& value)
{
    const QVariantMap map = value.toMap();
    Macro macro;
    macro.name = map.value("name").toString();
    if (macro.name.isEmpty())
        return std::nullopt;
    macro.shortcut = QKeySequence::fromString(map.value("shortcut").toString(), QKeySequence::PortableText);
    const QVariantList stepList = map.value("steps").toList();
    for (const QVariant& stepValue : stepList) {
        if (std::optional<MacroStep> step = MacroStep::fromVariant(stepValue))
            macro.steps.append(*step);
    }
    return macro;
}
