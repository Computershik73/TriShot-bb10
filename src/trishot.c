/*
 * TriShot: a screenshot of BlackBerry 10 by a tap of three fingers, on a phone whose volume keys are broken.
 *
 *   trishot --headless           the part without a window, which the phone starts as it is switched on: it keeps the watcher running
 *   trishot --watch <data>       the watcher, root: it looks at Screen's history of touches and takes the picture
 *   trishot --shot <out.png>     one picture now (root; for tests)
 *
 * An app of BlackBerry 10's hears no touch that is another app's, and its input sessions stay outside Screen's list (probe/). Root may read
 * the history, /dev/screen/input. Reading takes nothing from anybody: the app under the fingers has its touches as ever.
 * Where a finger was is compared and forgotten; nothing of it is written down.
 *
 * <data> has: settings ("enabled=1", "vibrate=1", "sound=0"), shoot (the window asks for a picture), state (what the window shows), log.
 *
 * The part without a window follows Megler's megler-push (GPL-3.0, github.com/Computershik73/megler-bb10): its timers and its way to root.
 */
#include "gesture.h"

#include <bps/bps.h>
#include <bps/navigator.h>
#include <bps/navigator_invoke.h>
#include <bps/soundplayer.h>
#include <bps/vibration.h>
#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <libpng16/png.h>
#include <poll.h>
#include <pthread.h>
#include <screen/screen.h>
#include <signal.h>
#include <spawn.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#define CAMERA "/accounts/1000/shared/camera"
extern char **environ;

static char g_data[512];
static struct { int enabled, vibrate, sound; } g_set = { 1, 1, 0 };

static long now_ms(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (long)(t.tv_sec % 1000000) * 1000 + t.tv_nsec / 1000000; }

static const char *in_data(const char *name)
{
    static char p[4][600];
    static int k;
    k = (k + 1) & 3;
    snprintf(p[k], sizeof(p[k]), "%s/%s", g_data, name);
    return p[k];
}

static void say(const char *fmt, ...)
{
    struct stat st;
    const char *path = in_data("log");
    const time_t now = time(NULL);
    struct tm t;
    va_list a;
    FILE *f;
    if (stat(path, &st) == 0 && st.st_size > 64 * 1024) rename(path, in_data("log.old"));
    if (!(f = fopen(path, "a"))) return;
    fchmod(fileno(f), 0666);
    localtime_r(&now, &t);
    fprintf(f, "%02d.%02d %02d:%02d:%02d ", t.tm_mday, t.tm_mon + 1, t.tm_hour, t.tm_min, t.tm_sec);
    va_start(a, fmt);
    vfprintf(f, fmt, a);
    va_end(a);
    fputc('\n', f);
    fclose(f);
}

/* What the window shows: a word, and with "shot" or "failed" what of. Written beside and renamed, so that it is never read by half. */
static void state(const char *word, const char *what)
{
    FILE *f = fopen(in_data("state.new"), "w");
    if (!f) return;
    fchmod(fileno(f), 0666);
    fprintf(f, "%s\n%s\n", word, what ? what : "");
    fclose(f);
    rename(in_data("state.new"), in_data("state"));
}

static void settings_read(void)
{
    char line[64];
    FILE *f = fopen(in_data("settings"), "r");
    g_set.enabled = g_set.vibrate = 1;
    g_set.sound = 0;
    if (!f) return;
    while (fgets(line, sizeof(line), f)) {
        sscanf(line, "enabled=%d", &g_set.enabled);
        sscanf(line, "vibrate=%d", &g_set.vibrate);
        sscanf(line, "sound=%d", &g_set.sound);
    }
    fclose(f);
}

/* ------------------------------------------------------------------------------------------------------------ the picture */

static struct {
    screen_context_t ctx;
    screen_display_t display;
    screen_buffer_t buf;
    unsigned char *pixels;
    int size[2], stride, angle;
} g_pic;

