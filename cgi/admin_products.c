#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <mysql/mysql.h>
#include "cgi.h"
#include "db.h"
#include "html.h"
#include "log.h"
#include "auth.h"

static int has_ctrl(const char *s) {
    for (; *s; s++) if ((unsigned char)*s < 32 || *s == 127) return 1;
    return 0;
}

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

static void show_form(MYSQL *c, long id, const char *name, const char *desc,
                      const char *price, const char *stock, long cat, const char *err) {
    html_begin(id ? "Edit product" : "Add product", NULL);
    printf("<div class=\"card\"><h2>%s</h2>", id ? "Edit product" : "Add product");
    if (err) { printf("<p class=\"error\">"); html_escape(err); printf("</p>"); }
    printf("<form method=\"post\" action=\"/cgi-bin/admin_products.cgi\">"
           "<input type=\"hidden\" name=\"action\" value=\"save\">"
           "<input type=\"hidden\" name=\"id\" value=\"%ld\">", id);
    printf("<label>Name<input name=\"name\" maxlength=\"150\" required value=\"");
    html_escape(name);
    printf("\"></label><label>Description<input name=\"description\" maxlength=\"1000\" value=\"");
    html_escape(desc);
    printf("\"></label><label>Price (Rs.)<input name=\"price\" required value=\"");
    html_escape(price);
    printf("\"></label><label>Stock<input name=\"stock\" required value=\"");
    html_escape(stock);
    printf("\"></label><label>Category<select name=\"category\">");
    print_categories(c, cat);
    printf("</select></label><button>Save</button> "
           "<a href=\"/cgi-bin/admin_products.cgi\">Cancel</a></form></div>");
    html_end();
}

static void show_list(MYSQL *c, const char *msg) {
    html_begin("Manage products", NULL);
    printf("<h2>Manage products</h2>");
    if (msg) { printf("<p class=\"ok\">"); html_escape(msg); printf("</p>"); }
    printf("<p><a class=\"btn\" href=\"/cgi-bin/admin_products.cgi?action=new\">+ Add product</a></p>");

    const char *sql =
        "SELECT p.id, p.name, c.name, p.price, p.stock, p.is_active "
        "FROM products p JOIN categories c ON c.id = p.category_id "
        "ORDER BY p.is_active DESC, p.id";
    if (mysql_query(c, sql)) html_fatal("Query error");
    MYSQL_RES *r = mysql_store_result(c);
    if (!r) html_fatal("Query error");

    printf("<table><tr><th>ID</th><th>Name</th><th>Category</th><th>Price</th>"
           "<th>Stock</th><th>Status</th><th>Actions</th></tr>");
    MYSQL_ROW row;
    while ((row = mysql_fetch_row(r))) {
        int active = row[5] && row[5][0] == '1';
        int low = atoi(row[4]) < 10;
        printf("<tr%s><td>%s</td><td>", active ? "" : " class=\"inactive\"", row[0]);
        html_escape(row[1]);
        printf("</td><td>");
        html_escape(row[2]);
        printf("</td><td>%s</td><td%s>%s</td><td>%s</td><td>"
               "<a href=\"/cgi-bin/admin_products.cgi?action=edit&amp;id=%s\">Edit</a> "
               "<form class=\"inline\" method=\"post\" action=\"/cgi-bin/admin_products.cgi\">"
               "<input type=\"hidden\" name=\"action\" value=\"%s\">"
               "<input type=\"hidden\" name=\"id\" value=\"%s\">"
               "<button%s>%s</button></form></td></tr>",
               row[3], low ? " class=\"low\"" : "", row[4],
               active ? "Active" : "Deleted", row[0],
               active ? "delete" : "restore", row[0],
               active ? " onclick=\"return confirm('Remove this product from the shop?')\"" : "",
               active ? "Delete" : "Restore");
    }
    printf("</table>");
    mysql_free_result(r);
    html_end();
}

