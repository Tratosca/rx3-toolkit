/* SPDX-License-Identifier: MPL-2.0 */
#ifndef RX3_REC_COPY_H
#define RX3_REC_COPY_H
/* The second file of a USB1+2 recording. rbp's recorder thread is the only
 * producer: it hands over each block it has written to USB2 and never waits.
 * One thread of ours is the only consumer: it owns the file on USB1, so a slow
 * or missing drive cannot hold up the recording on USB2. The two share a ring
 * and a list of marks, both free-running counters; no lock.
 *
 * The file is rbp's own: its 116-byte header with our sizes and number,
 * RECTMP.WAV while it is written, then RECnnn.WAV. A number already on the
 * drive is skipped, never replaced. */
#define REC_HEADER 116u
#define REC_HEADER_RIFF 4u          /* file size less 8 */
#define REC_HEADER_NUMBER 59u       /* the three digits of the title REC001 */
#define REC_HEADER_DATA 112u        /* bytes of audio */
#define REC_RING 0x200000u          /* 11.8 s at 44.1 kHz, a power of two */
#define REC_BATCH 0x10000u
#define REC_SYNC (44100u * 4u * 5u) /* what a pulled drive can lose: 5 s */
#define REC_MARKS 8u
#define REC_LAST 999
#define REC_MARGIN 32000000ull      /* rbp leaves as much free */
#define REC_DIRECTORY 64u

struct rec_mark { uint32_t at; int number; };   /* number 0 ends the file */
enum rec_revoke { REC_KEPT, REC_REVOKED, REC_RELEASED };
struct rec_copy {
    uint8_t *ring;
    uint32_t written, read;
    struct rec_mark marks[REC_MARKS];
    uint32_t marks_written, marks_read;
    unsigned int open;              /* producer: a recording is being copied */
    unsigned int busy;              /* consumer: a file is open */
    unsigned int revoked;           /* enum rec_revoke: the drive is leaving */
    uint32_t dropped;
    uint8_t header[REC_HEADER];
    char directory[REC_DIRECTORY];
    /* The consumer's own. */
    int fd, number;
    uint32_t bytes, synced;
    uint64_t room;
};
/* Bytes free on the drive that holds `directory`; 0 when it is gone. */
static uint64_t rec_free_bytes(const char *directory);
static void rec_log(const char *line, int number);

#define REC_LOAD(field) __atomic_load_n(&(field), __ATOMIC_SEQ_CST)
#define REC_STORE(field, value) __atomic_store_n(&(field), (value), __ATOMIC_SEQ_CST)

/* --- producer: rbp's recorder thread --- */

/* One mark stays free while a recording is open, for the one that ends it. */
static int rec_mark(struct rec_copy *c, int number)
{
    uint32_t used = c->marks_written - REC_LOAD(c->marks_read);
    if (used + (number ? 1u : 0u) >= REC_MARKS) return 0;
    struct rec_mark *mark = &c->marks[c->marks_written % REC_MARKS];
    mark->at = c->written;
    mark->number = number;
    REC_STORE(c->marks_written, c->marks_written + 1u);
    return 1;
}
/* rbp opened file `number`: a recording starts, or TRACK MARK splits it. */
static int rec_begin(struct rec_copy *c, int number)
{
    unsigned int revoked = REC_LOAD(c->revoked);
    if (!c->open) {
        if (revoked == REC_REVOKED) return 0;    /* the last file is closing */
        unsigned int released = REC_RELEASED;    /* never undoes a new revoke */
        __atomic_compare_exchange_n(&c->revoked, &released, REC_KEPT, 0,
                                    __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST);
    } else if (revoked) {
        return 0;
    }
    if (!rec_mark(c, number)) return 0;
    REC_STORE(c->open, 1u);
    return 1;
}
static void rec_push(struct rec_copy *c, const uint8_t *pcm, uint32_t bytes)
{
    if (!c->open || REC_LOAD(c->revoked)) return;
    if (REC_RING - (c->written - REC_LOAD(c->read)) < bytes) {
        c->dropped += bytes;
        return;
    }
    uint32_t offset = c->written % REC_RING, head = REC_RING - offset;
    if (head > bytes) head = bytes;
    memcpy(c->ring + offset, pcm, head);
    memcpy(c->ring, pcm + head, bytes - head);
    REC_STORE(c->written, c->written + bytes);
}
static void rec_end(struct rec_copy *c)
{
    if (!c->open) return;
    if (!REC_LOAD(c->revoked)) (void)rec_mark(c, 0);
    REC_STORE(c->open, 0u);
}

/* --- consumer: our thread --- */