static bool picture_open(void)
{
    static screen_display_t d[8];
    screen_pixmap_t pix;
    int n = 0, i, attached, fmt = SCREEN_FORMAT_RGBA8888, usage = SCREEN_USAGE_READ | SCREEN_USAGE_NATIVE;
    if (g_pic.pixels) return true;
    if (!g_pic.ctx && screen_create_context(&g_pic.ctx, SCREEN_DISPLAY_MANAGER_CONTEXT) != 0) { g_pic.ctx = NULL; say("no display manager's context (errno %d)", errno); return false; }
    screen_get_context_property_iv(g_pic.ctx, SCREEN_PROPERTY_DISPLAY_COUNT, &n);
    if (n < 1 || n > 8) { say("%d displays", n); return false; }
    screen_get_context_property_pv(g_pic.ctx, SCREEN_PROPERTY_DISPLAYS, (void **)d);
    g_pic.display = d[0];
    for (i = 0; i < n; i++) {                                 /* the phone's own, not a television's */
        int type = -1;
        attached = 0;
        screen_get_display_property_iv(d[i], SCREEN_PROPERTY_ATTACHED, &attached);
        screen_get_display_property_iv(d[i], SCREEN_PROPERTY_TYPE, &type);
        if (attached && type == SCREEN_DISPLAY_TYPE_INTERNAL) { g_pic.display = d[i]; break; }
    }
    if (screen_get_display_property_iv(g_pic.display, SCREEN_PROPERTY_SIZE, g_pic.size) != 0 || screen_create_pixmap(&pix, g_pic.ctx) != 0) { say("no pixmap (errno %d)", errno); return false; }
    screen_set_pixmap_property_iv(pix, SCREEN_PROPERTY_FORMAT, &fmt);
    screen_set_pixmap_property_iv(pix, SCREEN_PROPERTY_USAGE, &usage);
    screen_set_pixmap_property_iv(pix, SCREEN_PROPERTY_BUFFER_SIZE, g_pic.size);
    if (screen_create_pixmap_buffer(pix) != 0) { say("no memory for the picture (errno %d)", errno); screen_destroy_pixmap(pix); return false; }
    screen_get_pixmap_property_pv(pix, SCREEN_PROPERTY_RENDER_BUFFERS, (void **)&g_pic.buf);
    screen_get_buffer_property_iv(g_pic.buf, SCREEN_PROPERTY_STRIDE, &g_pic.stride);
    screen_get_buffer_property_pv(g_pic.buf, SCREEN_PROPERTY_POINTER, (void **)&g_pic.pixels);
    return g_pic.pixels != NULL;
}

/* How the picture is to be turned to stand upright, by the navigator's word: the display itself is read as it is held upright. */
static int turned(void)
{
    char text[2048];
    int fd = open("/pps/services/navigator/state", O_RDONLY), n;
    if (fd < 0) return 0;
    n = read(fd, text, sizeof(text) - 1);
    close(fd);
    if (n <= 0) return 0;
    text[n] = 0;
    return strstr(text, "orientation::left_up") ? 90 : strstr(text, "orientation::right_up") ? 270 : strstr(text, "orientation::bottom_up") ? 180 : 0;
}

static bool picture_take(void)
{
    if (!picture_open()) return false;
    if (screen_read_display(g_pic.display, g_pic.buf, 0, NULL, 0) != 0) { say("the display is not read (errno %d)", errno); return false; }
    g_pic.angle = turned();
    return true;
}

