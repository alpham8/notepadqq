#include "include/Sessions/sessions.h"

#include "include/Sessions/persistentcache.h"
#include "include/docengine.h"
#include "include/topeditorcontainer.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QLatin1StringView>
#include <QPointer>
#include <QSaveFile>
#include <QTemporaryDir>
#include <QTextCodec>
#include <QXmlStreamReader>
#include <QXmlStreamWriter>

#include <map>
#include <memory>
#include <vector>

#include <optional>

/* Session XML structure:
 *
 * <Notepadqq>
 *      <View>
 *          <Tab filePath="xxx" .../>
 *          <Tab filePath="xxx" .../>
 *      </View>
 *      <View>
 *          ...
 *      </View>
 *      ...
 * <Notepadqq>
 *
 *
 * All currently available attributes for <Tab>:
 * -> string filePath - path to the file if it exists
 * -> string cacheFilePath - path to the cache file if it exists
 * -> int scrollX - horizontal scroll position
 * -> int scrollY - vertical scroll position
 * -> string language - the display language of the document.
 * -> long int lastModified - optional, last modification date (in msecs since epoch) of the file point to in filePath
 * -> int active - optional, value is "1" if this tab is the open one in the tabview, otherwise "0".
 * -> string cacheCodec, int cacheBom - optional, encoding of the cache file: UTF-8, or UTF-16 with a byte order mark.
 *    Sessions of older versions lack them; their cache files are in the encoding of the document.
 * -> string codec, int bom - optional, with cacheCodec: the document's own encoding, given back to it on restore.
 * -> string title - optional, the tab title of a document without a file, such as "new 3"; kept on restore.
 * -> string bookmarks - optional, the bookmarked lines, 0-based and separated by commas, such as "3,17".
 * -> int spellCheck, string spellLanguage - optional: "1" if the tab was spell checked, and the dictionary, such as
 *    "de_DE". Sessions of older versions lack them; their tabs get the default of new documents.
 *
 * */

// Some shorthand names
constexpr int ALL_MAXIMUM_PRIORITY = DocEngine::DocumentLoader::ALL_MAXIMUM_PRIORITY;
constexpr int ALL_MINIMUM_PRIORITY = DocEngine::DocumentLoader::ALL_MINIMUM_PRIORITY;

struct TabData {
    QString filePath;
    QString cacheFilePath;
    int cursorX = 0;
    int cursorY = 0;
    int scrollX = 0;
    int scrollY = 0;
    bool active = false;
    QString language;
    qint64 lastModified = 0;
    bool customIndent = false;
    bool useTabs = false;
    int tabSize = 0;
    QString cacheCodec;
    bool cacheBom = false;
    QString codec;
    bool bom = false;
    QString title;
    QList<int> bookmarks;
    std::optional<bool> spellCheck; ///< Empty for sessions of older versions.
    QString spellLanguage;
};

namespace {

/** The bookmarks attribute of a <Tab>, such as "3,17"; entries that are not numbers are left out. */
QList<int> parseBookmarks(QStringView attribute)
{
    QList<int> lines;
    const QList<QStringView> parts = attribute.split(QLatin1Char(','), Qt::SkipEmptyParts);
    for (const QStringView part : parts) {
        bool isNumber = false;
        const int line = part.toInt(&isNumber);
        if (isNumber)
            lines.append(line);
    }
    return lines;
}

/** The bookmarks attribute of a <Tab>; see parseBookmarks(). */
QString formatBookmarks(const QList<int>& lines)
{
    QStringList parts;
    for (const int line : lines)
        parts.append(QString::number(line));
    return parts.join(QLatin1Char(','));
}

} // namespace

struct ViewData {
    std::vector<TabData> tabs;
};

/**
 * @brief Provides a convenience class to read session .xml files.
 */
class SessionReader {
public:
    SessionReader(QFile& input)
        : m_reader(&input)
    {
    }

    /**
     * @brief Completely read the session data
     * @param outSuccess pass a pointer to bool here to be informed about whether
     *        the reading process has encountered any errors.
     * @return The data read from the session file.
     */
    std::vector<ViewData> readData(bool* outSuccess = nullptr);

