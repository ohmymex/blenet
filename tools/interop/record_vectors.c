// Derived ENet 1.3.18 byte-level vector recorder for blenet.
// Links read-only against lsalzman/enet 1.3.18 (commit 5aa1b68) libenet.a.
// Captures every raw UDP datagram in both directions via a lossless loopback
// UDP relay and cross-checks inbound count with host->intercept on the server.

#include <arpa/inet.h>
#include <enet/enet.h>
#include <errno.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>

typedef struct {
    int sock;
    struct sockaddr_in srv_addr;
    struct sockaddr_in cli_addr;
    int has_cli;
    int use_crc;
    int use_rc;
    void *rc_ctx;
    FILE *out;
    const char *phase;
    struct timespec t0;
    int seq;
    int c2s;
    int s2c;
} Relay;

static int server_intercept_count = 0;

static int on_server_intercept(ENetHost *host, ENetEvent *event) {
    (void)host;
    (void)event;
    server_intercept_count++;
    return 0; // let ENet continue processing normally
}

static uint16_t read_u16_be(const uint8_t *p) {
    return (uint16_t)(((uint16_t)p[0] << 8) | p[1]);
}

static uint32_t read_u32_be(const uint8_t *p) {
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) |
           ((uint32_t)p[2] << 8) | (uint32_t)p[3];
}

