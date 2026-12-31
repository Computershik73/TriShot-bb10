/* What each call of the watcher's costs, in microseconds of this process's own processor time and by the clock: lookcost (root). */
#include <fcntl.h>
#include <poll.h>
#include <stdio.h>
#include <time.h>
#include <unistd.h>
static double at(clockid_t c) { struct timespec t; clock_gettime(c, &t); return t.tv_sec * 1e6 + t.tv_nsec / 1e3; }
#define COST(name, n, what) do { int k; double c = at(CLOCK_PROCESS_CPUTIME_ID), w = at(CLOCK_MONOTONIC); for (k = 0; k < n; k++) { what; } \
    printf("%-28s cpu %7.0f  clock %7.0f\n", name, (at(CLOCK_PROCESS_CPUTIME_ID) - c) / n, (at(CLOCK_MONOTONIC) - w) / n); } while (0)
int main(void)
{
    static char b[8192];
    int fd = open("/dev/screen/input", O_RDONLY), p[2], n = 0, got = 0, f;
    struct pollfd q;
    if (fd < 0 || pipe(p)) return 1;
    q.fd = p[0]; q.events = POLLIN;
    while ((f = read(fd, b + got, sizeof(b) - got)) > 0) { got += f; n++; }
    printf("the history: %d bytes in %d reads\n", got, n);
    COST("poll of a pipe", 50, poll(&q, 1, 0));
    COST("usleep 10 ms", 50, usleep(10000));
    COST("seek", 50, lseek(fd, 0, SEEK_SET));
    COST("seek, read 8192", 50, lseek(fd, 0, SEEK_SET); read(fd, b, 8192));
    COST("seek to the end, read 256", 50, lseek(fd, 7936, SEEK_SET); read(fd, b, 256));
    COST("open, read, close a PPS", 20, f = open("/pps/services/backlight/display0/state", O_RDONLY); read(f, b, 256); close(f));
    COST("a look, ten a second", 50, usleep(100000); poll(&q, 1, 0); lseek(fd, 7936, SEEK_SET); read(fd, b, 256));
    COST("access of no file", 20, access("/accounts/1000/shared/camera/no", F_OK));
    return 0;
}