    QString getError();

private:
    /**
     * @brief Helper functions to read specific parts of the xml structure
     */
    std::vector<ViewData> readViewData();
    std::vector<TabData> readTabData();

    QXmlStreamReader m_reader;
};

/**
 * @brief Provides a convenience class to write session .xml files.
 *
 * Call finish() after the last addViewData() to close the document; its result tells whether
 * everything was written.
 */
class SessionWriter {
public:
    SessionWriter(QIODevice& destination);

    /**
     * @brief Closes the document.
     * @return false if any part of the session could not be written to the device.
     */
    bool finish();

    /**
     * @brief Write ViewData to the session file. ViewData is the representation of a
     *        TabWidget and its tabs.
     *
     * @param The ViewData to be written.
     */
    void addViewData(const ViewData& vd);

private:
    /**
     * @brief Helper function to write specific parts of the xml structure
     */
    void addTabData(const TabData& td);

    QXmlStreamWriter m_writer;
};

std::vector<ViewData> SessionReader::readData(bool* outSuccess)
{
    std::vector<ViewData> result;

    if (m_reader.readNextStartElement()) {
        if (m_reader.name() == QLatin1StringView("Notepadqq")) {
            result = readViewData();
        } else
            m_reader.raiseError(QObject::tr("Error reading session file"));
    };

    if (outSuccess != nullptr)
        *outSuccess = !m_reader.error();

    return result;
}

QString SessionReader::getError()
{ return m_reader.errorString(); }

std::vector<ViewData> SessionReader::readViewData()
{
    std::vector<ViewData> result;

    while (m_reader.readNextStartElement()) {
        if (m_reader.name() == QLatin1StringView("View")) {
            ViewData vd;
            vd.tabs = readTabData();
            result.push_back(vd);
        } else
            m_reader.skipCurrentElement();
    }

    return result;
}

std::vector<TabData> SessionReader::readTabData()
{
    std::vector<TabData> result;

    while (m_reader.readNextStartElement()) {
        if (m_reader.name() == QLatin1StringView("Tab")) {
            const QXmlStreamAttributes& attrs = m_reader.attributes();

            TabData td;
            td.filePath = attrs.value("filePath").toString();
            td.cacheFilePath = attrs.value("cacheFilePath").toString();
            td.cursorX = attrs.value("cursorX").toInt();
            td.cursorY = attrs.value("cursorY").toInt();
            td.scrollX = attrs.value("scrollX").toInt();
            td.scrollY = attrs.value("scrollY").toInt();
            td.language = attrs.value("language").toString();
            td.lastModified = attrs.value("lastModified").toLongLong();
            td.active = attrs.value("active").toInt() != 0;
            td.customIndent = attrs.value("customIndent").toInt() != 0;
            td.useTabs = attrs.value("useTabs").toInt() != 0;
            td.tabSize = attrs.value("tabSize").toInt();
            td.cacheCodec = attrs.value("cacheCodec").toString();
            td.cacheBom = attrs.value("cacheBom").toInt() != 0;
            td.codec = attrs.value("codec").toString();
            td.bom = attrs.value("bom").toInt() != 0;
            td.title = attrs.value("title").toString();
            td.bookmarks = parseBookmarks(attrs.value("bookmarks"));
            if (attrs.hasAttribute("spellCheck"))
                td.spellCheck = attrs.value("spellCheck").toInt() != 0;
            td.spellLanguage = attrs.value("spellLanguage").toString();

            result.push_back(td);

            m_reader.readElementText();
        } else
            m_reader.skipCurrentElement();
    }

    return result;
}

SessionWriter::SessionWriter(QIODevice& destination)
    : m_writer(&destination)
{
    m_writer.setAutoFormatting(true);

    m_writer.writeStartDocument();
    m_writer.writeStartElement("Notepadqq");
}

bool SessionWriter::finish()
{
    m_writer.writeEndElement();
    m_writer.writeEndDocument();
    return !m_writer.hasError();
}

