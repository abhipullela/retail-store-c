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

static const char *STATUSES[] = { "PLACED", "PAID", "PACKED", "SHIPPED", "DELIVERED", "CANCELLED" };
#define NSTATUS 6

static const char *valid_status(const char *s) {
    if (!s) return NULL;
    for (int i = 0; i < NSTATUS; i++)
        if (!strcmp(s, STATUSES[i])) return STATUSES[i];   /* return OUR literal, not the input */
    return NULL;
}

/* The state machine. PAID is never set here: only the payment page does that. */
static int allowed(const char *from, const char *to, int cod_pending) {
    if (!strcmp(from, "PLACED"))
        return !strcmp(to, "CANCELLED") || (cod_pending && !strcmp(to, "PACKED"));
    if (!strcmp(from, "PAID"))
        return !strcmp(to, "PACKED") || !strcmp(to, "CANCELLED");
    if (!strcmp(from, "PACKED"))
        return !strcmp(to, "SHIPPED") || !strcmp(to, "CANCELLED");
    if (!strcmp(from, "SHIPPED"))
        return !strcmp(to, "DELIVERED");
    return 0;   /* DELIVERED and CANCELLED are final */
}

static void handle_advance(MYSQL *c, const Session *s) {
    long long oid = cgi_get_int("order", 0), id;
    const char *to = valid_status(cgi_get("to"));
    char url[96], from[16] = "", q[128];
    int cod = 0, f;
    MYSQL_BIND b[2];
    MYSQL_RES *r;

    id = oid;
    if (oid <= 0 || !to) goto bad;
    if (mysql_query(c, "START TRANSACTION")) goto bad;

    /* lock the order row so two admins (or admin + customer payment) can't race */
    snprintf(q, sizeof q, "SELECT status FROM orders WHERE id = %lld FOR UPDATE", oid);
    if (mysql_query(c, q)) goto rollback;
    r = mysql_store_result(c);
    if (r) mysql_free_result(r);

    f = order_lookup(c, oid, 0, from, sizeof from, &cod);
    if (f != 1 || !allowed(from, to, cod)) goto rollback;

    if (!strcmp(to, "CANCELLED")) {          /* return reserved stock */
        db_bind_int(&b[0], &id);
        if (db_exec(c, "UPDATE products p JOIN order_items oi ON oi.product_id = p.id "
                       "SET p.stock = p.stock + oi.qty WHERE oi.order_id = ?", b)) goto rollback;
    }
    db_bind_str(&b[0], to);
    db_bind_int(&b[1], &id);
    if (db_exec(c, "UPDATE orders SET status = ? WHERE id = ?", b)) goto rollback;

    db_bind_int(&b[0], &id);
    db_bind_str(&b[1], to);
    if (db_exec(c, "INSERT INTO order_status_history (order_id,status) VALUES (?,?)", b)) goto rollback;

    if (!strcmp(to, "DELIVERED") && cod) {   /* cash collected at the door */
        db_bind_int(&b[0], &id);
        if (db_exec(c, "UPDATE payments SET status='SUCCESS' "
                       "WHERE order_id = ? AND method='COD' AND status='PENDING'", b)) goto rollback;
    }
    if (mysql_query(c, "COMMIT")) goto rollback;

    LOG_INFO("admin uid=%ld order=%lld %s -> %s", s->uid, oid, from, to);
    snprintf(url, sizeof url, "/cgi-bin/admin_orders.cgi?id=%lld&msg=ok", oid);
    cgi_redirect(url, NULL);
    return;

rollback:
    mysql_query(c, "ROLLBACK");
    LOG_WARN("admin uid=%ld rejected transition order=%lld %s -> %s", s->uid, oid,
             from[0] ? from : "?", to ? to : "?");
bad:
    snprintf(url, sizeof url, "/cgi-bin/admin_orders.cgi?id=%lld&msg=bad", oid > 0 ? oid : 0);
    cgi_redirect(url, NULL);
}

