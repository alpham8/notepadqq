#include "include/EditorNS/deferredpagestate.h"

#include <algorithm>
#include <utility>

namespace EditorNS {

namespace {

const QString kCommandPrefix = QStringLiteral("C_CMD_");

/** The page's text as it reports it: CodeMirror splits lines at \r\n, \r and \n and joins them with \n. */
QString withPageLineEndings(QString text)
{
    text.replace(QStringLiteral("\r\n"), QStringLiteral("\n"));
    text.replace(QLatin1Char('\r'), QLatin1Char('\n'));
    return text;
}

} // namespace

bool DeferredPageState::isCommand(const QString& message)
{ return message.startsWith(kCommandPrefix); }

void DeferredPageState::record(const QString& message, const QVariant& data)
{
    m_commands.append({message, data});

    if (message == QLatin1String("C_CMD_ADD_VALUE_BLOCK")) {
        // The first blocks of a large text; the C_CMD_SET_VALUE that follows brings the last one.
        m_pendingValue += data.toString();
    } else if (message == QLatin1String("C_CMD_SET_VALUE")) {
        // Like CodeMirror's setValue(): a new history generation, the cursor and scroll position at the start.
        m_value = std::exchange(m_pendingValue, QString()) + data.toString();
        m_clean = false;
        ++m_generation;
        m_cursor = {0, 0};
        m_scroll = {0, 0};
        m_bookmarks.clear();
    } else if (message == QLatin1String("C_CMD_MARK_CLEAN")) {
        m_clean = true;
    } else if (message == QLatin1String("C_CMD_MARK_DIRTY")) {
        m_clean = false;
        ++m_generation;
    } else if (message == QLatin1String("C_CMD_SET_CURSOR")) {
        m_cursor = data.toList();
    } else if (message == QLatin1String("C_CMD_SET_SCROLL_POS")) {
        m_scroll = data.toList();
    } else if (message == QLatin1String("C_CMD_SET_INDENTATION_MODE")) {
        const QVariantMap mode = data.toMap();
        m_indentation["useTabs"] = mode.value("useTabs", m_indentation["useTabs"]);
        // A size of 0 keeps the current size, as on the page.
        if (mode.value("size").toInt() > 0)
            m_indentation["size"] = mode.value("size");
    } else if (message.contains(QLatin1String("BOOKMARK"))) {
        recordBookmarkCommand(message, data);
    }
}

void DeferredPageState::recordBookmarkCommand(const QString& message, const QVariant& data)
{
    const int cursorLine = m_cursor.value(0).toInt();

    if (message == QLatin1String("C_CMD_TOGGLE_BOOKMARK")) {
        if (!m_bookmarks.removeOne(cursorLine)) {
            m_bookmarks.append(cursorLine);
            std::sort(m_bookmarks.begin(), m_bookmarks.end());
        }
    } else if (message == QLatin1String("C_CMD_SET_BOOKMARKS")) {
        m_bookmarks.clear();
        const QVariantList lines = data.toList();
        const int textLines = lineCount();
        for (const QVariant& line : lines) {
            const int number = line.toInt();
            if (number >= 0 && number < textLines && !m_bookmarks.contains(number))
                m_bookmarks.append(number);
        }
        std::sort(m_bookmarks.begin(), m_bookmarks.end());
    } else if (message == QLatin1String("C_CMD_CLEAR_BOOKMARKS")) {
        m_bookmarks.clear();
    } else if (!m_bookmarks.isEmpty() && message == QLatin1String("C_CMD_NEXT_BOOKMARK")) {
        const auto next = std::upper_bound(m_bookmarks.cbegin(), m_bookmarks.cend(), cursorLine);
        m_cursor = {next != m_bookmarks.cend() ? *next : m_bookmarks.first(), 0};
    } else if (!m_bookmarks.isEmpty() && message == QLatin1String("C_CMD_PREVIOUS_BOOKMARK")) {
        const auto atOrAfter = std::lower_bound(m_bookmarks.cbegin(), m_bookmarks.cend(), cursorLine);
        m_cursor = {atOrAfter != m_bookmarks.cbegin() ? *std::prev(atOrAfter) : m_bookmarks.last(), 0};
    }
}

int DeferredPageState::lineCount() const
{ return static_cast<int>(withPageLineEndings(m_value).count(QLatin1Char('\n'))) + 1; }

std::optional<QVariant> DeferredPageState::answer(const QString& message) const
{
    if (message == QLatin1String("C_FUN_IS_CLEAN"))
        return QVariant(m_clean);
    if (message == QLatin1String("C_FUN_GET_VALUE"))
        return QVariant(withPageLineEndings(m_value));
    if (message == QLatin1String("C_FUN_GET_CURSOR"))
        return QVariant(m_cursor);
    if (message == QLatin1String("C_FUN_GET_SCROLL_POS"))
        return QVariant(m_scroll);
    if (message == QLatin1String("C_FUN_GET_INDENTATION_MODE"))
        return QVariant(m_indentation);
    if (message == QLatin1String("C_FUN_GET_HISTORY_GENERATION"))
        return QVariant(m_generation);
    if (message == QLatin1String("C_FUN_GET_BOOKMARKS")) {
        QVariantList lines;
        for (const int line : m_bookmarks)
            lines.append(line);
        return QVariant(lines);
    }
    return std::nullopt;
}

QList<DeferredPageState::Command> DeferredPageState::takeCommands()
{ return std::exchange(m_commands, {}); }

} // namespace EditorNS
