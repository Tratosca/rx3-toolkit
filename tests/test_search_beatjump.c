/* SPDX-License-Identifier: MPL-2.0 */
#define RX3_PLATFORM_H
#define RX3_SEARCH_BEATJUMP_TEST
#include <assert.h>
#include <stdint.h>
#include <string.h>
#include <sys/types.h>
#include <unistd.h>
extern int usleep(unsigned int);
#include "../mod/modules/search-beatjump/rx3_search_beatjump_module.c"

static unsigned long mismatch, refused;
static unsigned int requested, enabled, checked, played, last_channel, last_jump;
static search_fn buttons[2];

static int original(void *player, const void *input)
{
    (void)player;
    (void)input;
    return 17;
}

static int jump_enabled(void *engine, unsigned int channel, unsigned int jump)
{
    assert(!engine);
    checked++;
    last_channel = channel;
    last_jump = jump;
    return enabled;
}

static void play_jump(void *engine, unsigned int channel, unsigned int jump)
{
    assert(!engine && channel == last_channel && jump == last_jump);
    played++;
}

static const uint8_t *stock_code(unsigned long address)
{
    static const uint8_t changed[8] = {0};
    return mismatch == address ? changed : search_guard;
}

static void *install(unsigned long address, const uint8_t guard[8],
                     void *replacement, void **published)
{
    unsigned int index = requested++;
    assert(index < 2 && address == (index ? ON_KEY_SEARCH_FWD : ON_KEY_SEARCH_REV));
    assert(!memcmp(guard, search_guard, 8));
    if (address == refused) return 0;
    *published = (void *)original;
    buttons[index] = (search_fn)replacement;
    return *published;
}

static void log_message(const char *text) { assert(text && *text); }

int main(void)
{
    const struct rx3_services services = {
        .stock_code = stock_code, .hook = install, .log_line = log_message
    };
    const struct rx3_module *module = &rx3_search_beatjump_module;
    *module->services = &services;
    uint8_t player[0x68] = {0}, input[0x10] = {0};
    for (unsigned int i = 0; i < 2; i++) {
        mismatch = i ? ON_KEY_SEARCH_FWD : ON_KEY_SEARCH_REV;
        assert(module->start() && !requested);
        module->stop();
    }
    mismatch = 0;
    for (unsigned int i = 0; i < 2; i++) {
        refused = i ? ON_KEY_SEARCH_FWD : ON_KEY_SEARCH_REV;
        requested = 0;
        assert(!module->start() && requested == i + 1);
        /* The first button still scrubs until the pair has committed. */
        if (i) assert(buttons[0](player, input) == 17);
        module->stop();
        assert(!active && !original_rev && !original_fwd);
    }
    refused = requested = 0;
    assert(module->start() && requested == 2);
    enabled = 1;
    for (unsigned int channel = 0; channel < 2; channel++) {
        player[0x26] = channel + 1;
        for (unsigned int direction = 0; direction < 2; direction++) {
            input[0x0b] = 0x10;
            assert(buttons[direction](player, input) == 1);
            assert(last_channel == channel && last_jump == direction + 7);
            for (unsigned int phase = 1; phase <= 3; phase++) {
                input[0x0b] = phase;
                assert(buttons[direction](player, input) == 0);
            }
        }
    }
    assert(checked == 4 && played == 4);
    input[0x0b] = 0;
    enabled = 0;
    assert(buttons[0](player, input) == 1);
    uint32_t status = 2;
    memcpy(player + 0x64, &status, sizeof(status));
    assert(buttons[1](player, input) == 0);
    assert(buttons[1](player, 0) == 17 && buttons[0](0, input) == 17);
    assert(checked == 5 && played == 4);
    module->stop();
    assert(!callbacks && !active && !original_rev && !original_fwd);
    return 0;
}
