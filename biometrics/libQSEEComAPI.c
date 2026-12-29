// SPDX-FileCopyrightText: 2026 The LineageOS Project
// SPDX-License-Identifier: Apache-2.0

#define LOG_TAG "QSEEComShim"

#include <errno.h>
#include <fcntl.h>
#include <linux/tee.h>
#include <log/log.h>
#include <pthread.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#define QSEE_LISTENER_ID_FS     0x0au
#define QSEE_LISTENER_ID_TIME   0x0bu
#define QSEE_LISTENER_ID_GPFILE 0x7000u

#define QSEE_FS_BUF_SIZE        (32u * 1024u)
#define QSEE_TIME_BUF_SIZE      4096u
#define QSEE_GPFILE_BUF_SIZE    (512u * 1024u)

#define QSEE_FS_MAX_FDS         64
#define QSEE_FS_VFD_BASE        100
#define QSEE_FS_RW_MAX_DATA     0x4e20u

#define SFS_BASE_DIR            "/data/vendor/gf_data/sfs"

struct QseePatchCache {
    int shm_fd;
    int32_t shm_id;
    void *shm_va;
    size_t shm_sz;
};

struct QSEECom_handle {
    unsigned char *ion_sbuffer;
    uint32_t sb_size;
    int tee_fd;
    uint32_t session_id;
    int shm_fd;
    int32_t shm_id;
    size_t shm_alloc_size;
    pthread_mutex_t invoke_lock;
    struct QseePatchCache patch_cache[4];
};

struct QseePinnedTa {
    char name[64];
    int priv_fd;
    uint32_t load_session;
    bool active;
};

struct QSEECom_ion_fd_data {
    int32_t fd;
    uint32_t cmd_buf_offset;
};

struct QSEECom_ion_fd_info {
    struct QSEECom_ion_fd_data data[4];
};

struct QseeListenerSlot {
    uint32_t id;
    int shm_fd;
    int32_t shm_id;
    uint8_t *va;
    size_t sz;
    uint32_t session;
    bool active;
};

static pthread_mutex_t g_supp_lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_mutex_t g_ta_lock = PTHREAD_MUTEX_INITIALIZER;
static bool g_supp_started = false;
static int g_supp_fd = -1;
static struct QseeListenerSlot g_listeners[3];
static struct QseePinnedTa g_pinned_tas[4];
static int g_fs_fds[QSEE_FS_MAX_FDS];
static bool g_fs_fds_inited = false;
static int32_t g_fs_last_errno = 0;

static inline uint32_t rd_u32_le(const uint8_t *p) {
    uint32_t v = 0;
    memcpy(&v, p, sizeof(v));
    return v;
}

static inline int32_t rd_i32_le(const uint8_t *p) {
    int32_t v = 0;
    memcpy(&v, p, sizeof(v));
    return v;
}

static inline void wr_u32_le(uint8_t *p, uint32_t v) {
    memcpy(p, &v, sizeof(v));
}

static inline void wr_i32_le(uint8_t *p, int32_t v) {
    memcpy(p, &v, sizeof(v));
}

static inline void wr_u64_le(uint8_t *p, uint64_t v) {
    memcpy(p, &v, sizeof(v));
}

static int alloc_tee_shm(int tee_fd, size_t size, int32_t *out_id, void **out_va, size_t *out_sz) {
    struct tee_ioctl_shm_alloc_data alloc = {
        .size = (size + 4095) & ~(size_t)4095,
        .flags = 0,
        .id = 0,
    };
    int dmabuf_fd = ioctl(tee_fd, TEE_IOC_SHM_ALLOC, &alloc);
    if (dmabuf_fd < 0) return -errno;

    void *va = mmap(NULL, alloc.size, PROT_READ | PROT_WRITE, MAP_SHARED, dmabuf_fd, 0);
    if (va == MAP_FAILED) {
        int err = errno;
        close(dmabuf_fd);
        return -err;
    }
    *out_id = alloc.id;
    *out_va = va;
    *out_sz = alloc.size;
    return dmabuf_fd;
}

static int mkdir_parents(const char *fullpath) {
    char tmp[512];
    size_t len = strlen(fullpath);
    if (len == 0 || len >= sizeof(tmp)) return -ENAMETOOLONG;
    memcpy(tmp, fullpath, len + 1);

    for (char *p = tmp + 1; *p; ++p) {
        if (*p == '/') {
            *p = '\0';
            if (mkdir(tmp, 0700) != 0 && errno != EEXIST) {
                /* Ignore read-only intermediate prefixes above /data/vendor/gf_data */
            }
            *p = '/';
        }
    }
    return 0;
}

static bool sfs_build_path(uint32_t part, const uint8_t *raw256, char *out, size_t out_sz) {
    char clean[256];
    memcpy(clean, raw256, 255);
    clean[255] = '\0';

    const char *rel = clean;
    while (*rel == '/') ++rel;
    if (*rel == '\0') return false;
    if (strstr(rel, "..") != NULL) return false;

    if (strncmp(rel, "persist/data/", 13) == 0) {
        rel += 13;
        while (*rel == '/') ++rel;
    }
    if (*rel == '\0') return false;

    int n = snprintf(out, out_sz, "%s/%u/%s", SFS_BASE_DIR, part, rel);
    return n > 0 && (size_t)n < out_sz;
}

static void copy_backup_file(const char *src_path, const char *dst_path) {
    int sfd = open(src_path, O_RDONLY | O_CLOEXEC);
    if (sfd < 0) return;

    mkdir_parents(dst_path);
    int dfd = open(dst_path, O_CREAT | O_TRUNC | O_WRONLY | O_CLOEXEC, 0600);
    if (dfd < 0) {
        close(sfd);
        return;
    }

    uint8_t chunk[8192];
    for (;;) {
        ssize_t r = read(sfd, chunk, sizeof(chunk));
        if (r < 0) {
            if (errno == EINTR) continue;
            break;
        }
        if (r == 0) break;
        size_t off = 0;
        while (off < (size_t)r) {
            ssize_t w = write(dfd, chunk + off, (size_t)r - off);
            if (w < 0) {
                if (errno == EINTR) continue;
                off = (size_t)r;
                break;
            }
            off += (size_t)w;
        }
    }
    fsync(dfd);
    close(dfd);
    close(sfd);
}

