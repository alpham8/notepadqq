#include "include/largefileview.h"

#include <QApplication>
#include <QCheckBox>
#include <QClipboard>
#include <QFontDatabase>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QPainter>
#include <QPushButton>
#include <QScrollBar>

#include <algorithm>
#include <climits>

namespace {

/** Columns a tab advances to the next multiple of. */
constexpr int kTabWidth = 4;
/** Space left and right of the line numbers, in characters. */
constexpr int kGutterPadding = 1;

/** The screen column at which a character of a line is shown, with tabs expanded. */
qsizetype displayColumn(const QString& text, qsizetype column)
{
    const qsizetype end = std::min(column, text.size());
    if (!text.left(end).contains('\t'))
        return column;
    qsizetype display = 0;
    for (qsizetype i = 0; i < end; ++i)
        display = text.at(i) == '\t' ? (display / kTabWidth + 1) * kTabWidth : display + 1;
    return display + (column - end);
}

/** The character of a line shown at a screen column: the inverse of displayColumn(). */
qsizetype columnAtDisplay(const QString& text, qsizetype display)
{
    if (!text.contains('\t'))
        return std::min(display, text.size());
    qsizetype shown = 0;
    for (qsizetype i = 0; i < text.size(); ++i) {
        const qsizetype next = text.at(i) == '\t' ? (shown / kTabWidth + 1) * kTabWidth : shown + 1;
        if (display < next)
            return display - shown <= (next - shown) / 2 ? i : i + 1;
        shown = next;
    }
    return text.size();
}

/** A line as shown: tabs expanded to spaces. */
QString displayText(const QString& text)
{
    if (!text.contains('\t'))
        return text;
    QString shown;
    for (const QChar c : text) {
        if (c == '\t')
            shown += QString(kTabWidth - shown.size() % kTabWidth, ' ');
        else
            shown += c;
    }
    return shown;
}

} // namespace

LargeFileView::LargeFileView(QWidget* parent)
    : QAbstractScrollArea(parent)
{
    setFocusPolicy(Qt::StrongFocus);
    viewport()->setCursor(Qt::IBeamCursor);
    setTextFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));

    m_findBar = new QWidget(this);
    m_findText = new QLineEdit(m_findBar);
    m_findText->setPlaceholderText(tr("Find"));
    m_findText->setAccessibleName(tr("Find"));
    m_matchCase = new QCheckBox(tr("Match &case"), m_findBar);
    auto* previous = new QPushButton(tr("&Previous"), m_findBar);
    auto* next = new QPushButton(tr("&Next"), m_findBar);
    auto* close = new QPushButton(tr("Close"), m_findBar);
    auto* layout = new QHBoxLayout(m_findBar);
    layout->setContentsMargins(4, 2, 4, 2);
    layout->addWidget(m_findText, 1);
    layout->addWidget(m_matchCase);
    layout->addWidget(previous);
    layout->addWidget(next);
    layout->addWidget(close);
    connect(m_findText, &QLineEdit::returnPressed, this, [this] { findAgain(SearchDirection::Forward); });
    connect(next, &QPushButton::clicked, this, [this] { findAgain(SearchDirection::Forward); });
    connect(previous, &QPushButton::clicked, this, [this] { findAgain(SearchDirection::Backward); });
    connect(close, &QPushButton::clicked, this, [this] {
        m_findBar->hide();
        layoutFindBar();
        setFocus();
    });
    m_findBar->hide();
}

bool LargeFileView::open(const QString& path, QTextCodec* codec, qint64 skipBytes)
{
    if (!m_document.open(path, codec, skipBytes))
        return false;
    m_cursor = {};
    m_anchor = {};
    updateScrollBars();
    viewport()->update();
    emit cursorPositionChanged(0, 0);
    return true;
}

LargeFileDocument& LargeFileView::document()
{ return m_document; }

LargeFileView::Position LargeFileView::cursorPosition() const
{ return m_cursor; }

void LargeFileView::moveCursor(Position position, SelectionMode mode)
{
    const qint64 lastLine = std::max<qint64>(0, m_document.lineCount() - 1);
    position.line = std::clamp<qint64>(position.line, 0, lastLine);
    position.column = std::clamp<qsizetype>(position.column, 0, m_document.lineText(position.line).size());
    m_cursor = position;
    if (mode == SelectionMode::Move)
        m_anchor = position;
    ensureCursorVisible();
    viewport()->update();
    emit cursorPositionChanged(m_cursor.line, m_cursor.column);
}

QString LargeFileView::selectedText()
{ return m_anchor == m_cursor ? QString() : m_document.text(m_anchor, m_cursor); }

void LargeFileView::selectAll()
{
    const qint64 lastLine = std::max<qint64>(0, m_document.lineCount() - 1);
    m_anchor = {};
    moveCursor({lastLine, m_document.lineText(lastLine).size()}, SelectionMode::Extend);
}

