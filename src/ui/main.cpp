#include "include/EditorNS/editor.h"
#include "include/Extensions/extensionsloader.h"
#include "include/Sessions/backupservice.h"
#include "include/Sessions/persistentcache.h"
#include "include/Sessions/sessions.h"
#include "include/globals.h"
#include "include/mainwindow.h"
#include "include/notepadqq.h"
#include "include/nqqsettings.h"
#include "include/singleapplication.h"
#include "include/stats.h"

#include <QDateTime>
#include <QFileInfo>
#include <QLocale>
#include <QMessageBox>
#include <QObject>
#include <QRandomGenerator>
#include <QTranslator>
#include <QtGlobal>

#include <unistd.h> // For getuid

#ifdef QT_DEBUG
#include <QElapsedTimer>
#endif

void forceDefaultSettings();
void loadExtensions();
void keepUnreadableSession(QWidget* parent);

int main(int argc, char* argv[])
{
    QTranslator translator;
#ifdef QT_DEBUG
    QElapsedTimer __aet_timer;
    __aet_timer.start();
    qDebug() << "Start-time benchmark started.";

    printerrln("WARNING: Notepadqq is running in DEBUG mode.");
#endif

    // according to https://doc.qt.io/qt-6/qrandomgenerator.html:
    // "The global generator is securely seeded by the operating
    // system's cryptographic random number generator... It is not
    // necessary to seed the global generator manually."
    //
    // "Note: It is not permitted to seed the global or system
    // generators. Attempting to do so will result in a fatal error."
    //
    // QRandomGenerator::global()->seed(QDateTime::currentDateTimeUtc().time().msec() +
    // QRandomGenerator::global()->generate());

    SingleApplication a(argc, argv);

    QCoreApplication::setOrganizationName("Notepadqq");
    QCoreApplication::setApplicationName("Notepadqq");
    QCoreApplication::setApplicationVersion(Notepadqq::version);

    QGuiApplication::setDesktopFileName("notepadqq");

    QSettings::setDefaultFormat(QSettings::IniFormat);

    NqqSettings::ensureBackwardsCompatibility();
    NqqSettings& settings = NqqSettings::getInstance();
    settings.General.setNotepadqqVersion(POINTVERSION);

    forceDefaultSettings();

    // Initialize from system locale on first run, if no system locale is
    // set, our default will be used instead.
    if (settings.General.getLocalization().isEmpty()) {
        QLocale locale;
        // ISO 639 dictates language code will always be 2 letters
        if (locale.name().size() >= 2) {
            settings.General.setLocalization(locale.name().left(2));
        } else {
            settings.General.setLocalization("en");
        }
    }

    QString langCode = settings.General.getLocalization();
    if (translator.load(QLocale(langCode),
            QString("%1").arg(qApp->applicationName().toLower()),
            QString("_"),
            QString(":/translations"))) {
        a.installTranslator(&translator);
    } else {
        settings.General.setLocalization("en");
    }
    // Check for "run-and-exit" options like -h or -v
    const auto parser = Notepadqq::getCommandLineArgumentsParser(QApplication::arguments());

    if (parser->isSet("print-debug-info")) {
        Notepadqq::printEnvironmentInfo();
        return EXIT_SUCCESS;
    }

    // Check if we're running as root
    if (getuid() == 0 && !parser->isSet("allow-root")) {
        qWarning() << QObject::tr(
            "Notepadqq will ask for root privileges through polkit (pkexec) whenever they are needed."
            " Running Notepadqq as root is not recommended. Use --allow-root if you really want to.");

        return EXIT_SUCCESS;
    }

    if (a.attachToOtherInstance()) {
        return EXIT_SUCCESS;
    }

    // Arguments received from another instance
    QObject::connect(&a,
        &SingleApplication::receivedArguments,
        &a,
        [=](const QString& workingDirectory, const QStringList& arguments) {
            QSharedPointer<QCommandLineParser> receivedParser = Notepadqq::getCommandLineArgumentsParser(arguments);
            if (receivedParser->isSet("new-window")) {
                // Open a new window
                MainWindow* win = new MainWindow(workingDirectory, arguments, nullptr);
                win->show();
            } else {
                // Send the args to the last focused window
                MainWindow* win = MainWindow::lastActiveInstance();
                if (win != nullptr) {
                    win->openCommandLineProvidedUrls(workingDirectory, arguments);

                    // Activate the window
                    win->setWindowState((win->windowState() & ~Qt::WindowMinimized) | Qt::WindowActive);
                    win->show();
                    win->raise();
                    win->activateWindow();
                }
            }
        });

    // There are no other instances: start a new server.
    a.startServer();

    QFileInfo finfo(Notepadqq::editorPath());
    if (!finfo.isReadable()) {
        qCritical() << "Can't open file: " + finfo.filePath();
        return EXIT_FAILURE;
    }

    if (Extensions::ExtensionsLoader::extensionRuntimePresent()) {
        Extensions::ExtensionsLoader::startExtensionsServer();
        Extensions::ExtensionsLoader::loadExtensions(Notepadqq::extensionsPath());
        Extensions::ExtensionsLoader::checkRuntimeVersion();
    } else {
#ifdef QT_DEBUG
        qDebug() << "Extension support is not installed.";
#endif
    }

    // Check whether Nqq was properly shut down. If not, attempt to restore from the last autosave backup if enabled.
    const bool wantToRestore = settings.General.getAutosaveInterval() > 0 && BackupService::detectImproperShutdown();
    if (wantToRestore) {
        // Attempt to restore from backup. Don't forget to handle commandline arguments.
        if (BackupService::restoreFromBackup())
            MainWindow::instances().back()->openCommandLineProvidedUrls(QDir::currentPath(), QApplication::arguments());
    }

    // If we don't have a window by now (e.g. through restoring backup), we'll create one normally.
    if (MainWindow::instances().isEmpty()) {
        MainWindow* wnd = new MainWindow(QStringList(), nullptr);

        if (settings.General.getRememberTabsOnExit()) {
            const Sessions::LoadResult loaded = Sessions::loadSession(
                wnd->getDocEngine(), wnd->topEditorContainer(), PersistentCache::cacheSessionPath());
            if (loaded == Sessions::LoadResult::Unreadable)
                keepUnreadableSession(wnd);
            wnd->configurePostSessionUserInterface();
        }

        wnd->openCommandLineProvidedUrls(QDir::currentPath(), QApplication::arguments());
        wnd->show();
    }

    if (settings.General.getAutosaveInterval() > 0)
        BackupService::enableAutosave(settings.General.getAutosaveInterval());

#ifdef QT_DEBUG
    qint64 __aet_elapsed = __aet_timer.nsecsElapsed();
    qDebug() << QString("Started in " + QString::number(__aet_elapsed / 1000 / 1000) + "msec").toStdString().c_str();
#endif

    // Initialize stats, but delay so that we are sure that
    // any dialog will open on top of MainWindow without blocking it.
    QTimer::singleShot(0, []() { Stats::init(); });

    auto retVal = a.exec();

    // Properly cleanup cached editors
    Editor::invalidateEditorBuffer();

    BackupService::clearBackupData(); // Clear autosave cache on proper shutdown
    return retVal;
}