static void rec_path(const struct rec_copy *c, char *out, int number)
{
    static const char temporary[] = "/RECTMP.WAV";
    unsigned int length = 0;
    while (c->directory[length]) { out[length] = c->directory[length]; length++; }
    memcpy(out + length, temporary, sizeof(temporary));
    if (number) {
        out[length + 4u] = (char)('0' + number / 100);
        out[length + 5u] = (char)('0' + number / 10 % 10);
        out[length + 6u] = (char)('0' + number % 10);
    }
}
static int rec_write(int fd, const uint8_t *from, uint32_t bytes)
{
    while (bytes) {
        ssize_t done = write(fd, from, bytes);
        if (done <= 0) return 0;
        from += done;
        bytes -= (uint32_t)done;
    }
    return 1;
}
static int rec_header(struct rec_copy *c)
{
    uint32_t riff = c->bytes + REC_HEADER - 8u;
    uint8_t digits[3] = {(uint8_t)('0' + c->number / 100), (uint8_t)('0' + c->number / 10 % 10),
                         (uint8_t)('0' + c->number % 10)};
    memcpy(c->header + REC_HEADER_RIFF, &riff, 4);
    memcpy(c->header + REC_HEADER_NUMBER, digits, 3);
    memcpy(c->header + REC_HEADER_DATA, &c->bytes, 4);
    return lseek(c->fd, 0, SEEK_SET) == 0 && rec_write(c->fd, c->header, REC_HEADER) &&
           lseek(c->fd, 0, SEEK_END) >= 0;
}
static void rec_drop(struct rec_copy *c, const char *why)
{
    rec_log(why, c->number);
    close(c->fd);
    c->fd = -1;
}
static void rec_open(struct rec_copy *c, int number)
{
    char path[REC_DIRECTORY + 16u];
    for (; number <= REC_LAST; number++) {
        rec_path(c, path, number);
        int taken = open(path, O_RDONLY);
        if (taken < 0) break;
        close(taken);
    }
    c->number = number;
    c->bytes = c->synced = 0;
    c->room = rec_free_bytes(c->directory);
    if (number > REC_LAST || c->room < REC_MARGIN) {
        rec_log("master rec: no room on USB1, file ", number);
        return;
    }
    rec_path(c, path, 0);
    c->fd = open(path, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (c->fd < 0) rec_log("master rec: USB1 cannot be written, file ", number);
    else if (!rec_header(c)) rec_drop(c, "master rec: USB1 write error, file ");
}
/* Returns the number of the finished file, 0 when it stays RECTMP.WAV. */
static int rec_close(struct rec_copy *c)
{
    char from[REC_DIRECTORY + 16u], to[REC_DIRECTORY + 16u];
    if (c->fd < 0) return 0;
    int good = rec_header(c) && !fsync(c->fd);
    good = !close(c->fd) && good;
    c->fd = -1;
    rec_path(c, from, 0);
    rec_path(c, to, c->number);
    good = good && !rename(from, to);
    rec_log(good ? "master rec: USB1 file closed, " : "master rec: USB1 file not closed cleanly, ",
            c->number);
    return good ? c->number : 0;
}
static void rec_store(struct rec_copy *c, uint32_t bytes, int *finished)
{
    if (c->fd < 0) return;
    if (c->room < REC_MARGIN + bytes) {
        *finished = rec_close(c);
        rec_log("master rec: USB1 is full, file ", c->number);
        return;
    }
    if (!rec_write(c->fd, c->ring + c->read % REC_RING, bytes)) {
        rec_drop(c, "master rec: USB1 write error, file ");
        return;
    }
    c->room -= bytes;
    c->bytes += bytes;
    if (!rec_header(c)) { rec_drop(c, "master rec: USB1 write error, file "); return; }
    if (c->bytes - c->synced < REC_SYNC) return;
    c->synced = c->bytes;
    if (fsync(c->fd)) rec_drop(c, "master rec: USB1 write error, file ");
}
/* One step: 1 when there may be more to do at once. `finished` receives the
   number of a file that closed. */
static int rec_step(struct rec_copy *c, int *finished)
{
    *finished = 0;
    unsigned int revoked = REC_LOAD(c->revoked);
    int marked = REC_LOAD(c->marks_written) != c->marks_read;
    struct rec_mark mark = c->marks[c->marks_read % REC_MARKS];
    uint32_t ready = (marked ? mark.at : REC_LOAD(c->written)) - c->read;
    if (ready && (marked || revoked || ready >= REC_BATCH)) {
        uint32_t whole = REC_RING - c->read % REC_RING;
        if (ready > whole) ready = whole;
        if (ready > REC_BATCH) ready = REC_BATCH;
        rec_store(c, ready, finished);
        REC_STORE(c->read, c->read + ready);
        return 1;
    }
    if (marked) {
        *finished = rec_close(c);
        if (mark.number && !revoked) rec_open(c, mark.number);
        REC_STORE(c->busy, c->fd >= 0);
        REC_STORE(c->marks_read, c->marks_read + 1u);
        return 1;
    }
    if (revoked == REC_REVOKED) {
        *finished = rec_close(c);
        REC_STORE(c->busy, 0u);
        REC_STORE(c->revoked, REC_RELEASED);
        return 1;
    }
    return 0;
}

/* --- any thread --- */

static int rec_active(struct rec_copy *c)
{
    return REC_LOAD(c->open) || REC_LOAD(c->busy) ||
           REC_LOAD(c->marks_written) != REC_LOAD(c->marks_read);
}
/* The drive leaves: what was handed over is written, then the file closes. */
static void rec_revoke(struct rec_copy *c)
{
    REC_STORE(c->revoked, REC_REVOKED);
}
#endif
