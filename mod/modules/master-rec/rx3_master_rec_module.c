/* SPDX-License-Identifier: MPL-2.0 */
/* MASTER REC to USB1, USB2 or both. rbp has one recorder, WavWriter, and points
 * it at USB2. For USB1 alone this points it at USB1 just before the start and
 * shows USB1 to the key handler, which only asks whether a drive is mounted.
 * For both, rbp records to USB2 as in stock and rx3_rec_copy.h writes the same
 * blocks to USB1. At rest the recorder always points back at USB2.
 * Addresses, offsets and guards are rbp 1.20 3513d34b (1.19 differs from it in
 * three bytes, none of them here). */
#include "../core/api/rx3_module_api.h"
#include "rx3_rec_copy.h"

/* mixerengine::WavWriter, all on its own thread but the first */
#define PREPARE ((unsigned long)0x0005bc94u)       /* prepareRecording(dir, protected) */
#define CREATE_FILE ((unsigned long)0x0005bf80u)   /* createFile()'s body: REC and TRACK MARK */
#define SEND_BLOCK ((unsigned long)0x0005be54u)    /* executeSending(frames) */
#define CLOSE_FILE ((unsigned long)0x0005bd98u)    /* eventRecExit(): every way out */
#define RECORDING ((unsigned long)0x00057854u)     /* MixerEngine::getRecordingStatus() */
/* ui::, on the UI thread */
#define REC_KEY ((unsigned long)0x003442e8u)       /* MasterInnards::onEv_Rec(on) */
#define UNLOAD_DECK ((unsigned long)0x00323ca0u)   /* UsbStorageManager::request_play_unload(deck) */
#define REC_RESULT ((unsigned long)0x00323e74u)    /* UsbStorageManager::notify_rec_complete(msg, path) */
#define ATTACH ((unsigned long)0x0033ba30u)        /* DbProxy::reqAttach(channel, mount, ...) */
/* Called, never hooked. */
#define STORAGE_MANAGER ((unsigned long)0x0031dfc8u) /* IUiObjManager::getUsbStorageManager(channel) */
#define MIXER ((unsigned long)0x0031e068u)           /* IUiObjManager::getMixerSkeleton() */
#define REQUEST_REC ((unsigned long)0x002c9ce8u)     /* MixerSkeleton::requestToRec(on) */
#define WRITE_PROTECTED ((unsigned long)0x00197600u) /* vfs_check_wp(volume) */
#define CLEAR_CAUTION ((unsigned long)0x002bb600u)   /* CautionObj::unsetRecCaution() */
#define MOUNT_STATE ((unsigned long)0x00180458u)     /* GetMountInfo_DeviceDetectFlg(0, device) */
#define SEND_MESSAGE ((unsigned long)0x000ee0c0u)    /* Total_MainSendMessage_Arg, 12 arguments */

#define ENGINE ((unsigned long)0x011493c0u)        /* mixerengine::MixerEngine * */
#define ENGINE_WRITER 0x54u
#define MAILBOX_DB ((unsigned long)0x05a14f50u)
#define MAILBOX_MAIN ((unsigned long)0x0326721cu)
#define MESSAGE_REC_FILE 1005

#define WRITER_PCM 0x78u
#define WRITER_DIRECTORY 0x88u                     /* juce::String, 32-bit characters */
#define WRITER_OPEN 0x94u
#define WRITER_READY 0x95u
#define WRITER_RECORDING 0x9cu
#define WRITER_NUMBER 0xa8u
#define WRITER_HEADER 0xc0u
#define WRITER_NO_DRIVE 0x135u

#define MANAGER_CHANNEL 0x84u
#define MANAGER_STATE 0x88u                        /* 2 mounted, 3 pulled, 4 USB STOP */
#define MOUNTED 2u
#define MANAGER_REC_STOP 0x94u                     /* 2 = waits for the recording to end */
#define MANAGER_UNLOAD 0x95u                       /* per deck: 1 = asked, 2 = under way */
#define MANAGER_MOUNT 0xa0u                        /* "/media/usb1/sda1" */
#define MANAGER_DEVICE 0x3b0u                      /* 2 = USB1, 3 = USB2 */
#define MANAGER_FLAGS 0x3d0u
#define UNSUPPORTED 4u
/* USB2's manager asks getRecordingStatus from here when its drive leaves. */
#define MANAGER_LEAVING ((unsigned long)0x00323d64u)
#define MANAGER_LEAVING_END ((unsigned long)0x00324730u)

