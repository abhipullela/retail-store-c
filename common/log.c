#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>
#include <string.h>
#include <time.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/file.h>
#include "config.h"
#include "log.h"

void log_msg(const char *level, const char *fmt, ...) {
    char msg[1024], line[1280], ts[32];

    va_list ap;
    va_start(ap, fmt);
    vsnprintf(msg, sizeof msg, fmt, ap);
    va_end(ap);

    /* prevent log injection via embedded newlines */
    for (char *p = msg; *p; p++)
        if (*p == '\n' || *p == '\r') *p = ' ';

    time_t now = time(NULL);
    struct tm tm;
    localtime_r(&now, &tm);
    strftime(ts, sizeof ts, "%Y-%m-%d %H:%M:%S", &tm);

    const char *ip = getenv("REMOTE_ADDR");
    int n = snprintf(line, sizeof line, "%s [%s] pid=%d ip=%s %s\n",
                     ts, level, (int)getpid(), ip ? ip : "-", msg);
    if (n < 0) return;
    if ((size_t)n >= sizeof line) n = sizeof line - 1;

    int fd = open(LOG_PATH, O_WRONLY | O_CREAT | O_APPEND, 0640);
    if (fd < 0) return;
    flock(fd, LOCK_EX);               /* many CGI processes write at once */
    ssize_t r = write(fd, line, (size_t)n);
    (void)r;
    flock(fd, LOCK_UN);
    close(fd);
}
