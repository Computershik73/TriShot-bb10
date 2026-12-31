/*
 * TriShot: a screenshot of BlackBerry 10 by a tap of three fingers, on a phone whose volume keys are broken.
 *
 * This is its part without a window, which the phone starts as it is switched on. An app of BlackBerry 10's hears no touch that is
 * another app's, and its input sessions stay outside Screen's list (probe/); root may read Screen's history of touches. So this
 * program keeps root.py running, the watcher, and does what root is not needed for: the vibration, the sound, the log.
 *
 * The app's data folder has: settings ("enabled=1", "vibrate=1", "sound=0"), shoot (the window asks for a picture), state (what the
 * window shows: a word and what of), log.
 *
 * It follows Megler's megler-push (GPL-3.0, github.com/Computershik73/megler-bb10): its timer and its way to root.
 */
#include <bps/bps.h>
#include <bps/navigator.h>
#include <bps/navigator_invoke.h>
#include <bps/soundplayer.h>
#include <bps/vibration.h>
#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <signal.h>
#include <spawn.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/utsname.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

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
 * The phone ends programs that nobody has opened for long as its memory runs short, and one without a window is never opened. A timer of the phone's brings this one back. It is of ten minutes, the
 * least there is (five are refused), and an app may have one alone ("app quota exceeded for recurrent timers - max allowed: 1", the navigator's log). A timer that is there already is refused by its
 * name; it goes with the package. (Since 10.3: looked up.)
 */
static void timer_set(const char *name)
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
    const time_t begin = time(NULL);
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

/* ------------------------------------------------------------------------------------------------------------ the watcher */

static struct {
    pthread_mutex_t lock;
    bool root, ready;                                          /* the shell of root's answered; the watcher works */
    char word[400];                                            /* the last line that is not one of the watcher's: why it does not */
} g_heard = { PTHREAD_MUTEX_INITIALIZER, false, false, "" };

/* What the watcher says, a line each (root.py): beside the program's own waiting, so that the phone trembles at once. */
static void *hear(void *from)
{
    char line[600];
    FILE *f = fdopen((int)(intptr_t)from, "r");
    int other = 0;
    if (!f) return NULL;
    bps_initialize();
    while (fgets(line, sizeof(line), f)) {
        line[strcspn(line, "\r\n")] = 0;
        if (!strcmp(line, "TAKEN")) {
            if (g_set.vibrate) vibration_request(VIBRATION_INTENSITY_MEDIUM, 60);
            if (g_set.sound) soundplayer_play_sound_async("event_camera_shutter", NULL);
        } else if (!strncmp(line, "SAVED ", 6)) {
            say("saved %s", line + 6);
            state("shot", line + 6);
        } else if (!strncmp(line, "LOST ", 5)) {
            say("not saved: %s", line + 5);
            state("failed", line + 5);
            if (g_set.vibrate) vibration_request(VIBRATION_INTENSITY_HIGH, 400);
        } else if (!strncmp(line, "READY ", 6)) {
            say("the watcher begins: the screen is %s", line + 6);
            pthread_mutex_lock(&g_heard.lock);
            g_heard.ready = true;
            pthread_mutex_unlock(&g_heard.lock);
            state("ready", NULL);
        } else if (!strcmp(line, "TRISHOT-ROOT")) {
            pthread_mutex_lock(&g_heard.lock);
            g_heard.root = true;
            pthread_mutex_unlock(&g_heard.lock);
        } else if (line[0] && !strstr(line, "<prefix>")) {      /* (Python's word about its folders, of no meaning) */
            if (other++ < 20) say("  %s", line);
            pthread_mutex_lock(&g_heard.lock);
            snprintf(g_heard.word, sizeof(g_heard.word), "%s", line);
            pthread_mutex_unlock(&g_heard.lock);
        }
    }
    fclose(f);
    bps_shutdown();
    return NULL;
}

/*
 * root.py, by the helper of the rooted phone that runs a shell's commands as root. PathTrust lets root run what lies in BlackBerry's own /base alone (unless AutoRoot's use.berrycore is on: the phone
 * this was made on has it, others have not, and there a program of ours was refused). Python is there; begun by root it takes no commands ("-c option disabled for euid 0"), so it is begun as the
 * phone's user and becomes root by itself, which who comes from the helper may.
 */
static pid_t watcher_start(const char *script, int *in, pthread_t *ear)
{
    static const char *const helpers[] = { "/base/bin/__root", "/bin/__root", "/usr/bin/__root", "/var/rootdata/__root", "/base/bin/u_root", "/bin/u_root", "/usr/bin/u_root", "/var/rootdata/u_root", NULL };
    char command[1600];
    int k, r, p[2], o[2];
    pid_t pid = -1;
    pthread_attr_t a;
    snprintf(command, sizeof(command),
             "echo TRISHOT-ROOT; cd /; ulimit -d unlimited; ulimit -v unlimited\n"
             "exec /base/bin/on -u 100 /base/usr/bin/python3.2 -S -E -c \"import ctypes, os; os.setuid(0); exec(compile(open('%s', 'rb').read(), 'root.py', 'exec'))\"\n", script);
    for (k = 0; helpers[k]; k++) {
        char *const argv[] = { (char *)helpers[k], NULL };
        posix_spawn_file_actions_t fa;
        if (access(helpers[k], X_OK) != 0) continue;
        if (pipe(p) != 0) return -1;
        if (pipe(o) != 0) { close(p[0]); close(p[1]); return -1; }
        fcntl(p[1], F_SETFD, FD_CLOEXEC);                      /* the watcher itself must not hold them open */
        fcntl(o[0], F_SETFD, FD_CLOEXEC);
        posix_spawn_file_actions_init(&fa);
        posix_spawn_file_actions_adddup2(&fa, p[0], 0);
        posix_spawn_file_actions_adddup2(&fa, o[1], 1);
        posix_spawn_file_actions_adddup2(&fa, o[1], 2);
        posix_spawn_file_actions_addclose(&fa, p[0]);
        posix_spawn_file_actions_addclose(&fa, o[1]);
        r = posix_spawn(&pid, helpers[k], &fa, NULL, argv, environ);
        posix_spawn_file_actions_destroy(&fa);
        close(p[0]);
        close(o[1]);
        if (r == 0) break;
        say("%s is not run: %s", helpers[k], strerror(r));
        close(p[1]);
        close(o[0]);
    }
    if (!helpers[k]) return -1;
    g_heard.root = g_heard.ready = false;
    g_heard.word[0] = 0;
    pthread_attr_init(&a);
    pthread_attr_setstacksize(&a, 64 * 1024);
    if (pthread_create(ear, &a, hear, (void *)(intptr_t)o[0]) != 0) { close(o[0]); close(p[1]); return -1; }
    if (write(p[1], command, strlen(command)) < 0) say("the root helper took no command (errno %d)", errno);
    *in = p[1];
    return pid;
}

int main(void)
{
    const char *home = getenv("HOME");
    char script[600], cwd[512], word[400];
    struct utsname u;
    pid_t child = -1;
    pthread_t ear;
    int in = -1, quick = 0;
    long began = 0, again = 0;
    bool told = false;
    snprintf(g_data, sizeof(g_data), "%s", home ? home : "data");
    umask(0);
    if (!alone()) return 0;
    settings_read();
    if (!g_set.enabled) { state("off", NULL); return 0; }
    signal(SIGPIPE, SIG_IGN);
    if (!getcwd(cwd, sizeof(cwd))) return 1;
    /* (The folder's link "app" is of the launcher's making; the package's own place is there for everybody.) */
    snprintf(script, sizeof(script), "/apps/%s/native/root.py", strrchr(cwd, '/') ? strrchr(cwd, '/') + 1 : cwd);
    if (access(script, R_OK) != 0) snprintf(script, sizeof(script), "%s/app/native/root.py", cwd);
    say("TriShot " TRISHOT_VERSION " begins, process %d; %s %s", (int)getpid(), uname(&u) == 0 ? u.version : "?", u.machine);
    state("starting", NULL);
    if (bps_initialize() != BPS_SUCCESS || navigator_request_events(0) != BPS_SUCCESS) say("no events of the phone's (errno %d)", errno);
    timer_set("trishot.a");
    for (;;) {
        bps_event_t *ev = NULL;
        int status;
        if (child < 0 && now_ms() >= again) {
            child = watcher_start(script, &in, &ear);
            began = now_ms();
            told = false;
            if (child < 0) { say("no way to root"); state("noroot", NULL); again = began + 60000; }
        }
        bps_get_event(&ev, 1000);
        if (ev && bps_event_get_domain(ev) == navigator_get_domain() && bps_event_get_code(ev) == NAVIGATOR_EXIT) break;
        settings_read();
        if (!g_set.enabled) { say("switched off"); state("off", NULL); break; }
        if (child < 0) continue;
        if (access(in_data("shoot"), F_OK) == 0) {
            unlink(in_data("shoot"));
            if (write(in, "S\n", 2) < 0) say("the watcher hears nothing (errno %d)", errno);
        }
        if (!told && !g_heard.ready && now_ms() - began > 30000) {
            told = true;
            say("the watcher has not begun within 30 seconds");
            state(g_heard.root ? "nostart" : "noroot", "no answer within 30 seconds");
        }
        if (waitpid(child, &status, WNOHANG) != child) continue;
        close(in);
        in = child = -1;
        pthread_join(ear, NULL);
        snprintf(word, sizeof(word), "%s", g_heard.word[0] ? g_heard.word : "it ended without a word");
        say("the watcher ended (%s %d): %s", WIFEXITED(status) ? "code" : "signal", WIFEXITED(status) ? WEXITSTATUS(status) : WTERMSIG(status), word);
        /* What does not begin is asked for again more and more seldom; why it does not stays on the window meanwhile. */
        quick = g_heard.ready && now_ms() - began > 10000 ? 0 : quick + 1;
        again = now_ms() + (quick > 5 ? 60000 : 1000 * quick);
        if (!g_heard.ready) state(g_heard.root ? "nostart" : "noroot", word);
    }
    if (in >= 0) close(in);
    say("the part without a window ends");
    bps_shutdown();
    return 0;
}
