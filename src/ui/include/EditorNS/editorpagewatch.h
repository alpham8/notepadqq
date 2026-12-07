#ifndef EDITORPAGEWATCH_H
#define EDITORPAGEWATCH_H

#include <QObject>
#include <QTimer>

#include <chrono>

namespace EditorNS {

/**
 * Watches the web page of an editor from the start of loading until it reports that it is ready (J_EVT_READY).
 *
 * The C++ side holds back every request until then, so a page that never gets there leaves an empty tab that does
 * not react. The watch reports such a page once, either because the page could not be loaded at all or because it was
 * not ready in time, and reports when it becomes ready after all. It knows nothing about the page itself: the editor
 * feeds it the page's events.
 */
class EditorPageWatch : public QObject {
    Q_OBJECT

public:
    /** Why a page counts as failed. */
    enum class Failure {
        LoadFailed,     ///< The page could not be loaded, e.g. a missing file.
        NotReadyInTime, ///< The page loaded but did not report that it is ready, e.g. after a script error.
    };
    Q_ENUM(Failure)

    /**
     * @param readyTimeout How long a page may take from the start of loading until it is ready. Loading normally
     *                     takes well under a second, but a busy system can take far longer.
     * @param parent QObject parent.
     */
    EditorPageWatch(std::chrono::milliseconds readyTimeout, QObject* parent);

    /** A page started loading, the first one or a reload: it has the ready timeout from now on. */
    void pageLoading();

    /**
     * @brief The page finished loading its HTML.
     * @param ok false if the page could not be loaded; that is a failure right away.
     */
    void pageLoaded(bool ok);

    /** The page reported that it is ready. Ends a reported failure. */
    void pageReady();

    /** Whether a failure has been reported and the page has not become ready since. */
    bool hasFailed() const;

signals:
    /** The page failed; emitted once until the page becomes ready. */
    void failed(EditorNS::EditorPageWatch::Failure failure);

    /** The page became ready after a failure was reported. */
    void recovered();

private:
    /** Reports a failure unless one has been reported already. */
    void fail(Failure failure);

    QTimer m_readyTimer;
    bool m_failed = false;
};

} // namespace EditorNS

#endif // EDITORPAGEWATCH_H
