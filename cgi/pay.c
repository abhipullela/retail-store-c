#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <ctype.h>
#include <time.h>
#include <mysql/mysql.h>
#include "cgi.h"
#include "db.h"
#include "html.h"
#include "log.h"
#include "auth.h"
#include "rnd.h"

typedef struct { char status[16]; char total[24]; } Ord;

/* returns 1 found, 0 not found (or not yours), -1 error. lock=1 -> SELECT ... FOR UPDATE */
static int load_order(MYSQL *c, long long oid, long uid, int lock, Ord *o) {
    char q[256];
    snprintf(q, sizeof q, "SELECT status, total FROM orders WHERE id = %lld AND user_id = %ld%s",
             oid, uid, lock ? " FOR UPDATE" : "");
    if (mysql_query(c, q)) return -1;
    MYSQL_RES *r = mysql_store_result(c);
    if (!r) return -1;
    MYSQL_ROW row = mysql_fetch_row(r);
    int found = 0;
    if (row) {
        snprintf(o->status, sizeof o->status, "%s", row[0]);
        snprintf(o->total,  sizeof o->total,  "%s", row[1]);
        found = 1;
    }
    mysql_free_result(r);
    return found;
}

static int luhn_ok(const char *d, int n) {
    int sum = 0, alt = 0;
    for (int i = n - 1; i >= 0; i--) {
        int x = d[i] - '0';
        if (alt) { x *= 2; if (x > 9) x -= 9; }
        sum += x;
        alt = !alt;
    }
    return sum % 10 == 0;
}

static const char *check_card(const char *num, const char *exp, const char *cvv,
                              char *digits, size_t dsz) {
    size_t n = 0;
    if (!num) return "Card number is required.";
    for (; *num; num++) {
        if (*num == ' ' || *num == '-') continue;
        if (!isdigit((unsigned char)*num) || n + 1 >= dsz) return "Invalid card number.";
        digits[n++] = *num;
    }
    digits[n] = '\0';
    if (n < 13 || n > 19 || !luhn_ok(digits, (int)n)) return "Invalid card number.";

    int mm, yy;
    char tail;
    if (!exp || sscanf(exp, "%2d/%2d%c", &mm, &yy, &tail) != 2 || mm < 1 || mm > 12)
        return "Expiry must be in MM/YY format.";
    time_t now = time(NULL);
    struct tm tm;
    localtime_r(&now, &tm);
    int cy = (tm.tm_year + 1900) % 100, cm = tm.tm_mon + 1;
    if (yy < cy || (yy == cy && mm < cm)) return "This card has expired.";

    if (!cvv) return "CVV must be 3 or 4 digits.";
    size_t cl = strlen(cvv);
    if (cl < 3 || cl > 4) return "CVV must be 3 or 4 digits.";
    for (size_t i = 0; i < cl; i++)
        if (!isdigit((unsigned char)cvv[i])) return "CVV must be 3 or 4 digits.";
    return NULL;
}

static const char *check_upi(const char *u) {
    const char *bad = "Enter a valid UPI id (name@bank).";
    if (!u || !*u || strlen(u) > 50) return bad;
    const char *at = strchr(u, '@');
    if (!at || at == u || !at[1] || strchr(at + 1, '@')) return bad;
    for (const char *p = u; *p; p++)
        if (!(isalnum((unsigned char)*p) || *p == '.' || *p == '-' || *p == '_' || p == at))
            return bad;
    return NULL;
}

/* The "bank": card numbers ending 0002 and UPI ids ending @fail are declined. */
static int gateway(const char *method, const char *digits, const char *upi) {
    if (!strcmp(method, "CARD")) {
        size_t n = strlen(digits);
        return !(n >= 4 && !strcmp(digits + n - 4, "0002"));
    }
    if (!strcmp(method, "UPI")) {
        size_t n = strlen(upi);
        return !(n >= 5 && !strcasecmp(upi + n - 5, "@fail"));
    }
    return 1;   /* COD */
}