bool LargeFileView::find(const QString& text, SearchDirection direction, Qt::CaseSensitivity caseSensitivity)
{
    // Forward, the search starts after the current match; backward, before it.
    const Position from =
        direction == SearchDirection::Forward ? std::max(m_anchor, m_cursor) : std::min(m_anchor, m_cursor);
    const qint64 lastLine = std::max<qint64>(0, m_document.lineCount() - 1);
    const Position wrapFrom = direction == SearchDirection::Forward
                                  ? Position{0, 0}
                                  : Position{lastLine, m_document.lineText(lastLine).size()};
    QApplication::setOverrideCursor(Qt::WaitCursor);
    std::optional<Position> match = m_document.find(text, from, direction, caseSensitivity);
    if (!match)
        match = m_document.find(text, wrapFrom, direction, caseSensitivity);
    QApplication::restoreOverrideCursor();
    if (!match)
        return false;

    moveCursor(*match, SelectionMode::Move);
    moveCursor({match->line, match->column + text.size()}, SelectionMode::Extend);
    return true;
}

void LargeFileView::showFindBar(const QString& text)
{
    if (!text.isEmpty() && !text.contains('\n'))
        m_findText->setText(text);
    m_findBar->show();
    layoutFindBar();
    m_findText->setFocus();
    m_findText->selectAll();
}

void LargeFileView::findAgain(SearchDirection direction)
{
    if (m_findText->text().isEmpty()) {
        showFindBar(QString());
        return;
    }
    const Qt::CaseSensitivity caseSensitivity = m_matchCase->isChecked() ? Qt::CaseSensitive : Qt::CaseInsensitive;
    if (!find(m_findText->text(), direction, caseSensitivity))
        QApplication::beep();
}

void LargeFileView::setTextFont(const QFont& font)
{
    setFont(font);
    const QFontMetrics metrics(font);
    m_lineHeight = std::max(1, metrics.height());
    m_charWidth = std::max(1, metrics.horizontalAdvance(QLatin1Char('M')));
    updateScrollBars();
    viewport()->update();
}

void LargeFileView::paintEvent(QPaintEvent* /*event*/)
{
    QPainter painter(viewport());
    painter.setFont(font());
    painter.fillRect(viewport()->rect(), palette().base());
    painter.fillRect(QRect(0, 0, gutterWidth(), viewport()->height()), palette().alternateBase());

    const qint64 first = verticalScrollBar()->value();
    const qint64 last = std::min(m_document.lineCount(), first + visibleLines() + 1);
    for (qint64 line = first; line < last; ++line)
        paintLine(painter, line, static_cast<int>(line - first) * m_lineHeight);
}

void LargeFileView::paintLine(QPainter& painter, qint64 line, int y)
{
    const QFontMetrics metrics(font());
    const int baseline = y + metrics.ascent();
    painter.setPen(palette().color(QPalette::PlaceholderText));
    painter.drawText(QRect(0, y, gutterWidth() - kGutterPadding * m_charWidth, m_lineHeight),
        Qt::AlignRight | Qt::AlignVCenter,
        QString::number(line + 1));

    const QString text = m_document.lineText(line);
    const qsizetype firstColumn = horizontalScrollBar()->value();
    const int left = gutterWidth();
    const Position selectionStart = std::min(m_anchor, m_cursor);
    const Position selectionEnd = std::max(m_anchor, m_cursor);
    if (line >= selectionStart.line && line <= selectionEnd.line && selectionStart != selectionEnd) {
        const qsizetype from = line == selectionStart.line ? displayColumn(text, selectionStart.column) : 0;
        const qsizetype to =
            line == selectionEnd.line ? displayColumn(text, selectionEnd.column) : displayColumn(text, text.size()) + 1;
        const int x1 = left + static_cast<int>(std::max<qsizetype>(0, from - firstColumn)) * m_charWidth;
        const int x2 = left + static_cast<int>(std::max<qsizetype>(0, to - firstColumn)) * m_charWidth;
        painter.fillRect(QRect(x1, y, x2 - x1, m_lineHeight), palette().highlight());
    }

    painter.setPen(palette().color(QPalette::Text));
    const QString shown = displayText(text).mid(firstColumn, visibleColumns() + 1);
    painter.drawText(left, baseline, shown);

    if (line == m_cursor.line && hasFocus()) {
        const int x = left + static_cast<int>(displayColumn(text, m_cursor.column) - firstColumn) * m_charWidth;
        if (x >= left)
            painter.fillRect(QRect(x, y, 2, m_lineHeight), palette().text());
    }
}

void LargeFileView::resizeEvent(QResizeEvent* event)
{
    QAbstractScrollArea::resizeEvent(event);
    layoutFindBar();
    updateScrollBars();
}

void LargeFileView::keyPressEvent(QKeyEvent* event)
{
    if (event->matches(QKeySequence::Copy)) {
        QApplication::clipboard()->setText(selectedText());
    } else if (event->matches(QKeySequence::SelectAll)) {
        selectAll();
    } else if (event->matches(QKeySequence::Find)) {
        showFindBar(selectedText());
    } else if (!navigate(event)) {
        QAbstractScrollArea::keyPressEvent(event);
    }
}

