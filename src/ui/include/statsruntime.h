#ifndef STATSRUNTIME_H
#define STATSRUNTIME_H

#include <QJsonObject>
#include <QString>

#include <chrono>
#include <functional>

class QObject;
class QNetworkAccessManager;
class QNetworkReply;
class QNetworkRequest;
class QUrl;

namespace StatsRuntime {

/** What a weekly statistics report contains. Nothing in it may identify the user. */
struct Report {
    QString version;            ///< Notepadqq version.
    QString qtVersion;          ///< Qt version, with " (Snap)" for the snap.
    QString os;                 ///< QSysInfo::productType().
    QString osVersion;          ///< QSysInfo::productVersion().
    qsizetype extensionCount{}; ///< Number of loaded extensions; their names are not sent.
};

/**
 * @brief Builds the JSON body of a statistics report.
 * @param report Values to send.
 * @return Object with version, qt_version, os, os_version and extension_count. Extension names are left out on
 *         purpose: the name of a private extension can be unique to its user.
 */
QJsonObject reportBody(const Report& report);

/**
 * @brief Builds the request that posts a report to the statistics endpoint.
 * @param endpoint URL of the statistics endpoint.
 * @return Request with the content type application/json, the media type of the JSON body (RFC 8259).
 */
QNetworkRequest reportRequest(const QUrl& endpoint);

/**
 * @brief Return whether the weekly statistics interval has elapsed.
 */
bool isTransmissionDue(qint64 lastSeconds, qint64 nowSeconds);

/**
 * @brief Create the startup and periodic timers that drive the statistics check.
 */
void startTimers(QObject* owner,
    std::function<void()> check,
    std::chrono::milliseconds startupDelay,
    std::chrono::milliseconds periodicInterval);

/**
 * @brief Post telemetry with a bounded reply lifetime.
 */
QNetworkReply* post(const QNetworkRequest& request,
    const QByteArray& body,
    std::chrono::milliseconds timeout = std::chrono::seconds(10));

/**
 * @brief Post telemetry through a caller-supplied manager, primarily for tests.
 */
QNetworkReply* post(QNetworkAccessManager* manager,
    const QNetworkRequest& request,
    const QByteArray& body,
    std::chrono::milliseconds timeout);

} // namespace StatsRuntime

#endif // STATSRUNTIME_H
