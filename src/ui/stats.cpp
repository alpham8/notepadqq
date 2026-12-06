#include "include/stats.h"

#include "include/Extensions/extensionsloader.h"
#include "include/notepadqq.h"
#include "include/statsruntime.h"

#include <QJsonDocument>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPushButton>
#include <QSysInfo>
#include <QTimer>
#include <QUrl>

bool Stats::m_longTimerRunning = false;
bool Stats::m_isFirstNotepadqqRun = false;

#define DIALOG_NEVER_SHOWN 0
#define DIALOG_ALREADY_SHOWN 1
#define DIALOG_FIRST_TIME_IGNORED 2

void Stats::init()
{
    NqqSettings& settings = NqqSettings::getInstance();

    Stats::askUserPermission();

    // Check whether the user wants us to collect stats. If not, return.
    if (!settings.General.getCollectStatistics()) {
        return;
    }

    // Start the startup and periodic checks with QObject ownership so Qt cleans them up automatically.
    if (!m_longTimerRunning) {
        StatsRuntime::startTimers(qApp, [] { Stats::check(); }, std::chrono::seconds(10), std::chrono::hours(12));
        m_longTimerRunning = true;
    }
}

void Stats::check()
{
    // Check whether the user wants us to collect stats. If not, return.
    NqqSettings& settings = NqqSettings::getInstance();
    if (!settings.General.getCollectStatistics()) {
        return;
    }

    // Check if it is time to send the stats (i.e. a week has passed).
    // If not, return.
    if (!isTimeToSendStats()) {
        return;
    }
    settings.General.setLastStatisticTransmissionTime(currentUnixTimestamp());

    StatsRuntime::Report report;
    report.version = QString(POINTVERSION);
#ifndef BUILD_SNAP
    report.qtVersion = QString(qVersion());
#else
    report.qtVersion = QString(qVersion()) + " (Snap)";
#endif
    report.os = QSysInfo::productType();
    report.osVersion = QSysInfo::productVersion();
    report.extensionCount = Extensions::ExtensionsLoader::loadedExtensions().count();

    Stats::remoteApiSend(StatsRuntime::reportBody(report));
}

void Stats::remoteApiSend(const QJsonObject& data)
{
    const QNetworkRequest request = StatsRuntime::reportRequest(QUrl("https://notepadqq.com/api/stat/post.php"));
    StatsRuntime::post(request, QJsonDocument(data).toJson(QJsonDocument::Compact));
}

void Stats::askUserPermission()
{
    NqqSettings& settings = NqqSettings::getInstance();
    int dialogShown = settings.General.getStatisticsDialogShown();

    if (dialogShown == DIALOG_FIRST_TIME_IGNORED && !m_isFirstNotepadqqRun) {
        QMessageBox msgBox;
        msgBox.setWindowTitle(QCoreApplication::applicationName());
        msgBox.setIcon(QMessageBox::Question);
        msgBox.setText("<h3>" + QObject::tr("Would you like to help?") + "</h3>");
        msgBox.setInformativeText(
            "<html><body>"
            "<p>" +
            QObject::tr("You can help to improve Notepadqq by allowing us to collect <b>anonymous statistics</b>.") +
            "</p>" + "<b>" + QObject::tr("What will we collect?") + "</b><br>" +
            QObject::tr("We will collect information such as the version of Qt, the version of the OS, or the number "
                        "of extensions.<br>"
                        "You don't have to trust us: Notepadqq is open source, so you can %1check by yourself%2 😊")
                .arg("<a href=\"https://github.com/notepadqq/notepadqq/blob/master/src/ui/stats.cpp\">")
                .arg("</a>") +
            "</body></html>");

        QAbstractButton* ok = msgBox.addButton(QObject::tr("Okay, I agree"), QMessageBox::AcceptRole);
        msgBox.addButton(QObject::tr("No"), QMessageBox::RejectRole);

        msgBox.exec();

        settings.General.setStatisticsDialogShown(DIALOG_ALREADY_SHOWN);

        if (msgBox.clickedButton() == ok) {
            settings.General.setCollectStatistics(true);
        } else {
            settings.General.setCollectStatistics(false);
        }

    } else if (dialogShown == DIALOG_NEVER_SHOWN) {
        // Set m_isFirstNotepadqqRun to true, so that next executions of this method within
        // the current process won't show the dialog even if we're setting
        // statisticsDialogShown = DIALOG_FIRST_TIME_IGNORED.
        m_isFirstNotepadqqRun = true;
        settings.General.setStatisticsDialogShown(DIALOG_FIRST_TIME_IGNORED);
    }
}

bool Stats::isTimeToSendStats()
{
    NqqSettings& settings = NqqSettings::getInstance();
    return StatsRuntime::isTransmissionDue(settings.General.getLastStatisticTransmissionTime(), currentUnixTimestamp());
}

qint64 Stats::currentUnixTimestamp()
{
#if QT_VERSION >= 0x050800
    return QDateTime::currentDateTime().toSecsSinceEpoch();
#else
    return QDateTime::currentDateTime().toTime_t();
#endif
}
