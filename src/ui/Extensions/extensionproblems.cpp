#include "include/Extensions/extensionproblems.h"

namespace Extensions {

ExtensionProblems& ExtensionProblems::instance()
{
    static ExtensionProblems problems;
    return problems;
}

void ExtensionProblems::report(const QString& subject, const QString& reason)
{
    m_problems.append({subject, reason});
    emit reported();
}

QList<ExtensionProblem> ExtensionProblems::problems() const
{ return m_problems; }

void ExtensionProblems::clear()
{ m_problems.clear(); }

} // namespace Extensions
