#include "include/Search/searchstring.h"

#include <QRegularExpression>

QString SearchString::format(
    QString regex, SearchHelpers::SearchMode searchMode, const SearchHelpers::SearchOptions& searchOptions)
{
    // CodeMirror only knows regex search. So if user asks for "regular" search
    // we'll have to escape all regex characters.
    if (searchMode != SearchHelpers::SearchMode::Regex) {
        regex = QRegularExpression::escape(regex);
    }

    if (searchOptions.MatchWholeWord) {
        regex = "\\b" + regex + "\\b";
    }

    if (searchMode == SearchHelpers::SearchMode::SpecialChars) {
        regex = regex.replace("\\\\", "\\");
    }

    return regex;
}

namespace {

/** What to do with an escape that is neither a control character nor a code point, such as "\1" or "\\". */
enum class OtherEscapes {
    Resolve, ///< "\\" becomes a single backslash; any other stays as it is, backslash included.
    Keep     ///< Every one stays as it is, for regular expressions, where "\1" is a back reference.
};

/** The control character an escape letter stands for ("n" for "\n"); a null QChar if it stands for none. */
QChar controlCharacterFor(QChar letter)
{
    switch (letter.unicode()) {
    case 'a':
        return QChar('\a');
    case 'b':
        return QChar('\b');
    case 'f':
        return QChar('\f');
    case 'n':
        return QChar('\n');
    case 'r':
        return QChar('\r');
    case 't':
        return QChar('\t');
    case 'v':
        return QChar('\v');
    default:
        return QChar();
    }
}

/**
 * Replaces control character escapes and "\xHH" / "\uHHHH" code points in a text.
 * @param data Text with escapes.
 * @param otherEscapes What to do with any other escape.
 * @return The text with the escapes replaced; a backslash at the very end stays as it is.
 */
QString unescapeWith(const QString& data, OtherEscapes otherEscapes)
{
    const qsizetype length = data.size();
    QString unescaped;
    unescaped.reserve(length);

    for (qsizetype i = 0; i < length; ++i) {
        const QChar c = data[i];
        if (c != '\\' || i + 1 >= length) {
            unescaped.append(c);
            continue;
        }

        const QChar next = data[i + 1];
        const QChar control = controlCharacterFor(next);
        if (!control.isNull()) {
            unescaped.append(control);
            ++i;
            continue;
        }

        if (next == 'x' || next == 'u') {
            const int digits = next == 'x' ? 2 : 4;
            const QString hex = data.mid(i + 2, digits);
            bool isHex = false;
            const int codePoint = hex.toInt(&isHex, 16);
            if (isHex && hex.size() == digits) {
                unescaped.append(QChar(codePoint));
                i += 1 + digits;
                continue;
            }
        }

        if (otherEscapes == OtherEscapes::Resolve && next == '\\') {
            unescaped.append(c);
        } else {
            unescaped.append(c);
            unescaped.append(next);
        }
        ++i;
    }
    return unescaped;
}

} // namespace

QString SearchString::unescape(const QString& data)
{ return unescapeWith(data, OtherEscapes::Resolve); }

QString SearchString::unescapeRegexReplacement(const QString& data)
{ return unescapeWith(data, OtherEscapes::Keep); }