#define KEY_USB2_MANAGER 0x34u                     /* MasterInnards */
/* rbp's own messages: started 2, stopped 3, TRACK MARK 4, errors below 0. */
#define RESULT_STOPPED 3
#define RESULT_TRACK_MARK 4

#define THREAD_BUSY_US 50000u
#define THREAD_IDLE_US 200000u
#define PREPARE_WAIT_MS 600u
#define RELEASE_WAIT_MS 1500u
#define RAM_FLOOR_KB 0x4b000u

#define WORD(p, offset) (*(volatile uint32_t *)((uint8_t *)(p) + (offset)))
#define BYTE(p, offset) (*(volatile uint8_t *)((uint8_t *)(p) + (offset)))

enum target { TARGET_BOTH, TARGET_USB1, TARGET_USB2 };
typedef int (*object_fn)(void *);
typedef int (*object_int_fn)(void *, int);
typedef int (*prepare_fn)(void *writer, const char *directory, int write_protected);
typedef int (*result_fn)(void *manager, int message, const char *path);
typedef int (*attach_fn)(int channel, const char *mount, int, int, int, int);

static prepare_fn original_prepare;
static object_fn original_create, original_close, original_recording;
static object_int_fn original_send, original_key, original_unload;
static result_fn original_result;
static attach_fn original_attach;

static unsigned int callbacks;
static unsigned int target = TARGET_BOTH;
/* The drive rbp's recorder is recording to: 2 unless USB1 is the only target. */
static unsigned int recorder_drive = 2u;
static int caution;                                /* rbp's message about USB1 is up */
static struct rec_copy copy = {.fd = -1};
static pthread_t copy_thread;
static unsigned int copy_running;

static void enter(void) { __atomic_add_fetch(&callbacks, 1u, __ATOMIC_SEQ_CST); }
static int leave(int result)
{
    __atomic_sub_fetch(&callbacks, 1u, __ATOMIC_SEQ_CST);
    return result;
}

static void rec_log(const char *line, int number)
{
    rx3_framework->log_number(line, (unsigned long)number);
}
/* The kernel's 32-bit struct statfs, read as rbp's recorder reads it. */
static uint64_t rec_free_bytes(const char *directory)
{
    uint32_t info[32];
    if (statfs(directory, info)) return 0;
    return (uint64_t)info[1] * info[4];
}

/* --- rbp's objects --- */

static void *manager(int channel)
{
    return ((void *(*)(int))STORAGE_MANAGER)(channel);
}
static void *recorder(void)
{
    uint8_t *engine = *(uint8_t *volatile *)ENGINE;
    return engine ? *(void *volatile *)(engine + ENGINE_WRITER) : 0;
}
static int write_protected(void *m)
{
    /* notify_db_attach: volume 66 for device 2, 67 for device 3 */
    return ((int (*)(int))WRITE_PROTECTED)(WORD(m, MANAGER_DEVICE) == 2u ? 66 : 67) == 1;
}
static int mounted(void *m)
{
    return m && WORD(m, MANAGER_STATE) == MOUNTED && !(BYTE(m, MANAGER_FLAGS) & UNSUPPORTED);
}
static int usable(void *m) { return mounted(m) && !write_protected(m); }

