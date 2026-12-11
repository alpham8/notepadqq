#ifndef SPELLCHECKER_H
#define SPELLCHECKER_H

#include <QObject>
#include <QSet>
#include <QString>
#include <QStringList>

#include <map>
#include <memory>

/**
 * @brief Checks the spelling of words with Hunspell and the dictionaries installed on the system.
 *
 * A dictionary is a pair of files, <language>.aff and <language>.dic (such as de_DE.aff and de_DE.dic), in one of the
 * search directories; the first directory that has a language wins. A dictionary is loaded on first use and kept, so
 * there are never more than the dictionaries installed. Words of the personal word list count as correct in every
 * language.
 *
 * Words are passed as Qt strings and converted to the encoding the dictionary declares (its SET line) for Hunspell.
 */
class SpellChecker : public QObject {
    Q_OBJECT

public:
    /**
     * @param searchPaths Directories to look for dictionaries in, in order of preference.
     * @param personalDictionaryPath File of the personal word list, one word per line in UTF-8; created when the
     *        first word is added.
     * @param parent Owning object, if any.
     */
    SpellChecker(QStringList searchPaths, QString personalDictionaryPath, QObject* parent = nullptr);
    ~SpellChecker() override;

    /**
     * @brief The checker the application uses: the system's dictionary directories and the personal word list in
     *        Notepadqq's configuration directory. Created on first use.
     */
    static SpellChecker& shared();

    /**
     * @brief Where systems install Hunspell dictionaries, in search order: the directories of $DICPATH first, then
     *        the usual ones on Linux and macOS (also Homebrew's).
     * @return Directories; ones that do not exist are included, they simply hold no dictionary.
     */
    static QStringList defaultSearchPaths();

    /**
     * @brief Languages with a complete dictionary, such as "de_DE" and "en_US".
     * @return Sorted names; empty if no dictionary is installed.
     */
    QStringList availableLanguages() const;

    /**
     * @brief The language to check new documents in.
     * @param preferred The language the user chose last; empty if none.
     * @return The preferred language if its dictionary is installed, else the one of the system locale, else
     *         "en_US", else the first installed one; empty if no dictionary is installed.
     */
    QString defaultLanguage(const QString& preferred) const;

    /**
     * @brief Whether a word is spelled correctly.
     * @param language Dictionary to check with, see availableLanguages().
     * @param word A single word.
     * @return False only if the dictionary rejects the word. True for words of the personal list, for a language
     *         without a dictionary, and for words the dictionary's encoding cannot even represent.
     */
    bool isCorrect(const QString& language, const QString& word);

    /**
     * @brief Corrections Hunspell proposes for a misspelled word.
     * @param language Dictionary to ask, see availableLanguages().
     * @param word The misspelled word.
     * @param maximum How many suggestions to return at most.
     * @return Suggestions, best first; empty if there are none or the language has no dictionary.
     */
    QStringList suggestions(const QString& language, const QString& word, int maximum);

    /**
     * @brief Adds a word to the personal word list, so that it counts as correct in every language from now on.
     * @param word A single word; surrounding white space is removed.
     * @return False if the word is empty, contains white space, or could not be written to the list file.
     */
    bool addToPersonalDictionary(const QString& word);

signals:
    /** A word was added to the personal list; pages that underline it can stop doing so. */
    void personalDictionaryChanged(const QString& word);

private:
    struct Dictionary;

    /** The loaded dictionary of a language, loading it if needed; null if it has no dictionary files. */
    Dictionary* dictionary(const QString& language);

    /** Reads the personal word list once, before the first dictionary is used. */
    void loadPersonalWords();

    /** Directory that holds both files of the language's dictionary; empty if none does. */
    QString directoryOf(const QString& language) const;

    QStringList m_searchPaths;
    QString m_personalDictionaryPath;
    std::map<QString, std::unique_ptr<Dictionary>> m_dictionaries;
    QSet<QString> m_personalWords;
    bool m_personalWordsLoaded = false;
};

#endif // SPELLCHECKER_H