static void handle_gpfile_listener(uint8_t *buf, size_t buf_sz) {
    if (buf_sz < 16) return;
    uint32_t cmd = rd_u32_le(buf);

    if (cmd == 12u) {
        /* GPFILE_GET_VERSION -> version 2 */
        wr_u32_le(buf + 0x00, 12u);
        wr_u32_le(buf + 0x04, 2u);
        wr_i32_le(buf + 0x08, 0);
        return;
    }

    uint32_t part = cmd / 4u;
    uint32_t op = cmd % 4u;
    if (part > 2u) {
        wr_u32_le(buf + 0x00, cmd);
        wr_i32_le(buf + 0x04, EINVAL);
        wr_u32_le(buf + 0x08, 0u);
        return;
    }

    if (op == 0u) {
        /* FILE_READ: req={cmd, path[256], offset, count}, rsp={cmd, err, bytes_read, data[]} */
        if (buf_sz < 0x10cu) return;
        char fullpath[512];
        uint32_t offset = rd_u32_le(buf + 0x104);
        uint32_t count = rd_u32_le(buf + 0x108);
        if (!sfs_build_path(part, buf + 0x04, fullpath, sizeof(fullpath))) {
            wr_u32_le(buf + 0x00, cmd);
            wr_i32_le(buf + 0x04, EINVAL);
            wr_u32_le(buf + 0x08, 0u);
            return;
        }
        if (0x0cu + (size_t)count > buf_sz) {
            wr_u32_le(buf + 0x00, cmd);
            wr_i32_le(buf + 0x04, E2BIG);
            wr_u32_le(buf + 0x08, 0u);
            return;
        }

        int fd = open(fullpath, O_RDONLY | O_CLOEXEC);
        if (fd < 0) {
            int err = errno > 0 ? errno : EIO;
            wr_u32_le(buf + 0x00, cmd);
            wr_i32_le(buf + 0x04, err);
            wr_u32_le(buf + 0x08, 0u);
            return;
        }

        size_t total = 0;
        int err = 0;
        while (total < (size_t)count) {
            ssize_t r = pread(fd, buf + 0x0c + total, (size_t)count - total,
                              (off_t)offset + (off_t)total);
            if (r < 0) {
                if (errno == EINTR) continue;
                err = errno > 0 ? errno : EIO;
                break;
            }
            if (r == 0) break;
            total += (size_t)r;
        }
        close(fd);

        wr_u32_le(buf + 0x00, cmd);
        wr_i32_le(buf + 0x04, err);
        wr_u32_le(buf + 0x08, (uint32_t)total);
        return;
    }

    if (op == 1u) {
        /* FILE_WRITE: req={cmd, path[256], offset, count, backup, data[]}, rsp={cmd, err, written} */
        if (buf_sz < 0x110u) return;
        char fullpath[512];
        uint32_t offset = rd_u32_le(buf + 0x104);
        uint32_t count = rd_u32_le(buf + 0x108);
        uint32_t backup_flag = rd_u32_le(buf + 0x10c);
        if (!sfs_build_path(part, buf + 0x04, fullpath, sizeof(fullpath))) {
            wr_u32_le(buf + 0x00, cmd);
            wr_i32_le(buf + 0x04, EINVAL);
            wr_u32_le(buf + 0x08, 0u);
            return;
        }
        if (0x110u + (size_t)count > buf_sz) {
            wr_u32_le(buf + 0x00, cmd);
            wr_i32_le(buf + 0x04, E2BIG);
            wr_u32_le(buf + 0x08, 0u);
            return;
        }

        if (backup_flag != 0u && part == 0u && access(fullpath, F_OK) == 0) {
            char bakpath[512];
            if (sfs_build_path(1u, buf + 0x04, bakpath, sizeof(bakpath))) {
                copy_backup_file(fullpath, bakpath);
            }
        }

        mkdir_parents(fullpath);
        int open_flags = O_CREAT | O_WRONLY | O_CLOEXEC | (offset == 0u ? O_TRUNC : 0);
        int fd = open(fullpath, open_flags, 0600);
        if (fd < 0) {
            int err = errno > 0 ? errno : EIO;
            ALOGE("GPFILE write open('%s') failed: %s", fullpath, strerror(err));
            wr_u32_le(buf + 0x00, cmd);
            wr_i32_le(buf + 0x04, err);
            wr_u32_le(buf + 0x08, 0u);
            return;
        }

        size_t total = 0;
        int err = 0;
        while (total < (size_t)count) {
            ssize_t w = pwrite(fd, buf + 0x110 + total, (size_t)count - total,
                               (off_t)offset + (off_t)total);
            if (w < 0) {
                if (errno == EINTR) continue;
                err = errno > 0 ? errno : EIO;
                break;
            }
            total += (size_t)w;
        }
        fsync(fd);
        close(fd);

        wr_u32_le(buf + 0x00, cmd);
        wr_i32_le(buf + 0x04, err);
        wr_u32_le(buf + 0x08, (uint32_t)total);
        return;
    }

    if (op == 2u) {
        /* FILE_REMOVE: req={cmd, path[256]}, rsp={cmd, err} */
        if (buf_sz < 0x104u) return;
        char fullpath[512];
        if (!sfs_build_path(part, buf + 0x04, fullpath, sizeof(fullpath))) {
            wr_u32_le(buf + 0x00, cmd);
            wr_i32_le(buf + 0x04, EINVAL);
            return;
        }
        int err = (unlink(fullpath) == 0) ? 0 : (errno > 0 ? errno : EIO);
        wr_u32_le(buf + 0x00, cmd);
        wr_i32_le(buf + 0x04, err);
        return;
    }

    /* op == 3u: FILE_RENAME: req={cmd, from[256], to[256]}, rsp={cmd, err} */
    if (buf_sz < 0x204u) return;
    char full_from[512];
    char full_to[512];
    if (!sfs_build_path(part, buf + 0x04, full_from, sizeof(full_from)) ||
        !sfs_build_path(part, buf + 0x104, full_to, sizeof(full_to))) {
        wr_u32_le(buf + 0x00, cmd);
        wr_i32_le(buf + 0x04, EINVAL);
        return;
    }
    mkdir_parents(full_to);
    int err = (rename(full_from, full_to) == 0) ? 0 : (errno > 0 ? errno : EIO);
    wr_u32_le(buf + 0x00, cmd);
    wr_i32_le(buf + 0x04, err);
}

static void fs_ensure_fds_init(void) {
    if (!g_fs_fds_inited) {
        for (int i = 0; i < QSEE_FS_MAX_FDS; ++i) {
            g_fs_fds[i] = -1;
        }
        g_fs_fds_inited = true;
    }
}

static bool fs_build_path(const uint8_t *raw256, char *out, size_t out_sz) {
    char clean[256];
    memcpy(clean, raw256, 255);
    clean[255] = '\0';
    const char *rel = clean;
    while (*rel == '/') ++rel;
    uint32_t part = (strncmp(rel, "persist/", 8) == 0) ? 2u : 0u;
    return sfs_build_path(part, raw256, out, out_sz);
}