static void pay_page(MYSQL *c, long uid, long long oid, const char *err) {
    Ord o;
    int f = load_order(c, oid, uid, 0, &o);
    if (f < 0) html_fatal("Query error");
    if (f == 0) {
        html_begin("Order not found", "Status: 404 Not Found\r\n");
        printf("<h2>Order not found</h2><p><a href=\"/cgi-bin/products.cgi\">Back to the shop</a></p>");
        html_end();
        return;
    }
    if (strcmp(o.status, "PLACED") != 0) {
        html_begin("Order", NULL);
        printf("<h2>Order #%lld</h2><p>Status: <b>", oid);
        html_escape(o.status);
        printf("</b>. No payment is due.</p>"
               "<p><a href=\"/cgi-bin/products.cgi\">Continue shopping</a></p>");
        html_end();
        return;
    }
    html_begin("Payment", NULL);
    printf("<div class=\"card\"><h2>Pay for order #%lld</h2><p>Amount due: <b>Rs. %s</b></p>", oid, o.total);
    if (err) { printf("<p class=\"error\">"); html_escape(err); printf("</p>"); }
    printf("<form method=\"post\" action=\"/cgi-bin/pay.cgi\">"
           "<input type=\"hidden\" name=\"action\" value=\"pay\">"
           "<input type=\"hidden\" name=\"order\" value=\"%lld\">"
           "<label>Payment method<select name=\"method\">"
           "<option value=\"CARD\">Credit / debit card</option>"
           "<option value=\"UPI\">UPI</option>"
           "<option value=\"COD\">Cash on delivery</option></select></label>"
           "<label>Card number<input name=\"card\" maxlength=\"23\" autocomplete=\"off\"></label>"
           "<label>Expiry (MM/YY)<input name=\"expiry\" maxlength=\"5\" autocomplete=\"off\"></label>"
           "<label>CVV<input type=\"password\" name=\"cvv\" maxlength=\"4\" autocomplete=\"off\"></label>"
           "<label>UPI id<input name=\"upi\" maxlength=\"50\" placeholder=\"name@bank\"></label>"
           "<button>Pay now</button></form>"
           "<form method=\"post\" action=\"/cgi-bin/pay.cgi\" style=\"margin-top:10px\">"
           "<input type=\"hidden\" name=\"action\" value=\"cancel\">"
           "<input type=\"hidden\" name=\"order\" value=\"%lld\">"
           "<button>Cancel order</button></form>"
           "<p class=\"note\">Demo gateway: card 4242 4242 4242 4242 succeeds, "
           "4000 0000 0000 0002 is declined; UPI ids ending in @fail are declined. "
           "Card details are validated but never stored.</p></div>", oid, oid);
    html_end();
}