static bool picture_write(const char *path)
{
    const int w = g_pic.size[0], h = g_pic.size[1], turn = g_pic.angle, ow = turn % 180 ? h : w, oh = turn % 180 ? w : h;
    png_structp png = png_create_write_struct(PNG_LIBPNG_VER_STRING, NULL, NULL, NULL);
    png_infop info = png ? png_create_info_struct(png) : NULL;
    unsigned char *volatile row = (unsigned char *)malloc((size_t)ow * 3);
    FILE *volatile f = fopen(path, "wb");
    volatile bool good = false;
    int x, y;
    if (png && info && row && f && !setjmp(png_jmpbuf(png))) {
        png_init_io(png, f);
        png_set_compression_level(png, 2);
        png_set_IHDR(png, info, (png_uint_32)ow, (png_uint_32)oh, 8, PNG_COLOR_TYPE_RGB, PNG_INTERLACE_NONE, PNG_COMPRESSION_TYPE_DEFAULT, PNG_FILTER_TYPE_DEFAULT);
        png_write_info(png, info);
        for (y = 0; y < oh; y++) {
            unsigned char *o = row;
            for (x = 0; x < ow; x++, o += 3) {
                const int sx = turn == 0 ? x : turn == 180 ? w - 1 - x : turn == 90 ? y : w - 1 - y, sy = turn == 0 ? y : turn == 180 ? h - 1 - y : turn == 90 ? h - 1 - x : x;
                const unsigned char *s = g_pic.pixels + (size_t)sy * (size_t)g_pic.stride + (size_t)sx * 4;      /* B, G, R, X */
                o[0] = s[2];
                o[1] = s[1];
                o[2] = s[0];
            }
            png_write_row(png, row);
        }
        png_write_end(png, info);
        good = true;
    }
    if (png) png_destroy_write_struct(&png, info ? &info : NULL);
    if (f) {
        fchmod(fileno(f), 0664);
        if (fflush(f) != 0) good = false;
        if (fclose(f) != 0) good = false;
    }
    free(row);
    if (!good) unlink(path);
    return good;
}

/* ------------------------------------------------------------------------------------------------------------ the watcher */

static pthread_mutex_t g_lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t g_asked = PTHREAD_COND_INITIALIZER;
static bool g_saving;                                         /* the picture's memory is the saver's */

/* The picture is packed beside the watch, so that no touch is missed meanwhile. */
static void *saver(void *unused)
{
    (void)unused;
    pthread_mutex_lock(&g_lock);
    for (;;) {
        char name[64], part[128], path[128];
        time_t now;
        struct tm t;
        int k;
        bool good;
        while (!g_saving) pthread_cond_wait(&g_asked, &g_lock);
        pthread_mutex_unlock(&g_lock);
        if (g_set.vibrate) vibration_request(VIBRATION_INTENSITY_MEDIUM, 60);
        if (g_set.sound) soundplayer_play_sound_async("event_camera_shutter", NULL);
        now = time(NULL);
        localtime_r(&now, &t);
        strftime(name, sizeof(name), "IMG_%Y%m%d_%H%M%S", &t);
        snprintf(path, sizeof(path), CAMERA "/%s.png", name);
        for (k = 1; access(path, F_OK) == 0 && k < 100; k++) snprintf(path, sizeof(path), CAMERA "/%s_%d.png", name, k);
        snprintf(part, sizeof(part), CAMERA "/.trishot.part");      /* the phone's gallery is to find it whole */
        good = picture_write(part) && rename(part, path) == 0;
        if (good) { say("saved %s", path); state("shot", path); }
        else { say("not saved: %s (errno %d)", path, errno); state("failed", path); if (g_set.vibrate) { usleep(150000); vibration_request(VIBRATION_INTENSITY_HIGH, 400); } }
        pthread_mutex_lock(&g_lock);
        g_saving = false;
    }
    return NULL;
}

static bool saving(void) { bool r; pthread_mutex_lock(&g_lock); r = g_saving; pthread_mutex_unlock(&g_lock); return r; }
static void save(void) { pthread_mutex_lock(&g_lock); g_saving = true; pthread_cond_signal(&g_asked); pthread_mutex_unlock(&g_lock); }

static bool history_read(int *fd, unsigned char *into)
{
    int got = 0, n;
    if (*fd < 0 && (*fd = open("/dev/screen/input", O_RDONLY | O_CLOEXEC)) < 0) return false;
    if (lseek(*fd, 0, SEEK_SET) != 0) { close(*fd); *fd = -1; return false; }
    while (got < HISTORY && (n = read(*fd, into + got, (size_t)(HISTORY - got))) > 0) got += n;
    if (got == HISTORY) return true;
    close(*fd);
    *fd = -1;
    return false;
}

/* Whether the newest touches are those of the look before: a short read, and most looks end with it. */
#define TAIL (16 * RECORD)
static bool history_same(int fd, const unsigned char *was)
{
    unsigned char end[TAIL];
    return fd >= 0 && lseek(fd, HISTORY - TAIL, SEEK_SET) == HISTORY - TAIL && read(fd, end, TAIL) == TAIL && !memcmp(end, was + HISTORY - TAIL, TAIL);
}