static int32_t fs_alloc_vfd(int host_fd) {
    fs_ensure_fds_init();
    for (int i = 0; i < QSEE_FS_MAX_FDS; ++i) {
        if (g_fs_fds[i] < 0) {
            g_fs_fds[i] = host_fd;
            return QSEE_FS_VFD_BASE + i;
        }
    }
    close(host_fd);
    g_fs_last_errno = EMFILE;
    return -1;
}

static int fs_lookup_vfd(int32_t vfd) {
    fs_ensure_fds_init();
    int idx = vfd - QSEE_FS_VFD_BASE;
    if (idx < 0 || idx >= QSEE_FS_MAX_FDS || g_fs_fds[idx] < 0) {
        g_fs_last_errno = EBADF;
        return -1;
    }
    return g_fs_fds[idx];
}

static int fs_translate_open_flags(int32_t qflags) {
    int acc = qflags & 3;
    int hflags = (acc == 1) ? O_WRONLY : ((acc == 2) ? O_RDWR : O_RDONLY);
    if (qflags & 0x0040) hflags |= O_CREAT;
    if (qflags & 0x0080) hflags |= O_EXCL;
    if (qflags & 0x0200) hflags |= O_TRUNC;
    if (qflags & 0x0400) hflags |= O_APPEND;
    hflags |= O_CLOEXEC;
    return hflags;
}

static void fs_pack_arm32_stat(uint8_t *dst96, const struct stat *st) {
    memset(dst96, 0, 0x60);
    wr_u64_le(dst96 + 0x00, (uint64_t)st->st_dev);
    wr_u32_le(dst96 + 0x0c, (uint32_t)st->st_ino);
    wr_u32_le(dst96 + 0x10, (uint32_t)st->st_mode);
    wr_u32_le(dst96 + 0x14, (uint32_t)st->st_nlink);
    wr_u32_le(dst96 + 0x18, (uint32_t)st->st_uid);
    wr_u32_le(dst96 + 0x1c, (uint32_t)st->st_gid);
    wr_u64_le(dst96 + 0x20, (uint64_t)st->st_rdev);
    wr_u64_le(dst96 + 0x30, (uint64_t)st->st_size);
    wr_u32_le(dst96 + 0x38, (uint32_t)st->st_blksize);
    wr_u64_le(dst96 + 0x40, (uint64_t)st->st_blocks);
    wr_u32_le(dst96 + 0x48, (uint32_t)st->st_atim.tv_sec);
    wr_u32_le(dst96 + 0x4c, (uint32_t)st->st_atim.tv_nsec);
    wr_u32_le(dst96 + 0x50, (uint32_t)st->st_mtim.tv_sec);
    wr_u32_le(dst96 + 0x54, (uint32_t)st->st_mtim.tv_nsec);
    wr_u32_le(dst96 + 0x58, (uint32_t)st->st_ctim.tv_sec);
    wr_u32_le(dst96 + 0x5c, (uint32_t)st->st_ctim.tv_nsec);
}

