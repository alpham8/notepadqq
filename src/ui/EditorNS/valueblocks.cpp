#include "include/EditorNS/valueblocks.h"

#include <algorithm>

namespace EditorNS {

namespace {

/** How far back from the size limit a block looks for a line break to end at, as a share of the block. */
constexpr qsizetype kLineBreakSearchDivisor = 8;

/** Whether a block may end before position: not inside a surrogate pair, not between \r and \n. */
bool isBlockBorder(const QString& text, qsizetype position)
{
    if (position <= 0 || position >= text.size())
        return true;
    const QChar before = text.at(position - 1);
    const QChar after = text.at(position);
    return !(before.isHighSurrogate() && after.isLowSurrogate()) && !(before == '\r' && after == '\n');
}

/** Where the block starting at start ends: after a line break near the limit if there is one, else at the limit. */
qsizetype blockEnd(const QString& text, qsizetype start, qsizetype maxBlockSize)
{
    qsizetype end = start + maxBlockSize;
    if (end >= text.size())
        return text.size();

    const qsizetype searchFrom = end - maxBlockSize / kLineBreakSearchDivisor;
    const qsizetype lineBreak = text.lastIndexOf('\n', end - 1);
    if (lineBreak >= searchFrom)
        return lineBreak + 1;

    while (end > start + 1 && !isBlockBorder(text, end))
        --end;
    return end;
}

} // namespace

QStringList splitIntoBlocks(const QString& text, qsizetype maxBlockSize)
{
    const qsizetype size = std::max<qsizetype>(maxBlockSize, 2);
    if (text.size() <= size)
        return {text};

    QStringList blocks;
    for (qsizetype start = 0; start < text.size();) {
        const qsizetype end = blockEnd(text, start, size);
        blocks.append(text.mid(start, end - start));
        start = end;
    }
    return blocks;
}

} // namespace EditorNS
