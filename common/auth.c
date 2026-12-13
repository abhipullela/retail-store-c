#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <crypt.h>
#include "auth.h"
#include "cgi.h"
#include "html.h"
#include "log.h"
#include "rnd.h"

/* SHA-512 crypt: "$6$<16-char random salt>$<hash>", same format as openssl passwd -6 */
int auth_hash_password(const char *pw, char *out, size_t outsz) {
    static const char alpha[] =
        "./0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz";
    unsigned char r[16];
    if (rnd_bytes(r, sizeof r) != 0) return -1;

    char salt[24] = "$6$";
    for (int i = 0; i < 16; i++) salt[3 + i] = alpha[r[i] & 63];
    salt[19] = '$';
    salt[20] = '\0';

    const char *h = crypt(pw, salt);
    if (!h || h[0] == '*' || strlen(h) >= outsz) return -1;
    snprintf(out, outsz, "%s", h);
    return 0;
}

/* Constant-time comparison so timing doesn't leak how many characters matched */
int auth_verify_password(const char *pw, const char *hash) {
    const char *h = crypt(pw, hash);   /* the stored hash contains its own salt */
    if (!h || h[0] == '*') return 0;
    size_t a = strlen(h), b = strlen(hash);
    if (a != b) return 0;
    unsigned char diff = 0;
    for (size_t i = 0; i < a; i++) diff |= (unsigned char)(h[i] ^ hash[i]);
    return diff == 0;
}

/* Same CPU cost for unknown emails, so response time doesn't reveal which emails exist */
void auth_dummy_verify(const char *pw) {
    (void)crypt(pw, "$6$dummysaltdummy$");
}

void auth_require(Session *s, const char *role) {
    if (!session_load(s)) {
        cgi_redirect("/cgi-bin/login.cgi", NULL);
        exit(0);
    }
    html_set_user(s->name, s->role);
    if (role && strcmp(role, s->role) != 0) {
        LOG_WARN("forbidden: uid=%ld role=%s needed=%s", s->uid, s->role, role);
        html_begin("Forbidden", "Status: 403 Forbidden\r\n");
        printf("<h2>403 &ndash; Access denied</h2>"
               "<p>You do not have permission to view this page.</p>");
        html_end();
        exit(0);
    }
}