static void handle_fs_listener(uint8_t *buf, size_t buf_sz) {
    if (buf_sz < 8u) return;
    uint32_t cmd = rd_u32_le(buf);

    switch (cmd) {
        case 0x202u: /* open */
        case 0x203u: { /* openat */
            size_t path_off = (cmd == 0x202u) ? 0x04u : 0x08u;
            size_t flag_off = (cmd == 0x202u) ? 0x104u : 0x108u;
            if (buf_sz < flag_off + 4u) return;
            char fullpath[512];
            int32_t qflags = rd_i32_le(buf + flag_off);
            if (!fs_build_path(buf + path_off, fullpath, sizeof(fullpath))) {
                g_fs_last_errno = EINVAL;
                wr_u32_le(buf + 0x00, cmd);
                wr_i32_le(buf + 0x04, -1);
                return;
            }
            int hflags = fs_translate_open_flags(qflags);
            if (hflags & O_CREAT) {
                mkdir_parents(fullpath);
            }
            int fd = open(fullpath, hflags, 0600);
            int32_t vfd = -1;
            if (fd < 0) {
                g_fs_last_errno = (errno > 0) ? errno : EIO;
            } else {
                vfd = fs_alloc_vfd(fd);
            }
            wr_u32_le(buf + 0x00, cmd);
            wr_i32_le(buf + 0x04, vfd);
            return;
        }
        case 0x204u: { /* unlinkat */
            if (buf_sz < 0x10cu) return;
            char fullpath[512];
            int32_t flags = rd_i32_le(buf + 0x108);
            if (!fs_build_path(buf + 0x08, fullpath, sizeof(fullpath))) {
                g_fs_last_errno = EINVAL;
                wr_u32_le(buf + 0x00, cmd);
                wr_i32_le(buf + 0x04, -1);
                return;
            }
            int rc = (flags & 0x200) ? rmdir(fullpath) : unlink(fullpath);
            if (rc != 0) g_fs_last_errno = (errno > 0) ? errno : EIO;
            wr_u32_le(buf + 0x00, cmd);
            wr_i32_le(buf + 0x04, rc == 0 ? 0 : -1);
            return;
        }
        case 0x205u: { /* fcntl */
            if (buf_sz < 0x0cu) return;
            int32_t vfd = rd_i32_le(buf + 0x04);
            int32_t fcmd = rd_i32_le(buf + 0x08);
            int fd = fs_lookup_vfd(vfd);
            int rc = (fd < 0) ? -1 : ((fcmd == F_GETFL) ? fcntl(fd, F_GETFL) : 0);
            if (fd >= 0 && rc < 0) g_fs_last_errno = (errno > 0) ? errno : EIO;
            wr_u32_le(buf + 0x00, cmd);
            wr_i32_le(buf + 0x04, rc < 0 ? -1 : rc);
            return;
        }
        case 0x206u: { /* creat */
            if (buf_sz < 0x108u) return;
            char fullpath[512];
            if (!fs_build_path(buf + 0x04, fullpath, sizeof(fullpath))) {
                g_fs_last_errno = EINVAL;
                wr_u32_le(buf + 0x00, cmd);
                wr_i32_le(buf + 0x04, -1);
                return;
            }
            mkdir_parents(fullpath);
            int fd = open(fullpath, O_CREAT | O_WRONLY | O_TRUNC | O_CLOEXEC, 0600);
            int32_t vfd = -1;
            if (fd < 0) {
                g_fs_last_errno = (errno > 0) ? errno : EIO;
            } else {
                vfd = fs_alloc_vfd(fd);
            }
            wr_u32_le(buf + 0x00, cmd);
            wr_i32_le(buf + 0x04, vfd);
            return;
        }
        case 0x207u: { /* read: rsp={cmd, data[0x4e20], int32_t bytes_read} */
            if (buf_sz < 0x4e28u) return;
            int32_t vfd = rd_i32_le(buf + 0x04);
            uint32_t count = rd_u32_le(buf + 0x08);
            if (count > QSEE_FS_RW_MAX_DATA) count = QSEE_FS_RW_MAX_DATA;
            int fd = fs_lookup_vfd(vfd);
            memset(buf + 0x04, 0, QSEE_FS_RW_MAX_DATA);
            int32_t ret = -1;
            if (fd >= 0) {
                ssize_t r;
                do {
                    r = read(fd, buf + 0x04, count);
                } while (r < 0 && errno == EINTR);
                if (r < 0) {
                    g_fs_last_errno = (errno > 0) ? errno : EIO;
                } else {
                    ret = (int32_t)r;
                }
            }
            wr_u32_le(buf + 0x00, cmd);
            wr_i32_le(buf + 0x4e24, ret);
            return;
        }
        case 0x208u: { /* write: req={cmd, vfd, data[0x4e20], uint32_t count} */
            if (buf_sz < 0x4e2cu) return;
            int32_t vfd = rd_i32_le(buf + 0x04);
            uint32_t count = rd_u32_le(buf + 0x4e28);
            int fd = fs_lookup_vfd(vfd);
            int32_t ret = -1;
            if (count > QSEE_FS_RW_MAX_DATA) {
                g_fs_last_errno = EINVAL;
            } else if (fd >= 0) {
                size_t total = 0;
                while (total < (size_t)count) {
                    ssize_t w = write(fd, buf + 0x08 + total, (size_t)count - total);
                    if (w < 0) {
                        if (errno == EINTR) continue;
                        g_fs_last_errno = (errno > 0) ? errno : EIO;
                        break;
                    }
                    total += (size_t)w;
                }
                if (total == (size_t)count || total > 0) {
                    ret = (int32_t)total;
                }
            }
            wr_u32_le(buf + 0x00, cmd);
            wr_i32_le(buf + 0x04, ret);
            return;
        }
        case 0x209u: { /* close */
            int32_t vfd = rd_i32_le(buf + 0x04);
            int fd = fs_lookup_vfd(vfd);
            int32_t ret = -1;
            if (fd >= 0) {
                g_fs_fds[vfd - QSEE_FS_VFD_BASE] = -1;
                if (close(fd) == 0) {
                    ret = 0;
                } else {
                    g_fs_last_errno = (errno > 0) ? errno : EIO;
                }
            }
            wr_u32_le(buf + 0x00, cmd);
            wr_i32_le(buf + 0x04, ret);
            return;
        }
        case 0x20au: { /* lseek */
            if (buf_sz < 0x10u) return;
            int32_t vfd = rd_i32_le(buf + 0x04);
            int32_t offset = rd_i32_le(buf + 0x08);
            int32_t whence = rd_i32_le(buf + 0x0c);
            int fd = fs_lookup_vfd(vfd);
            int32_t ret = -1;
            if (fd >= 0) {
                int hwhence = (whence == 1) ? SEEK_CUR : ((whence == 2) ? SEEK_END : SEEK_SET);
                off_t pos = lseek(fd, (off_t)offset, hwhence);
                if (pos < 0) {
                    g_fs_last_errno = (errno > 0) ? errno : EIO;
                } else {
                    ret = (int32_t)pos;
                }
            }
            wr_u32_le(buf + 0x00, cmd);
            wr_i32_le(buf + 0x04, ret);
            return;
        }
        case 0x20cu: /* unlink */
        case 0x20du: /* rmdir */
        case 0x213u: { /* remove */
            if (buf_sz < 0x104u) return;
            char fullpath[512];
            if (!fs_build_path(buf + 0x04, fullpath, sizeof(fullpath))) {
                g_fs_last_errno = EINVAL;
                wr_u32_le(buf + 0x00, cmd);
                wr_i32_le(buf + 0x04, -1);
                return;
            }
            int rc = (cmd == 0x20cu) ? unlink(fullpath)
                                     : ((cmd == 0x20du) ? rmdir(fullpath) : remove(fullpath));
            if (rc != 0) g_fs_last_errno = (errno > 0) ? errno : EIO;
            wr_u32_le(buf + 0x00, cmd);
            wr_i32_le(buf + 0x04, rc == 0 ? 0 : -1);
            return;
        }
        case 0x20eu: { /* fstat */
            if (buf_sz < 0x68u) return;
            int32_t vfd = rd_i32_le(buf + 0x04);
            int fd = fs_lookup_vfd(vfd);
            struct stat st;
            int32_t ret = -1;
            memset(buf + 0x04, 0, 0x60);
            if (fd >= 0) {
                if (fstat(fd, &st) == 0) {
                    fs_pack_arm32_stat(buf + 0x04, &st);
                    ret = 0;
                } else {
                    g_fs_last_errno = (errno > 0) ? errno : EIO;
                }
            }
            wr_u32_le(buf + 0x00, cmd);
            wr_i32_le(buf + 0x64, ret);
            return;
        }
        case 0x20fu: { /* lstat */
            if (buf_sz < 0x104u) return;
            char fullpath[512];
            struct stat st;
            int32_t ret = -1;
            bool ok_path = fs_build_path(buf + 0x04, fullpath, sizeof(fullpath));
            memset(buf + 0x04, 0, 0x60);
            if (!ok_path) {
                g_fs_last_errno = EINVAL;
            } else if (lstat(fullpath, &st) == 0) {
                fs_pack_arm32_stat(buf + 0x04, &st);
                ret = 0;
            } else {
                g_fs_last_errno = (errno > 0) ? errno : EIO;
            }
            wr_u32_le(buf + 0x00, cmd);
            wr_i32_le(buf + 0x64, ret);
            return;
        }
        case 0x210u: { /* mkdir */
            if (buf_sz < 0x108u) return;
            char fullpath[512];
            if (!fs_build_path(buf + 0x04, fullpath, sizeof(fullpath))) {
                g_fs_last_errno = EINVAL;
                wr_u32_le(buf + 0x00, cmd);
                wr_i32_le(buf + 0x04, -1);
                return;
            }
            mkdir_parents(fullpath);
            int rc = mkdir(fullpath, 0700);
            if (rc != 0 && errno == EEXIST) {
                rc = 0;
            } else if (rc != 0) {
                g_fs_last_errno = (errno > 0) ? errno : EIO;
            }
            wr_u32_le(buf + 0x00, cmd);
            wr_i32_le(buf + 0x04, rc == 0 ? 0 : -1);
            return;
        }
        case 0x211u: { /* testdir */
            if (buf_sz < 0x104u) return;
            char fullpath[512];
            struct stat st;
            int32_t ret = -1;
            if (!fs_build_path(buf + 0x04, fullpath, sizeof(fullpath))) {
                g_fs_last_errno = EINVAL;
            } else if (stat(fullpath, &st) == 0 && S_ISDIR(st.st_mode)) {
                ret = 0;
            } else {
                g_fs_last_errno = ENOENT;
            }
            wr_u32_le(buf + 0x00, cmd);
            wr_i32_le(buf + 0x04, ret);
            return;
        }
        case 0x214u: { /* file_dir_chown_chmod */
            wr_u32_le(buf + 0x00, cmd);
            wr_i32_le(buf + 0x04, 0);
            return;
        }
        case 0x21cu: { /* file_get_errno */
            wr_u32_le(buf + 0x00, cmd);
            wr_i32_le(buf + 0x04, g_fs_last_errno);
            return;
        }
        default:
            ALOGW("Unhandled QSEE FS cmd=0x%x", cmd);
            g_fs_last_errno = ENOSYS;
            wr_u32_le(buf + 0x00, cmd);
            wr_i32_le(buf + 0x04, -1);
            return;
    }
}

