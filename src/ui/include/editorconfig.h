#ifndef EDITORCONFIG_H
#define EDITORCONFIG_H

#include <QList>
#include <QPair>
#include <QString>

#include <optional>

/**
 * @brief The properties an .editorconfig file sets for one file, as Notepadqq uses them.
 *
 * A property that no .editorconfig sets, or sets to "unset" or to a value Notepadqq does not know, is empty: the
 * editor then keeps its own setting for it.
 */
struct EditorConfigProperties {
    std::optional<bool> indentWithTabs;         ///< indent_style: tabs rather than spaces.
    std::optional<int> indentSize;              ///< Columns of one indentation level, from indent_size or tab_width.
    std::optional<QString> endOfLine;           ///< end_of_line as written to the file: "\n", "\r\n" or "\r".
    std::optional<QString> codecName;           ///< charset as a QTextCodec name, such as "UTF-8" or "ISO-8859-1".
    std::optional<bool> bom;                    ///< charset: whether to write a byte order mark.
    std::optional<bool> trimTrailingWhitespace; ///< trim_trailing_whitespace.
    std::optional<bool> insertFinalNewline;     ///< insert_final_newline.
    std::optional<int> maxLineLength;           ///< max_line_length, in columns.

    /** Whether the properties set the indentation, so that the per-language settings do not apply. */
    bool setsIndentation() const;
};

/**
 * @brief Reads .editorconfig files with the official C library, editorconfig-core-c.
 */
namespace EditorConfig {

/**
 * @brief Turns the name/value pairs an .editorconfig gives for a file into properties.
 * @param pairs Lower-case property names with their values, as the library returns them.
 * @return The properties Notepadqq knows; see EditorConfigProperties.
 */
EditorConfigProperties propertiesFromPairs(const QList<QPair<QString, QString>>& pairs);

/**
 * @brief Reads the .editorconfig files that apply to a file: those in its folder and above, up to one with
 *        "root = true".
 * @param filePath Absolute path of the file; it does not need to exist.
 * @return The properties for the file; empty if no .editorconfig applies, or if one cannot be read, which is then
 *         reported in the log.
 */
EditorConfigProperties propertiesForFile(const QString& filePath);

} // namespace EditorConfig

#endif // EDITORCONFIG_H
