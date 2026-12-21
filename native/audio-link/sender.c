/* SPDX-License-Identifier: MPL-2.0 */
/* USB Ethernet only. One paired PC pulls the current master. The sender
 * process is the only component that does socket I/O or converts to PCM. */
#define _GNU_SOURCE
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <net/if.h>
#include <netinet/tcp.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
#include "../../mod/modules/audio-link/ring.h"

#if __BYTE_ORDER__ != __ORDER_LITTLE_ENDIAN__
#error RX3 audio wire format requires little-endian PCM
#endif
#define PORT 50132
static struct audio_ring *ring;
static pid_t player;
static char request[73] = "RX3PLAY1";

static int alive(void)
{
    return !kill(player, 0) && audio_load(&ring->ready) == AUDIO_READY;
}

static int open_ring(void)
{
    for (int attempt = 0; attempt < 300 && !kill(player, 0); ++attempt) {
        if (!ring) {
            int fd = open("ring", O_RDWR);
            if (fd >= 0) {
                struct stat st;
                if (!fstat(fd, &st) && st.st_size == sizeof(*ring)) {
                    ring = mmap(NULL, sizeof(*ring), PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
                    if (ring == MAP_FAILED) ring = NULL;
                }
                close(fd);
            }
        }
        if (ring && alive()) return 1;
        usleep(100000);
    }
    return 0;
}

static int local_peer(in_addr_t ip)
{
#ifdef RX3_TEST_LOOPBACK
    return ip == htonl(INADDR_LOOPBACK);
#else
    return (ntohl(ip) >> 16) == 0xa9fe;
#endif
}

static in_addr_t address(int fd)
{
#ifdef RX3_TEST_LOOPBACK
    (void)fd;
    return htonl(INADDR_LOOPBACK);
#else
    struct ifreq req = {.ifr_name = "eth0"};
    if (ioctl(fd, SIOCGIFADDR, &req)) return 0;
    in_addr_t ip = ((struct sockaddr_in *)&req.ifr_addr)->sin_addr.s_addr;
    return local_peer(ip) ? ip : 0;
#endif
}

static int listener(int type, in_addr_t ip)
{
    int fd = socket(AF_INET, type, 0);
    if (fd < 0) return -1;
    int yes = 1;
    setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes));
#ifndef RX3_TEST_LOOPBACK
    if (setsockopt(fd, SOL_SOCKET, SO_BINDTODEVICE, "eth0", sizeof("eth0")))
        goto fail;
    /* A UDP socket bound to the local unicast address misses broadcasts. */
    if (type == SOCK_DGRAM) ip = INADDR_ANY;
#endif
    struct sockaddr_in sa = {.sin_family = AF_INET, .sin_port = htons(PORT),
                             .sin_addr.s_addr = ip};
    if (bind(fd, (struct sockaddr *)&sa, sizeof(sa)) ||
        (type == SOCK_STREAM && listen(fd, 1)) || fcntl(fd, F_SETFL, O_NONBLOCK)) goto fail;
    return fd;
fail:
    close(fd);
    return -1;
}

static void discover(int fd)
{
    char query[9];
    struct sockaddr_in from;
    socklen_t len = sizeof(from);
    if (recvfrom(fd, query, sizeof(query), MSG_DONTWAIT, (struct sockaddr *)&from, &len) == 8 &&
        local_peer(from.sin_addr.s_addr) && !memcmp(query, "RX3FIND1", 8))
        sendto(fd, "RX3HERE1", 8, MSG_DONTWAIT, (struct sockaddr *)&from, len);
}

static long long now_ms(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec * 1000LL + ts.tv_nsec / 1000000;
}

/* A partial send cannot be skipped inside a framed TCP stream. Close the
 * session on sustained backpressure rather than accumulating stale audio. */
static int transfer(int fd, void *data, size_t bytes, int receiving)
{
    long long end = now_ms() + (receiving ? 1500 : 30);
    char *at = data;
    while (bytes) {
        ssize_t n = receiving ? recv(fd, at, bytes, MSG_DONTWAIT) :
                                send(fd, at, bytes, MSG_DONTWAIT | MSG_NOSIGNAL);
        if (n > 0) {
            at += n;
            bytes -= n;
            continue;
        }
        if (!n || errno != EAGAIN) return 0;
        struct pollfd p = {fd, receiving ? POLLIN : POLLOUT, 0};
        int wait = (int)(end - now_ms());
        if (wait <= 0 || poll(&p, 1, wait) != 1 || !(p.revents & p.events)) return 0;
    }
    return 1;
}

