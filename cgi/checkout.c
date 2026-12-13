#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <mysql/mysql.h>
#include "cgi.h"
#include "db.h"
#include "html.h"
#include "log.h"
#include "auth.h"
#include "cartview.h"

static int has_ctrl(const char *s) {
    for (; *s; s++) if ((unsigned char)*s < 32 || *s == 127) return 1;
    return 0;
}

static void show_page(MYSQL *c, long uid, const char *err, const char *typed_addr) {
    int problem = 0;
    html_begin("Checkout", NULL);
    printf("<h2>Checkout</h2>");
    if (err) { printf("<p class=\"error\">"); html_escape(err); printf("</p>"); }
    int n = cart_render(c, uid, 0, &problem);
    if (n <= 0) {
        printf("<p>Your cart is empty. <a href=\"/cgi-bin/products.cgi\">Browse products</a></p>");
        html_end();
        return;
    }
    if (problem) {
        printf("<p class=\"error\">Some items are unavailable. "
               "<a href=\"/cgi-bin/cart.cgi\">Edit your cart</a></p>");
        html_end();
        return;
    }
    char addr[256] = "", q[128];
    if (typed_addr) snprintf(addr, sizeof addr, "%s", typed_addr);
    else {
        snprintf(q, sizeof q, "SELECT COALESCE(address,'') FROM users WHERE id = %ld", uid);
        if (!mysql_query(c, q)) {
            MYSQL_RES *r = mysql_store_result(c);
            if (r) {
                MYSQL_ROW row = mysql_fetch_row(r);
                if (row) snprintf(addr, sizeof addr, "%s", row[0]);
                mysql_free_result(r);
            }
        }
    }
    printf("<div class=\"card\"><form method=\"post\" action=\"/cgi-bin/checkout.cgi\">"
           "<input type=\"hidden\" name=\"action\" value=\"place\">"
           "<label>Shipping address<input name=\"address\" maxlength=\"255\" required value=\"");
    html_escape(addr);
    printf("\"></label><button>Place order</button></form></div>");
    html_end();
}

static void handle_place(MYSQL *c, long uid) {
    const char *addr = cgi_get("address");
    if (!addr || strlen(addr) < 5 || strlen(addr) > 255 || has_ctrl(addr)) {
        show_page(c, uid, "Please enter a shipping address (5 to 255 characters).", addr);
        return;
    }
    char q[400], err[320] = "", url[64];
    long long u = uid, oid = 0;
    int lines = 0, bad = 0;
    MYSQL_BIND b[3];
    MYSQL_RES *r;
    MYSQL_ROW row;

    if (mysql_query(c, "START TRANSACTION")) goto fail;

    /* Lock the product rows in a fixed (ascending id) order. Anyone else buying the
       same products waits here until we COMMIT or ROLLBACK. */
    snprintf(q, sizeof q,
        "SELECT p.name, ci.qty, p.stock, p.is_active FROM cart_items ci "
        "JOIN products p ON p.id = ci.product_id WHERE ci.user_id = %ld "
        "ORDER BY ci.product_id FOR UPDATE", uid);
    if (mysql_query(c, q)) goto fail;
    r = mysql_store_result(c);
    if (!r) goto fail;
    while ((row = mysql_fetch_row(r))) {
        lines++;
        int active = row[3] && row[3][0] == '1';
        if (!bad && !active) {
            bad = 1;
            snprintf(err, sizeof err, "%s is no longer available.", row[0]);
        } else if (!bad && atoi(row[1]) > atoi(row[2])) {
            bad = 1;
            snprintf(err, sizeof err, "Not enough stock for %s (only %d left).", row[0], atoi(row[2]));
        }
    }
    mysql_free_result(r);
    if (lines == 0) { mysql_query(c, "ROLLBACK"); show_page(c, uid, NULL, addr); return; }
    if (bad)        { mysql_query(c, "ROLLBACK"); show_page(c, uid, err, addr);  return; }

    /* order header (total is computed by the DB from the locked rows) */
    db_bind_int(&b[0], &u);
    db_bind_str(&b[1], addr);
    db_bind_int(&b[2], &u);
    if (db_exec(c, "INSERT INTO orders (user_id,total,status,shipping_address) "
                   "SELECT ?, SUM(ci.qty*p.price), 'PLACED', ? FROM cart_items ci "
                   "JOIN products p ON p.id = ci.product_id WHERE ci.user_id = ?", b)) goto fail;

    if (mysql_query(c, "SELECT LAST_INSERT_ID()")) goto fail;
    r = mysql_store_result(c);
    if (!r) goto fail;
    row = mysql_fetch_row(r);
    oid = row ? atoll(row[0]) : 0;
    mysql_free_result(r);
    if (oid <= 0) goto fail;

    /* order lines: unit_price is the price at purchase time */
    db_bind_int(&b[0], &oid);
    db_bind_int(&b[1], &u);
    if (db_exec(c, "INSERT INTO order_items (order_id,product_id,qty,unit_price) "
                   "SELECT ?, ci.product_id, ci.qty, p.price FROM cart_items ci "
                   "JOIN products p ON p.id = ci.product_id WHERE ci.user_id = ?", b)) goto fail;

    /* decrement stock (the CHECK (stock >= 0) constraint is a second safety net) */
    db_bind_int(&b[0], &u);
    if (db_exec(c, "UPDATE products p JOIN cart_items ci ON ci.product_id = p.id "
                   "SET p.stock = p.stock - ci.qty WHERE ci.user_id = ?", b)) goto fail;

    db_bind_int(&b[0], &oid);
    if (db_exec(c, "INSERT INTO order_status_history (order_id,status) VALUES (?, 'PLACED')", b)) goto fail;

    db_bind_int(&b[0], &u);
    if (db_exec(c, "DELETE FROM cart_items WHERE user_id = ?", b)) goto fail;

    if (mysql_query(c, "COMMIT")) goto fail;

    LOG_INFO("order placed id=%lld uid=%ld lines=%d", oid, uid, lines);
    snprintf(url, sizeof url, "/cgi-bin/pay.cgi?order=%lld", oid);
    cgi_redirect(url, NULL);
    return;

fail:
    mysql_query(c, "ROLLBACK");
    LOG_ERROR("checkout failed uid=%ld, rolled back", uid);
    show_page(c, uid, "Could not place the order. Please try again.", addr);
}

int main(void) {
    cgi_init();
    Session s;
    auth_require(&s, "customer");
    MYSQL *c = db_connect();
    if (!c) html_fatal("Database unavailable");

    const char *method = getenv("REQUEST_METHOD"), *action = cgi_get("action");
    if (method && !strcmp(method, "POST") && action && !strcmp(action, "place"))
        handle_place(c, s.uid);
    else
        show_page(c, s.uid, NULL, NULL);
    db_close(c);
    return 0;
}
