#include "include/Extensions/extensionsloader.h"

#include "include/Extensions/extensionproblems.h"
#include "include/Extensions/runtimeversion.h"
#include "include/mainwindow.h"
#include "include/notepadqq.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QDirIterator>
#include <QProcess>
#include <QRandomGenerator>

namespace Extensions {

QSharedPointer<ExtensionsServer> ExtensionsLoader::m_extensionsServer;
QMap<QString, QSharedPointer<Extension>> ExtensionsLoader::m_extensions;

ExtensionsLoader::ExtensionsLoader(QObject* parent)
    : QObject(parent)
{
}

ExtensionsLoader::~ExtensionsLoader() {}

QSharedPointer<Extensions::ExtensionsServer> ExtensionsLoader::startExtensionsServer()
{
    QString name = "notepadqq-exts-";
    name += QString::number(QDateTime::currentMSecsSinceEpoch());
    name += "-";
    name += QString::number(QRandomGenerator::global()->generate());

    return startExtensionsServer(name);
}

QSharedPointer<Extensions::ExtensionsServer> ExtensionsLoader::startExtensionsServer(QString name)
{
    QSharedPointer<Extensions::RuntimeSupport> rts =
        QSharedPointer<Extensions::RuntimeSupport>(new Extensions::RuntimeSupport());

    m_extensionsServer = QSharedPointer<Extensions::ExtensionsServer>(new Extensions::ExtensionsServer(rts));

    m_extensionsServer->startServer(name);

    return m_extensionsServer;
}

void ExtensionsLoader::loadExtensions(QString path)
{
    if (m_extensionsServer.isNull()) {
        return;
    }

    QDirIterator it(path, QDir::Dirs | QDir::NoDotAndDotDot | QDir::Readable, QDirIterator::NoIteratorFlags);
    while (it.hasNext()) {
        QString fileName = it.next();
        if (!fileName.endsWith("%%BACKUP", Qt::CaseInsensitive)) {
            QSharedPointer<Extension> ext =
                QSharedPointer<Extension>(new Extension(fileName, m_extensionsServer->socketPath()));
            m_extensions.insert(ext->id(), ext);
        }
    }
}

QMap<QString, QSharedPointer<Extension>> ExtensionsLoader::loadedExtensions()
{ return m_extensions; }

void ExtensionsLoader::checkRuntimeVersion()
{
    auto* process = new QProcess(qApp);
    connect(process, &QProcess::finished, process, [process](int exitCode, QProcess::ExitStatus status) {
        process->deleteLater();
        const std::optional<int> major =
            RuntimeVersion::nodeMajorVersion(QString::fromUtf8(process->readAllStandardOutput()));
        if (status != QProcess::NormalExit || exitCode != 0 || !major) {
            ExtensionProblems::instance().report(
                QStringLiteral("Node.js"), tr("It does not run: %1").arg(process->program()));
        } else if (*major < RuntimeVersion::kMinimumNodeMajor) {
            ExtensionProblems::instance().report(QStringLiteral("Node.js"),
                tr("Version %1 is too old; extensions need Node.js %2 or later.")
                    .arg(*major)
                    .arg(RuntimeVersion::kMinimumNodeMajor));
        }
    });
    connect(process, &QProcess::errorOccurred, process, [process](QProcess::ProcessError error) {
        if (error != QProcess::FailedToStart)
            return;
        process->deleteLater();
        ExtensionProblems::instance().report(
            QStringLiteral("Node.js"), tr("It cannot be started: %1").arg(process->program()));
    });
    process->start(Notepadqq::nodejsPath(), {QStringLiteral("--version")});
}

QSharedPointer<ExtensionsServer> ExtensionsLoader::extensionsServer()
{ return m_extensionsServer; }

bool ExtensionsLoader::extensionRuntimePresent()
{
    QFileInfo f = QFileInfo(Notepadqq::nodejsPath());
    // FIXME Check if version is correct
    return f.exists() && f.isExecutable();
}

} // namespace Extensions
