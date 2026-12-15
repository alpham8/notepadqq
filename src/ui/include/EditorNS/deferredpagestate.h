#ifndef DEFERREDPAGESTATE_H
#define DEFERREDPAGESTATE_H

#include <QList>
#include <QString>
#include <QVariant>

#include <optional>

namespace EditorNS {

/**
 * @brief Stands in for an editor page that is not loaded yet, or still loading.
 *
 * The editors of a restored session load their page only when their tab is first shown. Until that page is ready,
 * this state takes the commands meant for it and answers the questions that saving, autosave and closing ask, so
 * that none of them has to load the page or wait for it. The commands are kept in order, to be replayed once the
 * page loads.
 *
 * Messages follow the page's naming: "C_CMD_*" changes the page, "C_FUN_*" asks it something.
 */
class DeferredPageState {
public:
    /** A command for the page, as the editor would have sent it. */
    struct Command {
        QString message;
        QVariant data;
    };

    /**
     * @brief Whether a message changes the page rather than asking it something.
     * @param message Message name, such as "C_CMD_SET_VALUE".
     * @return True for commands ("C_CMD_*"), which this state records.
     */
    static bool isCommand(const QString& message);

    /**
     * @brief Applies a command to this state and keeps it for the page.
     * @param message A command, see isCommand().
     * @param data The command's payload, as the page expects it.
     */
    void record(const QString& message, const QVariant& data);

    /**
     * @brief The page's answer to a question, as far as this state knows it.
     * @param message A question ("C_FUN_*").
     * @return The answer in the page's format; empty for questions only the page itself can answer, such as the
     *         current selection.
     */
    std::optional<QVariant> answer(const QString& message) const;

    /**
     * @brief Hands over the commands recorded so far, oldest first, and forgets them.
     * @return What the page has to run to reach this state.
     */
    QList<Command> takeCommands();

private:
    /** Applies the bookmark commands, as the page does, to m_bookmarks and m_cursor. */
    void recordBookmarkCommand(const QString& message, const QVariant& data);

    /** Number of lines of the text, as the page counts them. */
    int lineCount() const;

    QList<Command> m_commands;
    QString m_value;
    /** Blocks of a large text received so far, until C_CMD_SET_VALUE completes it. */
    QString m_pendingValue;
    bool m_clean = true;
    int m_generation = 0;
    QVariantList m_cursor{0, 0};
    QVariantList m_scroll{0, 0};
    QVariantMap m_indentation{{"useTabs", true}, {"size", 4}};
    QList<int> m_bookmarks; ///< Bookmarked lines, 0-based and ascending.
};

} // namespace EditorNS

#endif // DEFERREDPAGESTATE_H
