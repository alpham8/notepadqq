// notepadqq-save-as-root: writes a file that the user may not change, on behalf of Notepadqq, as root.
//
// pkexec runs this program after polkit has authorized the action com.notepadqq.Notepadqq.save-as-root. It copies one
// file that the calling user owns over one target file, and nothing else. It runs with root rights, so it trusts
// nothing it is given:
//
// - It only runs under pkexec, which names the calling user in PKEXEC_UID.
// - The source must be a regular file of the calling user, opened without following a symbolic link.
// - The directory of the target must belong to root or to the calling user and must not be writable by anyone else.
//   Otherwise another user could swap the target for a link to any file between the check and the write; KTextEditor
//   had this hole as CVE-2018-10361.
// - Neither the target nor any directory on its way is a symbolic link; each is opened relative to the one before.
//   Notepadqq resolves links to the real file before it calls this program, without root rights, so a link found here
//   was put there afterwards.
// - Files are opened without blocking, so that a FIFO in place of a file cannot hang the program.
//
// The target keeps its inode, owner and mode; a new target gets mode 0644 and root as owner, like a file saved by any
// other program run as root.

#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

namespace {

/** Exit code for every refusal and failure; pkexec itself uses 126 and 127. */
constexpr int kFailed = 1;

/** Mode of a target that did not exist before. */
constexpr mode_t kNewFileMode = 0644;

/** Size of the buffer the content is copied through. */
constexpr size_t kBufferSize = 64 * 1024;

/** Prints the reason for a refusal or failure; Notepadqq writes the standard error output to its log. */
int fail(const char* what, const char* path)
{
    std::fprintf(stderr, "notepadqq-save-as-root: %s: %s\n", what, path);
    return kFailed;
}

/** Prints a failed system call with its error. */
int failErrno(const char* what, const char* path)
{
    std::fprintf(stderr, "notepadqq-save-as-root: %s %s: %s\n", what, path, std::strerror(errno));
    return kFailed;
}

/**
 * Reads the calling user from PKEXEC_UID, which pkexec sets.
 * @return true and the user id, or false if the variable is missing or not a plain number.
 */
bool findCallingUser(uid_t* uid)
{
    const char* value = std::getenv("PKEXEC_UID");
    if (value == nullptr || *value == '\0')
        return false;

    char* end = nullptr;
    errno = 0;
    const unsigned long parsed = std::strtoul(value, &end, 10);
    if (errno != 0 || *end != '\0' || parsed > static_cast<unsigned long>(static_cast<uid_t>(-1)))
        return false;

    *uid = static_cast<uid_t>(parsed);
    return true;
}

/** Whether a directory may hold a file root writes for the user: nobody else may replace entries in it. */
bool isTrustedDirectory(const struct stat& directory, uid_t caller)
{
    const bool ownedByRootOrCaller = directory.st_uid == 0 || directory.st_uid == caller;
    const bool writableByOthers = (directory.st_mode & (S_IWGRP | S_IWOTH)) != 0;
    return S_ISDIR(directory.st_mode) && ownedByRootOrCaller && !writableByOthers;
}

/**
 * Opens a directory one path component at a time, without following a symbolic link and without "." or "..".
 * @param directory Absolute path of the directory.
 * @return Descriptor of the directory, or -1 with errno set.
 */
int openDirectoryWithoutLinks(const std::string& directory)
{
    int fd = open("/", O_RDONLY | O_DIRECTORY | O_CLOEXEC);
    size_t start = 1;
    while (fd >= 0 && start < directory.size()) {
        size_t end = directory.find('/', start);
        if (end == std::string::npos)
            end = directory.size();
        const std::string component = directory.substr(start, end - start);
        start = end + 1;
        if (component.empty())
            continue;

        int next = -1;
        if (component == "." || component == "..")
            errno = EINVAL;
        else
            next = openat(fd, component.c_str(), O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
        const int error = errno;
        close(fd);
        errno = error;
        fd = next;
    }
    return fd;
}

/**
 * Opens the file to copy from.
 * @param path Absolute path of a regular file of the calling user.
 * @param caller User id that pkexec named in PKEXEC_UID.
 * @return Descriptor of the file, or -1 after the reason was printed.
 */
int openSource(const char* path, uid_t caller)
{
    const int fd = open(path, O_RDONLY | O_NOFOLLOW | O_NONBLOCK | O_CLOEXEC);
    if (fd < 0) {
        failErrno("cannot open", path);
        return -1;
    }

    struct stat status = {};
    if (fstat(fd, &status) != 0 || !S_ISREG(status.st_mode) || status.st_uid != caller) {
        fail("the source is not a regular file of the calling user", path);
        return -1;
    }
    return fd;
}

/**
 * Opens the file to write, creating it if it is missing.
 * @param target Absolute path of the file; neither it nor a directory on its way may be a symbolic link.
 * @param caller User id that pkexec named in PKEXEC_UID; its directories count as trusted.
 * @return Descriptor of the file, or -1 after the reason was printed.
 */
int openTarget(const std::string& target, uid_t caller)
{
    const size_t slash = target.rfind('/');
    const std::string directory = slash == 0 ? std::string("/") : target.substr(0, slash);
    const std::string name = target.substr(slash + 1);
    if (name.empty() || name == "." || name == "..") {
        fail("not a file name", target.c_str());
        return -1;
    }

    const int directoryFd = openDirectoryWithoutLinks(directory);
    if (directoryFd < 0) {
        failErrno("cannot open the directory of", target.c_str());
        return -1;
    }
    struct stat directoryStatus = {};
    if (fstat(directoryFd, &directoryStatus) != 0 || !isTrustedDirectory(directoryStatus, caller)) {
        fail("other users may change the directory of", target.c_str());
        return -1;
    }

    const int flags = O_WRONLY | O_CREAT | O_NOFOLLOW | O_NONBLOCK | O_CLOEXEC;
    const int fd = openat(directoryFd, name.c_str(), flags, kNewFileMode);
    if (fd < 0) {
        failErrno("cannot open", target.c_str());
        return -1;
    }
    struct stat status = {};
    if (fstat(fd, &status) != 0 || !S_ISREG(status.st_mode)) {
        fail("the target is not a regular file", target.c_str());
        return -1;
    }
    return fd;
}

/** Copies everything from one descriptor to another; false on the first read or write error. */
bool copyContent(int from, int to)
{
    char buffer[kBufferSize];
    for (;;) {
        const ssize_t got = read(from, buffer, sizeof(buffer));
        if (got == 0)
            return true;
        if (got < 0) {
            if (errno == EINTR)
                continue;
            return false;
        }

        ssize_t written = 0;
        while (written < got) {
            const ssize_t now = write(to, buffer + written, static_cast<size_t>(got - written));
            if (now < 0) {
                if (errno == EINTR)
                    continue;
                return false;
            }
            written += now;
        }
    }
}

} // namespace

int main(int argc, char** argv)
{
    if (argc != 3)
        return fail("usage", "notepadqq-save-as-root <source> <target>");

    const char* source = argv[1];
    const std::string target = argv[2];
    if (source[0] != '/' || target.empty() || target[0] != '/')
        return fail("paths must be absolute", argv[2]);

    uid_t caller = 0;
    if (!findCallingUser(&caller))
        return fail("must be run through pkexec", "PKEXEC_UID is not set");

    const int sourceFd = openSource(source, caller);
    if (sourceFd < 0)
        return kFailed;
    const int targetFd = openTarget(target, caller);
    if (targetFd < 0)
        return kFailed;

    if (ftruncate(targetFd, 0) != 0)
        return failErrno("cannot truncate", target.c_str());
    if (!copyContent(sourceFd, targetFd))
        return failErrno("cannot write", target.c_str());
    if (fsync(targetFd) != 0 || close(targetFd) != 0)
        return failErrno("cannot finish writing", target.c_str());

    return 0;
}