/* "<mount>/PIONEER REC"; 0 when it does not fit. */
static int rec_directory(const char *mount, char out[REC_DIRECTORY])
{
    static const char folder[] = "/PIONEER REC";
    unsigned int length = 0;
    while (mount[length]) length++;
    if (!length || length + sizeof(folder) > REC_DIRECTORY) return 0;
    memcpy(out, mount, length);
    memcpy(out + length, folder, sizeof(folder));
    return 1;
}
static int manager_directory(void *m, char out[REC_DIRECTORY])
{
    return rec_directory((const char *)m + MANAGER_MOUNT, out);
}
static int points_at(void *writer, const char *directory)
{
    const uint32_t *text = *(const uint32_t *const *)((uint8_t *)writer + WRITER_DIRECTORY);
    if (!text) return 0;
    while (*directory && *text == (uint8_t)*directory) { text++; directory++; }
    return !*text && !*directory;
}
/* A new recording: rbp's database reads the file in, as it does for USB2. */
static void list_recording(int number)
{
    if (number < 1 || ((int (*)(int, int))MOUNT_STATE)(0, 2) != 2) return;
    ((int (*)(int, uint32_t, uint32_t, int, int, int, int, int, int, int, int, int))SEND_MESSAGE)(
        MESSAGE_REC_FILE, *(volatile uint32_t *)MAILBOX_DB, *(volatile uint32_t *)MAILBOX_MAIN,
        2, 1, number, 0, 0, 0, 0, 0, 0);
}
/* "…/REC012.WAV": 12, or 0. */
static int path_number(const char *path)
{
    unsigned int length = 0;
    int number = 0;
    if (!path) return 0;
    while (path[length]) length++;
    if (length < 10u) return 0;
    for (const char *digit = path + length - 7u; digit < path + length - 4u; digit++) {
        if (*digit < '0' || *digit > '9') return 0;
        number = number * 10 + (*digit - '0');
    }
    return number;
}

/* --- the copy on USB1 --- */

