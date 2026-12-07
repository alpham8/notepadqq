#include "include/Extensions/runtimeversion.h"

#include <QRegularExpression>

namespace Extensions::RuntimeVersion {

std::optional<int> nodeMajorVersion(const QString& versionOutput)
{
    static const QRegularExpression version(QStringLiteral(R"(^v(\d+)\.\d+\.\d+$)"));
    const QRegularExpressionMatch match = version.match(versionOutput.trimmed());
    if (!match.hasMatch())
        return std::nullopt;
    return match.captured(1).toInt();
}

} // namespace Extensions::RuntimeVersion
