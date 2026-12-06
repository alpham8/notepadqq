#ifndef EDITOR_PROPERTIES_H
#define EDITOR_PROPERTIES_H

#include <tuple>

namespace EditorNS {

/**
 * Position in an editor document, as the editor page reports it.
 */
struct Cursor {
    int line = 0;   ///< Line, starting at 0.
    int column = 0; ///< Column within the line, starting at 0.

    bool operator==(const Cursor& x) const { return line == x.line && column == x.column; }

    bool operator<(const Cursor& x) const { return std::tie(line, column) < std::tie(x.line, x.column); }

    bool operator<=(const Cursor& x) const { return *this == x || *this < x; }

    bool operator>(const Cursor& x) const { return !(*this <= x); }

    bool operator>=(const Cursor& x) const { return !(*this < x); }
};

struct Selection {
    Cursor from;
    Cursor to;
};

/**
 * How a document is indented. The defaults match Notepadqq's default language settings, so a value that was
 * never filled in still describes a sensible indentation.
 */
struct IndentationMode {
    bool useTabs = true; ///< Indent with tabs rather than spaces.
    int size = 4;        ///< Width of one indentation level, in columns.
};
} // namespace EditorNS

#endif // EDITOR_PROPERTIES_H
