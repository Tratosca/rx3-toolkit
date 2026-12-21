/* SPDX-License-Identifier: MPL-2.0 */
#ifndef RX3_AUDIO_RING_H
#define RX3_AUDIO_RING_H
/* Shared between the mixer and one sender on the same ARM target. The mixer
 * owns head and lost, the reader owns tail and listening. Cursor subtraction
 * is unsigned and the frame capacity divides 2^32, including at wrap. */
#define AUDIO_CAPACITY 4096u
#define AUDIO_PACKET 256u
#define AUDIO_READY 0x52583341u
#define audio_load(p) __atomic_load_n((p), __ATOMIC_ACQUIRE)
#define audio_store(p,v) __atomic_store_n((p), (v), __ATOMIC_RELEASE)
struct audio_ring {
    unsigned int ready, rate, listening, head, tail, lost, last_frames;
    float samples[AUDIO_CAPACITY][2];
};
_Static_assert(sizeof(unsigned int) == 4 && sizeof(float) == 4 &&
               sizeof(short) == 2 && __atomic_always_lock_free(4, 0), "audio ABI");

/* Publish whole callbacks. A stalled or dead reader can fill the ring once,
 * but cannot force the mixer to wait, overwrite unread audio or retry. */
static inline void audio_capture(struct audio_ring *r, const void *stereo, unsigned int frames)
{
    if (!audio_load(&r->listening)) return;
    unsigned int head = audio_load(&r->head);
    unsigned int used = head - audio_load(&r->tail);
    if (frames > AUDIO_CAPACITY - used) {
        audio_store(&r->lost, audio_load(&r->lost) + 1u);
        return;
    }
    unsigned int at = head & (AUDIO_CAPACITY - 1u);
    unsigned int n = AUDIO_CAPACITY - at;
    if (n > frames) n = frames;
    unsigned int stride = sizeof(r->samples[0]);
    memcpy(r->samples + at, stereo, n * stride);
    if (n < frames)
        memcpy(r->samples, (const unsigned char *)stereo + n * stride, (frames - n) * stride);
    audio_store(&r->last_frames, frames);
    audio_store(&r->head, head + frames);
}

struct audio_packet {
    unsigned int sequence, count;
    short samples[AUDIO_PACKET][2];
};
static inline short audio_pcm(float value)
{
    if (value >= 1.0f) return 32767;
    if (value <= -1.0f) return -32768;
    if (value != value) return 0;
    return (short)(value * 32768.0f);
}

/* Never replay stale audio after an overrun. Allow ~23 ms at 44.1 kHz
 * or one complete mixer callback, whichever is larger. */
static inline int audio_read(struct audio_ring *r, struct audio_packet *p,
                             unsigned int *lost, unsigned int *sequence)
{
    unsigned int tail = audio_load(&r->tail);
    unsigned int head = audio_load(&r->head);
    unsigned int missed = audio_load(&r->lost);
    if (missed != *lost) {
        *lost = missed;
        ++*sequence;
        audio_store(&r->tail, head);
        return 0;
    }
    if (head == tail) return 0;
    unsigned int keep = audio_load(&r->last_frames);
    if (keep < 4u * AUDIO_PACKET) keep = 4u * AUDIO_PACKET;
    if (head - tail > keep) {
        tail = head - keep;
        ++*sequence;
    }
    p->sequence = (*sequence)++;
    p->count = head - tail < AUDIO_PACKET ? head - tail : AUDIO_PACKET;
    for (unsigned int i = 0; i < p->count; ++i) {
        const float *f = r->samples[(tail + i) & (AUDIO_CAPACITY - 1u)];
        p->samples[i][0] = audio_pcm(f[0]);
        p->samples[i][1] = audio_pcm(f[1]);
    }
    audio_store(&r->tail, tail + p->count);
    return 1;
}
#endif
