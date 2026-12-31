/*
 * A tap of three fingers at once, told from everything else fingers do. No calls of the system's: tests/gesture-test.c tries it on a PC.
 *
 * TAP_LOOK comes as the third finger lands: the picture is taken then, before the app under the fingers has answered them. TAP_FIRE comes as
 * the last finger leaves and it was a tap; TAP_DROP where it became something else, and the picture is thrown away.
 */
#ifndef TRISHOT_GESTURE_H
#define TRISHOT_GESTURE_H
#include <string.h>

enum { TAP_NONE, TAP_LOOK, TAP_FIRE, TAP_DROP };
enum { TAP_DOWN = 100, TAP_MOVE = 101, TAP_UP = 102 };      /* Screen's numbers */
#define TAP_FINGERS 3
#define TAP_IDS 16
#define TAP_LAND_MS 250                                      /* from the first finger's landing to the third's */
#define TAP_ALL_MS 800                                       /* to the last one's leaving */

typedef struct {
    unsigned down;                                           /* a bit for each finger on the screen */
    int seen, looked, failed, slop, x[TAP_IDS], y[TAP_IDS];
    long first;
} tap_state;

static inline void tap_begin(tap_state *g, int slop) { memset(g, 0, sizeof(*g)); g->slop = slop; }

static inline int tap_fail(tap_state *g)
{
    const int had = g->looked && !g->failed;
    g->failed = 1;
    return had ? TAP_DROP : TAP_NONE;
}

/* Touches were missed: whatever is on the screen now is not a tap, and the next begins with nothing. */
static inline int tap_lost(tap_state *g)
{
    const int r = tap_fail(g);
    g->down = 0;
    return r;
}

static inline int tap_touch(tap_state *g, int type, int id, int x, int y, long now)
{
    unsigned bit;
    int n = 0, i, dx, dy;
    if (id < 0 || id >= TAP_IDS) return tap_fail(g);
    bit = 1u << id;
    if (type == TAP_DOWN) {
        if (!g->down) { g->seen = g->looked = g->failed = 0; g->first = now; }
        g->down |= bit;
        g->x[id] = x;
        g->y[id] = y;
        g->seen++;
        if (g->failed) return TAP_NONE;
        for (i = 0; i < TAP_IDS; i++) n += (g->down >> i) & 1;
        if (n < g->seen || n > TAP_FINGERS || now - g->first > TAP_LAND_MS) return tap_fail(g);     /* one left before the others came, or a fourth */
        if (n == TAP_FINGERS) { g->looked = 1; return TAP_LOOK; }
        return TAP_NONE;
    }
    if (!(g->down & bit)) return TAP_NONE;                    /* it landed before we looked */
    dx = x - g->x[id];
    dy = y - g->y[id];
    if (type == TAP_MOVE) return !g->failed && dx * dx + dy * dy > g->slop * g->slop ? tap_fail(g) : TAP_NONE;
    if (type != TAP_UP) return TAP_NONE;
    g->down &= ~bit;
    if (g->failed) return TAP_NONE;
    if (dx * dx + dy * dy > g->slop * g->slop || now - g->first > TAP_ALL_MS) return tap_fail(g);
    if (g->down || !g->looked) return TAP_NONE;
    g->looked = 0;
    return TAP_FIRE;
}

/*
 * /dev/screen/input: the last 512 touches of the whole screen, 16 bytes each, the newest last:
 * the kind (100 to 102), the device, two bytes of no meaning, the finger, 0, x and y of 16 bits, the finger's width and height, zeros.
 */
#define HISTORY 8192
#define RECORD 16

/* How many of the newest are not in the look before; -1: all of them, so there may have been more. */
static inline int history_new(const unsigned char *was, const unsigned char *is)
{
    int k;
    for (k = 0; k < HISTORY; k += RECORD)
        if (!memcmp(was + k, is, (size_t)(HISTORY - k))) return k / RECORD;
    return -1;
}

static inline int history_touch(tap_state *g, const unsigned char *r, long now)
{
    return tap_touch(g, r[0], r[4], r[6] | r[7] << 8, r[8] | r[9] << 8, now);
}
#endif
