#ifndef RUNTIMEVERSION_H
#define RUNTIMEVERSION_H

#include <QString>

#include <optional>

namespace Extensions::RuntimeVersion {

/** The oldest major version of Node.js that extensions and the extension tools work with. */
constexpr int kMinimumNodeMajor = 18;

/**
 * @brief Reads the major version from the output of "node --version".
 * @param versionOutput What Node.js printed, e.g. "v18.19.1\n".
 * @return The major version, e.g. 18 (0 for the old 0.x releases); empty if the output is no Node.js version.
 */
std::optional<int> nodeMajorVersion(const QString& versionOutput);

} // namespace Extensions::RuntimeVersion

#endif // RUNTIMEVERSION_H