static bool dark(void)
{
    char text[256];
    const char *b;
    int fd = open("/pps/services/backlight/display0/state", O_RDONLY), n;
    if (fd < 0) return false;
    n = read(fd, text, sizeof(text) - 1);
    close(fd);
    if (n <= 0) return false;
    text[n] = 0;
    b = strstr(text, "CurrentBrightness:n:");
    return b && atof(b + 20) <= 0;
}

static int watch(const char *data)
{
    static unsigned char looks[2][HISTORY];
    struct rlimit free_of;
    tap_state tap;
    pthread_t t;
    int fd = -1, which = 0, n, i, wait_ms, failures = 0;
    long touched, checked = 0, now;
    bool taken = false, off = false;
    snprintf(g_data, sizeof(g_data), "%s", data);
    signal(SIGPIPE, SIG_IGN);
    if (geteuid() != 0) { state("noroot", NULL); return 3; }
    memset(&free_of, 0, sizeof(free_of));
    free_of.rlim_cur = free_of.rlim_max = RLIM_INFINITY;
    setrlimit(RLIMIT_DATA, &free_of);                          /* a part without a window has 3 MB, and so has what it starts */
    setrlimit(RLIMIT_AS, &free_of);
    settings_read();
    if (!g_set.enabled) return 0;
    if (!picture_open()) { state("nopicture", NULL); return 4; }
    if (!history_read(&fd, looks[0])) { say("no history of touches (errno %d)", errno); state("notouches", NULL); return 5; }
    bps_initialize();
    pthread_create(&t, NULL, saver, NULL);
    tap_begin(&tap, g_pic.size[0] / 8);                      /* 90 of a Leap's pixels, 8 mm: a real tap of three moved by 48 */
    say("the watcher begins: the screen is %dx%d", g_pic.size[0], g_pic.size[1]);
    state("ready", NULL);
    touched = now_ms();
    for (;;) {
        /* 25 times a second while fingers are about, 10 where nobody has touched it for a while, 3 with the screen dark. */
        now = now_ms();
        wait_ms = off ? 300 : now - touched > 4000 ? 100 : 40;
        {
            struct pollfd p = { 0, POLLIN, 0 };                /* its starter's pipe: closed, the starter is gone */
            char c;
            if (poll(&p, 1, 0) > 0 && read(0, &c, 1) <= 0) { say("the watcher ends"); return 0; }
        }
        usleep((unsigned)wait_ms * 1000);
        now = now_ms();
        if (now - checked > 2000 || now < checked) {
            checked = now;
            off = dark();
            settings_read();
            if (!g_set.enabled) { say("switched off"); state("off", NULL); return 0; }
            if (access(in_data("shoot"), F_OK) == 0) {
                unlink(in_data("shoot"));
                if (!saving() && picture_take()) { taken = false; save(); }
            }
        }
        if (history_same(fd, looks[which])) continue;
        if (!history_read(&fd, looks[!which])) {
            if (++failures > 100) { say("the history of touches is gone (errno %d)", errno); state("notouches", NULL); return 5; }
            continue;
        }
        failures = 0;
        n = history_new(looks[which], looks[!which]);
        which = !which;
        if (n == 0) continue;
        touched = now;
        if (n < 0) { if (tap_lost(&tap) == TAP_DROP) taken = false; continue; }
        for (i = HISTORY / RECORD - n; i < HISTORY / RECORD; i++) {
            const int what = history_touch(&tap, looks[which] + i * RECORD, now);
            if (what == TAP_LOOK) taken = !saving() && picture_take();
            else if (what == TAP_DROP) taken = false;
            else if (what == TAP_FIRE) {
                if (taken) save();
                taken = false;
            }
        }
    }
}

/* ------------------------------------------------------------------------------------------------------------ the part without a window */

static bool alone(void)
{
    struct flock l;
    const int fd = open(in_data("lock"), O_RDWR | O_CREAT | O_CLOEXEC, 0666);      /* open as long as the program runs */
    if (fd < 0) return true;
    memset(&l, 0, sizeof(l));
    l.l_type = F_WRLCK;
    l.l_whence = SEEK_SET;
    return fcntl(fd, F_SETLK, &l) == 0;
}