static void handle_pay(MYSQL *c, long uid, long long oid) {
    const char *method = cgi_get("method"), *upi = cgi_get("upi"), *verr = NULL;
    char digits[32] = "", txn[24];
    unsigned char rb[6];
    Ord o;
    MYSQL_BIND b[5];
    long long id = oid;
    int f, cod, approved;
    const char *pstatus;

    if (!method || (strcmp(method, "CARD") && strcmp(method, "UPI") && strcmp(method, "COD"))) {
        pay_page(c, uid, oid, "Choose a payment method.");
        return;
    }
    if (!strcmp(method, "CARD"))     verr = check_card(cgi_get("card"), cgi_get("expiry"), cgi_get("cvv"), digits, sizeof digits);
    else if (!strcmp(method, "UPI")) verr = check_upi(upi);
    if (verr) { pay_page(c, uid, oid, verr); return; }

    if (rnd_bytes(rb, sizeof rb) != 0) html_fatal("Random source unavailable");
    snprintf(txn, sizeof txn, "TXN%02X%02X%02X%02X%02X%02X", rb[0], rb[1], rb[2], rb[3], rb[4], rb[5]);

    if (mysql_query(c, "START TRANSACTION")) html_fatal("Database error");
    /* lock the order row: two tabs paying at once cannot both succeed */
    f = load_order(c, oid, uid, 1, &o);
    if (f != 1 || strcmp(o.status, "PLACED") != 0) {
        mysql_query(c, "ROLLBACK");
        pay_page(c, uid, oid, NULL);
        return;
    }
    {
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
    cod = !strcmp(method, "COD");
    approved = gateway(method, digits, upi ? upi : "");
    pstatus = !approved ? "FAILED" : (cod ? "PENDING" : "SUCCESS");

    db_bind_int(&b[0], &id);
    db_bind_str(&b[1], method);
    db_bind_str(&b[2], o.total);
    db_bind_str(&b[3], pstatus);
    db_bind_str(&b[4], txn);
    if (db_exec(c, "INSERT INTO payments (order_id,method,amount,status,txn_ref) VALUES (?,?,?,?,?)", b)) goto fail;
    if (approved && !cod) {
        db_bind_int(&b[0], &id);
        if (db_exec(c, "UPDATE orders SET status='PAID' WHERE id = ?", b)) goto fail;
        db_bind_int(&b[0], &id);
        if (db_exec(c, "INSERT INTO order_status_history (order_id,status) VALUES (?, 'PAID')", b)) goto fail;
    }
    if (mysql_query(c, "COMMIT")) goto fail;

    LOG_INFO("payment order=%lld method=%s status=%s txn=%s", oid, method, pstatus, txn);
    html_begin("Payment result", NULL);
    printf("<div class=\"card\">");
    if (!approved)
        printf("<h2 class=\"error\">Payment declined</h2><p>The bank declined this payment. "
               "Reference: %s</p><p><a class=\"btn\" href=\"/cgi-bin/pay.cgi?order=%lld\">Try again</a></p>", txn, oid);
    else if (cod)
        printf("<h2 class=\"ok\">Order confirmed</h2><p>Pay Rs. %s in cash on delivery. Reference: %s</p>", o.total, txn);
    else
        printf("<h2 class=\"ok\">Payment successful</h2><p>Rs. %s paid for order #%lld. Reference: %s</p>", o.total, oid, txn);
    printf("<p><a href=\"/cgi-bin/products.cgi\">Continue shopping</a></p></div>");
    html_end();
    return;

fail:
    mysql_query(c, "ROLLBACK");
    LOG_ERROR("payment failed (db) order=%lld", oid);
    pay_page(c, uid, oid, "Could not process the payment. Please try again.");
}

static void handle_cancel(MYSQL *c, long uid, long long oid) {
    Ord o;
    MYSQL_BIND b[1];
    long long id = oid;
    char url[64];
    int f;

    if (mysql_query(c, "START TRANSACTION")) html_fatal("Database error");
    f = load_order(c, oid, uid, 1, &o);
    if (f != 1 || strcmp(o.status, "PLACED") != 0) {
        mysql_query(c, "ROLLBACK");
        pay_page(c, uid, oid, NULL);
        return;
    }
    db_bind_int(&b[0], &id);   /* put the reserved stock back */
    if (db_exec(c, "UPDATE products p JOIN order_items oi ON oi.product_id = p.id "
                   "SET p.stock = p.stock + oi.qty WHERE oi.order_id = ?", b)) goto fail;
    db_bind_int(&b[0], &id);
    if (db_exec(c, "UPDATE orders SET status='CANCELLED' WHERE id = ?", b)) goto fail;
    db_bind_int(&b[0], &id);
    if (db_exec(c, "INSERT INTO order_status_history (order_id,status) VALUES (?, 'CANCELLED')", b)) goto fail;
    if (mysql_query(c, "COMMIT")) goto fail;

    LOG_INFO("order cancelled id=%lld uid=%ld (stock restored)", oid, uid);
    snprintf(url, sizeof url, "/cgi-bin/pay.cgi?order=%lld", oid);
    cgi_redirect(url, NULL);
    return;

fail:
    mysql_query(c, "ROLLBACK");
    pay_page(c, uid, oid, "Could not cancel the order. Please try again.");
}

int main(void) {
    cgi_init();
    Session s;
    auth_require(&s, "customer");
    long long oid = cgi_get_int("order", 0);
    if (oid <= 0) { cgi_redirect("/cgi-bin/products.cgi", NULL); return 0; }

    MYSQL *c = db_connect();
    if (!c) html_fatal("Database unavailable");
    const char *method = getenv("REQUEST_METHOD"), *action = cgi_get("action");
    int post = method && !strcmp(method, "POST");

    if (post && action && !strcmp(action, "pay"))         handle_pay(c, s.uid, oid);
    else if (post && action && !strcmp(action, "cancel")) handle_cancel(c, s.uid, oid);
    else                                                  pay_page(c, s.uid, oid, NULL);
    db_close(c);
    return 0;
}