static void handle_time_listener(uint8_t *buf, size_t buf_sz) {
    if (buf_sz < 64) return;
    uint32_t cmd = rd_u32_le(buf);
    memset(buf, 0, 64);
    wr_u32_le(buf + 0x00, cmd);

    struct timespec ts = {0, 0};
    clock_gettime(CLOCK_REALTIME, &ts);

    if (cmd == 0x302u) {
        wr_u32_le(buf + 0x04, (uint32_t)ts.tv_sec);
        wr_u32_le(buf + 0x08, (uint32_t)(ts.tv_nsec / 1000000L));
        wr_i32_le(buf + 0x0c, 0);
    } else if (cmd == 0x303u) {
        struct tm tmv;
        memset(&tmv, 0, sizeof(tmv));
        gmtime_r(&ts.tv_sec, &tmv);
        wr_i32_le(buf + 0x04, tmv.tm_sec);
        wr_i32_le(buf + 0x08, tmv.tm_min);
        wr_i32_le(buf + 0x0c, tmv.tm_hour);
        wr_i32_le(buf + 0x10, tmv.tm_mday);
        wr_i32_le(buf + 0x14, tmv.tm_mon);
        wr_i32_le(buf + 0x18, tmv.tm_year);
        wr_i32_le(buf + 0x1c, tmv.tm_wday);
        wr_i32_le(buf + 0x20, tmv.tm_yday);
        wr_i32_le(buf + 0x24, tmv.tm_isdst);
        wr_i32_le(buf + 0x28, 0);
    } else if (cmd == 0x304u) {
        uint64_t ms = (uint64_t)ts.tv_sec * 1000ULL + (uint64_t)(ts.tv_nsec / 1000000L);
        wr_u32_le(buf + 0x04, (uint32_t)ms);
        wr_i32_le(buf + 0x08, 0);
    } else {
        wr_i32_le(buf + 0x04, 0);
    }
}

static void *qsee_supplicant_thread(void *arg) {
    (void)arg;
    uint8_t recv_raw[sizeof(struct tee_iocl_supp_recv_arg) + 2 * sizeof(struct tee_ioctl_param)];
    uint8_t send_raw[sizeof(struct tee_iocl_supp_send_arg) + 1 * sizeof(struct tee_ioctl_param)];

    for (;;) {
        memset(recv_raw, 0, sizeof(recv_raw));
        struct tee_iocl_supp_recv_arg *rarg = (struct tee_iocl_supp_recv_arg *)recv_raw;
        struct tee_ioctl_param *rparams = (struct tee_ioctl_param *)(rarg + 1);
        rarg->num_params = 2;
        rparams[0].attr = TEE_IOCTL_PARAM_ATTR_TYPE_NONE;
        rparams[1].attr = TEE_IOCTL_PARAM_ATTR_TYPE_NONE;

        struct tee_ioctl_buf_data rbuf = {
            .buf_ptr = (uintptr_t)recv_raw,
            .buf_len = sizeof(recv_raw),
        };
        if (ioctl(g_supp_fd, TEE_IOC_SUPPL_RECV, &rbuf) < 0) {
            if (errno == EINTR) continue;
            ALOGE("TEE_IOC_SUPPL_RECV failed: %s", strerror(errno));
            usleep(50000);
            continue;
        }

        uint64_t req_gen = rparams[0].a;
        uint32_t listener_id = rarg->func;
        uint32_t status = 0;

        struct QseeListenerSlot *slot = NULL;
        for (size_t i = 0; i < sizeof(g_listeners) / sizeof(g_listeners[0]); ++i) {
            if (g_listeners[i].active && g_listeners[i].id == listener_id) {
                slot = &g_listeners[i];
                break;
            }
        }

        if (!slot) {
            ALOGW("Unhandled QSEE listener request id=0x%x", listener_id);
            status = 1;
        } else if (listener_id == QSEE_LISTENER_ID_GPFILE) {
            handle_gpfile_listener(slot->va, slot->sz);
        } else if (listener_id == QSEE_LISTENER_ID_TIME) {
            handle_time_listener(slot->va, slot->sz);
        } else if (listener_id == QSEE_LISTENER_ID_FS) {
            handle_fs_listener(slot->va, slot->sz);
        } else {
            status = 1;
        }

        memset(send_raw, 0, sizeof(send_raw));
        struct tee_iocl_supp_send_arg *sarg = (struct tee_iocl_supp_send_arg *)send_raw;
        struct tee_ioctl_param *sparams = (struct tee_ioctl_param *)(sarg + 1);
        sarg->ret = status;
        sarg->num_params = 1;
        sparams[0].attr = TEE_IOCTL_PARAM_ATTR_TYPE_VALUE_OUTPUT;
        sparams[0].a = req_gen;

        struct tee_ioctl_buf_data sbuf = {
            .buf_ptr = (uintptr_t)send_raw,
            .buf_len = sizeof(send_raw),
        };
        while (ioctl(g_supp_fd, TEE_IOC_SUPPL_SEND, &sbuf) < 0) {
            if (errno == EINTR) continue;
            ALOGE("TEE_IOC_SUPPL_SEND failed (id=0x%x gen=%llu): %s",
                  listener_id, (unsigned long long)req_gen, strerror(errno));
            break;
        }
    }
    return NULL;
}

