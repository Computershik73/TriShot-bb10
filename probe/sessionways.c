/*
 * How a session for touches gets into Screen's list of those that are asked (its dump in /dev/screen/<pid>/ssn-* then names
 * a session above or below), and what a three-finger tap looks like in /dev/screen/input, Screen's history of touches.
 *
 *   sessionways <way: 0..5>     root; one tap of three fingers on the middle of the screen, 3 s
 */
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <screen/screen.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

static long long now_ns(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1000000000LL + t.tv_nsec; }
static void put(screen_display_t d, int type, int id, int x, int y)
{
    screen_event_t ev; int pos[2] = { x, y }, pressure = 1; long long ts = now_ns();
    if (screen_create_event(&ev)) return;
    screen_set_event_property_iv(ev, SCREEN_PROPERTY_TYPE, &type);
    screen_set_event_property_iv(ev, SCREEN_PROPERTY_TOUCH_ID, &id);
    screen_set_event_property_iv(ev, SCREEN_PROPERTY_POSITION, pos);
    screen_set_event_property_iv(ev, SCREEN_PROPERTY_SOURCE_POSITION, pos);
    screen_set_event_property_iv(ev, SCREEN_PROPERTY_TOUCH_PRESSURE, &pressure);
    screen_set_event_property_llv(ev, SCREEN_PROPERTY_TIMESTAMP, &ts);
    if (screen_inject_event(d, ev)) printf("inject: %s\n", strerror(errno));
    screen_destroy_event(ev);
}
static void dump_sessions(void)
{
    char dir[64], path[128], line[256]; DIR *d; struct dirent *e; FILE *f;
    snprintf(dir, sizeof(dir), "/dev/screen/%d", (int)getpid());
    if (!(d = opendir(dir))) { printf("%s: %s\n", dir, strerror(errno)); return; }
    while ((e = readdir(d))) {
        if (strncmp(e->d_name, "ssn-", 4)) continue;
        snprintf(path, sizeof(path), "%s/%s", dir, e->d_name);
        if (!(f = fopen(path, "r"))) continue;
        while (fgets(line, sizeof(line), f)) if (strstr(line, "session ") || strstr(line, "flags") || strstr(line, "order") || strstr(line, "total")) printf("   %s", line);
        fclose(f);
    }
    closedir(d);
}
static int history(unsigned char *b) { int fd = open("/dev/screen/input", O_RDONLY), n, all = 0; if (fd < 0) return -1; while (all < 8192 && (n = read(fd, b + all, 8192 - all)) > 0) all += n; close(fd); return all; }