void SessionWriter::addViewData(const ViewData& vd)
{
    if (vd.tabs.empty())
        return;

    m_writer.writeStartElement("View");

    for (auto&& tab : vd.tabs)
        addTabData(tab);

    m_writer.writeEndElement();
}

void SessionWriter::addTabData(const TabData& td)
{
    m_writer.writeStartElement("Tab");

    QXmlStreamAttributes attrs;
    attrs.push_back(QXmlStreamAttribute("filePath", td.filePath));
    attrs.push_back(QXmlStreamAttribute("cacheFilePath", td.cacheFilePath));
    attrs.push_back(QXmlStreamAttribute("cursorX", QString::number(td.cursorX)));
    attrs.push_back(QXmlStreamAttribute("cursorY", QString::number(td.cursorY)));
    attrs.push_back(QXmlStreamAttribute("scrollX", QString::number(td.scrollX)));
    attrs.push_back(QXmlStreamAttribute("scrollY", QString::number(td.scrollY)));

    // A few attributes aren't often used, so we'll only write them into the file if they're
    // set to a non-default value as to not clutter up the xml file.
    if (!td.language.isEmpty())
        attrs.push_back(QXmlStreamAttribute("language", td.language));

    if (td.lastModified != 0)
        attrs.push_back(QXmlStreamAttribute("lastModified", QString::number(td.lastModified)));

    if (td.active)
        attrs.push_back(QXmlStreamAttribute("active", "1"));

    if (td.customIndent) {
        attrs.push_back(QXmlStreamAttribute("customIndent", "1"));
        attrs.push_back(QXmlStreamAttribute("useTabs", td.useTabs ? "1" : "0"));
        attrs.push_back(QXmlStreamAttribute("tabSize", QString::number(td.tabSize)));
    }

    if (!td.title.isEmpty())
        attrs.push_back(QXmlStreamAttribute("title", td.title));

    if (!td.bookmarks.isEmpty())
        attrs.push_back(QXmlStreamAttribute("bookmarks", formatBookmarks(td.bookmarks)));

    if (td.spellCheck.has_value())
        attrs.push_back(QXmlStreamAttribute("spellCheck", *td.spellCheck ? "1" : "0"));
    if (!td.spellLanguage.isEmpty())
        attrs.push_back(QXmlStreamAttribute("spellLanguage", td.spellLanguage));

    if (!td.cacheCodec.isEmpty()) {
        attrs.push_back(QXmlStreamAttribute("cacheCodec", td.cacheCodec));
        attrs.push_back(QXmlStreamAttribute("cacheBom", td.cacheBom ? "1" : "0"));
        attrs.push_back(QXmlStreamAttribute("codec", td.codec));
        attrs.push_back(QXmlStreamAttribute("bom", td.bom ? "1" : "0"));
    }

    m_writer.writeAttributes(attrs);

    m_writer.writeEndElement();
}

