#ifndef COLUMNRULERS_H
#define COLUMNRULERS_H

#include <QList>
#include <QString>

/**
 * @brief Reads and writes the "Column rulers at" setting: the columns at which the editor draws a vertical line.
 *
 * The setting is text the user types, such as "80, 120". It is read leniently: anything that is not a usable column
 * is dropped, so that a typo never stops the other rulers from being drawn.
 */
namespace ColumnRulers {

/** Highest column a ruler can be put at. */
constexpr int kMaxColumn = 1000;

/**
 * @brief Reads the columns of the setting.
 * @param text Columns separated by commas, as the user typed them; spaces around them do not matter.
 * @return Columns from 1 to kMaxColumn, each once, in the order given; empty if there is none.
 */
QList<int> parse(const QString& text);

/**
 * @brief Writes columns the way the setting stores them.
 * @param columns Columns, as parse() returns them.
 * @return The columns separated by ", ", such as "80, 120"; empty for no columns.
 */
QString format(const QList<int>& columns);

} // namespace ColumnRulers

#endif // COLUMNRULERS_H
