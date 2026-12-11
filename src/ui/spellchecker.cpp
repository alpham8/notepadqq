#include "include/spellchecker.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QLocale>
#include <QSettings>
#include <QTextCodec>
#include <QTextStream>

#include <algorithm>

#include <hunspell.h>

namespace {

const QString kAffixSuffix = QStringLiteral(".aff");
const QString kDictionarySuffix = QStringLiteral(".dic");
const QString kFallbackLanguage = QStringLiteral("en_US");

/** Frees a Hunspell handle; for std::unique_ptr. */
struct HunspellDeleter {
    void operator()(Hunhandle* handle) const { Hunspell_destroy(handle); }
};

/** Whether a word can go into the personal list: one line, no white space. */
bool isSingleWord(const QString& word)
{
    return !word.isEmpty() && std::none_of(word.cbegin(), word.cend(), [](QChar c) { return c.isSpace(); });
}

} // namespace

/** A loaded Hunspell dictionary and the encoding its words have to be passed in. */
struct SpellChecker::Dictionary {
    std::unique_ptr<Hunhandle, HunspellDeleter> handle;
    QTextCodec* codec = nullptr;
};

SpellChecker::SpellChecker(QStringList searchPaths, QString personalDictionaryPath, QObject* parent)
    : QObject(parent)
    , m_searchPaths(std::move(searchPaths))
    , m_personalDictionaryPath(std::move(personalDictionaryPath))
{
}

SpellChecker::~SpellChecker() = default;

SpellChecker& SpellChecker::shared()
{
    static SpellChecker checker(
        defaultSearchPaths(), QFileInfo(QSettings().fileName()).dir().absoluteFilePath("spelling-words.txt"));
    return checker;
}

QStringList SpellChecker::defaultSearchPaths()
{
    QStringList paths = qEnvironmentVariable("DICPATH").split(QDir::listSeparator(), Qt::SkipEmptyParts);
    paths << QDir::home().filePath("Library/Spelling") // macOS
          << QStringLiteral("/usr/share/hunspell") << QStringLiteral("/usr/share/myspell")
          << QStringLiteral("/usr/share/myspell/dicts") << QStringLiteral("/usr/local/share/hunspell")
          << QStringLiteral("/opt/homebrew/share/hunspell")
          << QStringLiteral("/home/linuxbrew/.linuxbrew/share/hunspell");
    return paths;
}

QStringList SpellChecker::availableLanguages() const
{
    QStringList languages;
    for (const QString& path : m_searchPaths) {
        const QStringList dictionaries = QDir(path).entryList({"*" + kDictionarySuffix}, QDir::Files);
        for (const QString& fileName : dictionaries) {
            const QString language = fileName.chopped(kDictionarySuffix.size());
            if (QFileInfo::exists(QDir(path).filePath(language + kAffixSuffix)) && !languages.contains(language))
                languages.append(language);
        }
    }
    languages.sort();
    return languages;
}

QString SpellChecker::defaultLanguage(const QString& preferred) const
{
    const QStringList languages = availableLanguages();
    if (languages.isEmpty())
        return QString();

    for (const QString& candidate : {preferred, QLocale::system().name(), kFallbackLanguage}) {
        if (!candidate.isEmpty() && languages.contains(candidate))
            return candidate;
    }
    return languages.first();
}

bool SpellChecker::isCorrect(const QString& language, const QString& word)
{
    Dictionary* dict = dictionary(language);
    if (dict == nullptr || m_personalWords.contains(word) || !dict->codec->canEncode(word))
        return true;
    return Hunspell_spell(dict->handle.get(), dict->codec->fromUnicode(word).constData()) != 0;
}

QStringList SpellChecker::suggestions(const QString& language, const QString& word, int maximum)
{
    Dictionary* dict = dictionary(language);
    if (dict == nullptr || !dict->codec->canEncode(word))
        return {};

    char** list = nullptr;
    const int count = Hunspell_suggest(dict->handle.get(), &list, dict->codec->fromUnicode(word).constData());
    QStringList result;
    for (int i = 0; i < count && result.size() < maximum; ++i)
        result.append(dict->codec->toUnicode(list[i]));
    Hunspell_free_list(dict->handle.get(), &list, count);
    return result;
}

bool SpellChecker::addToPersonalDictionary(const QString& word)
{
    const QString trimmed = word.trimmed();
    if (!isSingleWord(trimmed))
        return false;

    loadPersonalWords();
    if (!m_personalWords.contains(trimmed)) {
        QDir().mkpath(QFileInfo(m_personalDictionaryPath).absolutePath());
        QFile file(m_personalDictionaryPath);
        if (!file.open(QIODevice::Append | QIODevice::Text))
            return false;
        file.write((trimmed + '\n').toUtf8());
        if (!file.flush())
            return false;
        m_personalWords.insert(trimmed);
    }

    for (const auto& [language, dict] : m_dictionaries) {
        if (dict && dict->codec->canEncode(trimmed))
            Hunspell_add(dict->handle.get(), dict->codec->fromUnicode(trimmed).constData());
    }
    emit personalDictionaryChanged(trimmed);
    return true;
}

SpellChecker::Dictionary* SpellChecker::dictionary(const QString& language)
{
    const auto loaded = m_dictionaries.find(language);
    if (loaded != m_dictionaries.end())
        return loaded->second.get();

    const QString directory = directoryOf(language);
    if (directory.isEmpty())
        return nullptr;

    loadPersonalWords();
    const QByteArray affix = QFile::encodeName(QDir(directory).filePath(language + kAffixSuffix));
    const QByteArray words = QFile::encodeName(QDir(directory).filePath(language + kDictionarySuffix));
    auto dict = std::make_unique<Dictionary>();
    dict->handle.reset(Hunspell_create(affix.constData(), words.constData()));
    if (!dict->handle)
        return nullptr;
    dict->codec = QTextCodec::codecForName(Hunspell_get_dic_encoding(dict->handle.get()));
    if (dict->codec == nullptr)
        dict->codec = QTextCodec::codecForName("UTF-8");

    return m_dictionaries.emplace(language, std::move(dict)).first->second.get();
}

void SpellChecker::loadPersonalWords()
{
    if (m_personalWordsLoaded)
        return;
    m_personalWordsLoaded = true;

    QFile file(m_personalDictionaryPath);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
        return;
    QTextStream stream(&file);
    stream.setEncoding(QStringConverter::Utf8);
    while (!stream.atEnd()) {
        const QString word = stream.readLine().trimmed();
        if (isSingleWord(word))
            m_personalWords.insert(word);
    }
}

QString SpellChecker::directoryOf(const QString& language) const
{
    if (language.isEmpty() || language.contains('/') || language.contains('\\'))
        return QString();

    for (const QString& path : m_searchPaths) {
        const QDir directory(path);
        if (QFileInfo::exists(directory.filePath(language + kAffixSuffix)) &&
            QFileInfo::exists(directory.filePath(language + kDictionarySuffix)))
            return path;
    }
    return QString();
}
