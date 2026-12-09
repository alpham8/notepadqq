#ifndef SESSIONS_H
#define SESSIONS_H

#include <QString>
#include <QtPromise>

class DocEngine;
class TopEditorContainer;

namespace Sessions {

/** What loadSession() found. */
enum class LoadResult {
    Loaded,    ///< The session was read; its tabs are loading.
    Missing,   ///< There is no session file, or it holds no tabs.
    Unreadable ///< The session file exists but cannot be opened or parsed; nothing was loaded.
};

/**
 * @brief Saves a session as an XML file. Every editor page is asked for its state first, without waiting; the files
 *        are written once all pages have answered.
 * @param docEngine The DocEngine that will be used to save all tabs to disk.
 * @param editorContainer The TopEditorContainer whose views and tabs will be saved.
 * @param sessionPath Path to where the XML file should be created.
 * @param cacheDirPath Path to the directory where modified files will be written to. If
 *        left empty, no files will be cached. Each save writes into a new subdirectory; all
 *        other files inside the cache directory, except the session file itself, are deleted
 *        only after the new session file has been written completely.
 * @return Settles with whether the save has been successful; never rejected. On failure the previously saved
 *         session and its cache files are left untouched. Tabs closed while the pages answer are left out. If a
 *         page does not answer, the save fails, because its unsaved text could not be kept.
 */
QtPromise::QPromise<bool> saveSession(
    DocEngine* docEngine, TopEditorContainer* editorContainer, QString sessionPath, QString cacheDirPath = QString());

/**
 * @brief Loads a session XML file and restores all its tabs in the specified window.
 * @param docEngine The DocEngine used to load all files.
 * @param editorContainer The TopEditorContainer which will receive all newly created Tabs.
 * @param sessionPath Path to where the XML file is located.
 * @return Whether the session was loaded. An unreadable session must not be saved over without setting it aside
 *         first (setAsideSession()): saving deletes every cache file the new session does not use.
 */
LoadResult loadSession(DocEngine* docEngine, TopEditorContainer* editorContainer, QString sessionPath);

/**
 * @brief Moves a session file and its cache directory into a new directory next to the session file, so that the
 *        next save does not delete the cached text of its unsaved tabs.
 * @param sessionPath Session file; moved if it exists.
 * @param cacheDirPath Cache directory of the session; moved if it exists.
 * @return Path of the new directory, or an empty string if there was nothing to move or moving failed.
 */
QString setAsideSession(const QString& sessionPath, const QString& cacheDirPath);

} // namespace Sessions

#endif // SESSIONS_H
