/*
 * Which of Screen's input sessions hears the touches of the whole screen, other apps' included, without taking them.
 *
 *   touchprobe <seconds> <inject: 0|1> [uid]
 *
 * Four sessions, each in a context of its own; every one passes the touches on (SCREEN_SENSITIVITY_MASK_CONTINUE), so
 * nothing is taken from the apps. With inject, one still three-finger tap is put on the screen by a second context.
 */
#include <errno.h>
#include <screen/screen.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#define N 4
static const struct { const char *name; int z; int sens; } K[N] = {
    { "below", -1, SCREEN_SENSITIVITY_MASK_CONTINUE },
    { "above apps", 1500, SCREEN_SENSITIVITY_MASK_CONTINUE },
    { "above all", 3000, SCREEN_SENSITIVITY_MASK_CONTINUE },
    { "above all, always", 3001, SCREEN_SENSITIVITY_MASK_CONTINUE | SCREEN_SENSITIVITY_MASK_ALWAYS | SCREEN_SENSITIVITY_MASK_NO_FOCUS },
};

static long long now_ns(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1000000000LL + t.tv_nsec; }

static int put(screen_display_t d, int type, int id, int x, int y)
{
    screen_event_t ev; int pos[2] = { x, y }, pressure = 1, r; long long ts = now_ns();
    if (screen_create_event(&ev)) return -1;
    screen_set_event_property_iv(ev, SCREEN_PROPERTY_TYPE, &type);
    screen_set_event_property_iv(ev, SCREEN_PROPERTY_TOUCH_ID, &id);
    screen_set_event_property_iv(ev, SCREEN_PROPERTY_POSITION, pos);
    screen_set_event_property_iv(ev, SCREEN_PROPERTY_SOURCE_POSITION, pos);
    screen_set_event_property_iv(ev, SCREEN_PROPERTY_TOUCH_PRESSURE, &pressure);
    screen_set_event_property_llv(ev, SCREEN_PROPERTY_TIMESTAMP, &ts);
    r = screen_inject_event(d, ev);
    screen_destroy_event(ev);
    return r;
}

int main(int argc, char **argv)
{
    int seconds = argc > 1 ? atoi(argv[1]) : 5, inject = argc > 2 ? atoi(argv[2]) : 0, i, k, n[N][3];
    screen_context_t ctx[N], ictx = NULL;
    screen_session_t s[N];
    screen_display_t disp[8];
    screen_event_t ev;
    long long start, end;
    int done = 0, count = 0;
    memset(n, 0, sizeof(n)); memset(ctx, 0, sizeof(ctx));
    setvbuf(stdout, NULL, _IOLBF, 0);
    if (inject) {
        if (screen_create_context(&ictx, SCREEN_INPUT_PROVIDER_CONTEXT)) { printf("no provider: %s\n", strerror(errno)); return 1; }
        screen_get_context_property_iv(ictx, SCREEN_PROPERTY_DISPLAY_COUNT, &count);
        if (count < 1 || count > 8) return 1;
        screen_get_context_property_pv(ictx, SCREEN_PROPERTY_DISPLAYS, (void **)disp);
    }
    if (argc > 3 && setuid(atoi(argv[3]))) printf("setuid: %s\n", strerror(errno));
    printf("uid %d\n", (int)getuid());
    for (i = 0; i < N; i++) {
        s[i] = NULL;
        if (screen_create_context(&ctx[i], SCREEN_APPLICATION_CONTEXT)) { printf("%s: no context: %s\n", K[i].name, strerror(errno)); ctx[i] = NULL; continue; }
        if (screen_create_session_type(&s[i], ctx[i], SCREEN_EVENT_MTOUCH_TOUCH)) { printf("%s: no session: %s\n", K[i].name, strerror(errno)); continue; }
        /* the sensitivity first: a session above all that does not pass touches on would take them */
        if (screen_set_session_property_iv(s[i], SCREEN_PROPERTY_SENSITIVITY, &K[i].sens)) { printf("%s: sensitivity: %s\n", K[i].name, strerror(errno)); continue; }
        if (screen_set_session_property_iv(s[i], SCREEN_PROPERTY_ZORDER, &K[i].z)) printf("%s: zorder: %s\n", K[i].name, strerror(errno));
        {   /* a session hears what falls into its region; it begins with none */
            int size[2] = { 720, 1280 }, pos[2] = { 0, 0 };
            if (screen_set_session_property_iv(s[i], SCREEN_PROPERTY_SIZE, size)) printf("%s: size: %s\n", K[i].name, strerror(errno));
            if (screen_set_session_property_iv(s[i], SCREEN_PROPERTY_POSITION, pos)) printf("%s: position: %s\n", K[i].name, strerror(errno));
        }
        screen_flush_context(ctx[i], 0);
    }
    screen_create_event(&ev);
    start = now_ns(); end = start + seconds * 1000000000LL;
    while (now_ns() < end) {
        if (inject && !done && now_ns() - start > 500000000LL) {
            static const int at[3][2] = { { 250, 700 }, { 360, 640 }, { 470, 700 } };
            for (k = 0; k < 3; k++) if (put(disp[0], SCREEN_EVENT_MTOUCH_TOUCH, k, at[k][0], at[k][1])) printf("inject: %s\n", strerror(errno));
            usleep(60000);
            for (k = 0; k < 3; k++) put(disp[0], SCREEN_EVENT_MTOUCH_RELEASE, k, at[k][0], at[k][1]);
            done = 1;
        }
        for (i = 0; i < N; i++) {
            if (!ctx[i]) continue;
            for (;;) {
                int type = 0, id = -1, p[2] = { 0, 0 };
                if (screen_get_event(ctx[i], ev, 0)) break;
                screen_get_event_property_iv(ev, SCREEN_PROPERTY_TYPE, &type);
                if (type == SCREEN_EVENT_NONE) break;
                if (type < SCREEN_EVENT_MTOUCH_TOUCH || type > SCREEN_EVENT_MTOUCH_RELEASE) continue;
                screen_get_event_property_iv(ev, SCREEN_PROPERTY_TOUCH_ID, &id);
                screen_get_event_property_iv(ev, SCREEN_PROPERTY_SOURCE_POSITION, p);
                n[i][type - SCREEN_EVENT_MTOUCH_TOUCH]++;
                if (type != SCREEN_EVENT_MTOUCH_MOVE) printf("%5d ms  %-32s %s finger %d at %d,%d\n", (int)((now_ns() - start) / 1000000), K[i].name, type == SCREEN_EVENT_MTOUCH_TOUCH ? "down" : "up  ", id, p[0], p[1]);
            }
        }
        usleep(5000);
    }
    for (i = 0; i < N; i++) printf("%-32s down %d, moves %d, up %d\n", K[i].name, n[i][0], n[i][1], n[i][2]);
    return 0;
}
