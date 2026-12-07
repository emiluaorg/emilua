// Copyright (c) 2026 Emilua contributors
// SPDX-License-Identifier: MIT OR BSL-1.0

#include <fcntl.h>

#include <emilua/ambient_authority.hpp>
#include <sys/syscall.h>
#include <sys/stat.h>
#include <dirent.h>
#include <unistd.h>
#include <cstdarg>
#include <cstring>
#include <dlfcn.h>
#include <cerrno>
#include <cstdio>

extern "C" {

// mode_t is subject to default argument promotions when passed through ...
// (notably, it is unsigned short on 32-bit bionic).
using promoted_mode_t = decltype(+mode_t{});

static bool open_has_mode(std::uint64_t flags)
{
    return ((flags & O_CREAT) == O_CREAT) ||
        ((flags & O_TMPFILE) == O_TMPFILE);
}

static int real_openat2(int dirfd, const char* pathname, emilua::open_how* how)
{
    if (how->resolve == 0) {
        // Match bionic's openat(), which always enables large-file support.
        return syscall(
            SYS_openat, dirfd, pathname,
            static_cast<int>(how->flags) | O_LARGEFILE,
            static_cast<mode_t>(how->mode));
    }

    return syscall(
        SYS_openat2, dirfd, pathname, how, sizeof(emilua::open_how));
}

static int real_open(const char* file, int oflag, ...)
{
    mode_t mode = 0;
    if (open_has_mode(oflag)) {
        std::va_list args;
        va_start(args, oflag);
        mode = va_arg(args, promoted_mode_t);
        va_end(args);
    }

    return syscall(
        SYS_openat, AT_FDCWD, file, oflag | O_LARGEFILE, mode);
}

int open(const char* file, int oflag, ...)
{
    if (open_has_mode(oflag)) {
        std::va_list args;
        va_start(args, oflag);
        mode_t mode = va_arg(args, promoted_mode_t);
        va_end(args);
        if (emilua::ambient_authority.open) {
            return (*emilua::ambient_authority.open)(
                real_open, file, oflag, mode);
        }
        return real_open(file, oflag, mode);
    }

    if (emilua::ambient_authority.open) {
        return (*emilua::ambient_authority.open)(real_open, file, oflag);
    }
    return real_open(file, oflag);
}

int openat(int dirfd, const char* file, int oflag, ...)
{
    emilua::open_how how;
    std::memset(&how, 0, sizeof(how));
    how.flags = oflag;

    if (open_has_mode(oflag)) {
        std::va_list args;
        va_start(args, oflag);
        how.mode = va_arg(args, promoted_mode_t);
        va_end(args);
    }

    if (emilua::ambient_authority.openat2) {
        return (*emilua::ambient_authority.openat2)(
            real_openat2, dirfd, file, &how);
    }
    return real_openat2(dirfd, file, &how);
}

static int fopen_flags(const char* mode, bool& has_mode)
{
    int oflag;
    has_mode = false;

    switch (mode[0]) {
    case 'r':
        oflag = O_RDONLY;
        break;
    case 'w':
        oflag = O_WRONLY | O_CREAT | O_TRUNC;
        has_mode = true;
        break;
    case 'a':
        oflag = O_WRONLY | O_CREAT | O_APPEND;
        has_mode = true;
        break;
    default:
        errno = EINVAL;
        return -1;
    }

    if (std::strchr(mode, '+')) {
        oflag &= ~O_WRONLY;
        oflag |= O_RDWR;
    }
    if (std::strchr(mode, 'x')) {
        oflag |= O_EXCL;
    }
    if (std::strchr(mode, 'e')) {
        oflag |= O_CLOEXEC;
    }
    return oflag;
}

FILE* fopen(const char* pathname, const char* mode)
{
    bool has_mode;
    int oflag = fopen_flags(mode, has_mode);
    if (oflag == -1) {
        return NULL;
    }

    int fd = has_mode ? open(pathname, oflag, 0666) : open(pathname, oflag);
    if (fd == -1) {
        return NULL;
    }

    FILE* ret = fdopen(fd, mode);
    if (!ret) {
        int saved_errno = errno;
        (void)close(fd);
        errno = saved_errno;
    }
    return ret;
}

static int real_unlink(const char* pathname)
{
#ifdef SYS_unlink
    return syscall(SYS_unlink, pathname);
#else
    return syscall(SYS_unlinkat, AT_FDCWD, pathname, 0);
#endif
}

int unlink(const char* pathname)
{
    if (emilua::ambient_authority.unlink) {
        return (*emilua::ambient_authority.unlink)(real_unlink, pathname);
    }
    return real_unlink(pathname);
}

int remove(const char* pathname)
{
    if (unlink(pathname) == 0) {
        return 0;
    }

    if (errno == EISDIR || errno == EPERM) {
        return rmdir(pathname);
    }
    return -1;
}

static int real_rename(const char* pathname1, const char* pathname2)
{
#if defined(SYS_rename)
    return syscall(SYS_rename, pathname1, pathname2);
#elif defined(SYS_renameat)
    return syscall(SYS_renameat, AT_FDCWD, pathname1, AT_FDCWD, pathname2);
#else
    return syscall(
        SYS_renameat2, AT_FDCWD, pathname1, AT_FDCWD, pathname2, 0);
#endif
}

int rename(const char* pathname1, const char* pathname2)
{
    if (emilua::ambient_authority.rename) {
        return (*emilua::ambient_authority.rename)(
            real_rename, pathname1, pathname2);
    }
    return real_rename(pathname1, pathname2);
}

static int real_stat(const char* pathname, struct stat* statbuf)
{
    return fstatat(AT_FDCWD, pathname, statbuf, 0);
}

int stat(const char* pathname, struct stat* statbuf)
{
    if (emilua::ambient_authority.stat) {
        return (*emilua::ambient_authority.stat)(real_stat, pathname, statbuf);
    }
    return real_stat(pathname, statbuf);
}

static int real_lstat(const char* pathname, struct stat* statbuf)
{
    return fstatat(AT_FDCWD, pathname, statbuf, AT_SYMLINK_NOFOLLOW);
}

int lstat(const char* pathname, struct stat* statbuf)
{
    if (emilua::ambient_authority.lstat) {
        return (*emilua::ambient_authority.lstat)(
            real_lstat, pathname, statbuf);
    }
    return real_lstat(pathname, statbuf);
}

static int real_access(const char* pathname, int amode)
{
#ifdef SYS_access
    return syscall(SYS_access, pathname, amode);
#else
    return faccessat(AT_FDCWD, pathname, amode, 0);
#endif
}

int access(const char* pathname, int amode)
{
    if (emilua::ambient_authority.access) {
        return (*emilua::ambient_authority.access)(
            real_access, pathname, amode);
    }
    return real_access(pathname, amode);
}

static int real_eaccess(const char* pathname, int amode)
{
#ifdef SYS_faccessat2
    // Bionic deliberately rejects AT_EACCESS in faccessat(), so use the
    // kernel interface directly.
    int ret = syscall(
        SYS_faccessat2, AT_FDCWD, pathname, amode, AT_EACCESS);
    if (ret != -1 || errno != ENOSYS) {
        return ret;
    }
#endif // defined(SYS_faccessat2)

    if (getuid() == geteuid() && getgid() == getegid()) {
        return real_access(pathname, amode);
    }

    // Do not silently check against the real IDs on old kernels when the
    // effective IDs differ.
    errno = ENOTSUP;
    return -1;
}

int eaccess(const char* pathname, int amode)
{
    if (emilua::ambient_authority.eaccess) {
        return (*emilua::ambient_authority.eaccess)(
            real_eaccess, pathname, amode);
    }
    return real_eaccess(pathname, amode);
}

int euidaccess(const char* pathname, int amode)
{
    return eaccess(pathname, amode);
}

DIR* opendir(const char* name)
{
    if (name[0] == '\0') {
        errno = ENOENT;
        return NULL;
    }

    int fd = open(name, O_RDONLY | O_NONBLOCK | O_DIRECTORY | O_CLOEXEC);
    if (fd == -1) {
        return NULL;
    }

    DIR* ret = fdopendir(fd);
    if (!ret) {
        int saved_errno = errno;
        (void)close(fd);
        errno = saved_errno;
    }
    return ret;
}

static int real_mkdir(const char* pathname, mode_t mode)
{
#ifdef SYS_mkdir
    return syscall(SYS_mkdir, pathname, mode);
#else
    return syscall(SYS_mkdirat, AT_FDCWD, pathname, mode);
#endif
}

int mkdir(const char* pathname, mode_t mode)
{
    if (emilua::ambient_authority.mkdir) {
        return (*emilua::ambient_authority.mkdir)(real_mkdir, pathname, mode);
    }
    return real_mkdir(pathname, mode);
}

static int real_rmdir(const char* pathname)
{
#ifdef SYS_rmdir
    return syscall(SYS_rmdir, pathname);
#else
    return syscall(SYS_unlinkat, AT_FDCWD, pathname, AT_REMOVEDIR);
#endif
}

int rmdir(const char* pathname)
{
    if (emilua::ambient_authority.rmdir) {
        return (*emilua::ambient_authority.rmdir)(real_rmdir, pathname);
    }
    return real_rmdir(pathname);
}

static int real_connect(int s, const struct sockaddr* name, socklen_t namelen)
{
    return syscall(SYS_connect, s, name, namelen);
}

int connect(int s, const struct sockaddr* name, socklen_t namelen)
{
    if (emilua::ambient_authority.connect) {
        return (*emilua::ambient_authority.connect)(
            real_connect, s, name, namelen);
    }
    return real_connect(s, name, namelen);
}

static int real_bind(int s, const struct sockaddr* name, socklen_t namelen)
{
    return syscall(SYS_bind, s, name, namelen);
}

int bind(int s, const struct sockaddr* name, socklen_t namelen)
{
    if (emilua::ambient_authority.bind) {
        return (*emilua::ambient_authority.bind)(real_bind, s, name, namelen);
    }
    return real_bind(s, name, namelen);
}

int getaddrinfo(
    const char* node, const char* service, const struct addrinfo* hints,
    struct addrinfo** res)
{
    // Bionic provides no private alias for getaddrinfo(). RTLD_NEXT works for
    // dynamic links, but a static link has no next object from which to obtain
    // the real resolver. Fail cleanly there instead of recursing into myself.
    auto real_getaddrinfo = reinterpret_cast<int (*)(
        const char*, const char*, const struct addrinfo*, struct addrinfo**
    )>(dlsym(RTLD_NEXT, "getaddrinfo"));
    if (!real_getaddrinfo) {
        errno = ENOSYS;
        return EAI_SYSTEM;
    }

    if (emilua::ambient_authority.getaddrinfo) {
        return (*emilua::ambient_authority.getaddrinfo)(
            real_getaddrinfo, node, service, hints, res);
    }
    return real_getaddrinfo(node, service, hints, res);
}

} // extern "C"

namespace emilua {

int openat2(int dirfd, const char* file, open_how* how)
{
    if (ambient_authority.openat2) {
        return (*ambient_authority.openat2)(real_openat2, dirfd, file, how);
    }
    return real_openat2(dirfd, file, how);
}

} // namespace emilua