/*
 * The phone ends programs that nobody has opened for long as its memory runs short, and one without a window is never opened. Timers of the phone's bring this one back. Each is of ten minutes, the
 * least there is (five are refused), so there are two, five minutes apart. A timer that is there already is refused by its name; they go with the package. (Since 10.3: looked up.)
 */
static void timer_set(const char *name, int later)
{
#define L(name) __typeof__(navigator_invoke_##name) *name = (__typeof__(navigator_invoke_##name) *)dlsym(RTLD_DEFAULT, "navigator_invoke_" #name)
    L(timer_registration_create); L(timer_registration_set_id); L(timer_registration_set_timer_id); L(timer_registration_set_action); L(timer_registration_set_target);
    L(timer_registration_set_recurrence_rule); L(timer_registration_send); L(timer_registration_destroy);
    L(recurrence_rule_create); L(recurrence_rule_set_interval); L(recurrence_rule_set_start_date); L(recurrence_rule_destroy);
    L(specific_time_create); L(specific_time_set_year); L(specific_time_set_month); L(specific_time_set_day); L(specific_time_set_hour); L(specific_time_set_minute); L(specific_time_set_time_zone);
    L(specific_time_destroy);
#undef L
    navigator_invoke_timer_registration_t *reg = NULL;
    navigator_invoke_recurrence_rule_t *rule = NULL;
    navigator_invoke_specific_time_t *from = NULL;
    const time_t begin = time(NULL) + later * 60;
    struct tm t;
    if (!timer_registration_create || !timer_registration_set_id || !timer_registration_set_timer_id || !timer_registration_set_action || !timer_registration_set_target || !timer_registration_set_recurrence_rule
        || !timer_registration_send || !timer_registration_destroy || !recurrence_rule_create || !recurrence_rule_set_interval || !recurrence_rule_set_start_date || !recurrence_rule_destroy || !specific_time_create
        || !specific_time_set_year || !specific_time_set_month || !specific_time_set_day || !specific_time_set_hour || !specific_time_set_minute || !specific_time_set_time_zone || !specific_time_destroy) {
        say("this BlackBerry 10 has no timers for programs without a window");
        return;
    }
    gmtime_r(&begin, &t);
    if (timer_registration_create(&reg, NAVIGATOR_INVOKE_TIMER_TRIGGER_RECURRENT) != BPS_SUCCESS) return;
    if (recurrence_rule_create(&rule, NAVIGATOR_INVOKE_RECURRENCE_RULE_FREQUENCY_MINUTELY) == BPS_SUCCESS && specific_time_create(&from) == BPS_SUCCESS) {
        specific_time_set_year(from, t.tm_year + 1900);
        specific_time_set_month(from, t.tm_mon + 1);
        specific_time_set_day(from, t.tm_mday);
        specific_time_set_hour(from, t.tm_hour);
        specific_time_set_minute(from, t.tm_min);
        specific_time_set_time_zone(from, "Etc/GMT");
        recurrence_rule_set_interval(rule, 10);
        recurrence_rule_set_start_date(rule, from);
        timer_registration_set_id(reg, name);
        timer_registration_set_timer_id(reg, name);
        timer_registration_set_action(reg, NAVIGATOR_INVOKE_TIMER_ACTION_REGISTER);
        timer_registration_set_target(reg, "trishot.bb10.headless");
        timer_registration_set_recurrence_rule(reg, rule);
        if (timer_registration_send(reg) != BPS_SUCCESS) say("the timer %s was not asked for (errno %d)", name, errno);
    }
    if (from) specific_time_destroy(from);
    if (rule) recurrence_rule_destroy(rule);
    timer_registration_destroy(reg);
}

