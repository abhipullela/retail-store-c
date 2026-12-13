#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <mysql/mysql.h>
#include "html.h"
#include "orderview.h"

/* oid and uid are integers we parsed ourselves, so formatting them into SQL is safe */
int order_lookup(MYSQL *c, long long oid, long uid, char *status, size_t ssz, int *cod_pending) {
    char q[512], own[48] = "";
    if (uid > 0) snprintf(own, sizeof own, " AND o.user_id = %ld", uid);
    snprintf(q, sizeof q,
        "SELECT o.status, (SELECT COUNT(*) FROM payments p WHERE p.order_id = o.id "
        "AND p.method = 'COD' AND p.status = 'PENDING') FROM orders o WHERE o.id = %lld%s",
        oid, own);
    if (mysql_query(c, q)) return -1;
    MYSQL_RES *r = mysql_store_result(c);
    if (!r) return -1;
    MYSQL_ROW row = mysql_fetch_row(r);
    int found = 0;
    if (row) {
        if (status) snprintf(status, ssz, "%s", row[0]);
        if (cod_pending) *cod_pending = atoi(row[1]) > 0;
        found = 1;
    }
    mysql_free_result(r);
    return found;
}

int order_render(MYSQL *c, long long oid) {
    static const char *stages[] = { "PLACED", "PAID", "PACKED", "SHIPPED", "DELIVERED" };
    static const char *labels[] = { "Placed", "Paid", "Packed", "Shipped", "Delivered" };
    char q[640], when[5][24], cancelled[24] = "";
    MYSQL_RES *r;
    MYSQL_ROW row;
    memset(when, 0, sizeof when);

    snprintf(q, sizeof q,
        "SELECT o.status, o.total, o.shipping_address, o.created_at, u.name, u.email "
        "FROM orders o JOIN users u ON u.id = o.user_id WHERE o.id = %lld", oid);
    if (mysql_query(c, q)) return -1;
    r = mysql_store_result(c);
    row = r ? mysql_fetch_row(r) : NULL;
    if (!row) { if (r) mysql_free_result(r); return 0; }

    printf("<h2>Order #%lld</h2><p>Status: <b>", oid);
    html_escape(row[0]);
    printf("</b> &middot; Total: <b>Rs. %s</b> &middot; Placed: %s</p><p>Customer: ", row[1], row[3]);
    html_escape(row[4]);
    printf(" (");
    html_escape(row[5]);
    printf(")<br>Ship to: ");
    html_escape(row[2]);
    printf("</p>");
    mysql_free_result(r);

    /* status history -> tracker */
    snprintf(q, sizeof q,
        "SELECT status, changed_at FROM order_status_history WHERE order_id = %lld ORDER BY id", oid);
    if (mysql_query(c, q)) return -1;
    r = mysql_store_result(c);
    if (!r) return -1;
    while ((row = mysql_fetch_row(r))) {
        if (!strcmp(row[0], "CANCELLED")) { snprintf(cancelled, sizeof cancelled, "%s", row[1]); continue; }
        for (int i = 0; i < 5; i++)
            if (!strcmp(row[0], stages[i]) && !when[i][0])
                snprintf(when[i], sizeof when[i], "%s", row[1]);
    }
    mysql_free_result(r);

    printf("<ol class=\"tracker\">");
    for (int i = 0; i < 5; i++) {
        printf("<li%s>%s", when[i][0] ? " class=\"done\"" : "", labels[i]);
        if (when[i][0]) printf("<br><small>%s</small>", when[i]);
        printf("</li>");
    }
    printf("</ol>");
    if (cancelled[0]) printf("<p class=\"error\">This order was cancelled on %s.</p>", cancelled);

    /* items */
    snprintf(q, sizeof q,
        "SELECT p.name, oi.qty, oi.unit_price, ROUND(oi.qty*oi.unit_price,2) FROM order_items oi "
        "JOIN products p ON p.id = oi.product_id WHERE oi.order_id = %lld ORDER BY oi.id", oid);
    if (mysql_query(c, q)) return -1;
    r = mysql_store_result(c);
    if (!r) return -1;
    printf("<table><tr><th>Product</th><th>Qty</th><th>Unit price</th><th>Subtotal</th></tr>");
    while ((row = mysql_fetch_row(r))) {
        printf("<tr><td>");
        html_escape(row[0]);
        printf("</td><td>%s</td><td>Rs. %s</td><td>Rs. %s</td></tr>", row[1], row[2], row[3]);
    }
    printf("</table>");
    mysql_free_result(r);

    /* payments (no card data exists in this table) */
    snprintf(q, sizeof q,
        "SELECT method, amount, status, txn_ref, created_at FROM payments "
        "WHERE order_id = %lld ORDER BY id", oid);
    if (mysql_query(c, q)) return -1;
    r = mysql_store_result(c);
    if (!r) return -1;
    if (mysql_num_rows(r) > 0) {
        printf("<h3>Payments</h3><table><tr><th>Method</th><th>Amount</th><th>Status</th>"
               "<th>Reference</th><th>Time</th></tr>");
        while ((row = mysql_fetch_row(r))) {
            printf("<tr><td>");
            html_escape(row[0]);
            printf("</td><td>Rs. %s</td><td>", row[1]);
            html_escape(row[2]);
            printf("</td><td>");
            html_escape(row[3]);
            printf("</td><td>%s</td></tr>", row[4]);
        }
        printf("</table>");
    } else {
        printf("<p>No payment recorded yet.</p>");
    }
    mysql_free_result(r);
    return 1;
}