int main(int argc, char **argv)
{
    static const int kinds[6] = { SCREEN_APPLICATION_CONTEXT, SCREEN_APPLICATION_CONTEXT, SCREEN_APPLICATION_CONTEXT, SCREEN_INPUT_MANAGER_CONTEXT, SCREEN_INPUT_PROVIDER_CONTEXT, SCREEN_DISPLAY_MANAGER_CONTEXT };
    static unsigned char was[8192], is[8192];
    int way = argc > 1 ? atoi(argv[1]) : 0, sens = SCREEN_SENSITIVITY_MASK_CONTINUE | SCREEN_SENSITIVITY_MASK_ALWAYS | SCREEN_SENSITIVITY_MASK_NO_FOCUS, z = 3000, n = 0, i, k, on = 1, heard = 0;
    int size[2] = { 720, 1280 }, pos[2] = { 0, 0 };
    screen_context_t c, ic; screen_session_t s; screen_display_t disp[8]; screen_event_t ev; screen_window_t w; long long end;
    setvbuf(stdout, NULL, _IOLBF, 0);
    printf("== way %d\n", way);
    if (screen_create_context(&ic, SCREEN_INPUT_PROVIDER_CONTEXT)) { printf("provider: %s\n", strerror(errno)); return 1; }
    screen_get_context_property_iv(ic, SCREEN_PROPERTY_DISPLAY_COUNT, &n);
    if (n < 1 || n > 8) return 1;
    screen_get_context_property_pv(ic, SCREEN_PROPERTY_DISPLAYS, (void **)disp);
    if (screen_create_context(&c, kinds[way])) { printf("context: %s\n", strerror(errno)); return 1; }
    if (screen_create_session_type(&s, c, SCREEN_EVENT_MTOUCH_TOUCH)) { printf("session: %s\n", strerror(errno)); return 1; }
    if (screen_set_session_property_iv(s, SCREEN_PROPERTY_SENSITIVITY, &sens)) { printf("sensitivity: %s\n", strerror(errno)); return 1; }
    if (way != 1 && screen_set_session_property_iv(s, SCREEN_PROPERTY_ZORDER, &z)) printf("order: %s\n", strerror(errno));
    screen_set_session_property_iv(s, SCREEN_PROPERTY_SIZE, size);
    screen_set_session_property_iv(s, SCREEN_PROPERTY_POSITION, pos);
    if (way == 2) {      /* a window of its own, one clear pixel that takes no touches */
        int one[2] = { 1, 1 }, never = SCREEN_SENSITIVITY_NEVER, fmt = SCREEN_FORMAT_RGBA8888, use = SCREEN_USAGE_NATIVE, clear = SCREEN_TRANSPARENCY_SOURCE_OVER, r[4] = { 0, 0, 1, 1 }; screen_buffer_t b; int bg[] = { SCREEN_BLIT_COLOR, 0, SCREEN_BLIT_END };
        screen_create_window(&w, c);
        screen_set_window_property_iv(w, SCREEN_PROPERTY_SENSITIVITY, &never);
        screen_set_window_property_iv(w, SCREEN_PROPERTY_FORMAT, &fmt); screen_set_window_property_iv(w, SCREEN_PROPERTY_USAGE, &use);
        screen_set_window_property_iv(w, SCREEN_PROPERTY_TRANSPARENCY, &clear);
        screen_set_window_property_iv(w, SCREEN_PROPERTY_SIZE, one); screen_set_window_property_iv(w, SCREEN_PROPERTY_BUFFER_SIZE, one);
        if (screen_create_window_buffers(w, 1)) printf("buffers: %s\n", strerror(errno));
        screen_get_window_property_pv(w, SCREEN_PROPERTY_RENDER_BUFFERS, (void **)&b);
        screen_fill(c, b, bg);
        if (screen_post_window(w, b, 1, r, 0)) printf("post: %s\n", strerror(errno));
    }
    if (screen_set_session_property_iv(s, SCREEN_PROPERTY_VISIBLE, &on)) printf("visible: %s\n", strerror(errno));
    if (screen_flush_context(c, SCREEN_WAIT_IDLE)) printf("flush: %s\n", strerror(errno));
    usleep(300000);
    dump_sessions();
    history(was);
    for (k = 0; k < 3; k++) put(disp[0], SCREEN_EVENT_MTOUCH_TOUCH, k, 250 + 110 * k, 700);
    usleep(60000);
    for (k = 0; k < 3; k++) put(disp[0], SCREEN_EVENT_MTOUCH_RELEASE, k, 250 + 110 * k, 700);
    usleep(200000);
    n = history(is);
    screen_create_event(&ev);
    for (end = now_ns() + 500000000LL; now_ns() < end; ) {
        int type = 0;
        if (screen_get_event(c, ev, 50000000ull)) break;
        screen_get_event_property_iv(ev, SCREEN_PROPERTY_TYPE, &type);
        if (type >= SCREEN_EVENT_MTOUCH_TOUCH && type <= SCREEN_EVENT_MTOUCH_RELEASE) heard++;
    }
    printf("   heard %d touch events\n", heard);
    if (way == 0) {      /* only what this tap changed: whoever touched the phone before is nobody's business */
        printf("   history: %d bytes; changed rows of 16:\n", n);
        for (i = 0; i + 16 <= n; i += 16) if (memcmp(was + i, is + i, 16)) { printf("   %5d ", i); for (k = 0; k < 16; k++) printf("%02x%s", is[i + k], k % 4 == 3 ? " " : ""); printf("\n"); }
    }
    return 0;
}