static void stream(int fd, in_addr_t ip)
{
    int yes = 1, bytes = 4096;
    if (setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &yes, sizeof(yes)) ||
        setsockopt(fd, SOL_SOCKET, SO_SNDBUF, &bytes, sizeof(bytes))) return;
    char hello[sizeof(request) - 1];
    if (!transfer(fd, hello, sizeof(hello), 1) || memcmp(hello, request, sizeof(hello))) return;
    unsigned int rate = audio_load(&ring->rate);
    char header[12] = "RX3PCM01";
    memcpy(header + 8, &rate, sizeof(rate));
    if (!transfer(fd, header, sizeof(header), 0)) return;
    int marker = open("active", O_CREAT | O_WRONLY, 0600);
    if (marker < 0) return;
    close(marker);
    fprintf(stderr, "Audio link: paired receiver, %u Hz stereo\n", rate);
    unsigned int lost = audio_load(&ring->lost), seq = 0;
    audio_store(&ring->tail, audio_load(&ring->head));
    audio_store(&ring->listening, 1u);
    long long check = 0;
    while (audio_load(&ring->rate) == rate) {
        long long now = now_ms();
        if (now >= check) {
            struct pollfd p = {fd, POLLIN, 0};
            if (!alive() || address(fd) != ip || poll(&p, 1, 0)) break;
            check = now + 250;
        }
        struct audio_packet packet;
        if (!audio_read(ring, &packet, &lost, &seq)) {
            usleep(1000);
            continue;
        }
        if (!transfer(fd, &packet, 8 + packet.count * 4, 0)) break;
    }
    audio_store(&ring->listening, 0u);
    unlink("active");
    fprintf(stderr, "Audio link: receiver disconnected\n");
}

int main(int argc, char **argv)
{
    if (argc != 3 || chdir(argv[1])) return 2;
    char *end;
    player = (pid_t)strtol(argv[2], &end, 10);
    if (player <= 1 || *end) return 2;
    int key = open("pair", O_RDONLY);
    char extra;
    if (key < 0 || read(key, request + 8, 64) != 64 || read(key, &extra, 1) ||
        strspn(request + 8, "0123456789abcdefABCDEF") != 64) return 2;
    close(key);
    if (!open_ring()) {
        fprintf(stderr, "Audio link: master hook unavailable or player exited\n");
        return 3;
    }
    int probe = socket(AF_INET, SOCK_DGRAM, 0);
    if (probe < 0) return 4;
    int reported = 0;
    while (alive()) {
        in_addr_t ip = address(probe);
        if (!ip) { usleep(500000); continue; }
        int tcp = listener(SOCK_STREAM, ip), udp = listener(SOCK_DGRAM, ip);
        if (tcp < 0 || udp < 0) {
            if (!reported) fprintf(stderr, "Audio link: USB socket setup failed\n");
            reported = 1;
            sleep(1);
        } else {
            reported = 0;
            struct in_addr addr = {.s_addr = ip};
            fprintf(stderr, "Audio link: %s:%d\n", inet_ntoa(addr), PORT);
            struct pollfd sockets[] = {{tcp, POLLIN, 0}, {udp, POLLIN, 0}};
            while (alive() && address(probe) == ip) {
                if (poll(sockets, 2, 500) < 0) break;
                if (sockets[1].revents & POLLIN) discover(udp);
                if (sockets[0].revents & POLLIN) {
                    struct sockaddr_in peer;
                    socklen_t len = sizeof(peer);
                    int fd = accept(tcp, (struct sockaddr *)&peer, &len);
                    if (fd < 0) continue;
                    if (local_peer(peer.sin_addr.s_addr)) stream(fd, ip);
                    close(fd);
                }
            }
        }
        if (tcp >= 0) close(tcp);
        if (udp >= 0) close(udp);
    }
    close(probe);
    munmap(ring, sizeof(*ring));
    return 0;
}
