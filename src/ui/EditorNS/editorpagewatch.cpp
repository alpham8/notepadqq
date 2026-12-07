#include "include/EditorNS/editorpagewatch.h"

namespace EditorNS {

EditorPageWatch::EditorPageWatch(std::chrono::milliseconds readyTimeout, QObject* parent)
    : QObject(parent)
{
    m_readyTimer.setSingleShot(true);
    m_readyTimer.setInterval(readyTimeout);
    connect(&m_readyTimer, &QTimer::timeout, this, [this] { fail(Failure::NotReadyInTime); });
}

void EditorPageWatch::pageLoading()
{ m_readyTimer.start(); }

void EditorPageWatch::pageLoaded(bool ok)
{
    if (!ok)
        fail(Failure::LoadFailed);
}

void EditorPageWatch::pageReady()
{
    m_readyTimer.stop();
    if (!m_failed)
        return;

    m_failed = false;
    emit recovered();
}

bool EditorPageWatch::hasFailed() const
{ return m_failed; }

void EditorPageWatch::fail(Failure failure)
{
    m_readyTimer.stop();
    if (m_failed)
        return;

    m_failed = true;
    emit failed(failure);
}

} // namespace EditorNS