static uint32_t read_u32_le(const uint8_t *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static double elapsed_ms(const struct timespec *t0) {
    struct timespec now;
    clock_gettime(CLOCK_MONOTONIC, &now);
    double sec = (double)(now.tv_sec - t0->tv_sec);
    double nsec = (double)(now.tv_nsec - t0->tv_nsec);
    return sec * 1000.0 + nsec / 1e6;
}

static const char *cmd_name(uint8_t id) {
    switch (id) {
    case ENET_PROTOCOL_COMMAND_NONE: return "NONE";
    case ENET_PROTOCOL_COMMAND_ACKNOWLEDGE: return "ACK";
    case ENET_PROTOCOL_COMMAND_CONNECT: return "CONNECT";
    case ENET_PROTOCOL_COMMAND_VERIFY_CONNECT: return "VERIFY_CONNECT";
    case ENET_PROTOCOL_COMMAND_DISCONNECT: return "DISCONNECT";
    case ENET_PROTOCOL_COMMAND_PING: return "PING";
    case ENET_PROTOCOL_COMMAND_SEND_RELIABLE: return "SEND_RELIABLE";
    case ENET_PROTOCOL_COMMAND_SEND_UNRELIABLE: return "SEND_UNRELIABLE";
    case ENET_PROTOCOL_COMMAND_SEND_FRAGMENT: return "SEND_FRAGMENT";
    case ENET_PROTOCOL_COMMAND_SEND_UNSEQUENCED: return "SEND_UNSEQUENCED";
    case ENET_PROTOCOL_COMMAND_BANDWIDTH_LIMIT: return "BANDWIDTH_LIMIT";
    case ENET_PROTOCOL_COMMAND_THROTTLE_CONFIGURE: return "THROTTLE_CONFIGURE";
    case ENET_PROTOCOL_COMMAND_SEND_UNRELIABLE_FRAGMENT: return "SEND_UNRELIABLE_FRAGMENT";
    default: return "UNKNOWN";
    }
}

static size_t cmd_header_size(uint8_t id) {
    switch (id) {
    case ENET_PROTOCOL_COMMAND_ACKNOWLEDGE: return sizeof(ENetProtocolAcknowledge);
    case ENET_PROTOCOL_COMMAND_CONNECT: return sizeof(ENetProtocolConnect);
    case ENET_PROTOCOL_COMMAND_VERIFY_CONNECT: return sizeof(ENetProtocolVerifyConnect);
    case ENET_PROTOCOL_COMMAND_DISCONNECT: return sizeof(ENetProtocolDisconnect);
    case ENET_PROTOCOL_COMMAND_PING: return sizeof(ENetProtocolPing);
    case ENET_PROTOCOL_COMMAND_SEND_RELIABLE: return sizeof(ENetProtocolSendReliable);
    case ENET_PROTOCOL_COMMAND_SEND_UNRELIABLE: return sizeof(ENetProtocolSendUnreliable);
    case ENET_PROTOCOL_COMMAND_SEND_FRAGMENT: return sizeof(ENetProtocolSendFragment);
    case ENET_PROTOCOL_COMMAND_SEND_UNSEQUENCED: return sizeof(ENetProtocolSendUnsequenced);
    case ENET_PROTOCOL_COMMAND_BANDWIDTH_LIMIT: return sizeof(ENetProtocolBandwidthLimit);
    case ENET_PROTOCOL_COMMAND_THROTTLE_CONFIGURE: return sizeof(ENetProtocolThrottleConfigure);
    case ENET_PROTOCOL_COMMAND_SEND_UNRELIABLE_FRAGMENT: return sizeof(ENetProtocolSendFragment);
    default: return 0;
    }
}

static void write_decode(Relay *r, const uint8_t *buf, size_t len) {
    if (len < 2) {
        fprintf(r->out, "truncated len=%zu", len);
        return;
    }
    uint16_t raw = read_u16_be(buf);
    int has_sent = (raw & ENET_PROTOCOL_HEADER_FLAG_SENT_TIME) != 0;
    int compressed = (raw & ENET_PROTOCOL_HEADER_FLAG_COMPRESSED) != 0;
    uint8_t session = (uint8_t)((raw & ENET_PROTOCOL_HEADER_SESSION_MASK) >> ENET_PROTOCOL_HEADER_SESSION_SHIFT);
    uint16_t peer_id = raw & (uint16_t)~(ENET_PROTOCOL_HEADER_FLAG_MASK | ENET_PROTOCOL_HEADER_SESSION_MASK);

    size_t hdr_len = has_sent ? sizeof(ENetProtocolHeader) : offsetof(ENetProtocolHeader, sentTime);
    if (len < hdr_len) {
        fprintf(r->out, "truncated_hdr peer=0x%03x", peer_id);
        return;
    }

    char flags[4];
    int fi = 0;
    if (has_sent) flags[fi++] = 'S';
    if (compressed) flags[fi++] = 'C';
    if (fi == 0) flags[fi++] = '-';
    flags[fi] = '\0';

    fprintf(r->out, "peer=0x%03x flags=%s sess=%u", peer_id, flags, session);
    if (has_sent) {
        fprintf(r->out, " sent=0x%04x", read_u16_be(buf + 2));
    }
    if (r->use_crc) {
        if (len < hdr_len + 4) {
            fprintf(r->out, " crc=TRUNC");
            return;
        }
        fprintf(r->out, " crc=0x%08x", read_u32_be(buf + hdr_len));
        hdr_len += 4;
    }

    uint8_t decomp[4096];
    const uint8_t *body = buf + hdr_len;
    size_t body_len = len - hdr_len;
    if (compressed) {
        if (!r->rc_ctx) {
            fprintf(r->out, " cmds=[COMPRESSED_NO_CTX]");
            return;
        }
        size_t got = enet_range_coder_decompress(r->rc_ctx, body, body_len, decomp, sizeof(decomp));
        if (got == 0) {
            fprintf(r->out, " cmds=[DECOMPRESS_FAILED]");
            return;
        }
        fprintf(r->out, " raw_body=%zu", got);
        body = decomp;
        body_len = got;
    }

    fprintf(r->out, " cmds=[");
    size_t off = 0;
    int first = 1;
    while (off + sizeof(ENetProtocolCommandHeader) <= body_len) {
        const uint8_t *cp = body + off;
        uint8_t cmd_byte = cp[0];
        uint8_t cmd_id = cmd_byte & ENET_PROTOCOL_COMMAND_MASK;
        uint8_t ch = cp[1];
        uint16_t rseq = read_u16_be(cp + 2);
        int ack_flag = (cmd_byte & ENET_PROTOCOL_COMMAND_FLAG_ACKNOWLEDGE) != 0;
        int unseq_flag = (cmd_byte & ENET_PROTOCOL_COMMAND_FLAG_UNSEQUENCED) != 0;

        size_t csize = cmd_header_size(cmd_id);
        if (csize == 0 || off + csize > body_len) {
            if (!first) fprintf(r->out, ",");
            fprintf(r->out, "TRUNC(%u)", cmd_id);
            break;
        }
        if (!first) fprintf(r->out, ",");
        first = 0;
        fprintf(r->out, "%s(ch=%u,rseq=%u", cmd_name(cmd_id), ch, rseq);
        if (ack_flag) fprintf(r->out, ",A");
        if (unseq_flag) fprintf(r->out, ",U");

        size_t payload_len = 0;
        switch (cmd_id) {
        case ENET_PROTOCOL_COMMAND_ACKNOWLEDGE:
            fprintf(r->out, ",ack=%u,sent=0x%04x",
                    read_u16_be(cp + 4), read_u16_be(cp + 6));
            break;
        case ENET_PROTOCOL_COMMAND_CONNECT:
            fprintf(r->out, ",opid=%u,mtu=%u,win=%u,chs=%u,cid=0x%08x,data=%u",
                    read_u16_be(cp + 4), read_u32_be(cp + 8), read_u32_be(cp + 12),
                    read_u32_be(cp + 16), read_u32_le(cp + 40), read_u32_be(cp + 44));
            break;
        case ENET_PROTOCOL_COMMAND_VERIFY_CONNECT:
            fprintf(r->out, ",opid=%u,mtu=%u,win=%u,chs=%u,cid=0x%08x",
                    read_u16_be(cp + 4), read_u32_be(cp + 8), read_u32_be(cp + 12),
                    read_u32_be(cp + 16), read_u32_le(cp + 40));
            break;
        case ENET_PROTOCOL_COMMAND_DISCONNECT:
            fprintf(r->out, ",data=0x%x", read_u32_be(cp + 4));
            break;
        case ENET_PROTOCOL_COMMAND_SEND_RELIABLE:
            payload_len = read_u16_be(cp + 4);
            fprintf(r->out, ",len=%zu", payload_len);
            break;
        case ENET_PROTOCOL_COMMAND_SEND_UNRELIABLE:
            payload_len = read_u16_be(cp + 6);
            fprintf(r->out, ",useq=%u,len=%zu", read_u16_be(cp + 4), payload_len);
            break;
        case ENET_PROTOCOL_COMMAND_SEND_UNSEQUENCED:
            payload_len = read_u16_be(cp + 6);
            fprintf(r->out, ",grp=%u,len=%zu", read_u16_be(cp + 4), payload_len);
            break;
        case ENET_PROTOCOL_COMMAND_SEND_FRAGMENT:
        case ENET_PROTOCOL_COMMAND_SEND_UNRELIABLE_FRAGMENT:
            payload_len = read_u16_be(cp + 6);
            fprintf(r->out, ",start=%u,len=%zu,cnt=%u,num=%u,tot=%u,off=%u",
                    read_u16_be(cp + 4), payload_len, read_u32_be(cp + 8),
                    read_u32_be(cp + 12), read_u32_be(cp + 16), read_u32_be(cp + 20));
            break;
        default:
            break;
        }
        fprintf(r->out, ")");
        if (off + csize + payload_len > body_len) {
            fprintf(r->out, ",PAYLOAD_TRUNC");
            break;
        }
        off += csize + payload_len;
    }
    fprintf(r->out, "]");
}

static void log_datagram(Relay *r, const char *dir, const uint8_t *buf, size_t len) {
    double t = elapsed_ms(&r->t0);
    fprintf(r->out, "%d %s %s %.3f %zu ", r->seq++, dir, r->phase, t, len);
    for (size_t i = 0; i < len; i++) fprintf(r->out, "%02x", buf[i]);
    fprintf(r->out, " | ");
    write_decode(r, buf, len);
    fprintf(r->out, "\n");
}

static void pump_relay(Relay *r) {
    uint8_t buf[4096];
    for (;;) {
        struct sockaddr_in from;
        socklen_t flen = sizeof(from);
        ssize_t n = recvfrom(r->sock, buf, sizeof(buf), 0, (struct sockaddr *)&from, &flen);
        if (n < 0) {
            if (errno == EAGAIN || errno == EWOULDBLOCK) break;
            break;
        }
        if (from.sin_port == r->srv_addr.sin_port && from.sin_addr.s_addr == r->srv_addr.sin_addr.s_addr) {
            r->s2c++;
            log_datagram(r, "S->C", buf, (size_t)n);
            if (r->has_cli) {
                sendto(r->sock, buf, (size_t)n, 0, (struct sockaddr *)&r->cli_addr, sizeof(r->cli_addr));
            }
        } else {
            r->cli_addr = from;
            r->has_cli = 1;
            r->c2s++;
            log_datagram(r, "C->S", buf, (size_t)n);
            sendto(r->sock, buf, (size_t)n, 0, (struct sockaddr *)&r->srv_addr, sizeof(r->srv_addr));
        }
    }
}

static int make_relay_sock(uint16_t *out_port) {
    int fd = socket(AF_INET, SOCK_DGRAM, 0);
    if (fd < 0) return -1;
    int flags = fcntl(fd, F_GETFL, 0);
    fcntl(fd, F_SETFL, flags | O_NONBLOCK);
    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    addr.sin_port = 0;
    if (bind(fd, (struct sockaddr *)&addr, sizeof(addr)) != 0) { close(fd); return -1; }
    socklen_t alen = sizeof(addr);
    if (getsockname(fd, (struct sockaddr *)&addr, &alen) != 0) { close(fd); return -1; }
    *out_port = ntohs(addr.sin_port);
    return fd;
}

static void step_all(ENetHost *srv, ENetHost *cli, Relay *r,
                     int *srv_conn, int *cli_conn, int *srv_disc, int *cli_disc,
                     int *srv_rx, int *cli_rx, size_t *cli_rx_len, uint8_t *cli_rx_buf, size_t cli_rx_cap,
                     int echo_on_srv) {
    ENetEvent ev;
    while (enet_host_service(cli, &ev, 0) > 0) {
        if (ev.type == ENET_EVENT_TYPE_CONNECT) (*cli_conn)++;
        if (ev.type == ENET_EVENT_TYPE_DISCONNECT) (*cli_disc)++;
        if (ev.type == ENET_EVENT_TYPE_RECEIVE) {
            (*cli_rx)++;
            if (cli_rx_len) *cli_rx_len = ev.packet->dataLength;
            if (cli_rx_buf && ev.packet->dataLength <= cli_rx_cap) {
                memcpy(cli_rx_buf, ev.packet->data, ev.packet->dataLength);
            }
            enet_packet_destroy(ev.packet);
        }
    }
    pump_relay(r);
    while (enet_host_service(srv, &ev, 0) > 0) {
        if (ev.type == ENET_EVENT_TYPE_CONNECT) (*srv_conn)++;
        if (ev.type == ENET_EVENT_TYPE_DISCONNECT) (*srv_disc)++;
        if (ev.type == ENET_EVENT_TYPE_RECEIVE) {
            (*srv_rx)++;
            if (echo_on_srv) {
                ENetPacket *echo = enet_packet_create(
                    ev.packet->data,
                    ev.packet->dataLength,
                    ev.packet->flags & (ENET_PACKET_FLAG_RELIABLE | ENET_PACKET_FLAG_UNSEQUENCED));
                enet_peer_send(ev.peer, ev.channelID, echo);
                enet_host_flush(srv);
            }
            enet_packet_destroy(ev.packet);
        }
    }
    pump_relay(r);
}

static int run_scenario(const char *scenario, const char *mode, int use_crc, int use_rc, const char *out_path) {
    FILE *out = fopen(out_path, "w");
    if (!out) { fprintf(stderr, "cannot open %s\n", out_path); return 1; }

    ENetAddress srv_bind = { .host = ENET_HOST_ANY, .port = 0 };
    enet_address_set_host(&srv_bind, "127.0.0.1");
    ENetHost *srv = enet_host_create(&srv_bind, 32, 2, 0, 0);
    if (!srv) { fclose(out); return 1; }
    uint16_t srv_port = srv->address.port;
    server_intercept_count = 0;
    srv->intercept = on_server_intercept;

    ENetHost *cli = enet_host_create(NULL, 1, 2, 0, 0);
    if (!cli) { enet_host_destroy(srv); fclose(out); return 1; }

    if (use_crc) {
        srv->checksum = enet_crc32;
        cli->checksum = enet_crc32;
    }
    if (use_rc) {
        enet_host_compress_with_range_coder(srv);
        enet_host_compress_with_range_coder(cli);
    }

    uint16_t relay_port = 0;
    int rsock = make_relay_sock(&relay_port);
    if (rsock < 0) { enet_host_destroy(cli); enet_host_destroy(srv); fclose(out); return 1; }

    Relay relay;
    memset(&relay, 0, sizeof(relay));
    relay.sock = rsock;
    relay.srv_addr.sin_family = AF_INET;
    relay.srv_addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    relay.srv_addr.sin_port = htons(srv_port);
    relay.use_crc = use_crc;
    relay.use_rc = use_rc;
    relay.rc_ctx = use_rc ? enet_range_coder_create() : NULL;
    relay.out = out;
    relay.phase = "handshake";
    clock_gettime(CLOCK_MONOTONIC, &relay.t0);

    fprintf(out, "# enet-upstream=lsalzman/enet 1.3.18 (commit 5aa1b68)\n");
    fprintf(out, "# scenario=%s mode=%s crc=%d rc=%d\n", scenario, mode, use_crc, use_rc);
    fprintf(out, "# format: seq dir phase t_ms len hex | decode\n");
    fprintf(out, "# nondeterministic: connectID, sentTime, session, t_ms (and checksum bytes covering them)\n");

    ENetAddress target;
    enet_address_set_host(&target, "127.0.0.1");
    target.port = relay_port;
    ENetPeer *peer = enet_host_connect(cli, &target, 2, 0);

    int srv_conn = 0, cli_conn = 0, srv_disc = 0, cli_disc = 0, srv_rx = 0, cli_rx = 0;
    uint8_t rx_buf[6000];
    size_t rx_len = 0;

    for (int i = 0; i < 1000 && !(srv_conn && cli_conn); i++) {
        step_all(srv, cli, &relay, &srv_conn, &cli_conn, &srv_disc, &cli_disc,
                 &srv_rx, &cli_rx, &rx_len, rx_buf, sizeof(rx_buf), 1);
        usleep(1000);
    }
    // Drain any immediate post-handshake ACK
    for (int i = 0; i < 20; i++) {
        step_all(srv, cli, &relay, &srv_conn, &cli_conn, &srv_disc, &cli_disc,
                 &srv_rx, &cli_rx, &rx_len, rx_buf, sizeof(rx_buf), 1);
        usleep(1000);
    }

    int ok = (srv_conn && cli_conn);

    if (strcmp(scenario, "handshake") == 0) {
        // Done!
    } else if (strcmp(scenario, "reliable_small") == 0) {
        relay.phase = "reliable_small";
        const char *msg = "hello, blenet";
        enet_peer_send(peer, 0, enet_packet_create(msg, 13, ENET_PACKET_FLAG_RELIABLE));
        enet_host_flush(cli);
        for (int i = 0; i < 500 && !(srv_rx >= 1 && cli_rx >= 1); i++) {
            step_all(srv, cli, &relay, &srv_conn, &cli_conn, &srv_disc, &cli_disc,
                     &srv_rx, &cli_rx, &rx_len, rx_buf, sizeof(rx_buf), 1);
            usleep(1000);
        }
        for (int i = 0; i < 20; i++) {
            step_all(srv, cli, &relay, &srv_conn, &cli_conn, &srv_disc, &cli_disc,
                     &srv_rx, &cli_rx, &rx_len, rx_buf, sizeof(rx_buf), 1);
            usleep(1000);
        }
        ok = ok && srv_rx == 1 && cli_rx == 1 && rx_len == 13 && memcmp(rx_buf, msg, 13) == 0;
    } else if (strcmp(scenario, "reliable_frag_5000") == 0) {
        relay.phase = "reliable_frag_5000";
        static uint8_t big[5000];
        for (size_t i = 0; i < sizeof(big); i++) big[i] = (uint8_t)(i * 31 + 7);
        enet_peer_send(peer, 0, enet_packet_create(big, sizeof(big), ENET_PACKET_FLAG_RELIABLE));
        enet_host_flush(cli);
        for (int i = 0; i < 1000 && !(srv_rx >= 1 && cli_rx >= 1); i++) {
            step_all(srv, cli, &relay, &srv_conn, &cli_conn, &srv_disc, &cli_disc,
                     &srv_rx, &cli_rx, &rx_len, rx_buf, sizeof(rx_buf), 1);
            usleep(1000);
        }
        for (int i = 0; i < 30; i++) {
            step_all(srv, cli, &relay, &srv_conn, &cli_conn, &srv_disc, &cli_disc,
                     &srv_rx, &cli_rx, &rx_len, rx_buf, sizeof(rx_buf), 1);
            usleep(1000);
        }
        ok = ok && srv_rx == 1 && cli_rx == 1 && rx_len == sizeof(big) && memcmp(rx_buf, big, sizeof(big)) == 0;
    } else if (strcmp(scenario, "unreliable") == 0) {
        relay.phase = "unreliable";
        const char *msg = "unreliable";
        enet_peer_send(peer, 1, enet_packet_create(msg, 10, 0));
        enet_host_flush(cli);
        for (int i = 0; i < 500 && !(srv_rx >= 1 && cli_rx >= 1); i++) {
            step_all(srv, cli, &relay, &srv_conn, &cli_conn, &srv_disc, &cli_disc,
                     &srv_rx, &cli_rx, &rx_len, rx_buf, sizeof(rx_buf), 1);
            usleep(1000);
        }
        for (int i = 0; i < 15; i++) {
            step_all(srv, cli, &relay, &srv_conn, &cli_conn, &srv_disc, &cli_disc,
                     &srv_rx, &cli_rx, &rx_len, rx_buf, sizeof(rx_buf), 1);
            usleep(1000);
        }
        ok = ok && srv_rx == 1 && cli_rx == 1 && rx_len == 10 && memcmp(rx_buf, msg, 10) == 0;
    } else if (strcmp(scenario, "unsequenced") == 0) {
        relay.phase = "unsequenced";
        const char *msg = "unsequenced";
        enet_peer_send(peer, 1, enet_packet_create(msg, 11, ENET_PACKET_FLAG_UNSEQUENCED));
        enet_host_flush(cli);
        for (int i = 0; i < 500 && !(srv_rx >= 1 && cli_rx >= 1); i++) {
            step_all(srv, cli, &relay, &srv_conn, &cli_conn, &srv_disc, &cli_disc,
                     &srv_rx, &cli_rx, &rx_len, rx_buf, sizeof(rx_buf), 1);
            usleep(1000);
        }
        for (int i = 0; i < 15; i++) {
            step_all(srv, cli, &relay, &srv_conn, &cli_conn, &srv_disc, &cli_disc,
                     &srv_rx, &cli_rx, &rx_len, rx_buf, sizeof(rx_buf), 1);
            usleep(1000);
        }
        ok = ok && srv_rx == 1 && cli_rx == 1 && rx_len == 11 && memcmp(rx_buf, msg, 11) == 0;
    } else if (strcmp(scenario, "ping") == 0) {
        relay.phase = "ping";
        enet_peer_ping(peer);
        enet_host_flush(cli);
        int start_seq = relay.seq;
        for (int i = 0; i < 100 && (relay.seq - start_seq) < 2; i++) {
            step_all(srv, cli, &relay, &srv_conn, &cli_conn, &srv_disc, &cli_disc,
                     &srv_rx, &cli_rx, &rx_len, rx_buf, sizeof(rx_buf), 1);
            usleep(1000);
        }
        for (int i = 0; i < 15; i++) {
            step_all(srv, cli, &relay, &srv_conn, &cli_conn, &srv_disc, &cli_disc,
                     &srv_rx, &cli_rx, &rx_len, rx_buf, sizeof(rx_buf), 1);
            usleep(1000);
        }
        ok = ok && (relay.seq - start_seq) >= 2;
    } else if (strcmp(scenario, "disconnect") == 0) {
        relay.phase = "disconnect";
        enet_peer_disconnect(peer, 0x42);
        enet_host_flush(cli);
        for (int i = 0; i < 500 && !(srv_disc && cli_disc); i++) {
            step_all(srv, cli, &relay, &srv_conn, &cli_conn, &srv_disc, &cli_disc,
                     &srv_rx, &cli_rx, &rx_len, rx_buf, sizeof(rx_buf), 1);
            usleep(1000);
        }
        for (int i = 0; i < 15; i++) {
            step_all(srv, cli, &relay, &srv_conn, &cli_conn, &srv_disc, &cli_disc,
                     &srv_rx, &cli_rx, &rx_len, rx_buf, sizeof(rx_buf), 1);
            usleep(1000);
        }
        ok = ok && srv_disc && cli_disc;
    } else {
        fprintf(stderr, "unknown scenario: %s\n", scenario);
        ok = 0;
    }

    fprintf(out, "# summary: datagrams=%d c2s=%d s2c=%d server_intercept=%d ok=%d\n",
            relay.seq, relay.c2s, relay.s2c, server_intercept_count, ok);
    printf("%-18s %-7s datagrams=%2d c2s=%2d s2c=%2d intercept=%2d ok=%d\n",
           scenario, mode, relay.seq, relay.c2s, relay.s2c, server_intercept_count, ok);

    if (relay.rc_ctx) enet_range_coder_destroy(relay.rc_ctx);
    close(rsock);
    enet_host_destroy(cli);
    enet_host_destroy(srv);
    fclose(out);
    return (ok && relay.c2s == server_intercept_count) ? 0 : 1;
}

int main(int argc, char **argv) {
    if (argc != 2) {
        fprintf(stderr, "usage: record_vectors OUT_DIR\n");
        return 2;
    }
    if (enet_initialize() != 0) {
        fprintf(stderr, "enet_initialize failed\n");
        return 1;
    }
    atexit(enet_deinitialize);

    const char *scenarios[] = {
        "handshake",
        "reliable_small",
        "reliable_frag_5000",
        "unreliable",
        "unsequenced",
        "ping",
        "disconnect",
    };
    struct { const char *name; int crc; int rc; } modes[] = {
        { "plain", 0, 0 },
        { "crc", 1, 0 },
        { "crc-rc", 1, 1 },
    };

    int rc = 0;
    char path[1024];
    for (size_t m = 0; m < 3; m++) {
        for (size_t s = 0; s < 7; s++) {
            snprintf(path, sizeof(path), "%s/%s/%s.txt", argv[1], modes[m].name, scenarios[s]);
            rc |= run_scenario(scenarios[s], modes[m].name, modes[m].crc, modes[m].rc, path);
        }
    }
    return rc;
}
