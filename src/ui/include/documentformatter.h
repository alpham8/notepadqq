#ifndef DOCUMENTFORMATTER_H
#define DOCUMENTFORMATTER_H

#include "include/EditorNS/editor_properties.h"

#include <QString>

#include <variant>

/**
 * @brief Indents JSON and XML text, for "Format JSON" and "Format XML" in the Edit menu.
 *
 * Both functions either return the whole text formatted or tell why the text could not be read; they never return a
 * partly formatted text. A text that ends with a line break keeps one.
 */
namespace DocumentFormatter {

/** Why a text could not be formatted, and where. */
struct FormatError {
    QString message; ///< The parser's description of the problem.
    int line = 0;    ///< Line of the problem, counted from 1; 0 if unknown.
    int column = 0;  ///< Column of the problem, counted from 1; 0 if unknown.
};

/** The formatted text, or why there is none. */
using FormatResult = std::variant<QString, FormatError>;

/**
 * @brief Puts every value of a JSON text on a line of its own, indented by its depth.
 * @param text A JSON document or value, formatted in any way.
 * @param indentation The unit of one level: a tab, or the given number of spaces.
 * @return The text with the keys in their order and strings and numbers exactly as written; empty objects and
 *         arrays stay "{}" and "[]". A FormatError if the text is not valid JSON.
 */
FormatResult formatJson(const QString& text, const EditorNS::IndentationMode& indentation);

/**
 * @brief Puts every element of an XML text on a line of its own, indented by its depth.
 * @param text An XML document or a single element.
 * @param indentation The unit of one level: a tab, or the given number of spaces.
 * @return The text with its comments, CDATA sections, processing instructions and XML declaration; a declaration is
 *         only written if the text had one. Whitespace between elements is replaced by the indentation. A
 *         FormatError if the text is not well-formed XML.
 */
FormatResult formatXml(const QString& text, const EditorNS::IndentationMode& indentation);

} // namespace DocumentFormatter

#endif // DOCUMENTFORMATTER_H