/* The watcher as root, by the helper of the rooted phone that reads a shell's commands. *in: the pipe that ends it as it is closed. */
static pid_t watcher_start(const char *self, int *in)
{
    static const char *const helpers[] = { "/base/bin/__root", "/bin/__root", "/usr/bin/__root", "/var/rootdata/__root", NULL };
    char command[1300];
    int i, p[2];
    pid_t pid = -1;
    for (i = 0; helpers[i]; i++) {
        char *const argv[] = { (char *)helpers[i], NULL };
        posix_spawn_file_actions_t fa;
        if (access(helpers[i], X_OK) != 0 || pipe(p) != 0) continue;
        fcntl(p[1], F_SETFD, FD_CLOEXEC);                      /* the watcher itself must not hold it open */
        posix_spawn_file_actions_init(&fa);
        posix_spawn_file_actions_adddup2(&fa, p[0], 0);
        posix_spawn_file_actions_addopen(&fa, 1, "/dev/null", O_WRONLY, 0);
        posix_spawn_file_actions_addopen(&fa, 2, "/dev/null", O_WRONLY, 0);
        posix_spawn_file_actions_addclose(&fa, p[0]);
        i = posix_spawn(&pid, helpers[i], &fa, NULL, argv, environ) == 0 ? i : i + 100;
        posix_spawn_file_actions_destroy(&fa);
        close(p[0]);
        if (i >= 100) { i -= 100; close(p[1]); pid = -1; continue; }
        snprintf(command, sizeof(command), "exec '%s' --watch '%s'\n", self, g_data);
        if (write(p[1], command, strlen(command)) < 0) say("the root helper took no command (errno %d)", errno);
        *in = p[1];
        return pid;
    }
    return -1;
}

static int headless(void)
{
    const char *home = getenv("HOME");
    char self[600], cwd[512];
    pid_t child = -1;
    int in = -1, quick = 0;
    long began = 0, again = 0;
    snprintf(g_data, sizeof(g_data), "%s", home ? home : "data");
    umask(0);
    if (!alone()) return 0;
    settings_read();
    if (!g_set.enabled) { state("off", NULL); return 0; }
    signal(SIGPIPE, SIG_IGN);
    if (!getcwd(cwd, sizeof(cwd))) return 1;
    snprintf(self, sizeof(self), "%s/app/native/trishot", cwd);
    say("the part without a window begins, process %d", (int)getpid());
    if (bps_initialize() != BPS_SUCCESS || navigator_request_events(0) != BPS_SUCCESS) say("no events of the phone's (errno %d)", errno);
    timer_set("trishot.a", 0);
    timer_set("trishot.b", 5);
    for (;;) {
        bps_event_t *ev = NULL;
        int status;
        if (child < 0 && now_ms() >= again) {
            state("starting", NULL);
            child = watcher_start(self, &in);
            began = now_ms();
            if (child < 0) { say("no way to root"); state("noroot", NULL); again = began + 60000; }
        }
        bps_get_event(&ev, 1000);
        if (ev && bps_event_get_domain(ev) == navigator_get_domain() && bps_event_get_code(ev) == NAVIGATOR_EXIT) break;
        if (child >= 0 && waitpid(child, &status, WNOHANG) == child) {
            child = -1;
            close(in);
            in = -1;
            settings_read();
            if (!g_set.enabled) { state("off", NULL); break; }
            quick = now_ms() - began < 10000 ? quick + 1 : 0;
            again = now_ms() + (quick > 5 ? 60000 : 1000 * quick);
            say("the watcher ended (%s %d)", WIFEXITED(status) ? "code" : "signal", WIFEXITED(status) ? WEXITSTATUS(status) : WTERMSIG(status));
            if (WIFEXITED(status) && WEXITSTATUS(status) == 1) state("noroot", NULL);      /* the helper ran no command */
        }
    }
    if (in >= 0) close(in);
    say("the part without a window ends");
    bps_shutdown();
    return 0;
}

int main(int argc, char **argv)
{
    if (argc > 2 && !strcmp(argv[1], "--watch")) return watch(argv[2]);
    if (argc > 2 && !strcmp(argv[1], "--shot")) {
        long a = now_ms(), b, c;
        snprintf(g_data, sizeof(g_data), "/var/tmp/trishot");
        if (!picture_take()) return 1;
        b = now_ms();
        if (!picture_write(argv[2])) return 1;
        c = now_ms();
        printf("%dx%d turned %d: taken in %ld ms, written in %ld ms\n", g_pic.size[0], g_pic.size[1], g_pic.angle, b - a, c - b);
        return 0;
    }
    return headless();
}
