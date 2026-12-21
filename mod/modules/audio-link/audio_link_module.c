/* SPDX-License-Identifier: MPL-2.0 */
#include "../core/api/rx3_module_api.h"
#include "ring.h"

static struct audio_ring *ring;
_Static_assert(sizeof(struct rx3_stereo) == sizeof(ring->samples[0]), "master layout");

static void master(struct rx3_stereo *output, unsigned int frames)
{
    audio_capture(ring, output, frames);
}

static void format(unsigned int rate)
{
    if (ring && rate) audio_store(&ring->rate, rate);
}

static int configured(void)
{
    const char *dir = getenv("RX3_AUDIO_DIR");
    return dir && *dir;
}

static int attach(void)
{
    char path[256];
    const char *dir = getenv("RX3_AUDIO_DIR");
    unsigned int n = 0;
    if (!dir || !*dir) return 0;
    while (*dir) {
        if (n >= sizeof(path) - sizeof("/ring")) return 0;
        path[n++] = *dir++;
    }
    memcpy(path + n, "/ring", sizeof("/ring"));
    /* Allocate on the RAM filesystem before attaching the callback. Refuse
     * an existing file in case the launcher reuses a stale directory. */
    const int read_write = 2, exclusive = 0200, shared = 1;
    int fd = open(path, read_write | O_CREAT | exclusive, 0600);
    if (fd < 0) return 0;
    static const char zero[4096];
    for (n = sizeof(*ring); n;) {
        unsigned int bytes = n < sizeof(zero) ? n : sizeof(zero);
        if (write(fd, zero, bytes) != (ssize_t)bytes) {
            close(fd);
            return 0;
        }
        n -= bytes;
    }
    void *p = mmap(0, sizeof(*ring), PROT_READ | PROT_WRITE, shared, fd, 0);
    close(fd);
    if (p == MAP_FAILED) return 0;
    ring = p;
    memset(ring, 0, sizeof(*ring));
    format(44100u);
    if (!rx3_on_master(master)) return 0;
    audio_store(&ring->ready, AUDIO_READY);
    return 1;
}

static void stop(void)
{
    if (!ring) return;
    audio_store(&ring->ready, 0u);
    /* The core releases the master callback and drains it before stop. */
    munmap(ring, sizeof(*ring));
    ring = 0;
}

static int start(void)
{
    /* A failed start rolls back every module. Monitoring is optional even
       when the master stage or shared memory is unavailable. */
    if (!attach()) {
        stop();
        rx3_framework->log_line("audio-link: master unavailable, monitor disabled");
    }
    return 1;
}

RX3_MODULE(rx3_audio_link_module,
    .name = "audio-link", .configured = configured,
    .start = start, .stop = stop, .audio_started = format);