static void show_detail(MYSQL *c, long long oid) {
    char status[16];
    int cod = 0;
    int f = order_lookup(c, oid, 0, status, sizeof status, &cod);
    if (f < 0) html_fatal("Query error");
    if (f == 0) {
        html_begin("Order not found", "Status: 404 Not Found\r\n");
        printf("<h2>Order not found</h2><p><a href=\"/cgi-bin/admin_orders.cgi\">All orders</a></p>");
        html_end();
        return;
    }
    html_begin("Order details", NULL);
    const char *m = cgi_get("msg");
    if (m && !strcmp(m, "ok"))  printf("<p class=\"ok\">Order updated.</p>");
    if (m && !strcmp(m, "bad")) printf("<p class=\"error\">That status change is not allowed.</p>");
    if (order_render(c, oid) < 0) html_fatal("Query error");

    printf("<h3>Update status</h3>");
    int any = 0;
    for (int i = 0; i < NSTATUS; i++) {
        if (!allowed(status, STATUSES[i], cod)) continue;
        any = 1;
        int cancel = !strcmp(STATUSES[i], "CANCELLED");
        printf("<form class=\"inline\" method=\"post\" action=\"/cgi-bin/admin_orders.cgi\">"
               "<input type=\"hidden\" name=\"action\" value=\"advance\">"
               "<input type=\"hidden\" name=\"order\" value=\"%lld\">"
               "<input type=\"hidden\" name=\"to\" value=\"%s\">"
               "<button%s>%s</button></form> ",
               oid, STATUSES[i],
               cancel ? " onclick=\"return confirm('Cancel this order and restock items?')\"" : "",
               cancel ? "Cancel order" : STATUSES[i]);
    }
    if (!any) printf("<p>This order is %s: no further changes are possible.</p>", status);
    printf("<p><a href=\"/cgi-bin/admin_orders.cgi\">&larr; All orders</a></p>");
    html_end();
}

static void show_list(MYSQL *c) {
    const char *flt = valid_status(cgi_get("status"));
    char q[400];
    snprintf(q, sizeof q,
        "SELECT o.id, u.name, o.created_at, o.total, o.status FROM orders o "
        "JOIN users u ON u.id = o.user_id %s%s%s ORDER BY o.id DESC LIMIT 200",
        flt ? "WHERE o.status = '" : "", flt ? flt : "", flt ? "'" : "");
    if (mysql_query(c, q)) html_fatal("Query error");
    MYSQL_RES *r = mysql_store_result(c);
    if (!r) html_fatal("Query error");

    html_begin("Manage orders", NULL);
    printf("<h2>Manage orders</h2><p>Filter: <a href=\"/cgi-bin/admin_orders.cgi\">All</a>");
    for (int i = 0; i < NSTATUS; i++)
        printf(" | <a href=\"/cgi-bin/admin_orders.cgi?status=%s\">%s</a>", STATUSES[i], STATUSES[i]);
    printf("</p>");
    if (mysql_num_rows(r) == 0) {
        printf("<p>No orders.</p>");
    } else {
        printf("<table><tr><th>Order</th><th>Customer</th><th>Date</th><th>Total</th>"
               "<th>Status</th><th></th></tr>");
        MYSQL_ROW row;
        while ((row = mysql_fetch_row(r))) {
            printf("<tr><td>#%s</td><td>", row[0]);
            html_escape(row[1]);
            printf("</td><td>%s</td><td>Rs. %s</td><td>", row[2], row[3]);
            html_escape(row[4]);
            printf("</td><td><a href=\"/cgi-bin/admin_orders.cgi?id=%s\">Open</a></td></tr>", row[0]);
        }
        printf("</table>");
    }
    mysql_free_result(r);
    html_end();
}

int main(void) {
    cgi_init();
    Session s;
    auth_require(&s, "admin");
    MYSQL *c = db_connect();
    if (!c) html_fatal("Database unavailable");

    const char *method = getenv("REQUEST_METHOD"), *action = cgi_get("action");
    long long oid = cgi_get_int("id", 0);
    if (method && !strcmp(method, "POST") && action && !strcmp(action, "advance"))
        handle_advance(c, &s);
    else if (oid > 0)
        show_detail(c, oid);
    else
        show_list(c);
    db_close(c);
    return 0;
}
