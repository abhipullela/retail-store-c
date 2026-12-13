#include <stdio.h>
#include <string.h>
#include <mysql/mysql.h>
#include "cgi.h"
#include "db.h"
#include "html.h"
#include "log.h"

int main(void) {
    cgi_init();

    MYSQL *c = db_connect();
    if (!c) html_fatal("Database unavailable");

    long long id = cgi_get_int("id", 0);
    LOG_INFO("ptest lookup id=%lld", id);

    /* --- prepared statement: the ? is bound, never concatenated --- */
    const char *sql = "SELECT name, price, stock FROM products WHERE id = ?";
    MYSQL_STMT *st = mysql_stmt_init(c);
    if (!st || mysql_stmt_prepare(st, sql, strlen(sql))) {
        LOG_ERROR("prepare failed: %s", mysql_error(c));
        html_fatal("Query error");
    }

    MYSQL_BIND in[1];
    memset(in, 0, sizeof in);
    in[0].buffer_type = MYSQL_TYPE_LONGLONG;
    in[0].buffer = &id;
    mysql_stmt_bind_param(st, in);

    if (mysql_stmt_execute(st)) {
        LOG_ERROR("execute failed: %s", mysql_stmt_error(st));
        html_fatal("Query error");
    }

    char name[151] = "", price[32] = "";
    int stock = 0;
    unsigned long nlen = 0, plen = 0;
    MYSQL_BIND out[3];
    memset(out, 0, sizeof out);
    out[0].buffer_type = MYSQL_TYPE_STRING; out[0].buffer = name;
    out[0].buffer_length = sizeof name - 1; out[0].length = &nlen;
    out[1].buffer_type = MYSQL_TYPE_STRING; out[1].buffer = price;
    out[1].buffer_length = sizeof price - 1; out[1].length = &plen;
    out[2].buffer_type = MYSQL_TYPE_LONG;   out[2].buffer = &stock;
    mysql_stmt_bind_result(st, out);

    int found = (mysql_stmt_fetch(st) == 0);
    if (nlen > sizeof name - 1)  nlen = sizeof name - 1;
    if (plen > sizeof price - 1) plen = sizeof price - 1;
    name[nlen] = '\0';
    price[plen] = '\0';
    mysql_stmt_close(st);
    db_close(c);

    /* --- page --- */
    html_begin("Phase 2 self-test", NULL);
    printf("<h2>Phase 2 self-test</h2>");

    if (found) {
        printf("<p>Product #%lld: <b>", id);
        html_escape(name);
        printf("</b> &mdash; Rs. %s &mdash; stock %d</p>", price, stock);
    } else {
        printf("<p>No product with that id.</p>");
    }

    const char *note = cgi_get("note");
    if (note) {
        printf("<p>You posted: <code>");
        html_escape(note);
        printf("</code></p>");
    }

    printf("<form method=\"post\" action=\"/cgi-bin/ptest.cgi\">"
           "<input name=\"note\" placeholder=\"type something\"> "
           "<button>Send</button></form>");
    html_end();
    return 0;
}
