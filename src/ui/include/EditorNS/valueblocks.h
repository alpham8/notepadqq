#ifndef VALUEBLOCKS_H
#define VALUEBLOCKS_H

#include <QString>
#include <QStringList>

namespace EditorNS {

/** Largest block of a document's text sent to the editor page in one message, in UTF-16 code units (~4 MB). */
constexpr qsizetype kValueBlockSize = 2 * 1024 * 1024;

/**
 * @brief Splits a document's text into blocks for the editor page, so that no single message has to hold all of a
 *        large file. Joined in order, the blocks give the text back.
 *
 * A block ends after a line break where one is near the size limit, and never between the two halves of a surrogate
 * pair or between the \r and \n of a Windows line break, which the page would otherwise read as two line breaks.
 *
 * @param text The whole text.
 * @param maxBlockSize Largest block, in UTF-16 code units; at least 2.
 * @return The blocks; one block for a text up to maxBlockSize, and one empty block for an empty text.
 */
QStringList splitIntoBlocks(const QString& text, qsizetype maxBlockSize = kValueBlockSize);

} // namespace EditorNS

#endif // VALUEBLOCKS_H