static bool register_qsee_listener(int supp_fd, uint32_t id, size_t sb_size,
                                   struct QseeListenerSlot *slot) {
    memset(slot, 0, sizeof(*slot));
    slot->id = id;
    void *va = NULL;
    size_t sz = 0;
    int32_t shm_id = 0;
    int shm_fd = alloc_tee_shm(supp_fd, sb_size, &shm_id, &va, &sz);
    if (shm_fd < 0) {
        ALOGE("Listener 0x%x shm alloc failed: %d", id, shm_fd);
        return false;
    }
    memset(va, 0, sz);

    uint8_t raw[sizeof(struct tee_ioctl_open_session_arg) + 2 * sizeof(struct tee_ioctl_param)];
    memset(raw, 0, sizeof(raw));
    struct tee_ioctl_open_session_arg *arg = (struct tee_ioctl_open_session_arg *)raw;
    struct tee_ioctl_param *params = (struct tee_ioctl_param *)(arg + 1);
    arg->num_params = 2;
    params[0].attr = TEE_IOCTL_PARAM_ATTR_TYPE_VALUE_INPUT;
    params[0].a = id;
    params[1].attr = TEE_IOCTL_PARAM_ATTR_TYPE_MEMREF_INOUT;
    params[1].a = 0;
    params[1].b = sz;
    params[1].c = (uint64_t)shm_id;

    struct tee_ioctl_buf_data buf = {
        .buf_ptr = (uintptr_t)raw,
        .buf_len = sizeof(raw),
    };
    if (ioctl(supp_fd, TEE_IOC_OPEN_SESSION, &buf) < 0 || arg->ret != 0) {
        ALOGE("Failed to register QSEE listener 0x%x: errno=%d ret=0x%x", id, errno, arg->ret);
        munmap(va, sz);
        close(shm_fd);
        return false;
    }

    slot->shm_fd = shm_fd;
    slot->shm_id = shm_id;
    slot->va = (uint8_t *)va;
    slot->sz = sz;
    slot->session = arg->session;
    slot->active = true;
    ALOGI("Registered QSEE listener 0x%x (session=%u, sb=%zu)", id, arg->session, sz);
    return true;
}

static void ensure_qsee_supplicant(void) {
    pthread_mutex_lock(&g_supp_lock);
    if (g_supp_started) {
        pthread_mutex_unlock(&g_supp_lock);
        return;
    }

    mkdir(SFS_BASE_DIR, 0700);
    int fd = open("/dev/teepriv0", O_RDWR | O_CLOEXEC);
    if (fd < 0) {
        ALOGE("Supplicant open('/dev/teepriv0') failed: %s", strerror(errno));
        pthread_mutex_unlock(&g_supp_lock);
        return;
    }

    bool ok_gp = register_qsee_listener(fd, QSEE_LISTENER_ID_GPFILE, QSEE_GPFILE_BUF_SIZE,
                                        &g_listeners[0]);
    bool ok_tm = register_qsee_listener(fd, QSEE_LISTENER_ID_TIME, QSEE_TIME_BUF_SIZE,
                                        &g_listeners[1]);
    bool ok_fs = register_qsee_listener(fd, QSEE_LISTENER_ID_FS, QSEE_FS_BUF_SIZE,
                                        &g_listeners[2]);
    if (!ok_gp || !ok_tm || !ok_fs) {
        ALOGE("Incomplete QSEE listener registration (gp=%d tm=%d fs=%d), retrying later",
              ok_gp, ok_tm, ok_fs);
        for (size_t i = 0; i < sizeof(g_listeners) / sizeof(g_listeners[0]); ++i) {
            if (g_listeners[i].active) {
                if (g_listeners[i].va && g_listeners[i].sz) {
                    munmap(g_listeners[i].va, g_listeners[i].sz);
                }
                if (g_listeners[i].shm_fd >= 0) {
                    close(g_listeners[i].shm_fd);
                }
                memset(&g_listeners[i], 0, sizeof(g_listeners[i]));
            }
        }
        close(fd);
        pthread_mutex_unlock(&g_supp_lock);
        return;
    }

    g_supp_fd = fd;
    pthread_t tid;
    pthread_attr_t attr;
    pthread_attr_init(&attr);
    pthread_attr_setdetachstate(&attr, PTHREAD_CREATE_DETACHED);
    if (pthread_create(&tid, &attr, qsee_supplicant_thread, NULL) == 0) {
        g_supp_started = true;
    } else {
        ALOGE("Failed to spawn QSEE supplicant thread");
    }
    pthread_attr_destroy(&attr);
    pthread_mutex_unlock(&g_supp_lock);
}

static int try_open_app_session(int fd, const char *fname, uint32_t *out_session) {
    int32_t name_id = 0;
    void *name_va = NULL;
    size_t name_alloc_sz = 0;
    int name_fd = alloc_tee_shm(fd, 4096, &name_id, &name_va, &name_alloc_sz);
    if (name_fd < 0) return name_fd;

    size_t slen = strlen(fname);
    memset(name_va, 0, name_alloc_sz);
    memcpy(name_va, fname, slen);

    uint8_t raw[sizeof(struct tee_ioctl_open_session_arg) + sizeof(struct tee_ioctl_param)];
    int rc = -EINVAL;

    for (int with_nul = 0; with_nul <= 1; ++with_nul) {
        memset(raw, 0, sizeof(raw));
        struct tee_ioctl_open_session_arg *arg = (struct tee_ioctl_open_session_arg *)raw;
        struct tee_ioctl_param *param = (struct tee_ioctl_param *)(arg + 1);
        arg->num_params = 1;
        param[0].attr = TEE_IOCTL_PARAM_ATTR_TYPE_MEMREF_INPUT;
        param[0].a = 0;
        param[0].b = slen + (size_t)with_nul;
        param[0].c = (uint64_t)name_id;

        struct tee_ioctl_buf_data buf = {
            .buf_ptr = (uintptr_t)raw,
            .buf_len = sizeof(raw),
        };
        if (ioctl(fd, TEE_IOC_OPEN_SESSION, &buf) == 0 && arg->ret == 0) {
            *out_session = arg->session;
            rc = 0;
            break;
        }
        rc = -errno;
        if (rc != -EINVAL) break;
    }

    munmap(name_va, name_alloc_sz);
    close(name_fd);
    return rc;
}

