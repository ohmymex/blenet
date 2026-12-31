// Reference peer built on upstream ENet 1.3.18, used to test blenet interop.
//
//   enet_peer server PORT [--crc] [--rc]
//       Echoes every packet back on the same channel with the same flags.
//   enet_peer client HOST PORT [--crc] [--rc]
//       Sends a reliable 13-byte message on channel 0, a reliable 5000-byte
//       message on channel 0 (forces fragmentation), and an unreliable message
//       on channel 1, then waits for the echoes and disconnects.
//
// --crc sets host->checksum = enet_crc32; --rc enables the range coder.
// One line per event goes to stdout so a test can match on it.
// Exit code 0 means every expected echo arrived.

#include <enet/enet.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void configure(ENetHost *host, int argc, char **argv) {
    for (int i = 0; i < argc; i++) {
        if (strcmp(argv[i], "--crc") == 0) host->checksum = enet_crc32;
        if (strcmp(argv[i], "--rc") == 0) enet_host_compress_with_range_coder(host);
    }
}

static int run_server(int port, int argc, char **argv) {
    ENetAddress address = { .host = ENET_HOST_ANY, .port = (enet_uint16)port };
    ENetHost *host = enet_host_create(&address, 32, 2, 0, 0);
    if (host == NULL) { fprintf(stderr, "server: enet_host_create failed\n"); return 1; }
    configure(host, argc, argv);
    printf("listening %d\n", port);
    fflush(stdout);

    ENetEvent event;
    for (;;) {
        while (enet_host_service(host, &event, 100) > 0) {
            switch (event.type) {
            case ENET_EVENT_TYPE_CONNECT:
                printf("connect peer=%u\n", event.peer->incomingPeerID);
                break;
            case ENET_EVENT_TYPE_RECEIVE: {
                printf("recv ch=%u len=%zu flags=%u\n", event.channelID,
                       event.packet->dataLength, event.packet->flags);
                ENetPacket *echo = enet_packet_create(event.packet->data,
                    event.packet->dataLength,
                    event.packet->flags & (ENET_PACKET_FLAG_RELIABLE | ENET_PACKET_FLAG_UNSEQUENCED));
                enet_peer_send(event.peer, event.channelID, echo);
                enet_packet_destroy(event.packet);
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
}

static int run_client(const char *hostname, int port, int argc, char **argv) {
    ENetHost *host = enet_host_create(NULL, 1, 2, 0, 0);
    if (host == NULL) { fprintf(stderr, "client: enet_host_create failed\n"); return 1; }
    configure(host, argc, argv);

    ENetAddress address = { .port = (enet_uint16)port };
    if (enet_address_set_host(&address, hostname) != 0) {
        fprintf(stderr, "client: cannot resolve %s\n", hostname);
        return 1;
    }
    ENetPeer *peer = enet_host_connect(host, &address, 2, 0);
    ENetEvent event;
    if (enet_host_service(host, &event, 5000) <= 0 || event.type != ENET_EVENT_TYPE_CONNECT) {
        printf("connect timeout\n");
        return 1;
    }
    printf("connected\n");

    static char big[5000];
    for (size_t i = 0; i < sizeof big; i++) big[i] = (char)(i * 31 + 7);
    enet_peer_send(peer, 0, enet_packet_create("hello, blenet", 13, ENET_PACKET_FLAG_RELIABLE));
    enet_peer_send(peer, 0, enet_packet_create(big, sizeof big, ENET_PACKET_FLAG_RELIABLE));
    enet_peer_send(peer, 1, enet_packet_create("unreliable", 10, 0));

    int small_ok = 0, big_ok = 0, unreliable_seen = 0;
    for (int waited = 0; waited < 5000 && !(small_ok && big_ok); waited += 100) {
        while (enet_host_service(host, &event, 100) > 0) {
            if (event.type != ENET_EVENT_TYPE_RECEIVE) continue;
            ENetPacket *p = event.packet;
            printf("echo ch=%u len=%zu\n", event.channelID, p->dataLength);
            if (p->dataLength == 13 && memcmp(p->data, "hello, blenet", 13) == 0) small_ok = 1;
            if (p->dataLength == sizeof big && memcmp(p->data, big, sizeof big) == 0) big_ok = 1;
            if (event.channelID == 1) unreliable_seen = 1;
            enet_packet_destroy(p);
        }
    }

    enet_peer_disconnect(peer, 0);
    int disconnected = 0;
    while (!disconnected && enet_host_service(host, &event, 3000) > 0) {
        if (event.type == ENET_EVENT_TYPE_RECEIVE) enet_packet_destroy(event.packet);
        if (event.type == ENET_EVENT_TYPE_DISCONNECT) disconnected = 1;
    }
    printf("small=%d big=%d unreliable=%d disconnected=%d\n", small_ok, big_ok, unreliable_seen, disconnected);
    enet_host_destroy(host);
    // Unreliable delivery is not guaranteed, so it does not affect the exit code.
    return (small_ok && big_ok && disconnected) ? 0 : 1;
}

int main(int argc, char **argv) {
    if (enet_initialize() != 0) { fprintf(stderr, "enet_initialize failed\n"); return 1; }
    atexit(enet_deinitialize);
    if (argc >= 3 && strcmp(argv[1], "server") == 0)
        return run_server(atoi(argv[2]), argc - 3, argv + 3);
    if (argc >= 4 && strcmp(argv[1], "client") == 0)
        return run_client(argv[2], atoi(argv[3]), argc - 4, argv + 4);
    fprintf(stderr, "usage: enet_peer server PORT [--crc] [--rc]\n"
                    "       enet_peer client HOST PORT [--crc] [--rc]\n");
    return 2;
}
