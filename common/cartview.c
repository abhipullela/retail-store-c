#include <stdio.h>
#include <stdlib.h>
#include <mysql/mysql.h>
#include "html.h"
#include "cartview.h"

/* uid is a long from our own session file, so formatting it into SQL is safe */
int cart_render(MYSQL *c, long uid, int editable, int *problem) {
    char q[600];
    if (problem) *problem = 0;
    snprintf(q, sizeof q,
        "SELECT p.id, p.name, p.price, ci.qty, p.stock, p.is_active, "
        "ROUND(p.price*ci.qty,2) FROM cart_items ci "
        "JOIN products p ON p.id = ci.product_id "
        "WHERE ci.user_id = %ld ORDER BY p.name", uid);
    if (mysql_query(c, q)) return -1;
    MYSQL_RES *r = mysql_store_result(c);
    if (!r) return -1;
    int n = (int)mysql_num_rows(r);
    if (n == 0) { mysql_free_result(r); return 0; }

    printf("<table><tr><th>Product</th><th>Price</th><th>Qty</th>"
           "<th>Subtotal</th><th>Notes</th>%s</tr>", editable ? "<th></th>" : "");
    MYSQL_ROW row;
    while ((row = mysql_fetch_row(r))) {
        int active = row[5] && row[5][0] == '1';
        int qty = atoi(row[3]), stock = atoi(row[4]);
        printf("<tr><td>");
        html_escape(row[1]);
        printf("</td><td>Rs. %s</td><td>", row[2]);
        if (editable)
            printf("<form class=\"inline\" method=\"post\" action=\"/cgi-bin/cart.cgi\">"
                   "<input type=\"hidden\" name=\"action\" value=\"update\">"
                   "<input type=\"hidden\" name=\"product\" value=\"%s\">"
                   "<input type=\"number\" name=\"qty\" min=\"0\" max=\"99\" value=\"%d\" class=\"qty\">"
                   "<button>Update</button></form>", row[0], qty);
        else
            printf("%d", qty);
        printf("</td><td>Rs. %s</td><td>", row[6]);
        if (!active) {
            printf("<span class=\"low\">No longer available</span>");
            if (problem) *problem = 1;
        } else if (qty > stock) {
            printf("<span class=\"low\">Only %d in stock</span>", stock);
            if (problem) *problem = 1;
        }
        printf("</td>");
        if (editable)
            printf("<td><form class=\"inline\" method=\"post\" action=\"/cgi-bin/cart.cgi\">"
                   "<input type=\"hidden\" name=\"action\" value=\"remove\">"
                   "<input type=\"hidden\" name=\"product\" value=\"%s\">"
                   "<button>Remove</button></form></td>", row[0]);
        printf("</tr>");
    }
    printf("</table>");
    mysql_free_result(r);

    snprintf(q, sizeof q,
        "SELECT COALESCE(ROUND(SUM(ci.qty*p.price),2),0) FROM cart_items ci "
        "JOIN products p ON p.id = ci.product_id WHERE ci.user_id = %ld", uid);
    if (!mysql_query(c, q)) {
        r = mysql_store_result(c);
        if (r) {
            row = mysql_fetch_row(r);
            if (row) printf("<p><b>Total: Rs. %s</b></p>", row[0]);
            mysql_free_result(r);
        }
    }
    return n;
}
