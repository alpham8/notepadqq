#include "include/Search/searchobjects.h"

#include <QHash>

void SearchConfig::setScopeFromInt(int scopeAsInt)
{
    if (scopeAsInt > 0 && scopeAsInt < 3)
        searchScope = static_cast<SearchScope>(scopeAsInt);
}

QString SearchConfig::getScopeAsString() const
{
    switch (searchScope) {
    case ScopeCurrentDocument:
        return QObject::tr("Current Document");
    case ScopeAllOpenDocuments:
        return QObject::tr("All Documents");
    case ScopeFileSystem:
        return QObject::tr("File System");
    default:
        return QObject::tr("Invalid");
    }
}

QString MatchResult::getMatchString() const
{ return matchLineString.mid(positionInLine, matchLength); }

QString MatchResult::getPreMatchString(bool fullText) const
{
    const qsizetype pos = positionInLine;

    // Cut off part of the text if it is too long and the caller did not request full text
    if (!fullText && pos > CUTOFF_LENGTH)
        return "..." + matchLineString.mid(
                           std::max<qsizetype>(0, pos - CUTOFF_LENGTH), std::min<qsizetype>(CUTOFF_LENGTH, pos));
    else
        return matchLineString.left(pos);
}

QString MatchResult::getPostMatchString(bool fullText) const
{
    const qsizetype end = matchLineString.length();
    const qsizetype pos = positionInLine + matchLength;

    if (!fullText && end - pos > CUTOFF_LENGTH)
        return matchLineString.mid(pos, CUTOFF_LENGTH) + "...";
    else
        return matchLineString.right(end - pos);
}

bool DocResult::isUpToDateWith(const QString& content) const
{ return qHash(content) == contentHash; }

int SearchResult::countResults() const
{
    int total = 0;

    for (const DocResult& docResult : results)
        total += docResult.results.size();

    return total;
}
