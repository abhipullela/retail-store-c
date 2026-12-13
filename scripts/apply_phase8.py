#!/usr/bin/env python3
import sys

def patch(path, old, new):
    s = open(path).read()
    if new in s:
        print("SKIP  %s (already patched)" % path); return
    if s.count(old) != 1:
        print("FAIL  %s: anchor found %d times" % (path, s.count(old))); sys.exit(1)
    open(path, "w").write(s.replace(old, new))
    print("OK    %s" % path)

# 1. cgi.c: include log.h
patch("common/cgi.c",
      r'''#include "cgi.h"''',
      r'''#include "cgi.h"
#include "log.h"''')

# 2. cgi.c: cross-origin POST check, run at the start of cgi_init()
patch("common/cgi.c",
      r'''void cgi_init(void) {''',
      r'''/* Defence in depth against CSRF: browsers always send Origin on cross-site POSTs.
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
    check_origin();''')

# 3. html.c: security headers on every page
patch("common/html.c",
      r'''printf("Content-Type: text/html; charset=utf-8\r\n");''',
      r'''printf("Content-Type: text/html; charset=utf-8\r\n");
    printf("X-Content-Type-Options: nosniff\r\n"
           "X-Frame-Options: DENY\r\n"
           "Referrer-Policy: same-origin\r\n"
           "Content-Security-Policy: frame-ancestors 'none'; base-uri 'none'; form-action 'self'\r\n");''')

# 4. pay.c: an order already set to cash on delivery cannot be paid again
patch("cgi/pay.c",
      r'''cod = !strcmp(method, "COD");''',
      r'''{
        char cq[160];
        int dup = 0;
        snprintf(cq, sizeof cq, "SELECT COUNT(*) FROM payments WHERE order_id = %lld "
                 "AND method = 'COD' AND status = 'PENDING'", oid);
        if (!mysql_query(c, cq)) {
            MYSQL_RES *cr = mysql_store_result(c);
            if (cr) {
                MYSQL_ROW cw = mysql_fetch_row(cr);
                dup = cw && atoi(cw[0]) > 0;
                mysql_free_result(cr);
            }
        }
        if (dup) {
            mysql_query(c, "ROLLBACK");
            pay_page(c, uid, oid, "This order is already set to cash on delivery.");
            return;
        }
    }
    cod = !strcmp(method, "COD");''')
