#include "include/EditorNS/editorpage.h"

#include <QDebug>

namespace EditorNS {

namespace {

/**
 * The parts of an address that identify a page; query and fragment only parameterise it. Path segments are
 * normalised: the editor page's address can contain "..", which Chromium resolves before it navigates.
 */
constexpr QUrl::FormattingOptions kPageOnly = QUrl::RemoveQuery | QUrl::RemoveFragment | QUrl::NormalizePathSegments;

} // namespace

EditorPage::EditorPage(const QUrl& editorUrl, QObject* parent)
    : QWebEnginePage(parent)
    , m_editorUrl(editorUrl.adjusted(kPageOnly))
{
}

bool EditorPage::acceptNavigationRequest(const QUrl& url, NavigationType, bool)
{
    if (url.adjusted(kPageOnly) == m_editorUrl)
        return true;

    qWarning() << "Blocked a navigation away from the editor page to" << url.toDisplayString();
    return false;
}

} // namespace EditorNS
