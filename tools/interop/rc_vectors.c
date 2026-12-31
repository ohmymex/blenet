// Generates fixed ENet range coder test vectors from upstream libenet.a.
// Output format (<OUT_DIR>/<name>.txt):
//   # input-len N
//   # output-len M
//   input <lowercase hex>
//   output <lowercase hex or empty when incompressible>

#include <enet/enet.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void write_hex(FILE *f, const uint8_t *data, size_t len) {
    for (size_t i = 0; i < len; i++) {
        fprintf(f, "%02x", data[i]);
    }
}

static int emit_vector(void *ctx, const char *out_dir, const char *name,
                       const uint8_t *input, size_t in_len) {
    uint8_t dummy = 0;
    const uint8_t *in_ptr = in_len > 0 ? input : &dummy;
    size_t out_cap = in_len > 0 ? in_len : 1;
    uint8_t *out = malloc(out_cap);
    if (!out) {
        fprintf(stderr, "%s: out of memory\n", name);
        return 1;
    }

    ENetBuffer buf = { .data = (void *)in_ptr, .dataLength = in_len };
    size_t out_len = 0;
    if (in_len > 0) {
        out_len = enet_range_coder_compress(ctx, &buf, 1, in_len, out, in_len);
    }

    if (out_len > 0) {
        uint8_t *roundtrip = malloc(in_len);
        if (!roundtrip) {
            free(out);
            fprintf(stderr, "%s: out of memory\n", name);
            return 1;
        }
        size_t dec_len = enet_range_coder_decompress(ctx, out, out_len, roundtrip, in_len);
        if (dec_len != in_len || memcmp(roundtrip, input, in_len) != 0) {
            fprintf(stderr, "%s: round-trip mismatch (got %zu, want %zu)\n", name, dec_len, in_len);
            free(roundtrip);
            free(out);
            return 1;
        }
        free(roundtrip);
    }

    char path[1024];
    int n = snprintf(path, sizeof(path), "%s/%s.txt", out_dir, name);
    if (n < 0 || (size_t)n >= sizeof(path)) {
        free(out);
        fprintf(stderr, "%s: output path too long\n", name);
        return 1;
    }

    FILE *f = fopen(path, "w");
    if (!f) {
        free(out);
        fprintf(stderr, "%s: cannot open %s\n", name, path);
        return 1;
    }

    fprintf(f, "# input-len %zu\n", in_len);
    fprintf(f, "# output-len %zu\n", out_len);
    fprintf(f, "input");
    if (in_len > 0) {
        fputc(' ', f);
        write_hex(f, input, in_len);
    }
    fputc('\n', f);
    fprintf(f, "output");
    if (out_len > 0) {
        fputc(' ', f);
        write_hex(f, out, out_len);
    }
    fputc('\n', f);

    fclose(f);
    free(out);
    printf("%-8s input=%4zu output=%4zu\n", name, in_len, out_len);
    return 0;
}

int main(int argc, char **argv) {
    if (argc != 2) {
        fprintf(stderr, "usage: rc_vectors OUT_DIR\n");
        return 2;
    }
    const char *out_dir = argv[1];

    void *ctx = enet_range_coder_create();
    if (!ctx) {
        fprintf(stderr, "enet_range_coder_create failed\n");
        return 1;
    }

    int rc = 0;

    rc |= emit_vector(ctx, out_dir, "empty", NULL, 0);

    const uint8_t single[1] = { 0x41 };
    rc |= emit_vector(ctx, out_dir, "single", single, sizeof(single));

    const uint8_t ascii[] = "hello, blenet";
    rc |= emit_vector(ctx, out_dir, "ascii", ascii, sizeof(ascii) - 1);

    uint8_t repeat[512];
    memset(repeat, 0, sizeof(repeat));
    rc |= emit_vector(ctx, out_dir, "repeat", repeat, sizeof(repeat));

    uint8_t ramp[5000];
    for (size_t i = 0; i < sizeof(ramp); i++) {
        ramp[i] = (uint8_t)(i * 31 + 7);
    }
    rc |= emit_vector(ctx, out_dir, "ramp", ramp, sizeof(ramp));

    // 48-byte CONNECT command body from testdata/enet-1.3.18/plain/handshake.txt datagram 0.
    const uint8_t connect_body[48] = {
        0x82, 0xff, 0x00, 0x01, 0x00, 0x00, 0xff, 0xff,
        0x00, 0x00, 0x05, 0x70, 0x00, 0x01, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x02, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x13, 0x88,
        0x00, 0x00, 0x00, 0x02, 0x00, 0x00, 0x00, 0x02,
        0x86, 0x4d, 0x00, 0x77, 0x00, 0x00, 0x00, 0x00,
    };
    rc |= emit_vector(ctx, out_dir, "connect", connect_body, sizeof(connect_body));

    uint8_t random_buf[1024];
    uint32_t x = 1;
    for (size_t i = 0; i < sizeof(random_buf); i++) {
        x = x * 1103515245u + 12345u;
        random_buf[i] = (uint8_t)(x >> 16);
    }
    rc |= emit_vector(ctx, out_dir, "random", random_buf, sizeof(random_buf));

    enet_range_coder_destroy(ctx);
    return rc;
}
