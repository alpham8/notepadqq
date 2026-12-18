#include "include/EditorNS/asyncrequesttracker.h"

#include <QTimer>

#include <algorithm>
#include <limits>
#include <utility>

namespace EditorNS {

AsyncRequestTracker::AsyncRequestTracker(QObject* parent, std::chrono::milliseconds timeout)
    : AsyncRequestTracker(parent, timeout, timeout)
{
}

AsyncRequestTracker::AsyncRequestTracker(
    QObject* parent, std::chrono::milliseconds timeout, std::chrono::milliseconds readyTimeout)
    : QObject(parent)
    , m_timeout(timeout)
    , m_readyTimeout(readyTimeout)
{
}

AsyncRequestTracker::~AsyncRequestTracker()
{ rejectAll(); }

void AsyncRequestTracker::trackPromise(unsigned int id,
    QString message,
    QtPromise::QPromiseResolve<QVariant> resolve,
    QtPromise::QPromiseReject<QVariant> reject)
{
    PendingRequest request;
    request.message = std::move(message);
    request.resolve = std::move(resolve);
    request.reject = std::move(reject);
    startTimer(id, std::move(request));
}

bool AsyncRequestTracker::resolve(unsigned int id, const QVariant& data)
{
    if (!m_pendingRequests.contains(id))
        return false;

    PendingRequest request = take(id);
    restartRepliesAfter(id);
    if (request.resolve)
        (*request.resolve)(data);
    return true;
}

qsizetype AsyncRequestTracker::pendingCount() const
{ return m_pendingRequests.size(); }

void AsyncRequestTracker::rejectAll()
{
    QHash<unsigned int, PendingRequest> requests;
    requests.swap(m_pendingRequests);

    // QHash iterates in an order that changes with every process (its hash seed is random); reject in sent order.
    QList<unsigned int> ids = requests.keys();
    std::sort(ids.begin(), ids.end());
    for (const unsigned int id : ids) {
        PendingRequest& request = requests[id];
        if (request.timer) {
            request.timer->stop();
            delete request.timer;
        }

        if (request.reject)
            (*request.reject)(timeoutError(request.message));
    }
}

void AsyncRequestTracker::reject(unsigned int id)
{
    if (!m_pendingRequests.contains(id))
        return;

    PendingRequest request = take(id);
    if (request.reject)
        (*request.reject)(timeoutError(request.message));
}

AsyncRequestTracker::PendingRequest AsyncRequestTracker::take(unsigned int id)
{
    PendingRequest request = m_pendingRequests.take(id);
    if (request.timer) {
        request.timer->stop();
        delete request.timer;
        request.timer = nullptr;
    }
    return request;
}

void AsyncRequestTracker::startTimer(unsigned int id, PendingRequest request)
{
    Q_ASSERT(!m_pendingRequests.contains(id));

    auto* timer = new QTimer(this);
    timer->setSingleShot(true);
    request.timer = timer;
    m_pendingRequests.insert(id, std::move(request));

    connect(timer, &QTimer::timeout, this, [this, id] { reject(id); });
    timer->start(timerInterval(m_timeout));
}

void AsyncRequestTracker::waitForReady(unsigned int id)
{
    const auto it = m_pendingRequests.find(id);
    if (it != m_pendingRequests.end())
        it->isWaitingForReady = true;
    restartTimer(id, m_readyTimeout);
}

void AsyncRequestTracker::startReplyTimeout(unsigned int id)
{
    const auto it = m_pendingRequests.find(id);
    if (it != m_pendingRequests.end())
        it->isWaitingForReady = false;
    restartTimer(id, m_timeout);
}

void AsyncRequestTracker::restartRepliesAfter(unsigned int id)
{
    for (auto it = m_pendingRequests.cbegin(); it != m_pendingRequests.cend(); ++it) {
        if (it.key() > id && !it->isWaitingForReady)
            it->timer->start(timerInterval(m_timeout));
    }
}

void AsyncRequestTracker::restartTimer(unsigned int id, std::chrono::milliseconds duration)
{
    const auto it = m_pendingRequests.find(id);
    if (it == m_pendingRequests.end() || it->timer == nullptr)
        return;

    it->timer->start(timerInterval(duration));
}

int AsyncRequestTracker::timerInterval(std::chrono::milliseconds duration)
{
    return static_cast<int>(
        std::min<std::chrono::milliseconds::rep>(duration.count(), std::numeric_limits<int>::max()));
}

std::runtime_error AsyncRequestTracker::timeoutError(const QString& message)
{ return std::runtime_error(QStringLiteral("Timed out waiting for editor reply to %1").arg(message).toStdString()); }

bool AsyncRequestTracker::isPending(unsigned int id) const
{ return m_pendingRequests.contains(id); }

} // namespace EditorNS