/**
 * @brief Sets the session that could not be read aside, together with its cached tabs, and tells the user where.
 *
 * Saving the session on exit deletes every cache file the new session does not use, which would be all unsaved
 * text of the session that could not be read.
 * @param parent Window the message is shown over.
 */
void keepUnreadableSession(QWidget* parent)
{
    const QString kept =
        Sessions::setAsideSession(PersistentCache::cacheSessionPath(), PersistentCache::cacheDirPath());
    if (kept.isEmpty()) {
        qWarning() << "The last session could not be read, and its files could not be set aside.";
        return;
    }

    QMessageBox::warning(parent,
        QObject::tr("Session not restored"),
        QObject::tr("The tabs of the last session could not be restored. The session file and its unsaved texts "
                    "were kept in %1.")
            .arg(QDir::toNativeSeparators(kept)));
}

void forceDefaultSettings()
{
    NqqSettings& s = NqqSettings::getInstance();

    // Use tabs to indent makefile by default
    if (!s.Languages.hasUseDefaultSettings("makefile")) {
        s.Languages.setUseDefaultSettings("makefile", false);
        s.Languages.setIndentWithSpaces("makefile", false);
    }

    // Use two spaces to indent ruby by default
    if (!s.Languages.hasUseDefaultSettings("ruby")) {
        s.Languages.setUseDefaultSettings("ruby", false);
        s.Languages.setTabSize("ruby", 2);
        s.Languages.setIndentWithSpaces("ruby", true);
    }
}
