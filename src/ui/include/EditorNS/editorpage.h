#ifndef EDITORPAGE_H
#define EDITORPAGE_H

#include <QUrl>
#include <QWebEnginePage>

namespace EditorNS {

/**
 * @brief Web page of an editor, which stays on the editor page.
 *
 * The page shows the content of the opened file, and some of it is rendered as HTML, such as LaTeX math in
 * comments. A link in that content must not replace the editor with another page: the new page would still be
 * connected to Notepadqq through the web channel, and could read and answer its requests. Navigations are
 * therefore only allowed to the editor page itself, which covers loading and reloading it.
 */
class EditorPage : public QWebEnginePage {
    Q_OBJECT
public:
    /**
     * @param editorUrl Address of the editor page. Navigations to it are allowed with any query and fragment, and with
     *                  "." and ".." in its path resolved.
     * @param parent Owner of the page, usually the web view that shows it.
     */
    EditorPage(const QUrl& editorUrl, QObject* parent);

    /**
     * @brief Allows a navigation only if it leads to the editor page; logs every other one.
     * @param url Address the page would navigate to.
     * @return true for the editor page, false for any other address.
     */
    bool acceptNavigationRequest(const QUrl& url, NavigationType, bool) override;

private:
    /** Address of the editor page without query and fragment. */
    QUrl m_editorUrl;
};

} // namespace EditorNS

#endif // EDITORPAGE_H
