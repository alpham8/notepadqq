#ifndef SEARCHSTRING_H
#define SEARCHSTRING_H
#include "include/Search/searchhelpers.h"

#include <QString>

class SearchString {
public:
    /**
     * @brief Formats a search string for use in CodeMirror.
     * @param regex          The string to be worked on, either regex or not.
     * @param searchMode     If mode==regex, will return an escaped string
     * @param searchOptions  Handles wholeWord search option
     * @return QString       A regex string
     */
    static QString format(
        QString regex, SearchHelpers::SearchMode searchMode, const SearchHelpers::SearchOptions& searchOptions);

    /**
     * @brief Unescape escape sequences in `data`: control characters such as "\n", "\xHH", "\uHHHH" and "\\".
     *        Any other escape stays as it is, backslash included.
     * @param `data`:     The string to be worked on.
     * @return `QString`: `data` with escape sequences unescaped.
     */
    static QString unescape(const QString& data);

    /**
     * @brief Unescape the control characters ("\n", "\t" …) and code points ("\xHH", "\uHHHH") of a regular
     *        expression replacement, and keep every other escape, such as the back reference "\1" and "\\".
     * @param data Replacement as the user typed it.
     * @return The replacement for the editor page, which resolves the back references.
     */
    static QString unescapeRegexReplacement(const QString& data);
};

#endif // SEARCHSTRING_H
