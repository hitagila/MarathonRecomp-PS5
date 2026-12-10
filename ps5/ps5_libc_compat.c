/*
 * libc functions a PS5 title doesn't get from the system. The SDK's stubs put
 * them in libScePosixForWebKit / libkernel_sys, which aren't loaded for a
 * title, so the title link leaves those out and these fill the gap.
 * Process and link functions fail with ENOSYS; the rest are implemented.
 */
#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <string.h>
#include <sys/types.h>
#include <time.h>
#include <unistd.h>
#include <wchar.h>

int ffs(int value)
{
    return value ? __builtin_ctz((unsigned)value) + 1 : 0;
}

/* A title has no terminals. */
int isatty(int fd) { (void)fd; errno = ENOTTY; return 0; }

pid_t fork(void) { errno = ENOSYS; return -1; }
pid_t vfork(void) { errno = ENOSYS; return -1; }
pid_t setsid(void) { errno = ENOSYS; return -1; }

int getresuid(uid_t* r, uid_t* e, uid_t* s)
{
    if (r) *r = 0;
    if (e) *e = 0;
    if (s) *s = 0;
    return 0;
}

int getresgid(gid_t* r, gid_t* e, gid_t* s)
{
    if (r) *r = 0;
    if (e) *e = 0;
    if (s) *s = 0;
    return 0;
}

int link(const char* from, const char* to) { (void)from; (void)to; errno = ENOSYS; return -1; }
int symlink(const char* from, const char* to) { (void)from; (void)to; errno = ENOSYS; return -1; }

/* No symlinks on the title's file systems: nothing is ever a link. */
ssize_t readlink(const char* path, char* buf, size_t size)
{
    (void)path; (void)buf; (void)size;
    errno = EINVAL;
    return -1;
}

long pathconf(const char* path, int name)
{
    (void)path;
    switch (name) {
    case _PC_NAME_MAX: return 255;
    case _PC_PATH_MAX: return 1024;
    case _PC_LINK_MAX: return 1;
    default: errno = EINVAL; return -1;
    }
}

int mkstemp(char* tmpl)
{
    static const char chars[] = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789";
    size_t len = strlen(tmpl);
    if (len < 6 || strcmp(tmpl + len - 6, "XXXXXX") != 0) {
        errno = EINVAL;
        return -1;
    }
    uint64_t seed = (uint64_t)time(NULL) ^ ((uint64_t)(uintptr_t)tmpl << 16);
    for (int attempt = 0; attempt < 100; attempt++) {
        for (int i = 0; i < 6; i++) {
            seed = seed * 6364136223846793005ULL + 1442695040888963407ULL;
            tmpl[len - 6 + i] = chars[(seed >> 33) % (sizeof(chars) - 1)];
        }
        int fd = open(tmpl, O_RDWR | O_CREAT | O_EXCL, 0600);
        if (fd >= 0 || errno != EEXIST)
            return fd;
    }
    errno = EEXIST;
    return -1;
}

/* Days from 1970-01-01 to y-m-d in the proleptic Gregorian calendar. */
static int64_t days_from_civil(int64_t y, unsigned m, unsigned d)
{
    y -= m <= 2;
    int64_t era = (y >= 0 ? y : y - 399) / 400;
    unsigned yoe = (unsigned)(y - era * 400);
    unsigned doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + (int64_t)doe - 719468;
}

time_t timegm(struct tm* tm)
{
    int64_t year = (int64_t)tm->tm_year + 1900;
    int64_t mon = tm->tm_mon;
    year += mon / 12;
    mon %= 12;
    if (mon < 0) { mon += 12; year--; }
    int64_t days = days_from_civil(year, (unsigned)mon + 1, 1) + tm->tm_mday - 1;
    int64_t t = days * 86400 + (int64_t)tm->tm_hour * 3600 + (int64_t)tm->tm_min * 60 + tm->tm_sec;
    return (time_t)t;
}

size_t wcsnlen(const wchar_t* s, size_t max)
{
    size_t n = 0;
    while (n < max && s[n])
        n++;
    return n;
}

size_t wcslcpy(wchar_t* dst, const wchar_t* src, size_t size)
{
    size_t len = wcslen(src);
    if (size) {
        size_t n = len < size - 1 ? len : size - 1;
        wmemcpy(dst, src, n);
        dst[n] = 0;
    }
    return len;
}

size_t wcslcat(wchar_t* dst, const wchar_t* src, size_t size)
{
    size_t dlen = wcsnlen(dst, size);
    if (dlen == size)
        return size + wcslen(src);
    return dlen + wcslcpy(dst + dlen, src, size - dlen);
}
