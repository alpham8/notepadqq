#ifndef SEARCHHELPERS_H
#define SEARCHHELPERS_H

#include <QString>

#include <vector>

class SearchHelpers {
public:
    static std::vector<qsizetype> linePositions(const QString& data);

    enum class SearchMode { PlainText = 1, SpecialChars = 2, Regex = 3 };

    struct SearchOptions {
        unsigned MatchCase : 1;
        unsigned MatchWholeWord : 1;
        unsigned SearchFromStart : 1;
        unsigned IncludeSubDirs : 1;
        unsigned InSelection : 1; ///< Only in the selected text: for replace all, select all and count.

        SearchOptions()
            : MatchCase(0)
            , MatchWholeWord(0)
            , SearchFromStart(0)
            , IncludeSubDirs(0)
            , InSelection(0)
        {
        }
    };
};

#endif // SEARCHHELPERS_H
