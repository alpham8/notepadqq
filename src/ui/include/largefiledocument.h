#ifndef LARGEFILEDOCUMENT_H
#define LARGEFILEDOCUMENT_H

#include <QFile>
#include <QHash>
#include <QList>
#include <QString>

#include <optional>

class QTextCodec;

/**
 * @brief A large text file, read only as far as it is shown: the file model of the read-only large file viewer.
 *
 * Opening reads the file once, in blocks, to find where each line starts; afterwards a line is read from the file
 * when it is asked for, and kept in a cache of bounded size. The whole text is never in memory, so files of
 * hundreds of megabytes open quickly and with little memory. The file is read, not mapped: a file that another
 * program shortens meanwhile then yields short lines instead of a crash.
 *
 * Lines end at \n; a \r before it belongs to the line break. Only encodings in which \n is the byte 0x0A work this
 * way (UTF-8 and the single-byte encodings); UTF-16 does not.
 */
class LargeFileDocument {
public:
    /** Which way a search goes from its start. */
    enum class SearchDirection {
        Forward,  ///< Towards the end: matches starting at or after the start.
        Backward, ///< Towards the beginning: matches starting before the start.
    };

    /** A place in the text: a line, and a column counted in UTF-16 code units of its decoded text. */
    struct Position {
        qint64 line = 0;
        qsizetype column = 0;

        bool operator==(const Position& other) const { return line == other.line && column == other.column; }
        bool operator<(const Position& other) const
        { return line < other.line || (line == other.line && column < other.column); }
    };

    /**
     * @brief Opens a file and indexes its lines.
     * @param path Local path of the file.
     * @param codec Encoding to decode lines with; one in which \n is a single byte.
     * @param skipBytes Bytes at the start that are no text, such as a byte order mark.
     * @return False if the file cannot be read.
     */
    bool open(const QString& path, QTextCodec* codec, qint64 skipBytes);

    /** Path of the open file. */
    QString path() const;

    /** Encoding the lines are decoded with. */
    QTextCodec* codec() const;

    /** Number of lines; a file ending with a line break has an empty last line, as in the editor. */
    qint64 lineCount() const;

    /** Length in bytes of the longest line, line break excluded; an upper bound of its length in characters. */
    qint64 longestLineBytes() const;

    /** The line break of the file: "\r\n" if the first line ends with one, else "\n". */
    QString lineEnding() const;

    /**
     * @brief The decoded text of a line, without its line break.
     * @param line Index of the line; an index past the end gives an empty string.
     */
    QString lineText(qint64 line);

    /**
     * @brief The text between two positions, with "\n" between lines; for copying a selection.
     * @param from Start, included.
     * @param to End, excluded; positions in either order are fine.
     */
    QString text(Position from, Position to);

    /**
     * @brief Searches for text from a position, reading the file in blocks.
     * @param needle Text to find; empty finds nothing.
     * @param from Where to start.
     * @param direction Which way to search from there.
     * @param caseSensitivity Whether case matters; insensitive folds ASCII letters only.
     * @return Start of the match; nothing if there is none in that direction.
     */
    std::optional<Position> find(
        const QString& needle, Position from, SearchDirection direction, Qt::CaseSensitivity caseSensitivity);

    /** The position of a byte offset of the file; the offset has to be at a character boundary. */
    Position positionOfOffset(qint64 offset);

private:
    /** Byte offset of a position in the file. */
    qint64 offsetOf(Position position);

    /** The bytes of a line, line break excluded. */
    QByteArray lineBytes(qint64 line);

    /** Reads bytes of the file; fewer if the file ends earlier. */
    QByteArray readAt(qint64 offset, qint64 size);

    /** Keeps a decoded line, dropping the oldest ones beyond the cache's size. */
    void cacheLine(qint64 line, const QString& text);

    QFile m_file;
    QTextCodec* m_codec = nullptr;
    qint64 m_dataStart = 0;
    qint64 m_fileSize = 0;
    QList<qint64> m_lineStarts; ///< Byte offset of each line's start, ascending.
    qint64 m_longestLineBytes = 0;
    bool m_crLf = false;
    QHash<qint64, QString> m_cache;
    QList<qint64> m_cacheOrder; ///< Cached lines, oldest first.
    qsizetype m_cachedChars = 0;
};

#endif // LARGEFILEDOCUMENT_H
