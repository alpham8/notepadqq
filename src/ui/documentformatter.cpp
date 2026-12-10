#include "include/documentformatter.h"

#include <QJsonDocument>
#include <QJsonParseError>
#include <QXmlStreamReader>
#include <QXmlStreamWriter>

namespace DocumentFormatter {

namespace {

/** The text of one indentation level. */
QString indentUnit(const EditorNS::IndentationMode& indentation)
{ return indentation.useTabs ? QStringLiteral("\t") : QString(qMax(1, indentation.size), QLatin1Char(' ')); }

/** Index of the first character from @p from on that is not white space; the length of @p text if none. */
qsizetype nextNonSpace(const QString& text, qsizetype from)
{
    while (from < text.size() && text.at(from).isSpace())
        ++from;
    return from;
}

/** Line and column, counted from 1, of a byte offset into the UTF-8 form of a text. */
FormatError errorAt(const QString& message, const QString& text, qsizetype utf8Offset)
{
    const QString before = QString::fromUtf8(text.toUtf8().left(utf8Offset));
    const qsizetype lineStart = before.lastIndexOf(QLatin1Char('\n')) + 1;
    return {message,
        static_cast<int>(before.count(QLatin1Char('\n')) + 1),
        static_cast<int>(before.size() - lineStart + 1)};
}

/** Copies a JSON string starting at @p start, a quote, to @p out; returns the index of its closing quote. */
qsizetype copyJsonString(const QString& text, qsizetype start, QString* out)
{
    qsizetype i = start;
    out->append(text.at(i));
    while (++i < text.size()) {
        out->append(text.at(i));
        if (text.at(i) == QLatin1Char('\\'))
            out->append(text.at(++i));
        else if (text.at(i) == QLatin1Char('"'))
            break;
    }
    return i;
}

/** Re-indents JSON that is known to be valid, keeping everything but the white space between tokens. */
QString indentJson(const QString& text, const QString& unit)
{
    QString out;
    int depth = 0;
    const auto newLine = [&out, &unit, &depth] { out += QLatin1Char('\n') + unit.repeated(depth); };

    for (qsizetype i = 0; i < text.size(); ++i) {
        const QChar ch = text.at(i);
        if (ch.isSpace())
            continue;

        if (ch == QLatin1Char('"')) {
            i = copyJsonString(text, i, &out);
        } else if (ch == QLatin1Char('{') || ch == QLatin1Char('[')) {
            out += ch;
            const qsizetype next = nextNonSpace(text, i + 1);
            const QChar close = ch == QLatin1Char('{') ? QLatin1Char('}') : QLatin1Char(']');
            if (next < text.size() && text.at(next) == close) {
                out += close;
                i = next;
            } else {
                ++depth;
                newLine();
            }
        } else if (ch == QLatin1Char('}') || ch == QLatin1Char(']')) {
            --depth;
            newLine();
            out += ch;
        } else if (ch == QLatin1Char(',')) {
            out += ch;
            newLine();
        } else if (ch == QLatin1Char(':')) {
            out += QStringLiteral(": ");
        } else {
            out += ch;
        }
    }
    return out;
}

/** The XML declaration at the start of a text, as written; empty if there is none. */
QString xmlDeclarationOf(const QString& text)
{
    const qsizetype start = nextNonSpace(text, 0);
    if (!text.mid(start).startsWith(QStringLiteral("<?xml")))
        return QString();
    const qsizetype end = text.indexOf(QStringLiteral("?>"), start);
    return end == -1 ? QString() : text.mid(start, end + 2 - start);
}

/** The text ends with a line break if the original did. */
QString withFinalLineBreakOf(const QString& original, QString formatted)
{
    while (formatted.endsWith(QLatin1Char('\n')))
        formatted.chop(1);
    if (original.endsWith(QLatin1Char('\n')))
        formatted += QLatin1Char('\n');
    return formatted;
}

} // namespace

FormatResult formatJson(const QString& text, const EditorNS::IndentationMode& indentation)
{
    // QJsonDocument would sort the keys, so it only checks the text.
    QJsonParseError error;
    QJsonDocument::fromJson(text.toUtf8(), &error);
    if (error.error != QJsonParseError::NoError)
        return errorAt(error.errorString(), text, error.offset);

    return withFinalLineBreakOf(text, indentJson(text, indentUnit(indentation)));
}

FormatResult formatXml(const QString& text, const EditorNS::IndentationMode& indentation)
{
    QXmlStreamReader reader(text);
    QString out;
    QXmlStreamWriter writer(&out);
    writer.setAutoFormatting(true);
    // A negative indent means that many tabs.
    writer.setAutoFormattingIndent(indentation.useTabs ? -1 : qMax(1, indentation.size));

    while (!reader.atEnd()) {
        reader.readNext();
        if (reader.isWhitespace() || reader.isEndDocument())
            continue;
        // The declaration is copied as written; the writer would add standalone="no" and drop the encoding.
        if (reader.isStartDocument())
            continue;
        writer.writeCurrentToken(reader);
    }
    if (reader.hasError())
        return FormatError{
            reader.errorString(), static_cast<int>(reader.lineNumber()), static_cast<int>(reader.columnNumber())};

    while (out.startsWith(QLatin1Char('\n')))
        out.remove(0, 1);
    const QString declaration = xmlDeclarationOf(text);
    return withFinalLineBreakOf(text, declaration.isEmpty() ? out : declaration + QLatin1Char('\n') + out);
}

} // namespace DocumentFormatter
