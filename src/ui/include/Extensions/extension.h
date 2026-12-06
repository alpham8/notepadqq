#ifndef EXTENSION_H
#define EXTENSION_H

#include <QObject>
#include <QProcess>

namespace Extensions {

class Extension : public QObject {
    Q_OBJECT
public:
    explicit Extension(QString path, QString serverSocketPath);

    QString id() const;
    QString name() const;
    static QJsonObject getManifest(const QString& extensionPath);
signals:

public slots:

private slots:
    void on_processError(QProcess::ProcessError error);

    /**
     * @brief Reports an extension whose runtime exits. An extension runs as long as Notepadqq does, so any exit while
     *        the Extension object lives means that it stopped working; a crash is left to on_processError().
     * @param exitCode Exit code of the runtime, e.g. 9 when Node.js rejects an option.
     * @param exitStatus Whether the runtime exited by itself or crashed.
     */
    void on_processFinished(int exitCode, QProcess::ExitStatus exitStatus);

private:
    QString m_extensionId;
    QString m_name;
    QString m_runtime;
    void failedToLoadExtension(QString path, QString reason);
    QProcess* process = nullptr;
};

} // namespace Extensions

#endif // EXTENSION_H
