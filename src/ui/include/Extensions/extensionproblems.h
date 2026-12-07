#ifndef EXTENSIONPROBLEMS_H
#define EXTENSIONPROBLEMS_H

#include <QList>
#include <QObject>
#include <QString>

namespace Extensions {

/** One problem with an extension or with the runtime extensions need, as the user sees it. */
struct ExtensionProblem {
    QString subject; ///< What failed: the name or folder of an extension, or "Node.js".
    QString reason;  ///< Why, as a sentence for the user.
};

/**
 * Collects the problems with extensions of this Notepadqq process, so that the user can see them: windows show a
 * banner, and the extensions page of the preferences lists them.
 *
 * Extensions load before the first window exists, and their runtimes can fail at any time later, so the problems are
 * kept here and announced with reported() as they come in. There is one instance per process.
 */
class ExtensionProblems : public QObject {
    Q_OBJECT

public:
    /** The problems of this process. */
    static ExtensionProblems& instance();

    /**
     * @brief Adds a problem and announces it.
     * @param subject What failed: the name or folder of an extension, or "Node.js".
     * @param reason Why, as a sentence for the user.
     */
    void report(const QString& subject, const QString& reason);

    /** All problems so far, oldest first; empty if extensions work. */
    QList<ExtensionProblem> problems() const;

    /** Forgets all problems; the tests use it to start from a clean state. */
    void clear();

signals:
    /** A problem was added. */
    void reported();

private:
    ExtensionProblems() = default;

    QList<ExtensionProblem> m_problems;
};

} // namespace Extensions

#endif // EXTENSIONPROBLEMS_H