static void *copy_main(void *unused)
{
    (void)unused;
    while (__atomic_load_n(&copy_running, __ATOMIC_SEQ_CST)) {
        int finished, more = rec_step(&copy, &finished);
        list_recording(finished);
        if (!more) usleep(rec_active(&copy) ? THREAD_BUSY_US : THREAD_IDLE_US);
    }
    return 0;
}
/* Ring and thread exist from the first USB1+2 recording on. */
static int copy_ready(void *writer)
{
    if (copy_running) return 1;
    const struct rx3_memory_service *memory = rx3_framework->memory;
    if (!memory->reserve(&copy, REC_RING, RAM_FLOOR_KB)) return 0;
    void *ring = mmap(0, REC_RING, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (ring == MAP_FAILED) { memory->abandon(&copy, REC_RING); return 0; }
    memset(ring, 0, REC_RING);
    memory->settle(&copy, REC_RING);
    copy.ring = ring;
    memcpy(copy.header, (uint8_t *)writer + WRITER_HEADER, REC_HEADER);
    copy_running = 1u;
    if (!pthread_create(&copy_thread, 0, copy_main, 0)) return 1;
    copy_running = 0u;
    copy.ring = 0;
    munmap(ring, REC_RING);
    memory->release(&copy, REC_RING);
    return 0;
}
static void copy_begin(void *writer)
{
    int number = (int)WORD(writer, WRITER_NUMBER);
    if (!copy.open) {
        void *usb1 = manager(1);
        if (__atomic_load_n(&target, __ATOMIC_SEQ_CST) != TARGET_BOTH ||
            __atomic_load_n(&recorder_drive, __ATOMIC_SEQ_CST) != 2u || !usable(usb1)) return;
        if (!copy_ready(writer)) {
            rx3_framework->log_line("master rec: not enough memory, recording to USB2 only");
            return;
        }
        char directory[REC_DIRECTORY] = {0};
        if (!manager_directory(usb1, directory)) return;
        /* The thread may still be closing the last file, by this name. */
        if (memcmp(directory, copy.directory, REC_DIRECTORY)) {
            if (rec_active(&copy)) return;
            memcpy(copy.directory, directory, REC_DIRECTORY);
        }
        (void)mkdir(directory, 0755u);
        copy.dropped = 0;
    }
    if (!rec_begin(&copy, number)) rec_log("master rec: USB1 misses file ", number);
}

/* --- rbp's recorder thread --- */

static int create_file(void *writer)
{
    enter();
    int result = original_create(writer);
    if (result && BYTE(writer, WRITER_OPEN)) copy_begin(writer);
    return leave(result);
}
static int send_block(void *writer, int frames)
{
    enter();
    int result = original_send(writer, frames);
    if (result && frames > 0)
        rec_push(&copy, *(const uint8_t *const *)((uint8_t *)writer + WRITER_PCM),
                 (uint32_t)frames * 4u);
    return leave(result);
}
static int close_file(void *writer)
{
    enter();
    if (copy.open) {
        rec_end(&copy);
        if (copy.dropped)
            rx3_framework->log_number("master rec: USB1 too slow, frames missing ", copy.dropped / 4u);
    }
    return leave(original_close(writer));
}

/* --- rbp's UI thread --- */

/* Point the recorder at a drive and wait until it has read its folder. */
static int point_at(void *writer, void *m)
{
    char directory[REC_DIRECTORY];
    if (!manager_directory(m, directory)) return 0;
    (void)mkdir(directory, 0755u);
    BYTE(writer, WRITER_READY) = 0;
    BYTE(writer, WRITER_NO_DRIVE) = 0;
    original_prepare(writer, directory, 0);
    for (unsigned int ms = 0; ms < PREPARE_WAIT_MS; ms += 5u) {
        if (BYTE(writer, WRITER_READY) || BYTE(writer, WRITER_NO_DRIVE)) break;
        usleep(5000u);
    }
    return BYTE(writer, WRITER_READY);
}
/* Does this recording go to USB2 (with a copy or without)? */
static int starts_on_usb2(void *writer, void *usb1, void *usb2, unsigned int wanted)
{
    char directory[REC_DIRECTORY];
    if (wanted == TARGET_USB2 || (wanted == TARGET_BOTH && usable(usb2))) {
        /* rbp pointed it there when USB2 was mounted, and its refusals stand. */
        if (mounted(usb2) && manager_directory(usb1, directory) && points_at(writer, directory))
            (void)point_at(writer, usb2);
        return 1;
    }
    return wanted == TARGET_BOTH && !usable(usb1);
}
static int rec_key(void *innards, int on)
{
    enter();
    void *writer = recorder(), *usb1 = manager(1);
    if (!on || !writer || !usb1 || BYTE(writer, WRITER_RECORDING))
        return leave(original_key(innards, on));
    unsigned int wanted = __atomic_load_n(&target, __ATOMIC_SEQ_CST);
    __atomic_store_n(&recorder_drive, 2u, __ATOMIC_SEQ_CST);
    if (starts_on_usb2(writer, usb1, manager(2), wanted))
        return leave(original_key(innards, on));
    /* No USB1: nothing happens, as stock without USB2. Write protected or full:
       rbp's own message. Always read the folder again: the drive may have been
       exchanged, and a stale number would replace a recording on it. */
    __atomic_store_n(&recorder_drive, 1u, __ATOMIC_SEQ_CST);
    if (usable(usb1)) (void)point_at(writer, usb1);
    else if (WORD(usb1, MANAGER_STATE) == MOUNTED) original_prepare(writer, "", 1);
    uint32_t usb2 = WORD(innards, KEY_USB2_MANAGER);
    WORD(innards, KEY_USB2_MANAGER) = (uint32_t)(unsigned long)usb1;
    int result = original_key(innards, on);
    WORD(innards, KEY_USB2_MANAGER) = usb2;
    return leave(result);
}
/* USB2 leaves while the recorder is on USB1: that recording goes on. */
static int recording(void *engine)
{
    unsigned long caller = (unsigned long)__builtin_return_address(0);
    enter();
    int result = original_recording(engine);
    if (caller >= MANAGER_LEAVING && caller < MANAGER_LEAVING_END &&
        __atomic_load_n(&recorder_drive, __ATOMIC_SEQ_CST) == 1u) result = 0;
    return leave(result);
}
/* rbp points the recorder at a USB2 just mounted: not during a recording on
   USB1. rec_result() catches up. */
static int prepare(void *writer, const char *directory, int protected)
{
    enter();
    int busy = BYTE(writer, WRITER_RECORDING) &&
               __atomic_load_n(&recorder_drive, __ATOMIC_SEQ_CST) == 1u;
    return leave(busy ? 0 : original_prepare(writer, directory, protected));
}
static void drop_caution(void)
{
    if (caution) ((void (*)(void))CLEAR_CAUTION)();
    caution = 0;
}
/* USB1 leaves, pulled or by USB STOP. Its file closes before the decks are
   unloaded and the drive is unmounted, as rbp does for USB2. */
static int unload_deck(void *m, int deck)
{
    enter();
    if (WORD(m, MANAGER_CHANNEL) == 1u && (unsigned int)deck < 2u &&
        BYTE(m, MANAGER_UNLOAD + (unsigned int)deck) == 1u) {
        void *writer = recorder();
        if (BYTE(m, MANAGER_REC_STOP) == 2u) return leave(0);
        if (__atomic_load_n(&recorder_drive, __ATOMIC_SEQ_CST) == 1u && writer &&
            BYTE(writer, WRITER_RECORDING)) {
            BYTE(m, MANAGER_REC_STOP) = 2u;
            ((int (*)(void *, int))REQUEST_REC)(((void *(*)(void))MIXER)(), 0);
            return leave(0);
        }
        if (rec_active(&copy) && REC_LOAD(copy.revoked) == REC_KEPT) {
            rec_revoke(&copy);
            for (unsigned int ms = 0; ms < RELEASE_WAIT_MS &&
                 REC_LOAD(copy.revoked) != REC_RELEASED; ms += 10u) usleep(10000u);
        }
        drop_caution();
    }
    return leave(original_unload(m, deck));
}
static void rec_result_usb1(void *usb2, void *usb1, void *writer, int message, const char *path)
{
    if (message == RESULT_STOPPED || message == RESULT_TRACK_MARK) list_recording(path_number(path));
    if (BYTE(writer, WRITER_RECORDING)) return;
    __atomic_store_n(&recorder_drive, 2u, __ATOMIC_SEQ_CST);
    if (message < 0) {
        caution = 1;
        if (WORD(usb1, MANAGER_STATE) != MOUNTED) drop_caution();
    }
    if (BYTE(usb1, MANAGER_REC_STOP) == 2u) {
        BYTE(usb1, MANAGER_REC_STOP) = 0;
        original_unload(usb1, 0);
        original_unload(usb1, 1);
    }
    char directory[REC_DIRECTORY];
    if (mounted(usb2) && manager_directory(usb2, directory))
        original_prepare(writer, directory, write_protected(usb2));
}
static int rec_result(void *usb2, int message, const char *path)
{
    enter();
    void *writer = recorder(), *usb1 = manager(1);
    if (__atomic_load_n(&recorder_drive, __ATOMIC_SEQ_CST) != 1u || !writer || !usb1)
        return leave(original_result(usb2, message, path));
    rec_result_usb1(usb2, usb1, writer, message, path);
    return leave(0);
}
/* rbp creates PIONEER REC on a USB2 drive before its database reads it, so the
   folder can be listed. The same for USB1. */
static int attach(int channel, const char *mount, int a, int b, int c, int d)
{
    enter();
    char directory[REC_DIRECTORY];
    if (channel == 1 && mount && __atomic_load_n(&target, __ATOMIC_SEQ_CST) != TARGET_USB2 &&
        rec_directory(mount, directory)) (void)mkdir(directory, 0755u);
    return leave(original_attach(channel, mount, a, b, c, d));
}

/* A change made in UTILITY counts from the next recording. */
static void tick(void)
{
    const char *value = rx3_framework->settings->value("master-rec.target");
    unsigned int wanted = TARGET_BOTH;
    if (value && !memcmp(value, "usb1", 5)) wanted = TARGET_USB1;
    else if (value && !memcmp(value, "usb2", 5)) wanted = TARGET_USB2;
    __atomic_store_n(&target, wanted, __ATOMIC_SEQ_CST);
}

static int known_functions(void)
{
    static const struct { unsigned long address; uint8_t code[8]; } called[] = {
        {STORAGE_MANAGER, {0x1c,0x30,0x9f,0xe5,0x01,0x00,0x40,0xe2}},
        {MIXER,           {0xb0,0x36,0x06,0xe3,0x68,0x32,0x40,0xe3}},
        {REQUEST_REC,     {0x38,0x40,0x2d,0xe9,0x00,0x40,0xa0,0xe1}},
        {WRITE_PROTECTED, {0x41,0x00,0x40,0xe2,0x70,0x30,0xef,0xe6}},
        {CLEAR_CAUTION,   {0x08,0x40,0x2d,0xe9,0x40,0x30,0x9f,0xe5}},
        {MOUNT_STATE,     {0x2c,0x00,0x50,0xe3,0x05,0x00,0x51,0x93}},
        {SEND_MESSAGE,    {0xf0,0x4f,0x2d,0xe9,0x14,0xd0,0x4d,0xe2}},
    };
    for (unsigned int i = 0; i < sizeof(called) / sizeof(called[0]); i++)
        if (memcmp((const void *)called[i].address, called[i].code, 8)) return 0;
    return 1;
}
static int start(void)
{
    static const uint8_t prepare_guard[8] = {0x00,0x00,0x52,0xe3,0x02,0x30,0xa0,0xe3};
    static const uint8_t create_guard[8] = {0xf8,0x40,0x2d,0xe9,0x90,0x50,0x80,0xe2};
    static const uint8_t send_guard[8] = {0x00,0x0b,0xf5,0xee,0x01,0x00,0x11,0xe3};
    static const uint8_t close_guard[8] = {0x70,0x40,0x2d,0xe9,0x00,0x40,0xa0,0xe1};
    static const uint8_t recording_guard[8] = {0x54,0x00,0x90,0xe5,0x00,0x00,0x50,0xe3};
    static const uint8_t key_guard[8] = {0xf8,0x45,0x2d,0xe9,0x00,0x40,0xa0,0xe1};
    static const uint8_t unload_guard[8] = {0x01,0x20,0x80,0xe0,0x10,0x40,0x2d,0xe9};
    static const uint8_t result_guard[8] = {0x84,0x30,0x90,0xe5,0x10,0x40,0x2d,0xe9};
    static const uint8_t attach_guard[8] = {0xf0,0x47,0x2d,0xe9,0x00,0x60,0xa0,0xe1};
    if (!known_functions()) {
        rx3_framework->log_line("master rec: player functions differ, staying off");
        return 0;
    }
    tick();
    /* The key last: until it is in, every recording is a stock one. */
    return rx3_hook(PREPARE, prepare_guard, (void *)prepare, (void **)&original_prepare) &&
           rx3_hook(CLOSE_FILE, close_guard, (void *)close_file, (void **)&original_close) &&
           rx3_hook(SEND_BLOCK, send_guard, (void *)send_block, (void **)&original_send) &&
           rx3_hook(CREATE_FILE, create_guard, (void *)create_file, (void **)&original_create) &&
           rx3_hook(RECORDING, recording_guard, (void *)recording, (void **)&original_recording) &&
           rx3_hook(UNLOAD_DECK, unload_guard, (void *)unload_deck, (void **)&original_unload) &&
           rx3_hook(REC_RESULT, result_guard, (void *)rec_result, (void **)&original_result) &&
           rx3_hook(ATTACH, attach_guard, (void *)attach, (void **)&original_attach) &&
           rx3_hook(REC_KEY, key_guard, (void *)rec_key, (void **)&original_key);
}
/* The hooks are gone: a copy under way is written out and closed. */
static void stop(void)
{
    rx3_wait_idle(&callbacks);
    if (!copy_running) return;
    rec_revoke(&copy);
    while (REC_LOAD(copy.revoked) != REC_RELEASED) usleep(10000u);
    __atomic_store_n(&copy_running, 0u, __ATOMIC_SEQ_CST);
    pthread_join(copy_thread, 0);
    munmap(copy.ring, REC_RING);
    rx3_framework->memory->release(&copy, REC_RING);
    copy.ring = 0;
}

RX3_MODULE(rx3_master_rec_module,
    .name = "master-rec", .start = start, .stop = stop, .tick = tick);
