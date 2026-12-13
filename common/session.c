#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>
#include <time.h>
#include <sys/stat.h>
#include <sys/file.h>
#include "config.h"
#include "cgi.h"
#include "log.h"
#include "rnd.h"
#include "session.h"

/* Only 64 lowercase hex chars are accepted. This blocks path traversal
   such as "../../etc/passwd" in a forged cookie. */
static int valid_token(const char *t) {
    if (strlen(t) != 64) return 0;
    for (; *t; t++)
        if (!((*t >= '0' && *t <= '9') || (*t >= 'a' && *t <= 'f'))) return 0;
    return 1;
}

static void token_path(const char *tok, char *out, size_t sz) {
    snprintf(out, sz, "%s/%s", SESSION_DIR, tok);
}

int session_create(const Session *s, char token_out[65]) {
    static const char hex[] = "0123456789abcdef";
    unsigned char raw[32];
    if (rnd_bytes(raw, sizeof raw) != 0) {
        LOG_ERROR("session: cannot read /dev/urandom");
        return -1;
    }
    for (int i = 0; i < 32; i++) {
        token_out[2 * i]     = hex[raw[i] >> 4];
        token_out[2 * i + 1] = hex[raw[i] & 15];
    }
    token_out[64] = '\0';

    char path[256];
    token_path(token_out, path, sizeof path);

    /* O_EXCL: fail if the file already exists, so we never reuse a session */
    int fd = open(path, O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, 0600);
    if (fd < 0) {
        LOG_ERROR("session: create failed: %s", strerror(errno));
        return -1;
    }
    flock(fd, LOCK_EX);               /* readers wait until the write is complete */

    char name[101];
    snprintf(name, sizeof name, "%s", s->name);
    for (char *p = name; *p; p++)
        if ((unsigned char)*p < 32) *p = ' ';

    dprintf(fd, "%ld %s\n%s\n", s->uid, s->role, name);
    flock(fd, LOCK_UN);
    close(fd);
    return 0;
}

int session_load(Session *out) {
    char tok[128];
    if (!cgi_cookie(COOKIE_NAME, tok, sizeof tok) || !valid_token(tok)) return 0;

    char path[256];
    token_path(tok, path, sizeof path);

    int fd = open(path, O_RDONLY | O_CLOEXEC);
    if (fd < 0) return 0;
    flock(fd, LOCK_SH);

    struct stat st;
    if (fstat(fd, &st) != 0 || time(NULL) - st.st_mtime > SESSION_TTL) {
        close(fd);
        unlink(path);                 /* expired: delete the session file */
        return 0;
    }

    FILE *f = fdopen(fd, "r");
    if (!f) { close(fd); return 0; }

    char l1[64], l2[256], role[16];
    long uid;
    int ok = fgets(l1, sizeof l1, f) && sscanf(l1, "%ld %15s", &uid, role) == 2
             && fgets(l2, sizeof l2, f);
    if (ok) {
        l2[strcspn(l2, "\r\n")] = '\0';
        out->uid = uid;
        snprintf(out->role, sizeof out->role, "%s", role);
	strncpy(out->name, l2, sizeof out->name - 1);
        out->name[sizeof out->name - 1] = '\0';
        memcpy(out->token, tok, 64);      /* valid_token() guarantees exactly 64 chars */
        out->token[64] = '\0';
        // snprintf(out->name, sizeof out->name, "%s", l2);
        // snprintf(out->token, sizeof out->token, "%s", tok);
        futimens(fileno(f), NULL);    /* touch mtime: sliding idle timeout */
    }
    fclose(f);                        /* closes fd and releases the lock */
    return ok ? 1 : 0;
}

void session_destroy(void) {
    char tok[128], path[256];
    if (!cgi_cookie(COOKIE_NAME, tok, sizeof tok) || !valid_token(tok)) return;
    token_path(tok, path, sizeof path);
    unlink(path);
}

/* Add "Secure;" to the cookie once the site is served over HTTPS */
void session_cookie_header(const char *token, char *out, size_t outsz) {
    snprintf(out, outsz,
             "Set-Cookie: %s=%s; Path=/; HttpOnly; SameSite=Lax; Max-Age=%d\r\n",
             COOKIE_NAME, token, SESSION_TTL);
}

void session_clear_cookie_header(char *out, size_t outsz) {
    snprintf(out, outsz,
             "Set-Cookie: %s=; Path=/; HttpOnly; SameSite=Lax; Max-Age=0\r\n",
             COOKIE_NAME);
}
