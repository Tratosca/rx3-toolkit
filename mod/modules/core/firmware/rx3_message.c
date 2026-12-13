/* SPDX-License-Identifier: MPL-2.0
 * Renderer-owned notices. Producers post bounded UTF-16 to rx3_notice;
 * the render task paints a temporary message in the native header.
 */

#include "../api/rx3_platform.h"
#include "../services/rx3_log.h"
#include "../rx3_core.h"
#include "rx3_message.h"

/* The RX3 legacy renderer does not initialize uif::MsgManager. The similarly
 * named ui::Caution::set throws if it is called there and ignores custom text.
 * Notices are bounded renderer-owned text, painted in the native header. */
uint16_t message_display_text[96];
unsigned message_display_active,message_refresh_pending;
void (*rx3_message_refresh)(void);

/* gUtilityLanguageNo: one byte, and it counts from one. The Utility row reads
   it and subtracts one before indexing, which is the off-by-one that would
   otherwise pick the language next to the operator's. */
#define UTILITY_LANGUAGE_NO ((unsigned long)0x00521310)
#define RX3_LANGUAGE_COUNT 18u

/* The order the player lists them in, so a table below can be read against it:
   1 ENGLISH, 2 FRANCAIS, 3 DEUTSCH, 4 ITALIANO, 5 NEDERLANDS, 6 ESPANOL,
   7 RUSSIAN, 8 KOREAN, 9 CHINESE SIMPLIFIED, 10 CHINESE TRADITIONAL,
   11 JAPANESE, 12 PORTUGUES, 13 SVENSKA, 14 CESTINA, 15 MAGYAR, 16 DANSK,
   17 GREEK, 18 TURKCE. */

#define RX3_MESSAGE_OFF_SENTINEL "/tmp/rx3-messages.off"
#define RX3_MESSAGE_HOLD_US 4000000u

/* A message is one string per language, English first. A table shorter than the
   language it is asked for falls back to English, which is what the player does
   with a string set that does not cover a language either. */
struct rx3_message {
    const uint16_t *const *by_language;
    unsigned char count;
};

int messages_enabled = 1;


#include "../services/rx3_notice.h"

/* RX3 MESSAGE SELECT BEGIN */
/* The player's language number, as a table index.
 *
 * It counts from one and the tables count from zero, which the Utility row
 * itself shows: it reads the number and subtracts one before indexing. Getting
 * that wrong shows an operator the language listed next to theirs, and says
 * nothing about it. Anything outside the range the player knows falls back to
 * English rather than indexing on a byte we do not understand.
 */
static unsigned int rx3_message_language_from(unsigned int number)
{
    if (number < 1u || number > RX3_LANGUAGE_COUNT)
        return 0u;
    return number - 1u;
}

/* Which string a message shows in a given language.
 *
 * Separated from the byte that says which language because this is the half
 * that can be wrong in silence: an index past the end of a table reads whatever
 * follows it and hands the player a pointer to nothing. The test compiles this
 * block on the computer and walks every index against every table length.
 */
static const uint16_t *rx3_message_text_for(const struct rx3_message *message,
                                            unsigned int language)
{
    if (!message || !message->by_language || !message->count)
        return 0;
    if (language >= message->count || !message->by_language[language])
        language = 0u;
    return message->by_language[language];
}
/* RX3 MESSAGE SELECT END */

/* The operator's language, zero based, or 0 when the byte says something this
   core does not recognise. Reading it is a byte load: no call, no vtable, and
   nothing that cares which thread asks. */
static unsigned int rx3_message_language(void)
{
    return rx3_message_language_from(
        *(const volatile uint8_t *)UTILITY_LANGUAGE_NO);
}

static const uint16_t *rx3_message_text(const struct rx3_message *message)
{
    return rx3_message_text_for(message, rx3_message_language());
}

/* The switch an operator can reach without building another drive. A frozen
   player is the failure this path has already produced once, and the symptom
   would arrive in the middle of a set. */
