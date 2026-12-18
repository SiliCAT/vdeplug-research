/* G05 / V01.08: test unmodified vdestream parser.
 * Upstream: https://github.com/rd235/vdeplug4
 * Pin: 8648f219faf26fac7de4422b42515f069bc13db5
 * Build (UP points to that checkout):
 *   cc -std=c11 -Wall -Wextra -I"$UP/include" stream_boundaries.c \
 *     "$UP/libvdeplug4/libvdestream.c" -o stream_boundaries
 * Run: ./stream_boundaries (0=pass, 1=integrity failure, 2=setup failure).
 */
#include <stdio.h>
#include <string.h>
#include <libvdeplug.h>

enum { A = 64, B = 1514, N = 2 + A + 2 + B };
static unsigned char wire[N];

struct result { unsigned count, errors, mismatch; };

static ssize_t on_frame(void *arg, void *buf, size_t len)
{
    struct result *r = arg;
    size_t expected = r->count == 0 ? A : B;
    unsigned char *p = wire + (r->count == 0 ? 2 : A + 4);
    if (r->count >= 2 || len != expected || memcmp(buf, p, expected))
        r->mismatch++;
    r->count++;
    return (ssize_t)len;
}

static void on_error(void *arg, int type, char *format, ...)
{
    (void)type;
    (void)format;
    ((struct result *)arg)->errors++;
}

static int run(const char *name, size_t split, int bytewise)
{
    struct result r = {0};
    VDESTREAM *s = vdestream_open(&r, -1, on_frame, on_error);
    if (!s) return 2;
    if (bytewise) {
        for (size_t i = 0; i < N; i++)
            vdestream_recv(s, wire + i, 1);
    } else {
        vdestream_recv(s, wire, split);
        if (split < N)
            vdestream_recv(s, wire + split, N - split);
    }
    vdestream_close(s);
    int fail = r.count != 2 || r.errors || r.mismatch;
    printf("%-24s %s frames=%u/2 errors=%u mismatch=%u\n",
           name, fail ? "FAIL" : "PASS", r.count, r.errors, r.mismatch);
    return fail;
}

int main(void)
{
    wire[0] = A >> 8;
    wire[1] = A & 255;
    memset(wire + 2, 0xff, A);
    wire[A + 2] = B >> 8;
    wire[A + 3] = B & 255;
    memset(wire + A + 4, 0xa5, B);
    const struct { const char *name; size_t cut; int bytewise; } cases[] = {
        {"T01 whole stream", N, 0},
        {"T02 payload split", 20, 0},
        {"T03 first header split", 1, 0},
        {"T04 frame boundary", A + 2, 0},
        {"T05 next header split", A + 3, 0},
        {"T06 bytewise stream", 0, 1},
    };
    unsigned failed = 0;
    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        int rc = run(cases[i].name, cases[i].cut, cases[i].bytewise);
        if (rc == 2) return 2;
        failed += rc != 0;
    }
    printf("SUMMARY failed=%u total=%zu\n", failed,
           sizeof cases / sizeof cases[0]);
    return failed ? 1 : 0;
}
