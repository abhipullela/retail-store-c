#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <mysql/mysql.h>
#include "cgi.h"
#include "db.h"
#include "html.h"
#include "log.h"
#include "auth.h"

static void print_categories(MYSQL *c, long sel) {
    if (mysql_query(c, "SELECT id, name FROM categories ORDER BY name")) return;
    MYSQL_RES *r = mysql_store_result(c);
    if (!r) return;
    MYSQL_ROW row;
    while ((row = mysql_fetch_row(r))) {
        printf("<option value=\"%s\"%s>", row[0], atol(row[0]) == sel ? " selected" : "");
        html_escape(row[1]);
        printf("</option>");
    }
    mysql_free_result(r);
}

int main(void) {
    cgi_init();
    Session s;
    auth_require(&s, NULL);
    int can_buy = strcmp(s.role, "customer") == 0;

    MYSQL *c = db_connect();
    if (!c) html_fatal("Database unavailable");

    const char *q = cgi_get("q");
    if (!q || strlen(q) > 100) q = "";
    long long cat = cgi_get_int("cat", 0);

    html_begin("Shop", NULL);
    printf("<h2>Shop</h2>");
    if (can_buy) printf("<p><a class=\"btn\" href=\"/cgi-bin/cart.cgi\">View cart</a></p>");
    printf("<form method=\"get\" action=\"/cgi-bin/products.cgi\" class=\"toolbar\">"
           "<input name=\"q\" placeholder=\"Search products\" value=\"");
    html_escape(q);
    printf("\"><select name=\"cat\"><option value=\"0\">All categories</option>");
    print_categories(c, (long)cat);
    printf("</select><button>Search</button></form>");

    char pat[256];
    snprintf(pat, sizeof pat, "%%%s%%", q);

    const char *sql =
        "SELECT p.id, p.name, c.name, p.price, p.stock "
        "FROM products p JOIN categories c ON c.id = p.category_id "
        "WHERE p.is_active = 1 AND (? = 0 OR p.category_id = ?) AND p.name LIKE ? "
        "ORDER BY p.name";
    MYSQL_STMT *st = mysql_stmt_init(c);
    if (!st || mysql_stmt_prepare(st, sql, strlen(sql))) html_fatal("Query error");

    MYSQL_BIND in[3];
    db_bind_int(&in[0], &cat);
    db_bind_int(&in[1], &cat);
    db_bind_str(&in[2], pat);
    mysql_stmt_bind_param(st, in);
    if (mysql_stmt_execute(st)) { LOG_ERROR("products: %s", mysql_stmt_error(st)); html_fatal("Query error"); }

    long long id = 0;
    char name[151], cname[81], price[32];
    unsigned long nl = 0, cl = 0, pl = 0;
    int stock = 0;
    MYSQL_BIND out[5];
    memset(out, 0, sizeof out);
    out[0].buffer_type = MYSQL_TYPE_LONGLONG; out[0].buffer = &id;
    out[1].buffer_type = MYSQL_TYPE_STRING; out[1].buffer = name;  out[1].buffer_length = sizeof name - 1;  out[1].length = &nl;
    out[2].buffer_type = MYSQL_TYPE_STRING; out[2].buffer = cname; out[2].buffer_length = sizeof cname - 1; out[2].length = &cl;
    out[3].buffer_type = MYSQL_TYPE_STRING; out[3].buffer = price; out[3].buffer_length = sizeof price - 1; out[3].length = &pl;
    out[4].buffer_type = MYSQL_TYPE_LONG;   out[4].buffer = &stock;
    mysql_stmt_bind_result(st, out);

    printf("<table><tr><th>Product</th><th>Category</th><th>Price</th><th>Availability</th>%s</tr>",
           can_buy ? "<th></th>" : "");
    int rows = 0, rc;
    while ((rc = mysql_stmt_fetch(st)) == 0 || rc == MYSQL_DATA_TRUNCATED) {
        if (nl > sizeof name - 1)  nl = sizeof name - 1;
        if (cl > sizeof cname - 1) cl = sizeof cname - 1;
        if (pl > sizeof price - 1) pl = sizeof price - 1;
        name[nl] = '\0'; cname[cl] = '\0'; price[pl] = '\0';
        rows++;
        printf("<tr><td>");
        html_escape(name);
        printf("</td><td>");
        html_escape(cname);
        printf("</td><td>Rs. %s</td><td>", price);
        if (stock <= 0)      printf("<span class=\"low\">Out of stock</span>");
        else if (stock <= 5) printf("<span class=\"low\">Only %d left</span>", stock);
        else                 printf("In stock (%d)", stock);
        printf("</td>");
        if (can_buy) {
            printf("<td>");
            if (stock > 0)
                printf("<form class=\"inline\" method=\"post\" action=\"/cgi-bin/cart.cgi\">"
                       "<input type=\"hidden\" name=\"action\" value=\"add\">"
                       "<input type=\"hidden\" name=\"product\" value=\"%lld\">"
                       "<input type=\"number\" name=\"qty\" value=\"1\" min=\"1\" max=\"%d\" class=\"qty\">"
                       "<button>Add to cart</button></form>", id, stock > 99 ? 99 : stock);
            printf("</td>");
        }
        printf("</tr>");
    }
    printf("</table>");
    if (rows == 0) printf("<p>No products found.</p>");
    mysql_stmt_close(st);
    db_close(c);
    html_end();
    return 0;
}