namespace {

/**
 * @brief Creates a new, uniquely named directory inside the cache directory for the files of one save.
 *
 * Writing into a fresh directory keeps the files of the previous session untouched until the new session
 * file has been committed, so a failed or interrupted save never leaves a session that points to deleted
 * cache files.
 *
 * @param cacheDirPath Cache directory; created if it does not exist.
 * @return Absolute path of the new directory, or an empty string if it could not be created.
 */
QString createCacheGeneration(const QString& cacheDirPath)
{
    if (!QDir().mkpath(cacheDirPath))
        return QString();

    QTemporaryDir generation(QDir(cacheDirPath).absoluteFilePath(QStringLiteral("session-XXXXXX")));
    if (!generation.isValid())
        return QString();

    generation.setAutoRemove(false);
    return generation.path();
}

/**
 * @brief Deletes everything inside the cache directory that the committed session no longer uses.
 *
 * @param cacheDirPath Cache directory to clean up.
 * @param keptGeneration Directory holding the cache files of the committed session.
 * @param sessionPath Session file; kept when it lives inside the cache directory, as backups do.
 */
void removeStaleCacheEntries(const QString& cacheDirPath, const QString& keptGeneration, const QString& sessionPath)
{
    const QString keptGenerationPath = QFileInfo(keptGeneration).absoluteFilePath();
    const QString sessionFilePath = QFileInfo(sessionPath).absoluteFilePath();
    const QFileInfoList entries =
        QDir(cacheDirPath).entryInfoList(QDir::AllEntries | QDir::Hidden | QDir::System | QDir::NoDotAndDotDot);

    for (const QFileInfo& entry : entries) {
        const QString entryPath = entry.absoluteFilePath();
        if (entryPath == keptGenerationPath || entryPath == sessionFilePath)
            continue;

        if (entry.isDir() && !entry.isSymLink())
            QDir(entryPath).removeRecursively();
        else
            QFile::remove(entryPath);
    }
}

/**
 * @brief Writes the session file atomically: the previous file stays in place until the new one is complete.
 *
 * @param sessionPath Session file to replace.
 * @param viewData Views and tabs to store.
 * @return false if the file could not be written completely; the previous file is then unchanged.
 */
bool writeSessionFile(const QString& sessionPath, const std::vector<ViewData>& viewData)
{
    QSaveFile file(sessionPath);
    if (!file.open(QIODevice::WriteOnly))
        return false;

    SessionWriter sessionWriter(file);

    for (const auto& view : viewData)
        sessionWriter.addViewData(view);

    return sessionWriter.finish() && file.commit();
}

/** State of one editor, taken from its editor page before a session is written. */
struct EditorSnapshot {
    QPointer<Editor> editor; ///< The editor the snapshot was taken from; null once it is closed.
    bool isClean = true;
    IndentationMode indentation;
    QPair<int, int> cursorPosition;
    QPair<int, int> scrollPosition;
    QList<int> bookmarks;
    DocEngine::DecodedText content; ///< Text with the document's line endings; only taken for unsaved documents.
};

/** Snapshots of the editors of one window, by editor. */
using EditorSnapshots = std::map<const Editor*, EditorSnapshot>;

/** Where a session goes: the session file, and the directory for unsaved documents (none if empty). */
struct SessionFiles {
    QString sessionPath;
    QString cacheDirPath;
};

/**
 * @brief Asks one editor page for everything a session needs, without waiting.
 * @param editor Editor to ask; may be closed while its page answers.
 * @param withContent Whether to take the text of an unsaved document, for the session cache.
 * @return Settles with the snapshot; rejected if the page does not answer in time or the editor is closed first.
 */
QtPromise::QPromise<EditorSnapshot> takeSnapshot(Editor* editor, bool withContent)
{
    QPointer<Editor> guarded = editor;
    auto snapshot = std::make_shared<EditorSnapshot>();
    snapshot->editor = editor;
    snapshot->content.codec = editor->codec();
    snapshot->content.bom = editor->bom();
    const QString lineEnding = editor->endOfLineSequence();
    // The large file viewer's text is the file itself; its empty editor page must never go into the cache.
    const bool isLargeFileViewer = editor->isLargeFileViewer();

    return editor->isCleanP()
        .then([guarded, snapshot, isLargeFileViewer](bool isClean) {
            snapshot->isClean = isClean || isLargeFileViewer;
            return guarded ? guarded->indentationModeP() : QtPromise::QPromise<IndentationMode>::reject(0);
        })
        .then([guarded, snapshot](const IndentationMode& indentation) {
            snapshot->indentation = indentation;
            return guarded ? guarded->cursorPositionP() : QtPromise::QPromise<QPair<int, int>>::reject(0);
        })
        .then([guarded, snapshot](const QPair<int, int>& cursorPosition) {
            snapshot->cursorPosition = cursorPosition;
            return guarded ? guarded->scrollPositionP() : QtPromise::QPromise<QPair<int, int>>::reject(0);
        })
        .then([guarded, snapshot](const QPair<int, int>& scrollPosition) {
            snapshot->scrollPosition = scrollPosition;
            return guarded ? guarded->bookmarksP() : QtPromise::QPromise<QList<int>>::reject(0);
        })
        .then([guarded, snapshot, withContent](const QList<int>& bookmarks) {
            snapshot->bookmarks = bookmarks;
            if (!withContent || snapshot->isClean)
                return QtPromise::QPromise<QString>::resolve(QString());
            return guarded ? guarded->valueP() : QtPromise::QPromise<QString>::reject(0);
        })
        .then([snapshot, lineEnding](QString text) {
            snapshot->content.text = text.replace("\n", lineEnding);
            return *snapshot;
        });
}

/**
 * @brief Takes snapshots of all editors of a window. The pages are asked all at once.
 * @param editorContainer Window whose editors to ask.
 * @param withContent Whether to take the text of unsaved documents.
 * @return Settles with the snapshots of the editors that still exist; a tab closed meanwhile drops out. Rejected if
 *         a page that still exists did not answer, because its unsaved text could not be kept then.
 */
QtPromise::QPromise<std::shared_ptr<EditorSnapshots>> takeSnapshots(
    TopEditorContainer* editorContainer, bool withContent)
{
    auto snapshots = std::make_shared<EditorSnapshots>();
    QVector<QtPromise::QPromise<void>> pending;

    editorContainer->forEachEditor([&](const int, const int, EditorTabWidget*, Editor* editor) {
        QPointer<Editor> guarded = editor;
        pending.append(takeSnapshot(editor, withContent)
                .then([snapshots, editor](const EditorSnapshot& snapshot) { (*snapshots)[editor] = snapshot; })
                .fail([guarded]() {
                    return guarded ? QtPromise::QPromise<void>::reject(0) : QtPromise::QPromise<void>::resolve();
                }));
        return true;
    });

    return QtPromise::all(pending).then([snapshots]() { return snapshots; });
}

/**
 * @brief Writes the session file and the cache of unsaved documents from snapshots taken beforehand.
 * @param editorContainer Window whose views and tabs are saved; tabs without a snapshot are left out.
 * @param snapshots State of the editors, from takeSnapshots().
 * @param files Session file and cache directory.
 * @return Whether the save has been successful.
 */
bool writeSession(TopEditorContainer* editorContainer, const EditorSnapshots& snapshots, const SessionFiles& files)
{
    const QString& sessionPath = files.sessionPath;
    const QString& cacheDirPath = files.cacheDirPath;
    const bool cacheModifiedFiles = !cacheDirPath.isEmpty();

    QString generationPath;
    QDir cacheDir;

    if (cacheModifiedFiles) {
        generationPath = createCacheGeneration(cacheDirPath);
        if (generationPath.isEmpty())
            return false;

        cacheDir = QDir(generationPath);
    }

    // Removes the files of this save after a failure; the previous session stays usable.
    const auto discardGeneration = [&generationPath] {
        if (!generationPath.isEmpty())
            QDir(generationPath).removeRecursively();
    };

    std::vector<ViewData> viewData;

    // Loop through all tabwidgets and their tabs
    const int tabWidgetsCount = editorContainer->count();
    for (int i = 0; i < tabWidgetsCount; i++) {
        EditorTabWidget* tabWidget = editorContainer->tabWidget(i);

        if (tabWidget == nullptr) {
            continue;
        }

        const int tabCount = tabWidget->count();

        viewData.push_back(ViewData());
        ViewData& currentViewData = viewData.back();

        for (int j = 0; j < tabCount; j++) {
            auto editor = tabWidget->editor(j);
            // A clone is a second view of a document whose original is saved.
            if (editor->isClone())
                continue;
            const auto snapshotEntry = snapshots.find(editor);
            // A tab opened while the editor pages answered is saved with the next session.
            if (snapshotEntry == snapshots.end() || snapshotEntry->second.editor != editor)
                continue;

            const EditorSnapshot& snapshot = snapshotEntry->second;
            bool isClean = snapshot.isClean;
            bool isOrphan = editor->filePath().isEmpty();
            IndentationMode indentInfo = snapshot.indentation;

            if (isOrphan && !cacheModifiedFiles)
                continue; // Don't save temporary files if we're not caching tabs

            TabData td;

            if (!isClean && cacheModifiedFiles) {
                // Tab is dirty, meaning it needs to be cached.
                QUrl cacheFilePath = PersistentCache::createValidCacheName(cacheDir, tabWidget->tabText(j));

                td.cacheFilePath = cacheFilePath.toLocalFile();

                // The cache is always Unicode, so that it keeps every character; the document keeps its encoding.
                DocEngine::DecodedText cached = snapshot.content;
                const DocEngine::UnicodeEncoding unicode = DocEngine::unicodeEncodingFor(cached.text);
                cached.codec = unicode.codec;
                cached.bom = unicode.bom;
                td.cacheCodec = QString::fromLatin1(unicode.codec->name());
                td.cacheBom = unicode.bom;
                td.codec = QString::fromLatin1(snapshot.content.codec->name());
                td.bom = snapshot.content.bom;

                if (!DocEngine::write(cacheFilePath, cached)) {
                    discardGeneration();
                    return false;
                }
            } else if (isOrphan) {
                // Since we didn't cache the file and it is an orphan, we won't save it in the session.
                continue;
            }
            // Else tab is an opened unmodified file, we don't have to do anything special.

            td.filePath = !isOrphan ? editor->filePath().toLocalFile() : "";
            if (isOrphan)
                td.title = tabWidget->tabText(j);

            // Finally save other misc information about the tab.
            const auto& cursorPos = snapshot.cursorPosition;
            const auto& scrollPos = snapshot.scrollPosition;
            td.cursorX = cursorPos.first;
            td.cursorY = cursorPos.second;
            td.scrollX = scrollPos.first;
            td.scrollY = scrollPos.second;
            td.bookmarks = snapshot.bookmarks;
            td.spellCheck = editor->isSpellCheckEnabled();
            td.spellLanguage = editor->spellCheckLanguage();
            td.active = tabWidget->currentEditor() == editor;
            td.language = editor->getLanguage()->id;

            // Cache the custom indentation state of the file
            if (editor->isUsingCustomIndentationMode()) {
                td.customIndent = true;
                td.useTabs = indentInfo.useTabs;
                td.tabSize = indentInfo.size;
            }
            // If we're caching and there's a file opened in the tab we want to inform the
            // user whether the file's contents have changed since Nqq was last opened.
            // For this we save and later compare the modification date.
            if (!isOrphan && cacheModifiedFiles) {
                // As a special case, if the file has *already* changed we set the modification
                // time to 1 so we always trigger the warning.
                if (editor->fileOnDiskChanged())
                    td.lastModified = 1;
                else
                    td.lastModified = QFileInfo(td.filePath).lastModified().toMSecsSinceEpoch();
            }

            currentViewData.tabs.push_back(td);

        } // end for
    } // end for

    // Write all information to a session file
    if (!writeSessionFile(sessionPath, viewData)) {
        discardGeneration();
        return false;
    }

    // Only now that the new session is committed may the files of the previous one go.
    if (cacheModifiedFiles)
        removeStaleCacheEntries(cacheDirPath, generationPath, sessionPath);

    return true;
}

} // namespace

