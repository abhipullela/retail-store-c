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

static void do_post(MYSQL *c, long uid, const char *action) {
    long long u = uid, pid = cgi_get_int("product", 0), qty = cgi_get_int("qty", -1);
    const char *msg = "error";
    MYSQL_BIND b[4];
    unsigned e;

    if (!strcmp(action, "add")) {
        if (pid <= 0 || qty < 1 || qty > 99) msg = "badqty";
        else {
            db_bind_int(&b[0], &u);
            db_bind_int(&b[1], &qty);
            db_bind_int(&b[2], &pid);
            db_bind_int(&b[3], &qty);
            /* only active products can be added; re-adding increases qty (max 99) */
            e = db_exec(c, "INSERT INTO cart_items (user_id,product_id,qty) "
                           "SELECT ?, id, ? FROM products WHERE id = ? AND is_active = 1 "
                           "ON DUPLICATE KEY UPDATE qty = LEAST(cart_items.qty + ?, 99)", b);
            msg = e ? "error" : "added";
        }
    } else if (!strcmp(action, "update")) {
        if (pid <= 0 || qty < 0 || qty > 99) msg = "badqty";
        else if (qty == 0) {
            db_bind_int(&b[0], &u);
            db_bind_int(&b[1], &pid);
            e = db_exec(c, "DELETE FROM cart_items WHERE user_id = ? AND product_id = ?", b);
            msg = e ? "error" : "removed";
        } else {
            db_bind_int(&b[0], &qty);
            db_bind_int(&b[1], &u);
            db_bind_int(&b[2], &pid);
            e = db_exec(c, "UPDATE cart_items SET qty = ? WHERE user_id = ? AND product_id = ?", b);
            msg = e ? "error" : "updated";
        }
    } else if (!strcmp(action, "remove")) {
        db_bind_int(&b[0], &u);
        db_bind_int(&b[1], &pid);
        e = db_exec(c, "DELETE FROM cart_items WHERE user_id = ? AND product_id = ?", b);
        msg = e ? "error" : "removed";
    }
    LOG_INFO("cart %s uid=%ld product=%lld qty=%lld -> %s", action, uid, pid, qty, msg);

    char url[64];
    snprintf(url, sizeof url, "/cgi-bin/cart.cgi?msg=%s", msg);
    cgi_redirect(url, NULL);          /* Post/Redirect/Get: refresh won't resubmit */
}

int main(void) {
    cgi_init();
    Session s;
    auth_require(&s, "customer");

    MYSQL *c = db_connect();
    if (!c) html_fatal("Database unavailable");

    const char *method = getenv("REQUEST_METHOD"), *action = cgi_get("action");
    if (method && !strcmp(method, "POST") && action) {
        do_post(c, s.uid, action);
        db_close(c);
        return 0;
    }

    html_begin("Your cart", NULL);
    printf("<h2>Your cart</h2>");
    const char *m = cgi_get("msg");
    if (m) {
        if      (!strcmp(m, "added"))   printf("<p class=\"ok\">Added to cart.</p>");
        else if (!strcmp(m, "updated")) printf("<p class=\"ok\">Cart updated.</p>");
        else if (!strcmp(m, "removed")) printf("<p class=\"ok\">Item removed.</p>");
        else if (!strcmp(m, "badqty"))  printf("<p class=\"error\">Quantity must be between 1 and 99.</p>");
        else if (!strcmp(m, "error"))   printf("<p class=\"error\">Could not update the cart.</p>");
    }
    int problem = 0;
    int n = cart_render(c, s.uid, 1, &problem);
    if (n < 0) html_fatal("Query error");
    if (n == 0) printf("<p>Your cart is empty.</p>");
    printf("<p><a href=\"/cgi-bin/products.cgi\">Continue shopping</a>");
    if (n > 0 && !problem)
        printf(" &nbsp; <a class=\"btn\" href=\"/cgi-bin/checkout.cgi\">Checkout</a>");
    printf("</p>");
    if (problem) printf("<p class=\"error\">Adjust the highlighted items before checkout.</p>");
    db_close(c);
    html_end();
    return 0;
}
