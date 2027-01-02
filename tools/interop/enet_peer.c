// Reference peer for wire tests against upstream ENet 1.3.18.
#include <enet/enet.h>
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    const char *hostname;
    unsigned port, burst, wait_ms, disconnect_ms, mtu;
    int crc, rc, fill_mtu;
    enum { GRACEFUL, LATER, NOW } disconnect;
} Options;

static int number(const char *arg, unsigned *out) {
    char *end;
    if (*arg < '0' || *arg > '9') return 0;
    errno = 0;
    unsigned long n = strtoul(arg, &end, 10);
    if (errno || *end || n > UINT32_MAX) return 0;
    *out = (unsigned)n;
    return 1;
}

static int parse_options(Options *o, int argc, char **argv) {
    if (argc < 3) return 0;
    int i = 2;
    if (!strcmp(argv[1], "client") && argc >= 4) o->hostname = argv[i++];
    else if (strcmp(argv[1], "server")) return 0;
    if (!number(argv[i++], &o->port) || !o->port || o->port > UINT16_MAX) return 0;

    while (i < argc) {
        const char *arg = argv[i++];
        if (!strcmp(arg, "--crc")) o->crc = 1;
        else if (!strcmp(arg, "--rc")) o->rc = 1;
        else if (!strcmp(arg, "--mtu")) {
            if (i == argc || !number(argv[i++], &o->mtu) ||
                o->mtu < ENET_PROTOCOL_MINIMUM_MTU || o->mtu > ENET_PROTOCOL_MAXIMUM_MTU) return 0;
        } else if (o->hostname && !strcmp(arg, "--fill-mtu")) o->fill_mtu = 1;
        else if (!o->hostname || i == argc) return 0;
        else if (!strcmp(arg, "--burst")) {
            if (!number(argv[i++], &o->burst)) return 0;
        } else if (!strcmp(arg, "--wait-ms")) {
            if (!number(argv[i++], &o->wait_ms)) return 0;
            o->disconnect_ms = o->wait_ms;
        } else if (!strcmp(arg, "--disconnect")) {
            const char *mode = argv[i++];
            if (!strcmp(mode, "graceful")) o->disconnect = GRACEFUL;
            else if (!strcmp(mode, "later")) o->disconnect = LATER;
            else if (!strcmp(mode, "now")) o->disconnect = NOW;
            else return 0;
        } else return 0;
    }
    return 1;
}

static int send_packet(ENetPeer *peer, enet_uint8 channel, const void *bytes,
                       size_t size, unsigned flags) {
    ENetPacket *packet = enet_packet_create(bytes, size, flags);
    if (!packet) return 0;
    if (enet_peer_send(peer, channel, packet) == 0) return 1;
    enet_packet_destroy(packet);
    return 0;
}

static int run_server(ENetHost *host, unsigned port) {
    printf("listening %u\n", port);
    fflush(stdout);

    ENetEvent event;
    for (;;) {
        int rc = enet_host_service(host, &event, 100);
        if (rc < 0) {
            fprintf(stderr, "server: enet_host_service failed\n");
            return 1;
        }
        if (!rc) continue;
        switch (event.type) {
        case ENET_EVENT_TYPE_CONNECT:
            printf("connect peer=%u\n", event.peer->incomingPeerID);
            break;
        case ENET_EVENT_TYPE_RECEIVE: {
            ENetPacket *p = event.packet;
            printf("recv ch=%u len=%zu flags=%u\n", event.channelID, p->dataLength, p->flags);
            int sent = send_packet(event.peer, event.channelID, p->data, p->dataLength,
                                   p->flags & (ENET_PACKET_FLAG_RELIABLE | ENET_PACKET_FLAG_UNSEQUENCED));
            enet_packet_destroy(p);
            if (!sent) {
                fprintf(stderr, "server: cannot queue echo\n");
                return 1;
            }
            // Do not let C reassemble a split client batch into one oversized echo.
            if (host->checksum && event.peer->mtu > ENET_PROTOCOL_MAXIMUM_MTU - sizeof(enet_uint32))
                enet_host_flush(host);
            break;
        }
        case ENET_EVENT_TYPE_DISCONNECT:
            printf("disconnect peer=%u\n", event.peer->incomingPeerID);
            break;
        default:
            break;
        }
        fflush(stdout);
    }
}

static enet_uint8 big[5000];

static size_t burst_message(unsigned i, enet_uint8 *bytes) {
    size_t size = i % 10 == 9 ? 3000 : 16;
    enet_uint32 id = ENET_HOST_TO_NET_32(i);
    memcpy(bytes, &id, sizeof id);
    for (size_t k = 4; k < size; k++) bytes[k] = (enet_uint8)(i * 31 + k * 7);
    return size;
}

