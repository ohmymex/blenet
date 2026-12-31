// Single-client UDP relay for interop tests.
#include <enet/enet.h>
#include <enet/time.h>
#include <errno.h>
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    ENetAddress listen, target;
    uint64_t seed;
    unsigned drop, dup, delay, jitter;
} Options;

static int number(const char *arg, uint64_t limit, uint64_t *out) {
    char *end;
    if (*arg < '0' || *arg > '9') return 0;
    errno = 0;
    uint64_t n = strtoull(arg, &end, 10);
    if (errno || *end || n > limit) return 0;
    *out = n;
    return 1;
}

static int parse_options(Options *o, int argc, char **argv) {
    uint64_t n;
    if (argc < 4 || argc % 2) return 0;
    if (!number(argv[1], UINT16_MAX, &n) || !n) return 0;
    o->listen.port = (enet_uint16)n;
    if (!number(argv[3], UINT16_MAX, &n) || !n) return 0;
    o->target.port = (enet_uint16)n;

    for (int i = 4; i < argc; i += 2) {
        if (!strcmp(argv[i], "--seed")) {
            if (!number(argv[i + 1], UINT64_MAX, &o->seed)) return 0;
        } else {
            if (!number(argv[i + 1], ENET_TIME_OVERFLOW - 1, &n)) return 0;
            if (!strcmp(argv[i], "--drop")) o->drop = (unsigned)n;
            else if (!strcmp(argv[i], "--dup")) o->dup = (unsigned)n;
            else if (!strcmp(argv[i], "--delay-ms")) o->delay = (unsigned)n;
            else if (!strcmp(argv[i], "--jitter-ms")) o->jitter = (unsigned)n;
            else return 0;
        }
    }
    return o->drop <= 1000 && o->dup <= 1000 && o->delay + o->jitter < ENET_TIME_OVERFLOW;
}

static uint64_t splitmix64(uint64_t *state) {
    uint64_t z = (*state += UINT64_C(0x9e3779b97f4a7c15));
    z = (z ^ (z >> 30)) * UINT64_C(0xbf58476d1ce4e5b9);
    z = (z ^ (z >> 27)) * UINT64_C(0x94d049bb133111eb);
    return z ^ (z >> 31);
}

typedef struct {
    ENetAddress dest;
    uint64_t arrival;
    unsigned due;
    int from_target, size;
    enet_uint8 bytes[];
} Datagram;

enum { CAPACITY = 4096, STATS_MS = 250 };

typedef struct {
    Datagram *pending[CAPACITY];
    unsigned count;
    ENetAddress client;
    uint64_t arrival, latest[2];
    uint64_t forwarded, dropped, duplicated, reordered;
    int changed;
} Relay;

static int schedule(Relay *r, Options *o, unsigned now, int from_target,
                    const enet_uint8 *bytes, int size, int copy) {
    unsigned jitter = (unsigned)(splitmix64(&o->seed) % (o->jitter + 1));
    if (r->count == CAPACITY) {
        r->dropped++;
        return 1;
    }
    Datagram *d = malloc(sizeof *d + (size_t)size);
    if (!d) return 0;
    d->dest = from_target ? r->client : o->target;
    d->arrival = r->arrival;
    d->due = now + o->delay + jitter;
    d->from_target = from_target;
    d->size = size;
    memcpy(d->bytes, bytes, (size_t)size);

    // Pop from the end. Equal deadlines leave earlier arrivals nearer the end.
    unsigned i = r->count++;
    while (i && ENET_TIME_GREATER_EQUAL(d->due, r->pending[i - 1]->due)) {
        r->pending[i] = r->pending[i - 1];
        i--;
    }
    r->pending[i] = d;
    if (copy) r->duplicated++;
    return 1;
}

