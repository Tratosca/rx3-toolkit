/* SPDX-License-Identifier: MPL-2.0 */
/* cc -std=c11 -O2 -Wall -Wextra -Werror ring_test.c -o ring_test */
#include <assert.h>
#include <limits.h>
#include <math.h>
#include <string.h>
#include "../../mod/modules/audio-link/ring.h"

int main(void)
{
    static struct audio_ring r;
    struct audio_packet packet;
    unsigned int lost = 0, seq = 0;
    const float master[][2] = {{0.5f,-0.5f}, {1.0f,-1.0f}, {2.0f,-2.0f}, {NAN,0.0f}};
    audio_capture(&r, master, 4);
    assert(r.head == 0);
    r.listening = 1;
    r.head = r.tail = UINT_MAX - 1u;
    audio_capture(&r, master, 4);
    assert(r.head == 2);
    assert(audio_read(&r, &packet, &lost, &seq));
    assert(packet.sequence == 0 && packet.count == 4);
    short expected[] = {16384,-16384,32767,-32768,32767,-32768,0,0};
    assert(!memcmp(packet.samples, expected, sizeof(expected)));
    assert(!audio_read(&r, &packet, &lost, &seq));

    for (unsigned int i = 0; i < AUDIO_CAPACITY / 4; ++i)
        audio_capture(&r, master, 4);
    unsigned int head = r.head;
    audio_capture(&r, master, 4);
    assert(r.head == head && r.lost == 1);
    assert(!audio_read(&r, &packet, &lost, &seq));
    assert(r.tail == head);
    audio_capture(&r, master, 4);
    assert(audio_read(&r, &packet, &lost, &seq));
    assert(packet.sequence == 2 && packet.count == 4);

    for (unsigned int i = 0; i < 2 * AUDIO_PACKET; ++i)
        audio_capture(&r, master, 4);
    assert(audio_read(&r, &packet, &lost, &seq));
    assert(packet.sequence == 4 && packet.count == AUDIO_PACKET);
    assert(r.head - r.tail == 3 * AUDIO_PACKET);
    r.tail = r.head;
    static const float big[AUDIO_CAPACITY][2];
    audio_capture(&r, big, AUDIO_CAPACITY);
    unsigned int frames = 0;
    while (audio_read(&r, &packet, &lost, &seq)) frames += packet.count;
    assert(frames == AUDIO_CAPACITY);
    return 0;
}