typedef struct {
    int small_ok, big, unreliable, unsequenced;
    unsigned total, received, next[2], duplicates;
    int bad;
    enet_uint8 *seen;
    const char *hello;
    size_t big_len;
} Echoes;

static int send_messages(ENetPeer *peer, const Options *o, Echoes *e) {
    for (size_t i = 0; i < sizeof big; i++) big[i] = (enet_uint8)(i * 31 + 7);
    e->hello = o->fill_mtu ? "hello, blenet (mtu)!" : "hello, blenet";
    // Four bytes of header and two six-byte SEND_RELIABLE commands precede the payloads.
    e->big_len = o->fill_mtu ? peer->mtu - 16 - strlen(e->hello) : sizeof big;
    ENetHost *host = peer->host;
    if (o->fill_mtu) enet_host_flush(host);
    enet_uint32 packets = host->totalSentPackets, bytes_sent = host->totalSentData;
    if (!send_packet(peer, 0, e->hello, strlen(e->hello), ENET_PACKET_FLAG_RELIABLE) ||
        !send_packet(peer, 0, big, e->big_len, ENET_PACKET_FLAG_RELIABLE)) return 0;
    if (o->fill_mtu) {
        enet_host_flush(host);
        printf("batch datagrams=%u bytes=%u\n", host->totalSentPackets - packets, host->totalSentData - bytes_sent);
    }
    if (!send_packet(peer, 1, "unreliable", 10, 0) ||
        !send_packet(peer, 1, "unsequenced", 11, ENET_PACKET_FLAG_UNSEQUENCED)) return 0;

    enet_uint8 bytes[3000];
    for (unsigned i = 0; i < o->burst; i++) {
        size_t size = burst_message(i, bytes);
        if (!send_packet(peer, i % 2, bytes, size, ENET_PACKET_FLAG_RELIABLE)) return 0;
    }
    return 1;
}

static void record_burst(Echoes *e, unsigned channel, const ENetPacket *p) {
    enet_uint32 id;
    if (p->dataLength < sizeof id) {
        e->bad = 1;
        return;
    }
    memcpy(&id, p->data, sizeof id);
    unsigned i = ENET_NET_TO_HOST_32(id);
    enet_uint8 expected[3000];
    if (i >= e->total || channel != i % 2 || p->flags != ENET_PACKET_FLAG_RELIABLE ||
        p->dataLength != burst_message(i, expected) || memcmp(p->data, expected, p->dataLength)) {
        e->bad = 1;
        return;
    }
    if (e->seen[i]) {
        e->duplicates++;
        return;
    }
    if (e->next[channel] != i || (channel == 0 && !e->big)) e->bad = 1;
    e->next[channel] += 2;
    e->seen[i] = 1;
    e->received++;
}

static void record_echo(Echoes *e, unsigned channel, const ENetPacket *p) {
    printf("echo ch=%u len=%zu\n", channel, p->dataLength);
    if (!channel && p->flags == ENET_PACKET_FLAG_RELIABLE && p->dataLength == strlen(e->hello) &&
        !memcmp(p->data, e->hello, p->dataLength)) {
        if (e->small_ok) e->bad = 1;
        e->small_ok = 1;
    } else if (!channel && p->flags == ENET_PACKET_FLAG_RELIABLE && p->dataLength == e->big_len &&
               !memcmp(p->data, big, e->big_len)) {
        if (!e->small_ok || e->big) e->bad = 1;
        e->big = 1;
    } else if (channel == 1 && !p->flags && p->dataLength == 10 && !memcmp(p->data, "unreliable", 10)) {
        e->unreliable = 1;
    } else if (channel == 1 && p->flags == ENET_PACKET_FLAG_UNSEQUENCED && p->dataLength == 11 &&
               !memcmp(p->data, "unsequenced", 11)) {
        e->unsequenced = 1;
    } else {
        record_burst(e, channel, p);
    }
}

// enet_host_service can sleep for the entire timeout without retransmitting.
static int next_event(ENetHost *host, ENetEvent *event, unsigned start, unsigned timeout) {
    for (;;) {
        unsigned elapsed = enet_time_get() - start;
        if (elapsed >= timeout) return 0;
        unsigned left = timeout - elapsed;
        int rc = enet_host_service(host, event, left < 100 ? left : 100);
        if (rc < 0) fprintf(stderr, "client: enet_host_service failed\n");
        if (rc) return rc;
    }
}