static int receive_one(Relay *r, Options *o, ENetSocket sock) {
    enet_uint8 bytes[65536];
    ENetBuffer buf = { .data = bytes, .dataLength = sizeof bytes };
    ENetAddress src;
    int size = enet_socket_receive(sock, &src, &buf, 1);
    if (size == -1) return 0;
    if (size <= 0) return 1;
    int from_target = src.host == o->target.host && src.port == o->target.port;
    if (!from_target) r->client = src;
    r->arrival++;
    r->changed = 1;
    if (!r->client.port || splitmix64(&o->seed) % 1000 < o->drop) {
        r->dropped++;
        return 1;
    }
    unsigned now = enet_time_get();
    if (!schedule(r, o, now, from_target, bytes, size, 0)) return 0;
    if (splitmix64(&o->seed) % 1000 < o->dup)
        return schedule(r, o, now, from_target, bytes, size, 1);
    return 1;
}

static int forward_due(Relay *r, ENetSocket sock, unsigned now) {
    while (r->count) {
        Datagram *d = r->pending[r->count - 1];
        if (ENET_TIME_LESS(now, d->due)) break;
        ENetBuffer buf = { .data = d->bytes, .dataLength = (size_t)d->size };
        if (enet_socket_send(sock, &d->dest, &buf, 1) != d->size) return 0;
        uint64_t *latest = &r->latest[d->from_target];
        if (d->arrival < *latest) r->reordered++;
        else *latest = d->arrival;
        r->forwarded++;
        r->changed = 1;
        r->count--;
        free(d);
    }
    return 1;
}

static void run(Relay *r, Options *o, ENetSocket sock) {
    printf("relay listening %u\n", o->listen.port);
    fflush(stdout);
    unsigned last = enet_time_get();
    for (;;) {
        unsigned now = enet_time_get();
        if (!forward_due(r, sock, now)) {
            fprintf(stderr, "relay: enet_socket_send failed\n");
            return;
        }
        if (r->changed && now - last >= STATS_MS) {
            printf("stats forwarded=%" PRIu64 " dropped=%" PRIu64
                   " duplicated=%" PRIu64 " reordered=%" PRIu64 "\n",
                   r->forwarded, r->dropped, r->duplicated, r->reordered);
            fflush(stdout);
            last = now;
            r->changed = 0;
        }
        unsigned wait = r->changed ? STATS_MS - (now - last) : STATS_MS;
        if (r->count) {
            unsigned until_send = r->pending[r->count - 1]->due - now;
            if (until_send < wait) wait = until_send;
        }
        enet_uint32 condition = ENET_SOCKET_WAIT_RECEIVE | ENET_SOCKET_WAIT_INTERRUPT;
        if (enet_socket_wait(sock, &condition, wait) < 0) {
            fprintf(stderr, "relay: enet_socket_wait failed\n");
            return;
        }
        if ((condition & ENET_SOCKET_WAIT_RECEIVE) && !receive_one(r, o, sock)) {
            fprintf(stderr, "relay: cannot receive or queue datagram\n");
            return;
        }
    }
}

int main(int argc, char **argv) {
    Options o = { .seed = 1 };
    if (!parse_options(&o, argc, argv)) {
        fprintf(stderr, "usage: relay LISTEN_PORT TARGET_HOST TARGET_PORT [--seed N]\n"
                        "             [--drop PERMILLE] [--dup PERMILLE] [--delay-ms N] [--jitter-ms N]\n");
        return 2;
    }
    if (enet_initialize() != 0) { fprintf(stderr, "enet_initialize failed\n"); return 1; }
    atexit(enet_deinitialize);
    if (enet_address_set_host(&o.target, argv[2]) != 0) {
        fprintf(stderr, "relay: cannot resolve %s\n", argv[2]);
        return 1;
    }
    ENetSocket sock = enet_socket_create(ENET_SOCKET_TYPE_DATAGRAM);
    if (sock == ENET_SOCKET_NULL) {
        fprintf(stderr, "relay: cannot create socket\n");
        return 1;
    }
    if (enet_socket_bind(sock, &o.listen) != 0 ||
        enet_socket_set_option(sock, ENET_SOCKOPT_NONBLOCK, 1) != 0) {
        fprintf(stderr, "relay: cannot bind nonblocking socket on %u\n", o.listen.port);
    } else {
        Relay r = {0};
        run(&r, &o, sock);
        while (r.count) free(r.pending[--r.count]);
    }
    enet_socket_destroy(sock);
    return 1;
}
