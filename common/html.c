#include <stdio.h>
#include <stdlib.h>
#include "html.h"
#include "log.h"

static char g_name[128] = "";
static char g_role[16]  = "";

void html_escape(const char *s) {
    if (!s) return;
    for (; *s; s++) {
        switch (*s) {
            case '&':  fputs("&amp;",  stdout); break;
            case '<':  fputs("&lt;",   stdout); break;
            case '>':  fputs("&gt;",   stdout); break;
            case '"':  fputs("&quot;", stdout); break;
            case '\'': fputs("&#39;",  stdout); break;
            default:   fputc(*s, stdout);
        }
    }
}

void html_set_user(const char *name, const char *role) {
    snprintf(g_name, sizeof g_name, "%s", name ? name : "");
    snprintf(g_role, sizeof g_role, "%s", role ? role : "");
}

/* extra_headers: NULL, or complete lines ending in \r\n (e.g. Set-Cookie) */
void html_begin(const char *title, const char *extra_headers) {
    printf("Content-Type: text/html; charset=utf-8\r\n");
    printf("X-Content-Type-Options: nosniff\r\n"
           "X-Frame-Options: DENY\r\n"
           "Referrer-Policy: same-origin\r\n"
           "Content-Security-Policy: frame-ancestors 'none'; base-uri 'none'; form-action 'self'\r\n");
    if (extra_headers) printf("%s", extra_headers);
    printf("\r\n<!DOCTYPE html>\n<html><head><meta charset=\"utf-8\">"
           "<meta name=\"viewport\" content=\"width=device-width,initial-scale=1\">"
           "<title>");
    html_escape(title);
    printf("</title><link rel=\"stylesheet\" href=\"/retail/style.css\"></head>\n"
           "<body><header><h1>Retail Store</h1></header><main>\n");
}

void html_end(void) {
    printf("</main><footer>Online Retail Store &middot; Linux Systems "
           "Programming Project</footer></body></html>\n");
}

void html_fatal(const char *msg) {
    LOG_ERROR("fatal: %s", msg);
    printf("Status: 500 Internal Server Error\r\n"
           "Content-Type: text/html; charset=utf-8\r\n\r\n"
           "<!DOCTYPE html><html><body><h1>Something went wrong</h1><p>");
    html_escape(msg);
    printf("</p></body></html>\n");
    exit(1);
}