int rx3_message_allowed(void)
{
    int sentinel;
    if (!__atomic_load_n(&messages_enabled, __ATOMIC_SEQ_CST))
        return 0;
    sentinel = open(RX3_MESSAGE_OFF_SENTINEL, O_RDONLY);
    if (sentinel >= 0) {
        close(sentinel);
        __atomic_store_n(&messages_enabled, 0, __ATOMIC_SEQ_CST);
        log_line("messages: rx3-messages.off seen, no further notices");
        return 0;
    }
    return 1;
}

int rx3_message_call_site_ready(void)
{
    return text_template_ready != 0;
}
/* Called only by the render task. The producer's text never escapes a pump. */
static void rx3_message_render(unsigned int deck, const uint16_t *text, int show)
{
    (void)deck;
    unsigned n=0;
    if(show && text)while(n<95 && text[n]){message_display_text[n]=text[n];n++;}
    if(n && message_display_text[n-1]>=0xd800 && message_display_text[n-1]<=0xdbff)n--;
    message_display_text[n]=0;
    message_display_active=show && n;
    message_refresh_pending=1;
    if(show)log_line("messages: native header notice ready");
    else log_line("messages: native header notice expired");
}
static uint64_t notice_clock_ms(void) { return monotonic_enough_us() / 1000u; }
void rx3_message_run_pending(void)
{
    int enabled = __atomic_load_n(&messages_enabled, __ATOMIC_SEQ_CST) &&
        rx3_message_call_site_ready();
    rx3_notice_pump(notice_clock_ms, enabled, rx3_message_render);
    if (message_refresh_pending && rx3_message_refresh)
        rx3_message_refresh();
}

/* The prose lives next door, so a translation can be corrected without reading
   a byte guard or a thread rule. */
#include "../ui/rx3_messages.h"

static uint16_t startup_summary[RX3_NOTICE_TEXT_UNITS];
static int summary_append_utf16(unsigned int *used, const uint16_t *source)
{
    if (!source) return 0;
    while (*source) {
        if (*used + 1u >= RX3_NOTICE_TEXT_UNITS) return 0;
        startup_summary[(*used)++] = *source++;
    }
    startup_summary[*used] = 0;
    return 1;
}
static int summary_append_ascii(unsigned int *used, const char *source)
{
    if (!source) return 0;
    while (*source) {
        unsigned char character = (unsigned char)*source++;
        if (character < 0x20u || character > 0x7eu ||
            *used + 1u >= RX3_NOTICE_TEXT_UNITS) return 0;
        startup_summary[(*used)++] = character;
    }
    startup_summary[*used] = 0;
    return 1;
}
enum rx3_notice_result rx3_message_show_startup(void)
{
    const char *version = getenv("RX3_TOOLKIT_VERSION");
    const char *count = getenv("RX3_ACTIVE_MODULES");
    if (!count || !*count) return RX3_NOTICE_INVALID;
    for (const char *p = count; *p; p++)
        if (*p < '0' || *p > '9') return RX3_NOTICE_INVALID;
    unsigned int used = 0;
    /* An image without a version still says it is running. */
    if (!summary_append_ascii(&used, "RX3 TOOLKIT ") ||
        !summary_append_utf16(&used, rx3_message_text(&message_active)) ||
        !summary_append_ascii(&used, " ") ||
        (version && *version && (!summary_append_ascii(&used, version) ||
                                 !summary_append_ascii(&used, " "))) ||
        !summary_append_ascii(&used, "- ") ||
        !summary_append_utf16(&used, rx3_message_text(&message_mod_count)) ||
        !summary_append_ascii(&used, ": ") ||
        !summary_append_ascii(&used, count))
        return RX3_NOTICE_INVALID;
    struct rx3_notice request = {
        &message_active, 0u, 0u, RX3_NOTICE_INFO,
        RX3_MESSAGE_HOLD_US / 1000u, startup_summary
    };
    return rx3_notices.post(&request);
}