namespace Sessions {

QtPromise::QPromise<bool> saveSession(
    DocEngine* docEngine, TopEditorContainer* editorContainer, QString sessionPath, QString cacheDirPath)
{
    if (editorContainer == nullptr)
        return QtPromise::QPromise<bool>::resolve(false);

    QPointer<DocEngine> guardedDocEngine = docEngine;
    QPointer<TopEditorContainer> guardedContainer = editorContainer;
    const SessionFiles files{sessionPath, cacheDirPath};

    return takeSnapshots(editorContainer, !cacheDirPath.isEmpty())
        .then([guardedDocEngine, guardedContainer, files](const std::shared_ptr<EditorSnapshots>& snapshots) {
            // The window may have been closed while its editor pages answered.
            if (!guardedDocEngine || !guardedContainer)
                return false;
            return writeSession(guardedContainer, *snapshots, files);
        })
        .fail([]() { return false; });
}

LoadResult loadSession(DocEngine* docEngine, TopEditorContainer* editorContainer, QString sessionPath)
{
    QFile file(sessionPath);
    if (!file.exists())
        return LoadResult::Missing;
    if (!file.open(QIODevice::ReadOnly))
        return LoadResult::Unreadable;

    SessionReader reader(file);

    bool success = false;
    const auto& views = reader.readData(&success);

    if (!success)
        return LoadResult::Unreadable;
    if (views.empty())
        return LoadResult::Missing;

    int viewCounter = 0;
    for (const auto& view : views) {
        // Each new view must be created if it does not yet exist.
        EditorTabWidget* tabW = editorContainer->tabWidget(viewCounter);
        Editor* activeEditor = nullptr;

        if (!tabW)
            tabW = editorContainer->addTabWidget();

        viewCounter++;

        for (const TabData& tab : view.tabs) {
            const QFileInfo fileInfo(tab.filePath);
            const bool fileExists = fileInfo.exists();
            const bool cacheFileExists = QFileInfo(tab.cacheFilePath).exists();

            const QUrl fileUrl = QUrl::fromLocalFile(tab.filePath);
            const QUrl cacheFileUrl = QUrl::fromLocalFile(tab.cacheFilePath);

            // This is the file to load the document from
            const QUrl& loadUrl = cacheFileExists ? cacheFileUrl : fileUrl;

            if (!fileExists && !cacheFileExists)
                continue;

            auto loader =
                docEngine->getDocumentLoader()
                    .setUrl(loadUrl)
                    .setTabWidget(tabW)
                    .setRememberLastDir(false)
                    .setFileSizeWarning(DocEngine::FileSizeActionYesToAll)
                    .setPriorityIdx(tab.active ? ALL_MAXIMUM_PRIORITY : ALL_MINIMUM_PRIORITY)
                    .setPageLoad(tab.active ? Editor::PageLoad::Immediately : Editor::PageLoad::OnFirstShow)
                    .setManualEditorInitialization([=](Editor* editor, const QUrl& /*url*/) {
                        int idx = tabW->indexOf(editor);

                        editor->setCursorPosition(tab.cursorX, tab.cursorY);
                        editor->setScrollPosition(tab.scrollX, tab.scrollY);
                        if (!tab.bookmarks.isEmpty())
                            editor->setBookmarks(tab.bookmarks);
                        if (tab.spellCheck.has_value())
                            editor->setSpellCheck(*tab.spellCheck,
                                tab.spellLanguage.isEmpty() ? editor->spellCheckLanguage() : tab.spellLanguage);

                        if (tab.customIndent) {
                            editor->setCustomIndentationMode(tab.useTabs, tab.tabSize);
                        }

                        // DocEngine sets the editor's fileName to loadUrl since this is where the file
                        // was loaded from. Since loadUrl could point to a cached file we reset it here.
                        if (cacheFileExists) {
                            editor->markDirty();
                            editor->setLanguageFromFilePath();
                            QTextCodec* documentCodec = QTextCodec::codecForName(tab.codec.toLatin1());
                            if (!tab.cacheCodec.isEmpty() && documentCodec != nullptr) {
                                editor->setCodec(documentCodec);
                                editor->setBom(tab.bom);
                            }
                        }

                        // Set the correct dirty/clean icon immediately based on what we already know,
                        // without waiting for JS round-trips through QWebChannel.
                        tabW->setSavedIcon(idx, !cacheFileExists);

                        if (tab.filePath.isEmpty()) {
                            QString tabText = tabW->tabText(idx);
                            editor->setFilePath(QUrl());
                            tabW->setTabText(idx, tabText);
                        } else {
                            editor->setFilePath(fileUrl);
                            if (fileExists)
                                docEngine->monitorDocument(editor);
                        }

                        // If we're loading an existing file from cache we want to inform the user whether
                        // the file has changed since Nqq was last closed. For this we can compare the
                        // file's last modification date.
                        if (fileExists && cacheFileExists && tab.lastModified != 0) {
                            auto lastModified = fileInfo.lastModified().toMSecsSinceEpoch();

                            if (lastModified > tab.lastModified) {
                                editor->setFileOnDiskChanged(true);
                            }
                        }

                        // If the orig. file does not exist but *should* exist, we inform the user of its
                        // removal.
                        if (!fileExists && !fileUrl.isEmpty()) {
                            editor->setFileOnDiskChanged(true);
                            emit docEngine->fileOnDiskChanged(tabW, idx, true);
                        }

                        if (!tab.language.isEmpty())
                            editor->setLanguage(tab.language);

                        // loadDocuments() explicitly calls setFocus() so we'll have to undo that.
                        editor->clearFocus();

                        if (tab.active) {
                            // We need to trigger a final call to MainWindow::refreshEditorUiInfo to display
                            // the correct info on start-up. The easiest way is to emit a cleanChanged()
                            // event. We already know the state from cacheFileExists — no need for a JS
                            // round-trip.
                            emit editor->cleanChanged(!cacheFileExists);
                        }
                    });

            QTextCodec* cacheCodec = QTextCodec::codecForName(tab.cacheCodec.toLatin1());
            if (cacheFileExists && cacheCodec != nullptr) {
                loader.setTextCodec(cacheCodec).setBOM(tab.cacheBom);
            } else if (tab.filePath.isEmpty()) {
                loader.setTextCodec(QTextCodec::codecForName("UTF-8")).setBOM(false);
            }

            auto loadedDocs = loader.executeInBackground();

            if (loadedDocs.length() == 0) {
                // For some reason it hasn't been loaded
                continue;
            }

            // We need to set the correct title as soon as possible, otherwise
            // the UI will jump around changing the width of the tabs while they
            // are loading.
            auto loadingEditor = loadedDocs.first().first;
            // Reserve the real document URL before the asynchronous load finishes so a
            // command-line request can reuse this loading tab instead of opening a duplicate.
            if (!tab.filePath.isEmpty()) {
                loadingEditor->setFilePath(fileUrl);
            }
            QString tabText;
            if (tab.filePath.isEmpty()) {
                tabText = tab.title.isEmpty() ? docEngine->getNewDocumentName() : tab.title;
            } else {
                tabText = tabW->generateTabTitleForUrl(QUrl(tab.filePath));
            }
            tabW->setTabText(loadingEditor, tabText);

            if (tab.active) {
                activeEditor = loadingEditor;
            }

        } // end for

        // In case a new tabwidget was created but no tabs were actually added to it,
        // we'll attempt to re-use the widget for the next view.
        if (tabW->count() == 0) {
            viewCounter--;
        } else { // Otherwise we finish by making the right tab the currently open one.
            const int activeIndex = tabW->indexOf(activeEditor);
            tabW->setCurrentIndex(activeIndex >= 0 ? activeIndex : 0);
        }

    } // end for

    // Stop if we haven't added any views at all, otherwise we have to clean up after ourselves.
    if (viewCounter <= 0)
        return LoadResult::Loaded;

    // Give focus to the first tab widget
    EditorTabWidget* firstTabW = editorContainer->tabWidget(0);
    auto currEd = firstTabW->currentEditor();
    currEd->setFocus();

    // If the last tabwidget still has no tabs in it at this point, we'll have to delete it.
    EditorTabWidget* lastTabW = editorContainer->tabWidget(editorContainer->count() - 1);
    lastTabW->deleteIfEmpty();
    return LoadResult::Loaded;
}

QString setAsideSession(const QString& sessionPath, const QString& cacheDirPath)
{
    const bool hasSession = QFileInfo::exists(sessionPath);
    const bool hasCache = QFileInfo(cacheDirPath).isDir();
    if (!hasSession && !hasCache)
        return QString();

    const QString stamp = QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd-HHmmss"));
    const QString keptPath = QFileInfo(sessionPath).dir().filePath(QStringLiteral("unreadableSession-") + stamp);
    if (!QDir().mkpath(keptPath))
        return QString();

    const QDir kept(keptPath);
    if (hasSession && !QFile::rename(sessionPath, kept.filePath(QFileInfo(sessionPath).fileName())))
        return QString();
    if (hasCache && !QDir().rename(cacheDirPath, kept.filePath(QFileInfo(cacheDirPath).fileName())))
        return QString();
    return keptPath;
}

} // namespace Sessions
