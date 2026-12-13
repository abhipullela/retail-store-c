#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include "config.h"
#include "cgi.h"
#include "log.h"

static struct { char *key; char *val; } params[MAX_PARAMS];
static int nparams = 0;

static void url_decode(char *s) {
    char *o = s;
    while (*s) {
        if (*s == '+') { *o++ = ' '; s++; }
        else if (*s == '%' && isxdigit((unsigned char)s[1]) &&
                 isxdigit((unsigned char)s[2])) {
            char h[3] = { s[1], s[2], 0 };
            *o++ = (char)strtol(h, NULL, 16);
            s += 3;
        } else *o++ = *s++;
    }
    *o = '\0';
}

/* takes ownership of buf; the process is short-lived so we never free it */
static void parse_pairs(char *buf) {
    if (!buf) return;
    char *save = NULL;
    for (char *tok = strtok_r(buf, "&", &save); tok && nparams < MAX_PARAMS;
         tok = strtok_r(NULL, "&", &save)) {
        char *eq = strchr(tok, '=');
        if (eq) *eq++ = '\0'; else eq = tok + strlen(tok);
        url_decode(tok);
        url_decode(eq);
        params[nparams].key = tok;
        params[nparams].val = eq;
        nparams++;
    }
}

/* Defence in depth against CSRF: browsers always send Origin on cross-site POSTs.
   If it is present and does not match our own Host, refuse the request. */
static void check_origin(void) {
    const char *m = getenv("REQUEST_METHOD");
    if (!m || strcmp(m, "POST") != 0) return;
    const char *o = getenv("HTTP_ORIGIN"), *h = getenv("HTTP_HOST");
    if (!o || !h) return;
    const char *p = strstr(o, "://");
    p = p ? p + 3 : o;
    if (strcmp(p, h) == 0) return;
    LOG_WARN("blocked cross-origin POST origin=%.100s", o);
    printf("Status: 403 Forbidden\r\nContent-Type: text/plain\r\n\r\n"
           "Cross-origin request blocked\n");
    exit(0);
}

void cgi_init(void) {
    check_origin();
    const char *qs = getenv("QUERY_STRING");
    if (qs && *qs) parse_pairs(strdup(qs));

    const char *method = getenv("REQUEST_METHOD");
    if (method && strcmp(method, "POST") == 0) {
        const char *cl = getenv("CONTENT_LENGTH");
        long len = cl ? atol(cl) : 0;
        if (len > 0 && len <= MAX_BODY) {
            char *body = malloc((size_t)len + 1);
            if (!body) return;
            size_t got = fread(body, 1, (size_t)len, stdin);
            body[got] = '\0';
            parse_pairs(body);
        }
    }
}

const char *cgi_get(const char *key) {
    for (int i = 0; i < nparams; i++)
        if (strcmp(params[i].key, key) == 0) return params[i].val;
    return NULL;
}

long cgi_get_int(const char *key, long def) {
    const char *v = cgi_get(key);
    if (!v || !*v) return def;
    char *end;
    long n = strtol(v, &end, 10);
    return (*end == '\0') ? n : def;   /* "1 OR 1=1" is rejected */
}

int cgi_cookie(const char *name, char *out, size_t outsz) {
    const char *env = getenv("HTTP_COOKIE");
    if (!env) return 0;
    char *copy = strdup(env), *save = NULL;
    if (!copy) return 0;
    int found = 0;
    for (char *tok = strtok_r(copy, ";", &save); tok;
         tok = strtok_r(NULL, ";", &save)) {
        while (*tok == ' ') tok++;
        char *eq = strchr(tok, '=');
        if (!eq) continue;
        *eq = '\0';
        if (strcmp(tok, name) == 0) {
            snprintf(out, outsz, "%s", eq + 1);
            found = 1;
            break;
        }
    }
    free(copy);
    return found;
}

void cgi_redirect(const char *url, const char *extra_headers) {
    printf("Status: 302 Found\r\n");
    if (extra_headers) printf("%s", extra_headers);
    printf("Location: %s\r\n\r\n", url);
}
