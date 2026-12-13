#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <mysql/mysql.h>
#include "cgi.h"
#include "db.h"
#include "html.h"
#include "log.h"
#include "auth.h"
#include "orderview.h"

int main(void) {
    cgi_init();
    Session s;
    auth_require(&s, "customer");
    MYSQL *c = db_connect();
    if (!c) html_fatal("Database unavailable");

    long long oid = cgi_get_int("id", 0);
    if (oid > 0) {
        char status[16];
        int cod = 0;
        int f = order_lookup(c, oid, s.uid, status, sizeof status, &cod);   /* only MY orders */
        if (f < 0) html_fatal("Query error");
        if (f == 0) {
            html_begin("Order not found", "Status: 404 Not Found\r\n");
            printf("<h2>Order not found</h2><p><a href=\"/cgi-bin/myorders.cgi\">My orders</a></p>");
            html_end();
            db_close(c);
            return 0;
        }
        html_begin("Order details", NULL);
        if (order_render(c, oid) < 0) html_fatal("Query error");
        if (!strcmp(status, "PLACED") && !cod)
            printf("<p><a class=\"btn\" href=\"/cgi-bin/pay.cgi?order=%lld\">Pay now</a></p>", oid);
        else if (!strcmp(status, "PLACED") && cod)
            printf("<p>Cash on delivery: the store will pack and ship your order.</p>");
        printf("<p><a href=\"/cgi-bin/myorders.cgi\">&larr; All my orders</a></p>");
        html_end();
        db_close(c);
        return 0;
    }

    char q[256];
    snprintf(q, sizeof q,
        "SELECT id, created_at, total, status FROM orders WHERE user_id = %ld ORDER BY id DESC", s.uid);
    if (mysql_query(c, q)) html_fatal("Query error");
    MYSQL_RES *r = mysql_store_result(c);
    if (!r) html_fatal("Query error");

    html_begin("My orders", NULL);
    printf("<h2>My orders</h2>");
    if (mysql_num_rows(r) == 0) {
        printf("<p>You have no orders yet. <a href=\"/cgi-bin/products.cgi\">Start shopping</a></p>");
    } else {
        printf("<table><tr><th>Order</th><th>Date</th><th>Total</th><th>Status</th><th></th></tr>");
        MYSQL_ROW row;
        while ((row = mysql_fetch_row(r))) {
            printf("<tr><td>#%s</td><td>%s</td><td>Rs. %s</td><td>", row[0], row[1], row[2]);
            html_escape(row[3]);
            printf("</td><td><a href=\"/cgi-bin/myorders.cgi?id=%s\">Track</a></td></tr>", row[0]);
        }
        printf("</table>");
    }
    mysql_free_result(r);
    db_close(c);
    html_end();
    return 0;
}
