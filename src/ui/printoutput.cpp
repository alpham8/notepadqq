#include "include/printoutput.h"

#include <QFile>

PrintOutput& PrintOutput::forThisProcess()
{
    static PrintOutput instance;
    return instance;
}

QString PrintOutput::writePdf(const QByteArray& data)
{
    if (!m_directory.isValid())
        return QString();

    const QString fileName = m_directory.filePath(QString("notepadqq-print-%1.pdf").arg(++m_writtenFiles));
    QFile file(fileName);
    if (!file.open(QIODevice::WriteOnly))
        return QString();

    file.setPermissions(QFile::ReadOwner | QFile::WriteOwner);
    const bool isWritten = file.write(data) == data.size() && file.flush();
    file.close();
    if (!isWritten) {
        QFile::remove(fileName);
        return QString();
    }

    return fileName;
}

QString PrintOutput::directoryPath() const
{ return m_directory.isValid() ? m_directory.path() : QString(); }
