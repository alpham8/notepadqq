#include "include/editorconfig.h"

#include <QDebug>
#include <QDir>
#include <QFileInfo>
#include <QHash>

#include <memory>

#include <editorconfig/editorconfig.h>

namespace {

/** Line endings by the values of end_of_line. */
const QHash<QString, QString> kEndOfLines = {{"lf", "\n"}, {"crlf", "\r\n"}, {"cr", "\r"}};

/** QTextCodec names, and whether to write a BOM, by the values of charset. */
const QHash<QString, QPair<QString, bool>> kCharsets = {{"utf-8", {"UTF-8", false}},
    {"utf-8-bom", {"UTF-8", true}},
    {"latin1", {"ISO-8859-1", false}},
    {"utf-16be", {"UTF-16BE", true}},
    {"utf-16le", {"UTF-16LE", true}}};

/** A positive number, or nothing for "unset", "tab" or anything else. */
std::optional<int> positiveNumber(const QString& value)
{
    bool isNumber = false;
    const int number = value.toInt(&isNumber);
    if (isNumber && number > 0)
        return number;
    return std::nullopt;
}

/** true or false, or nothing for any other value. */
std::optional<bool> boolean(const QString& value)
{
    if (value == QLatin1String("true"))
        return true;
    if (value == QLatin1String("false"))
        return false;
    return std::nullopt;
}

/**
 * The width of one indentation level: indent_size, or tab_width for "indent_size = tab" and for tabs; tab_width
 * defaults to indent_size, as the specification says.
 */
std::optional<int> indentSizeOf(const QHash<QString, QString>& values, const std::optional<bool>& indentWithTabs)
{
    const std::optional<int> indentSize = positiveNumber(values.value("indent_size"));
    const std::optional<int> tabWidth = positiveNumber(values.value("tab_width"));
    if (indentWithTabs.value_or(false) || values.value("indent_size") == QLatin1String("tab"))
        return tabWidth ? tabWidth : indentSize;
    return indentSize ? indentSize : tabWidth;
}

} // namespace

bool EditorConfigProperties::setsIndentation() const
{ return indentWithTabs.has_value() || indentSize.has_value(); }

namespace EditorConfig {

EditorConfigProperties propertiesFromPairs(const QList<QPair<QString, QString>>& pairs)
{
    QHash<QString, QString> values;
    for (const auto& pair : pairs)
        values.insert(pair.first.toLower(), pair.second.toLower());

    EditorConfigProperties properties;
    const QString indentStyle = values.value("indent_style");
    if (indentStyle == QLatin1String("tab") || indentStyle == QLatin1String("space"))
        properties.indentWithTabs = indentStyle == QLatin1String("tab");
    properties.indentSize = indentSizeOf(values, properties.indentWithTabs);

    if (kEndOfLines.contains(values.value("end_of_line")))
        properties.endOfLine = kEndOfLines.value(values.value("end_of_line"));
    if (kCharsets.contains(values.value("charset"))) {
        properties.codecName = kCharsets.value(values.value("charset")).first;
        properties.bom = kCharsets.value(values.value("charset")).second;
    }
    properties.trimTrailingWhitespace = boolean(values.value("trim_trailing_whitespace"));
    properties.insertFinalNewline = boolean(values.value("insert_final_newline"));
    properties.maxLineLength = positiveNumber(values.value("max_line_length"));
    return properties;
}

EditorConfigProperties propertiesForFile(const QString& filePath)
{
    // The library needs an absolute path, and the handle has to be destroyed whatever happens.
    const QString absolutePath = QDir::cleanPath(QFileInfo(filePath).absoluteFilePath());
    const std::unique_ptr<void, int (*)(editorconfig_handle)> handle(
        editorconfig_handle_init(), &editorconfig_handle_destroy);
    if (handle == nullptr)
        return EditorConfigProperties();

    const int result = editorconfig_parse(absolutePath.toLocal8Bit().constData(), handle.get());
    if (result != 0) {
        const char* errorFile = editorconfig_handle_get_err_file(handle.get());
        qWarning() << "Ignoring the .editorconfig for" << absolutePath << ":" << editorconfig_get_error_msg(result)
                   << (errorFile != nullptr ? QString::fromLocal8Bit(errorFile) : QString())
                   << (result > 0 ? QString("line %1").arg(result) : QString());
        return EditorConfigProperties();
    }

    QList<QPair<QString, QString>> pairs;
    const int count = editorconfig_handle_get_name_value_count(handle.get());
    for (int i = 0; i < count; ++i) {
        const char* name = nullptr;
        const char* value = nullptr;
        editorconfig_handle_get_name_value(handle.get(), i, &name, &value);
        if (name != nullptr && value != nullptr)
            pairs.append({QString::fromUtf8(name), QString::fromUtf8(value)});
    }
    return propertiesFromPairs(pairs);
}

} // namespace EditorConfig
