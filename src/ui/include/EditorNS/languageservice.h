#ifndef _LANGUAGECACHE_H_
#define _LANGUAGECACHE_H_

#include <QList>
#include <QString>
#include <QStringList>
#include <QVector>

/**
 * @brief Fast and efficient language cache/lookup for Notepadqq
 */
namespace EditorNS {
/**
 * @brief Language struct containing all the language data
 */
struct Language {
    QString id;
    QString name;
    QString mime;
    QString mode;
    QStringList fileNames;
    QStringList fileExtensions;
    QStringList firstNonBlankLine;
    /** Regular expressions on the whole path, for files whose name and extension say nothing, such as nginx sites. */
    QStringList pathPatterns;
    Language() {}
    Language(const Language& o) = default;
    Language(Language&& o) = default;
    Language& operator=(const Language& o) = default;
    Language& operator=(Language&& o) = default;
};

typedef QVector<Language> LanguageList;

class LanguageService {
public:
    static LanguageService& getInstance();
    LanguageService(LanguageService const&) = delete;
    void operator=(LanguageService const&) = delete;

    /**
     * @brief Look up a language by its given Id
     *        containing the position of the language in the cache.
     * @param id
     * @return const Language pointer
     */
    const Language* lookupById(const QString& id);

    /**
     * @brief Look up a language by its file name
     *        containing the position of the language in the cache.
     * @param fileName
     * @return const Language pointer
     */
    const Language* lookupByFileName(const QString& fileName);

    /**
     * @brief Look up a language by the file extension: a two-part extension such as "cmake.in" first, then the last
     *        one; for a template suffix such as ".dist" or ".example", the extension before it.
     * @param fileName
     * @return const Language pointer
     */
    const Language* lookupByExtension(const QString& fileName);

    /**
     * @brief Looks up the language of a file by its path: its name, then its extension, then the path patterns of
     *        the languages, which apply to configuration files named just ".conf" or nothing.
     * @param filePath Path of the file, absolute or relative; only the name counts for the first two steps.
     * @return The language, or null if none fits.
     */
    const Language* lookupByPath(const QString& filePath);

    /**
     * @brief Look up a language by the content of the first few lines
     *        i.e. shebang
     * @param content
     * @return const Language pointer
     */
    const Language* lookupByContent(QString content);

    /**
     * @brief Return a list of all the languages currently available in
     *        cache.
     * @return const QVector<Language>
     */
    const LanguageList& languages() { return m_languages; }

private:
    LanguageService();
    LanguageList m_languages;
};

} // namespace EditorNS
#endif //_LANGUAGECACHE_H_