static int complete(const Echoes *e) {
    return e->small_ok && e->big && e->received == e->total;
}

static int exchange(ENetPeer *peer, const Options *o, Echoes *e) {
    if (!send_messages(peer, o, e)) {
        fprintf(stderr, "client: cannot queue messages\n");
        return 0;
    }
    ENetEvent event;
    unsigned start = enet_time_get();
    unsigned timeout = o->wait_ms;
    int draining = 0;
    for (;;) {
        int rc = next_event(peer->host, &event, start, timeout);
        if (rc < 0 || (rc && event.type == ENET_EVENT_TYPE_DISCONNECT)) return 0;
        if (!rc) break;
        if (event.type != ENET_EVENT_TYPE_RECEIVE) continue;
        record_echo(e, event.channelID, event.packet);
        enet_packet_destroy(event.packet);
        if (!draining && complete(e)) {
            // Allow late unreliable echoes and check for duplicate reliable packets.
            draining = 1;
            start = enet_time_get();
            timeout = 200;
        }
    }

    if (o->disconnect == NOW) {
        enet_peer_disconnect_now(peer, 0);
        return 1;
    }
    if (o->disconnect == LATER) enet_peer_disconnect_later(peer, 0);
    else enet_peer_disconnect(peer, 0);
    start = enet_time_get();
    while (next_event(peer->host, &event, start, o->disconnect_ms) > 0) {
        if (event.type == ENET_EVENT_TYPE_DISCONNECT) return 1;
        if (event.type == ENET_EVENT_TYPE_RECEIVE) {
            record_echo(e, event.channelID, event.packet);
            enet_packet_destroy(event.packet);
        }
    }
    return 0;
}

static int run_client(ENetHost *host, ENetAddress *address, const Options *o) {
    if (enet_address_set_host(address, o->hostname) != 0) {
        fprintf(stderr, "client: cannot resolve %s\n", o->hostname);
        return 1;
    }
    ENetPeer *peer = enet_host_connect(host, address, 2, 0);
    ENetEvent event;
    if (!peer || next_event(host, &event, enet_time_get(), 5000) <= 0 ||
        event.type != ENET_EVENT_TYPE_CONNECT) {
        printf("connect timeout\n");
        return 1;
    }
    printf("connected\n");
    printf("mtu=%u\n", peer->mtu);

    Echoes e = { .total = o->burst, .next = {0, 1} };
    if (e.total) {
        e.seen = calloc(e.total, 1);
        if (!e.seen) {
            fprintf(stderr, "client: cannot allocate burst tracker\n");
            return 1;
        }
    }
    int disconnected = exchange(peer, o, &e);
    free(e.seen);
    printf("burst=%u/%u order=%s dup=%u\n", e.received, e.total, e.bad ? "bad" : "ok", e.duplicates);
    printf("small=%d big=%d unreliable=%d unsequenced=%d disconnected=%d\n",
           e.small_ok, e.big, e.unreliable, e.unsequenced, disconnected);
    return complete(&e) && !e.bad && !e.duplicates && disconnected ? 0 : 1;
}

int main(int argc, char **argv) {
    Options o = { .wait_ms = 5000, .disconnect_ms = 3000, .mtu = ENET_HOST_DEFAULT_MTU };
    if (!parse_options(&o, argc, argv)) {
        fprintf(stderr, "usage: enet_peer server PORT [--crc] [--rc] [--mtu N]\n"
                        "       enet_peer client HOST PORT [--crc] [--rc] [--mtu N] [--fill-mtu] [--burst N] [--wait-ms N]\n"
                        "                        [--disconnect graceful|later|now]\n");
        return 2;
    }
    if (enet_initialize() != 0) { fprintf(stderr, "enet_initialize failed\n"); return 1; }
    atexit(enet_deinitialize);
    ENetAddress address = { .host = ENET_HOST_ANY, .port = (enet_uint16)o.port };
    ENetHost *host = enet_host_create(o.hostname ? NULL : &address, o.hostname ? 1 : 32, 2, 0, 0);
    if (!host) { fprintf(stderr, "enet_host_create failed\n"); return 1; }
    host->mtu = o.mtu;
    if (o.crc) host->checksum = enet_crc32;
    if (o.rc && enet_host_compress_with_range_coder(host) != 0) {
        fprintf(stderr, "cannot enable range coder\n");
        enet_host_destroy(host);
        return 1;
    }
    int rc = o.hostname ? run_client(host, &address, &o) : run_server(host, o.port);
    enet_host_destroy(host);
    return rc;
}
