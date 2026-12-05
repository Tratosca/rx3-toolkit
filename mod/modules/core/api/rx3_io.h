/* SPDX-License-Identifier: MPL-2.0 */
#ifndef RX3_IO_H
#define RX3_IO_H

/* read() may return less than asked; a short file or an error gives -1. */
static inline int rx3_read_exactly(int fd, void *destination, size_t length)
{
    uint8_t *cursor = destination;
    while (length) {
        ssize_t got = read(fd, cursor, length > 0x100000u ? 0x100000u : length);
        if (got <= 0)
            return -1;
        cursor += got;
        length -= (size_t)got;
    }
    return 0;
}

/* Wait until no callback still holds a "readers active" count. */
static inline void rx3_wait_idle(const volatile unsigned int *counter)
{
    while (__atomic_load_n(counter, __ATOMIC_SEQ_CST))
        usleep(1000u);
}

#endif