bool LargeFileView::navigate(QKeyEvent* event)
{
    const SelectionMode mode =
        event->modifiers().testFlag(Qt::ShiftModifier) ? SelectionMode::Extend : SelectionMode::Move;
    const bool control = event->modifiers().testFlag(Qt::ControlModifier);
    Position target = m_cursor;
    switch (event->key()) {
    case Qt::Key_Up:
        --target.line;
        break;
    case Qt::Key_Down:
        ++target.line;
        break;
    case Qt::Key_PageUp:
        target.line -= visibleLines();
        break;
    case Qt::Key_PageDown:
        target.line += visibleLines();
        break;
    case Qt::Key_Left:
        target = target.column > 0 || target.line == 0
                     ? Position{target.line, target.column - 1}
                     : Position{target.line - 1, m_document.lineText(target.line - 1).size()};
        break;
    case Qt::Key_Right:
        target = target.column < m_document.lineText(target.line).size() || target.line + 1 >= m_document.lineCount()
                     ? Position{target.line, target.column + 1}
                     : Position{target.line + 1, 0};
        break;
    case Qt::Key_Home:
        target = control ? Position{0, 0} : Position{target.line, 0};
        break;
    case Qt::Key_End:
        target.line = control ? m_document.lineCount() - 1 : target.line;
        target.column = m_document.lineText(target.line).size();
        break;
    default:
        return false;
    }
    moveCursor(target, mode);
    return true;
}

void LargeFileView::mousePressEvent(QMouseEvent* event)
{
    if (event->button() != Qt::LeftButton)
        return;
    const bool extend = event->modifiers().testFlag(Qt::ShiftModifier);
    moveCursor(positionAt(event->position().toPoint()), extend ? SelectionMode::Extend : SelectionMode::Move);
}

void LargeFileView::mouseMoveEvent(QMouseEvent* event)
{
    if (event->buttons().testFlag(Qt::LeftButton))
        moveCursor(positionAt(event->position().toPoint()), SelectionMode::Extend);
}

void LargeFileView::scrollContentsBy(int /*dx*/, int /*dy*/)
{ viewport()->update(); }

int LargeFileView::visibleLines() const
{ return std::max(1, viewport()->height() / m_lineHeight); }

int LargeFileView::visibleColumns() const
{ return std::max(1, (viewport()->width() - gutterWidth()) / m_charWidth); }

int LargeFileView::gutterWidth() const
{
    const int digits = static_cast<int>(QString::number(std::max<qint64>(1, m_document.lineCount())).size());
    return (digits + 2 * kGutterPadding) * m_charWidth;
}

void LargeFileView::updateScrollBars()
{
    const qint64 lines = m_document.lineCount();
    verticalScrollBar()->setRange(0, static_cast<int>(std::max<qint64>(0, lines - visibleLines())));
    verticalScrollBar()->setPageStep(visibleLines());
    // The longest line in bytes is an upper bound of its columns; tabs may need a few more.
    const qint64 columns = m_document.longestLineBytes() + kTabWidth;
    horizontalScrollBar()->setRange(0, static_cast<int>(std::clamp<qint64>(columns - visibleColumns(), 0, INT_MAX)));
    horizontalScrollBar()->setPageStep(visibleColumns());
}

void LargeFileView::ensureCursorVisible()
{
    QScrollBar* vertical = verticalScrollBar();
    if (m_cursor.line < vertical->value())
        vertical->setValue(static_cast<int>(m_cursor.line));
    else if (m_cursor.line >= vertical->value() + visibleLines())
        vertical->setValue(static_cast<int>(m_cursor.line - visibleLines() + 1));

    QScrollBar* horizontal = horizontalScrollBar();
    const qsizetype column = displayColumn(m_document.lineText(m_cursor.line), m_cursor.column);
    if (column < horizontal->value())
        horizontal->setValue(static_cast<int>(column));
    else if (column >= horizontal->value() + visibleColumns())
        horizontal->setValue(static_cast<int>(column - visibleColumns() + 1));
}

LargeFileView::Position LargeFileView::positionAt(const QPoint& point)
{
    const qint64 line = verticalScrollBar()->value() + std::max(0, point.y()) / m_lineHeight;
    const qsizetype display =
        horizontalScrollBar()->value() + std::max(0, point.x() - gutterWidth() + m_charWidth / 2) / m_charWidth;
    const qint64 lastLine = std::max<qint64>(0, m_document.lineCount() - 1);
    const qint64 clamped = std::min(line, lastLine);
    return {clamped, columnAtDisplay(m_document.lineText(clamped), display)};
}

void LargeFileView::layoutFindBar()
{
    const int barHeight = m_findBar->isVisible() ? m_findBar->sizeHint().height() : 0;
    setViewportMargins(0, 0, 0, barHeight);
    if (barHeight > 0) {
        const QRect area = contentsRect();
        const int scrollBarHeight = horizontalScrollBar()->isVisible() ? horizontalScrollBar()->height() : 0;
        m_findBar->setGeometry(area.left(), area.bottom() - barHeight - scrollBarHeight + 1, area.width(), barHeight);
    }
}
