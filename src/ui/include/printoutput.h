#ifndef PRINTOUTPUT_H
#define PRINTOUTPUT_H

#include <QByteArray>
#include <QString>
#include <QTemporaryDir>

/**
 * @brief Private, temporary home for the PDF files that "Print" hands to the system's PDF viewer.
 *
 * The files are written into a directory that only the current user can access (QTemporaryDir creates it with
 * owner-only permissions), and the directory is removed together with this object. The PDF viewer opens the file
 * asynchronously, so a file cannot be deleted right after it has been handed over; forThisProcess() therefore
 * keeps one instance until Notepadqq exits.
 */
class PrintOutput {
public:
    /**
     * @brief The instance used by the application; its files are removed when the process exits normally.
     */
    static PrintOutput& forThisProcess();

    /**
     * @brief Writes a PDF document into the private directory.
     * @param data Content of the PDF document.
     * @return Absolute path of the new file, readable and writable by the owner only; an empty string if the
     *         directory or the file could not be written.
     */
    QString writePdf(const QByteArray& data);

    /**
     * @brief Directory that holds the files; empty if it could not be created.
     */
    QString directoryPath() const;

private:
    QTemporaryDir m_directory;
    int m_writtenFiles = 0;
};

#endif // PRINTOUTPUT_H