static void pin_loaded_ta_locked(const char *fname, int priv_fd, uint32_t load_sess) {
    for (size_t i = 0; i < sizeof(g_pinned_tas) / sizeof(g_pinned_tas[0]); ++i) {
        if (g_pinned_tas[i].active && strcmp(g_pinned_tas[i].name, fname) == 0) {
            close(priv_fd);
            return;
        }
    }
    for (size_t i = 0; i < sizeof(g_pinned_tas) / sizeof(g_pinned_tas[0]); ++i) {
        if (!g_pinned_tas[i].active) {
            snprintf(g_pinned_tas[i].name, sizeof(g_pinned_tas[i].name), "%s", fname);
            g_pinned_tas[i].priv_fd = priv_fd;
            g_pinned_tas[i].load_session = load_sess;
            g_pinned_tas[i].active = true;
            ALOGI("Pinned QSEE TA '%s' resident in TZ (load_session=%u)", fname, load_sess);
            return;
        }
    }
    close(priv_fd);
}

int QSEECom_start_app(struct QSEECom_handle **clnt_handle, const char *path,
                      const char *fname, uint32_t sb_size) {
    (void)path;
    if (!clnt_handle || !fname) return -EINVAL;

    ensure_qsee_supplicant();

    pthread_mutex_lock(&g_ta_lock);

    int tee_fd = open("/dev/tee0", O_RDWR | O_CLOEXEC);
    if (tee_fd < 0) {
        int err = -errno;
        ALOGE("Failed to open /dev/tee0: %s", strerror(-err));
        pthread_mutex_unlock(&g_ta_lock);
        return err;
    }

    uint32_t session_id = 0;
    int rc = try_open_app_session(tee_fd, fname, &session_id);
    if (rc < 0) {
        int priv_fd = open("/dev/teepriv0", O_RDWR | O_CLOEXEC);
        if (priv_fd < 0) {
            int err = -errno;
            ALOGE("Failed to open /dev/teepriv0 to load '%s': %s", fname, strerror(-err));
            close(tee_fd);
            pthread_mutex_unlock(&g_ta_lock);
            return err;
        }
        uint32_t load_sess = 0;
        int lrc = try_open_app_session(priv_fd, fname, &load_sess);
        if (lrc < 0) {
            ALOGE("Failed to load TA '%s' via /dev/teepriv0: %d", fname, lrc);
            close(priv_fd);
            close(tee_fd);
            pthread_mutex_unlock(&g_ta_lock);
            return lrc;
        }
        rc = try_open_app_session(tee_fd, fname, &session_id);
        if (rc < 0) {
            ALOGE("Failed to open /dev/tee0 session after loading '%s': %d", fname, rc);
            close(priv_fd);
            close(tee_fd);
            pthread_mutex_unlock(&g_ta_lock);
            return rc;
        }
        /* Keep TA resident across HAL reinit cycles to avoid CMA reload churn */
        pin_loaded_ta_locked(fname, priv_fd, load_sess);
    }

    size_t alloc_sb = (sb_size < 4096) ? 8192 : (((size_t)sb_size * 2 + 4095) & ~(size_t)4095);
    int32_t shm_id = 0;
    void *shm_va = NULL;
    size_t shm_sz = 0;
    int shm_fd = alloc_tee_shm(tee_fd, alloc_sb, &shm_id, &shm_va, &shm_sz);
    if (shm_fd < 0) {
        ALOGE("Failed to alloc TA '%s' sbuffer (%zu): %d", fname, alloc_sb, shm_fd);
        struct tee_ioctl_close_session_arg carg = { .session = session_id };
        ioctl(tee_fd, TEE_IOC_CLOSE_SESSION, &carg);
        close(tee_fd);
        pthread_mutex_unlock(&g_ta_lock);
        return shm_fd;
    }
    memset(shm_va, 0, shm_sz);

    struct QSEECom_handle *h = (struct QSEECom_handle *)calloc(1, sizeof(*h));
    if (!h) {
        munmap(shm_va, shm_sz);
        close(shm_fd);
        struct tee_ioctl_close_session_arg carg = { .session = session_id };
        ioctl(tee_fd, TEE_IOC_CLOSE_SESSION, &carg);
        close(tee_fd);
        pthread_mutex_unlock(&g_ta_lock);
        return -ENOMEM;
    }
    pthread_mutex_init(&h->invoke_lock, NULL);
    for (int i = 0; i < 4; ++i) {
        h->patch_cache[i].shm_fd = -1;
    }
    h->ion_sbuffer = (unsigned char *)shm_va;
    h->sb_size = sb_size;
    h->tee_fd = tee_fd;
    h->session_id = session_id;
    h->shm_fd = shm_fd;
    h->shm_id = shm_id;
    h->shm_alloc_size = shm_sz;

    *clnt_handle = h;
    pthread_mutex_unlock(&g_ta_lock);
    ALOGI("Connected QSEE TA '%s' (session=%u, sb=%zu)", fname, session_id, shm_sz);
    return 0;
}

int QSEECom_shutdown_app(struct QSEECom_handle **clnt_handle) {
    pthread_mutex_lock(&g_ta_lock);
    if (!clnt_handle || !*clnt_handle) {
        pthread_mutex_unlock(&g_ta_lock);
        return 0;
    }
    struct QSEECom_handle *h = *clnt_handle;
    *clnt_handle = NULL;
    pthread_mutex_unlock(&g_ta_lock);

    pthread_mutex_lock(&h->invoke_lock);
    for (int i = 0; i < 4; ++i) {
        if (h->patch_cache[i].shm_va && h->patch_cache[i].shm_sz) {
            munmap(h->patch_cache[i].shm_va, h->patch_cache[i].shm_sz);
        }
        if (h->patch_cache[i].shm_fd >= 0) {
            close(h->patch_cache[i].shm_fd);
        }
        memset(&h->patch_cache[i], 0, sizeof(h->patch_cache[i]));
        h->patch_cache[i].shm_fd = -1;
    }
    if (h->ion_sbuffer && h->shm_alloc_size) {
        munmap(h->ion_sbuffer, h->shm_alloc_size);
    }
    if (h->shm_fd >= 0) close(h->shm_fd);
    if (h->tee_fd >= 0) {
        struct tee_ioctl_close_session_arg carg = { .session = h->session_id };
        ioctl(h->tee_fd, TEE_IOC_CLOSE_SESSION, &carg);
        close(h->tee_fd);
    }
    pthread_mutex_unlock(&h->invoke_lock);
    pthread_mutex_destroy(&h->invoke_lock);
    free(h);
    return 0;
}

