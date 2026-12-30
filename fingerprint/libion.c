// SPDX-FileCopyrightText: 2026 The LineageOS Project
// SPDX-License-Identifier: Apache-2.0

#include <errno.h>
#include <fcntl.h>
#include <linux/dma-heap.h>
#include <stddef.h>
#include <sys/ioctl.h>
#include <unistd.h>

int ion_open(void) {
    return open("/dev/dma_heap/system", O_RDONLY | O_CLOEXEC);
}

int ion_close(int fd) {
    return (fd >= 0) ? close(fd) : 0;
}

int ion_alloc_fd(int fd, size_t len, size_t align, unsigned int heap_mask, unsigned int flags,
                 int* handle_fd) {
    (void)align;
    (void)heap_mask;
    (void)flags;
    if (!handle_fd) return -EINVAL;

    int temp_fd = -1;
    if (fd < 0) {
        temp_fd = ion_open();
        if (temp_fd < 0) return -errno;
        fd = temp_fd;
    }

    size_t alloc_len = (len == 0) ? 4096 : ((len + 4095) & ~(size_t)4095);
    struct dma_heap_allocation_data data = {
            .len = alloc_len,
            .fd = 0,
            .fd_flags = O_RDWR | O_CLOEXEC,
            .heap_flags = 0,
    };

    int ret = ioctl(fd, DMA_HEAP_IOCTL_ALLOC, &data);
    int saved_err = errno;
    if (temp_fd >= 0) close(temp_fd);
    if (ret < 0) return -saved_err;

    *handle_fd = (int)data.fd;
    return 0;
}
