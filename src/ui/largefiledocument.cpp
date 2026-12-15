#include "include/largefiledocument.h"

#include <QTextCodec>

#include <algorithm>
#include <cstring>

namespace {

/** How much of the file is read at once when indexing and searching. */
constexpr qint64 kReadBlockSize = 4 * 1024 * 1024;
/** Most decoded characters the line cache keeps (~128 MB): enough for a screen of 1 MB lines. */
constexpr qsizetype kCacheChars = 64 * 1024 * 1024;

/** The bytes with ASCII letters made lower case, for a search that ignores case. */
QByteArray foldAscii(QByteArray bytes)
{
    for (char& byte : bytes) {
        if (byte >= 'A' && byte <= 'Z')
            byte = static_cast<char>(byte - 'A' + 'a');
    }
    return bytes;
}

} // namespace

bool LargeFileDocument::open(const QString& path, QTextCodec* codec, qint64 skipBytes)
{
    m_file.close();
    m_file.setFileName(path);
    if (codec == nullptr || !m_file.open(QIODevice::ReadOnly))
        return false;

    m_codec = codec;
    m_dataStart = std::clamp<qint64>(skipBytes, 0, m_file.size());
    m_lineStarts = {m_dataStart};
    m_longestLineBytes = 0;
    m_crLf = false;
    m_cache.clear();
    m_cacheOrder.clear();
    m_cachedChars = 0;

    QByteArray block(kReadBlockSize, Qt::Uninitialized);
    qint64 offset = m_dataStart;
    bool isFirstBreak = true;
    char lastByte = '\0';
    m_file.seek(offset);
    for (qint64 got = 0; (got = m_file.read(block.data(), kReadBlockSize)) > 0; offset += got) {
        const char* data = block.constData();
        for (const char* hit = data; (hit = static_cast<const char*>(std::memchr(hit, '\n', data + got - hit)));
            ++hit) {
            const qint64 lineBreak = offset + (hit - data);
            if (isFirstBreak) {
                isFirstBreak = false;
                m_crLf = (hit > data ? hit[-1] : lastByte) == '\r' && lineBreak > m_lineStarts.last();
            }
            m_longestLineBytes = std::max(m_longestLineBytes, lineBreak - m_lineStarts.last());
            m_lineStarts.append(lineBreak + 1);
        }
        lastByte = data[got - 1];
    }
    m_fileSize = offset;
    m_longestLineBytes = std::max(m_longestLineBytes, m_fileSize - m_lineStarts.last());
    return true;
}

QString LargeFileDocument::path() const
{ return m_file.fileName(); }

QTextCodec* LargeFileDocument::codec() const
{ return m_codec; }

qint64 LargeFileDocument::lineCount() const
{ return m_lineStarts.size(); }

qint64 LargeFileDocument::longestLineBytes() const
{ return m_longestLineBytes; }

QString LargeFileDocument::lineEnding() const
{ return m_crLf ? QStringLiteral("\r\n") : QStringLiteral("\n"); }

QString LargeFileDocument::lineText(qint64 line)
{
    if (line < 0 || line >= lineCount())
        return QString();

    const auto cached = m_cache.constFind(line);
    if (cached != m_cache.cend())
        return *cached;

    const QString text = m_codec->toUnicode(lineBytes(line));
    cacheLine(line, text);
    return text;
}

QString LargeFileDocument::text(Position from, Position to)
{
    if (to < from)
        std::swap(from, to);
    if (from.line == to.line)
        return lineText(from.line).mid(from.column, to.column - from.column);

    QStringList parts{lineText(from.line).mid(from.column)};
    for (qint64 line = from.line + 1; line < to.line; ++line)
        parts.append(lineText(line));
    parts.append(lineText(to.line).left(to.column));
    return parts.join(QLatin1Char('\n'));
}

std::optional<LargeFileDocument::Position> LargeFileDocument::find(
    const QString& needle, Position from, SearchDirection direction, Qt::CaseSensitivity caseSensitivity)
{
    const bool matchCase = caseSensitivity == Qt::CaseSensitive;
    const QByteArray encoded = m_codec->fromUnicode(needle);
    if (encoded.isEmpty())
        return std::nullopt;
    const QByteArray pattern = matchCase ? encoded : foldAscii(encoded);
    const qint64 overlap = pattern.size() - 1;
    const qint64 start = offsetOf(from);

    if (direction == SearchDirection::Forward) {
        for (qint64 blockStart = start; blockStart < m_fileSize; blockStart += kReadBlockSize) {
            const QByteArray bytes = readAt(blockStart, kReadBlockSize + overlap);
            const qsizetype hit = (matchCase ? bytes : foldAscii(bytes)).indexOf(pattern);
            if (hit >= 0)
                return positionOfOffset(blockStart + hit);
        }
        return std::nullopt;
    }

    for (qint64 end = start; end > m_dataStart;) {
        const qint64 blockStart = std::max(m_dataStart, end - kReadBlockSize);
        const QByteArray bytes = readAt(blockStart, end - blockStart + overlap);
        const qsizetype hit = (matchCase ? bytes : foldAscii(bytes)).lastIndexOf(pattern, end - blockStart - 1);
        if (hit >= 0)
            return positionOfOffset(blockStart + hit);
        end = blockStart;
    }
    return std::nullopt;
}

LargeFileDocument::Position LargeFileDocument::positionOfOffset(qint64 offset)
{
    const auto after = std::upper_bound(m_lineStarts.cbegin(), m_lineStarts.cend(), offset);
    const qint64 line = std::max<qint64>(0, (after - m_lineStarts.cbegin()) - 1);
    const QByteArray before = readAt(m_lineStarts.at(line), offset - m_lineStarts.at(line));
    return {line, m_codec->toUnicode(before).size()};
}

qint64 LargeFileDocument::offsetOf(Position position)
{
    if (position.line >= lineCount())
        return m_fileSize;
    const qint64 line = std::max<qint64>(0, position.line);
    return m_lineStarts.at(line) + m_codec->fromUnicode(lineText(line).left(position.column)).size();
}

QByteArray LargeFileDocument::lineBytes(qint64 line)
{
    const qint64 start = m_lineStarts.at(line);
    const qint64 end = line + 1 < lineCount() ? m_lineStarts.at(line + 1) - 1 : m_fileSize;
    QByteArray bytes = readAt(start, end - start);
    if (bytes.endsWith('\r') && line + 1 < lineCount())
        bytes.chop(1);
    return bytes;
}

QByteArray LargeFileDocument::readAt(qint64 offset, qint64 size)
{
    if (size <= 0 || !m_file.seek(offset))
        return QByteArray();
    return m_file.read(size);
}

void LargeFileDocument::cacheLine(qint64 line, const QString& text)
{
    m_cache.insert(line, text);
    m_cacheOrder.append(line);
    m_cachedChars += text.size();
    while (m_cachedChars > kCacheChars && m_cacheOrder.size() > 1) {
        const qint64 oldest = m_cacheOrder.takeFirst();
        m_cachedChars -= m_cache.take(oldest).size();
    }
}
