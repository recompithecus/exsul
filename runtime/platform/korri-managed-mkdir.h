// Linux-only constructor policy for Core's inherited managed-state sharing.
// Never chmod an existing tree. No ACL, outside managed state: ordinary 0755.
#ifndef KORRI_MANAGED_MKDIR_H
#define KORRI_MANAGED_MKDIR_H
#include <endian.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <linux/posix_acl.h>
#include <linux/posix_acl_xattr.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/xattr.h>
#include <unistd.h>

// Kernel xattrs are validated again before selecting a more permissive mask.
// In particular, a read-only default mask must never be widened.
static inline int korri_acl_shared(const void *bytes, size_t length) {
    struct posix_acl_xattr_header header;
    if (length < sizeof header || (length - sizeof header) % sizeof(struct posix_acl_xattr_entry)) goto invalid;
    memcpy(&header, bytes, sizeof header);
    if (le32toh(header.a_version) != POSIX_ACL_XATTR_VERSION) goto invalid;
    int phase = 0, owner = -1, group = -1, mask = -1, other = -1;
    int named = 0, sharing = 0, users = 0, groups = 0;
    uint32_t last_user = 0, last_group = 0;
    for (size_t offset = sizeof header; offset < length; offset += sizeof(struct posix_acl_xattr_entry)) {
        struct posix_acl_xattr_entry entry;
        memcpy(&entry, (const unsigned char *)bytes + offset, sizeof entry);
        unsigned tag = le16toh(entry.e_tag), perm = le16toh(entry.e_perm);
        uint32_t id = le32toh(entry.e_id);
        if (perm & ~7u) goto invalid;
        switch (tag) {
        case ACL_USER_OBJ:
            if (phase != 0 || id != UINT32_MAX) goto invalid;
            owner = (int)perm; phase = 1;
            break;
        case ACL_USER:
            if (phase != 1 || id == UINT32_MAX || (users && id <= last_user)) goto invalid;
            users++; last_user = id; named = 1; sharing |= perm == 7;
            break;
        case ACL_GROUP_OBJ:
            if (phase != 1 || id != UINT32_MAX) goto invalid;
            group = (int)perm; phase = 2; sharing |= perm == 7;
            break;
        case ACL_GROUP:
            if (phase != 2 || id == UINT32_MAX || (groups && id <= last_group)) goto invalid;
            groups++; last_group = id; named = 1; sharing |= perm == 7;
            break;
        case ACL_MASK:
            if (phase != 2 || id != UINT32_MAX) goto invalid;
            mask = (int)perm; phase = 3;
            break;
        case ACL_OTHER:
            if ((phase != 2 && phase != 3) || id != UINT32_MAX || (named && mask < 0)) goto invalid;
            other = (int)perm; phase = 4;
            break;
        default: goto invalid;
        }
    }
    if (phase != 4 || owner < 0 || group < 0 || other < 0) goto invalid;
    return owner == 7 && other == 0 && (mask < 0 ? group : mask) == 7 && sharing;
invalid:
    errno = EINVAL;
    return -1;
}

static inline int korri_shared_default_acl(int parent) {
    ssize_t length = fgetxattr(parent, "system.posix_acl_default", NULL, 0);
    if (length < 0) {
        if (errno == ENODATA || errno == EOPNOTSUPP) return 0;
        return -1;
    }
    if (!length) return 0;
    if (length > 65536) { errno = E2BIG; return -1; }
    void *bytes = malloc((size_t)length);
    if (!bytes) { errno = ENOMEM; return -1; }
    ssize_t read = fgetxattr(parent, "system.posix_acl_default", bytes, (size_t)length);
    int result = read < 0 ? -1 : korri_acl_shared(bytes, (size_t)read);
    int error = errno;
    free(bytes);
    errno = error;
    return result;
}

static inline int korri_canonical_directory_path(const char *path) {
    size_t length = strnlen(path, PATH_MAX);
    if (length < 2 || length == PATH_MAX || path[0] != '/' || path[length - 1] == '/') return 0;
    const char *part = path + 1;
    for (const char *p = part;; p++) {
        unsigned char c = (unsigned char)*p;
        if (c && (c < 32 || c == 127 || c == '\\')) return 0;
        if (c && c != '/') continue;
        size_t size = (size_t)(p - part);
        if (!size || size > NAME_MAX || (size == 1 && part[0] == '.') ||
            (size == 2 && part[0] == '.' && part[1] == '.')) return 0;
        if (!c) return 1;
        part = p + 1;
    }
}

// Walk from / using directory descriptors: no parent symlink is followed.
static inline int korri_open_directory(const char *path) {
    int fd = open("/", O_PATH | O_DIRECTORY | O_CLOEXEC);
    if (fd < 0) return -1;
    const char *part = path + 1;
    while (*part) {
        const char *slash = strchr(part, '/');
        size_t length = slash ? (size_t)(slash - part) : strlen(part);
        char name[NAME_MAX + 1];
        memcpy(name, part, length); name[length] = 0;
        // Ancestors need search permission only; do not require account listing.
        int flags = slash ? O_PATH : O_RDONLY;
        int next = openat(fd, name, flags | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
        int error = errno;
        close(fd);
        if (next < 0) { errno = error; return -1; }
        fd = next;
        if (!slash) break;
        part = slash + 1;
    }
    return fd;
}

static inline int korri_managed_mkdir(const char *path) {
    if (!path) { errno = EFAULT; return -1; }
    const char *state = getenv("KORRI_XENO_STATE");
    if (!state || !korri_canonical_directory_path(state)) return mkdir(path, 0755);
    size_t length = strlen(state);
    if (strncmp(path, state, length) || path[length] != '/') return mkdir(path, 0755);
    if (!korri_canonical_directory_path(path)) { errno = EINVAL; return -1; }
    char parent[PATH_MAX];
    const char *name = strrchr(path, '/') + 1;
    size_t size = (size_t)(name - path - 1);
    memcpy(parent, path, size); parent[size] = 0;
    int fd = korri_open_directory(parent);
    if (fd < 0) return -1;
    int shared = korri_shared_default_acl(fd);
    if (shared < 0) {
        int error = errno; close(fd); errno = error;
        return -1;
    }
    // The kernel retains every inherited entry and its explicit permissions.
    // Only the requested class mask changes; other access is never added.
    int result = mkdirat(fd, name, shared ? 0770 : 0755);
    int error = errno;
    close(fd);
    errno = error;
    return result;
}
#endif