int QSEECom_send_modified_cmd(struct QSEECom_handle *handle, void *send_buf,
                              uint32_t sbuf_len, void *resp_buf, uint32_t rbuf_len,
                              struct QSEECom_ion_fd_info *ifd_data) {
    if (!handle || !send_buf || !resp_buf || sbuf_len == 0 || rbuf_len == 0) {
        return -EINVAL;
    }

    pthread_mutex_lock(&handle->invoke_lock);

    uintptr_t base = (uintptr_t)handle->ion_sbuffer;
    uintptr_t sptr = (uintptr_t)send_buf;
    uintptr_t rptr = (uintptr_t)resp_buf;
    if (sptr < base || rptr < base ||
        (sptr - base) + sbuf_len > handle->shm_alloc_size ||
        (rptr - base) + rbuf_len > handle->shm_alloc_size) {
        ALOGE("send/resp buffer outside ion_sbuffer");
        pthread_mutex_unlock(&handle->invoke_lock);
        return -EINVAL;
    }

    struct PatchSlot {
        void *caller_va;
        size_t len;
        int32_t shm_id;
        void *shm_va;
        uint32_t cmd_off;
    } patches[4];
    memset(patches, 0, sizeof(patches));
    int num_patches = 0;

    if (ifd_data) {
        for (int i = 0; i < 4; ++i) {
            if (ifd_data->data[i].fd <= 0) continue;
            int cfd = ifd_data->data[i].fd;
            off_t flen = lseek(cfd, 0, SEEK_END);
            if (flen > 0) lseek(cfd, 0, SEEK_SET);
            if (flen <= 0) continue;

            void *cva = mmap(NULL, (size_t)flen, PROT_READ | PROT_WRITE, MAP_SHARED, cfd, 0);
            if (cva == MAP_FAILED) {
                ALOGE("Failed to mmap modified_cmd fd %d", cfd);
                goto cleanup_err;
            }

            struct QseePatchCache *pc = &handle->patch_cache[num_patches];
            if (pc->shm_fd < 0 || pc->shm_sz < (size_t)flen) {
                if (pc->shm_va && pc->shm_sz) munmap(pc->shm_va, pc->shm_sz);
                if (pc->shm_fd >= 0) close(pc->shm_fd);
                memset(pc, 0, sizeof(*pc));
                pc->shm_fd = -1;

                size_t want_sz = (size_t)flen;
                if (want_sz > (64u * 1024u) && want_sz < (384u * 1024u)) {
                    want_sz = 384u * 1024u;
                }
                int pfd = alloc_tee_shm(handle->tee_fd, want_sz, &pc->shm_id, &pc->shm_va,
                                        &pc->shm_sz);
                if (pfd < 0) {
                    ALOGE("Failed to alloc patch tee_shm (%zu): %d", want_sz, pfd);
                    munmap(cva, (size_t)flen);
                    goto cleanup_err;
                }
                pc->shm_fd = pfd;
            }

            memcpy(pc->shm_va, cva, (size_t)flen);
            patches[num_patches].caller_va = cva;
            patches[num_patches].len = (size_t)flen;
            patches[num_patches].shm_id = pc->shm_id;
            patches[num_patches].shm_va = pc->shm_va;
            patches[num_patches].cmd_off = ifd_data->data[i].cmd_buf_offset;
            ++num_patches;
        }
    }

    {
        size_t total_params = 2 + 2 * (size_t)num_patches;
        size_t raw_sz = sizeof(struct tee_ioctl_invoke_arg) +
                        total_params * sizeof(struct tee_ioctl_param);
        uint8_t raw[sizeof(struct tee_ioctl_invoke_arg) + 10 * sizeof(struct tee_ioctl_param)];
        memset(raw, 0, sizeof(raw));

        struct tee_ioctl_invoke_arg *arg = (struct tee_ioctl_invoke_arg *)raw;
        struct tee_ioctl_param *params = (struct tee_ioctl_param *)(arg + 1);
        arg->func = 0;
        arg->session = handle->session_id;
        arg->num_params = (uint32_t)total_params;

        params[0].attr = TEE_IOCTL_PARAM_ATTR_TYPE_MEMREF_INPUT;
        params[0].a = (uint64_t)(sptr - base);
        params[0].b = sbuf_len;
        params[0].c = (uint64_t)handle->shm_id;

        params[1].attr = TEE_IOCTL_PARAM_ATTR_TYPE_MEMREF_OUTPUT;
        params[1].a = (uint64_t)(rptr - base);
        params[1].b = rbuf_len;
        params[1].c = (uint64_t)handle->shm_id;

        for (int i = 0; i < num_patches; ++i) {
            params[2 + 2 * i].attr = TEE_IOCTL_PARAM_ATTR_TYPE_VALUE_INPUT;
            params[2 + 2 * i].a = patches[i].cmd_off;
            params[2 + 2 * i].b = 4;
            params[2 + 2 * i].c = 0;

            params[2 + 2 * i + 1].attr = TEE_IOCTL_PARAM_ATTR_TYPE_MEMREF_INOUT;
            params[2 + 2 * i + 1].a = 0;
            params[2 + 2 * i + 1].b = patches[i].len;
            params[2 + 2 * i + 1].c = (uint64_t)patches[i].shm_id;
        }

        struct tee_ioctl_buf_data buf = {
            .buf_ptr = (uintptr_t)raw,
            .buf_len = raw_sz,
        };
        int rc = ioctl(handle->tee_fd, TEE_IOC_INVOKE, &buf);
        if (rc < 0 || arg->ret != 0) {
            ALOGE("TEE_IOC_INVOKE failed: rc=%d errno=%d ret=0x%x", rc, errno, arg->ret);
            goto cleanup_err;
        }

        for (int i = 0; i < num_patches; ++i) {
            memcpy(patches[i].caller_va, patches[i].shm_va, patches[i].len);
            munmap(patches[i].caller_va, patches[i].len);
        }
        pthread_mutex_unlock(&handle->invoke_lock);
        return 0;
    }

cleanup_err:
    for (int i = 0; i < num_patches; ++i) {
        if (patches[i].caller_va) munmap(patches[i].caller_va, patches[i].len);
    }
    pthread_mutex_unlock(&handle->invoke_lock);
    return -EIO;
}

int QSEECom_send_cmd(struct QSEECom_handle *handle, void *send_buf,
                     uint32_t sbuf_len, void *resp_buf, uint32_t rbuf_len) {
    return QSEECom_send_modified_cmd(handle, send_buf, sbuf_len, resp_buf, rbuf_len, NULL);
}

int QSEECom_set_bandwidth(struct QSEECom_handle *handle, bool high) {
    (void)handle;
    (void)high;
    return 0;
}
