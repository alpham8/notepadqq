#ifndef LARGEFILEVIEW_H
#define LARGEFILEVIEW_H

#include "include/largefiledocument.h"

#include <QAbstractScrollArea>

class QCheckBox;
class QLineEdit;

/**
 * @brief Read-only view of a large file: draws only the lines on screen, and of a long line only the visible part,
 *        from a LargeFileDocument.
 *
 * Shows line numbers, a cursor and a selection that can be copied, and has a find bar of its own. Columns are
 * counted in characters of a line; a tab is shown up to the next multiple of four columns.
 */
class LargeFileView : public QAbstractScrollArea {
    Q_OBJECT

public:
    using Position = LargeFileDocument::Position;
    using SearchDirection = LargeFileDocument::SearchDirection;

    /** Whether moving the cursor starts a new selection there or extends the current one. */
    enum class SelectionMode {
        Move,   ///< The selection collapses to the cursor.
        Extend, ///< The selection grows from its anchor to the cursor.
    };

    explicit LargeFileView(QWidget* parent = nullptr);

    /**
     * @brief Opens a file; see LargeFileDocument::open().
     * @return False if the file cannot be read.
     */
    bool open(const QString& path, QTextCodec* codec, qint64 skipBytes);

    /** The file shown. */
    LargeFileDocument& document();

    /** Where the cursor is. */
    Position cursorPosition() const;

    /**
     * @brief Moves the cursor and scrolls it into view.
     * @param position Target; it is clamped to the text.
     * @param mode Whether the selection starts afresh at the target or grows to it.
     */
    void moveCursor(Position position, SelectionMode mode);

    /** The selected text, with "\n" between lines; empty if nothing is selected. */
    QString selectedText();

    /** Selects the whole text. */
    void selectAll();

    /**
     * @brief Searches from the cursor and selects the match, wrapping around the end of the file.
     * @param text Text to find.
     * @param direction Which way to search.
     * @param caseSensitivity Whether case matters; insensitive folds ASCII letters only.
     * @return False if the text does not occur at all.
     */
    bool find(const QString& text, SearchDirection direction, Qt::CaseSensitivity caseSensitivity);

    /**
     * @brief Shows the find bar and puts the keyboard focus into it.
     * @param text Text to search for; empty keeps what the bar has.
     */
    void showFindBar(const QString& text);

    /** Searches for the find bar's text again, in a direction; shows the bar if it has no text yet. */
    void findAgain(SearchDirection direction);

    /** Sets the font of the text and the line numbers; it should be monospaced. */
    void setTextFont(const QFont& font);

signals:
    /** The cursor moved; line and column count from 0. */
    void cursorPositionChanged(qint64 line, qsizetype column);

protected:
    void paintEvent(QPaintEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void scrollContentsBy(int dx, int dy) override;

private:
    /** Lines that fit on screen. */
    int visibleLines() const;

    /** Columns that fit on screen, right of the line numbers. */
    int visibleColumns() const;

    /** Width of the line numbers. */
    int gutterWidth() const;

    /** Sets the scroll bars' ranges for the file and the window size. */
    void updateScrollBars();

    /** Scrolls so that the cursor is on screen. */
    void ensureCursorVisible();

    /** The text position under a point of the viewport. */
    Position positionAt(const QPoint& point);

    /** Draws one line at a height of the viewport. */
    void paintLine(QPainter& painter, qint64 line, int y);

    /** Moves the cursor for a navigation key; false if the key is no navigation key. */
    bool navigate(QKeyEvent* event);

    /** Lays out the find bar at the bottom. */
    void layoutFindBar();

    LargeFileDocument m_document;
    Position m_cursor;
    Position m_anchor;
    int m_lineHeight = 1;
    int m_charWidth = 1;
    QWidget* m_findBar = nullptr;
    QLineEdit* m_findText = nullptr;
    QCheckBox* m_matchCase = nullptr;
};

#endif // LARGEFILEVIEW_H