static void handle_save(MYSQL *c, const Session *s) {
    long id = cgi_get_int("id", 0);
    long cat = cgi_get_int("category", 0);
    const char *name  = cgi_get("name");
    const char *desc  = cgi_get("description");
    const char *price = cgi_get("price");
    const char *stock = cgi_get("stock");
    if (!name)  name  = "";
    if (!desc)  desc  = "";
    if (!price) price = "";
    if (!stock) stock = "";

    const char *err = NULL;
    char *end;
    double p = strtod(price, &end);
    long   st = strtol(stock, &end, 10);   /* re-checked below */
    char *e1, *e2;
    p  = strtod(price, &e1);
    st = strtol(stock, &e2, 10);

    if (!*name || strlen(name) > 150 || has_ctrl(name))   err = "Name is required (max 150 characters).";
    else if (strlen(desc) > 1000 || has_ctrl(desc))       err = "Invalid description.";
    else if (!*price || *e1 != '\0' || !(p >= 0 && p <= 9999999)) err = "Invalid price.";
    else if (!*stock || *e2 != '\0' || st < 0 || st > 1000000)    err = "Stock must be a whole number from 0 to 1000000.";
    else if (cat <= 0)                                    err = "Choose a category.";

    if (err) { show_form(c, id, name, desc, price, stock, cat, err); return; }

    char pbuf[32];
    snprintf(pbuf, sizeof pbuf, "%.2f", p);   /* normalised, safe decimal string */
    long long cat_ll = cat, stock_ll = st, id_ll = id;
    unsigned e;

    if (id > 0) {
        MYSQL_BIND b[6];
        db_bind_int(&b[0], &cat_ll);
        db_bind_str(&b[1], name);
        db_bind_str(&b[2], desc);
        db_bind_str(&b[3], pbuf);
        db_bind_int(&b[4], &stock_ll);
        db_bind_int(&b[5], &id_ll);
        e = db_exec(c, "UPDATE products SET category_id=?, name=?, description=?, "
                       "price=?, stock=? WHERE id=?", b);
    } else {
        MYSQL_BIND b[5];
        db_bind_int(&b[0], &cat_ll);
        db_bind_str(&b[1], name);
        db_bind_str(&b[2], desc);
        db_bind_str(&b[3], pbuf);
        db_bind_int(&b[4], &stock_ll);
        e = db_exec(c, "INSERT INTO products (category_id,name,description,price,stock) "
                       "VALUES (?,?,?,?,?)", b);
    }
    if (e == 1452) { show_form(c, id, name, desc, price, stock, cat, "Invalid category."); return; }
    if (e)         { show_form(c, id, name, desc, price, stock, cat, "Could not save the product."); return; }

    LOG_INFO("admin uid=%ld %s product id=%ld name=%s price=%s stock=%ld",
             s->uid, id > 0 ? "updated" : "created", id, name, pbuf, st);
    cgi_redirect("/cgi-bin/admin_products.cgi?msg=saved", NULL);
}

static void handle_toggle(MYSQL *c, const Session *s, int active) {
    long long id = cgi_get_int("id", 0);
    MYSQL_BIND b[1];
    db_bind_int(&b[0], &id);
    unsigned e = db_exec(c, active ? "UPDATE products SET is_active=1 WHERE id=?"
                                   : "UPDATE products SET is_active=0 WHERE id=?", b);
    if (e) html_fatal("Could not update product");
    LOG_INFO("admin uid=%ld %s product id=%lld", s->uid, active ? "restored" : "deleted", id);
    cgi_redirect(active ? "/cgi-bin/admin_products.cgi?msg=restored"
                        : "/cgi-bin/admin_products.cgi?msg=deleted", NULL);
}

static void handle_edit(MYSQL *c, long id) {
    char q[256];
    /* id is a strtol()-parsed integer, so formatting it into SQL is injection-safe */
    snprintf(q, sizeof q,
             "SELECT category_id, name, COALESCE(description,''), price, stock "
             "FROM products WHERE id = %ld", id);
    if (mysql_query(c, q)) html_fatal("Query error");
    MYSQL_RES *r = mysql_store_result(c);
    MYSQL_ROW row = r ? mysql_fetch_row(r) : NULL;
    if (!row) { if (r) mysql_free_result(r); show_list(c, "Product not found."); return; }
    show_form(c, id, row[1], row[2], row[3], row[4], atol(row[0]), NULL);
    mysql_free_result(r);
}

int main(void) {
    cgi_init();
    Session s;
    auth_require(&s, "admin");

    MYSQL *c = db_connect();
    if (!c) html_fatal("Database unavailable");

    const char *method = getenv("REQUEST_METHOD");
    const char *action = cgi_get("action");
    int post = method && strcmp(method, "POST") == 0;

    if (post && action && !strcmp(action, "save"))         handle_save(c, &s);
    else if (post && action && !strcmp(action, "delete"))  handle_toggle(c, &s, 0);
    else if (post && action && !strcmp(action, "restore")) handle_toggle(c, &s, 1);
    else if (action && !strcmp(action, "new"))             show_form(c, 0, "", "", "", "0", 0, NULL);
    else if (action && !strcmp(action, "edit"))            handle_edit(c, cgi_get_int("id", 0));
    else {
        const char *m = cgi_get("msg"), *text = NULL;
        if (m && !strcmp(m, "saved"))         text = "Product saved.";
        else if (m && !strcmp(m, "deleted"))  text = "Product removed from the shop.";
        else if (m && !strcmp(m, "restored")) text = "Product restored.";
        show_list(c, text);
    }
    db_close(c);
    return 0;
}
