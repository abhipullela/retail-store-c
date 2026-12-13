#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <mysql/mysql.h>
#include "cgi.h"
#include "db.h"
#include "html.h"
#include "log.h"
#include "auth.h"

/* ---------- CSV export: parent forks a child, child streams rows through a pipe ---------- */

static int is_number(const char *s) {
    char *e;
    if (!*s) return 0;
    strtod(s, &e);
    return *e == '\0';
}

/* Every field is quoted and embedded quotes are doubled. Text starting with = + - @
   gets a leading ' so Excel cannot run it as a formula (CSV injection). */
static void csv_field(FILE *o, const char *s) {
    if (!s) s = "";
    int prefix = !is_number(s) &&
                 (s[0] == '=' || s[0] == '+' || s[0] == '-' || s[0] == '@' ||
                  s[0] == '\t' || s[0] == '\r');
    fputc('"', o);
    if (prefix) fputc('\'', o);
    for (; *s; s++) {
        if (*s == '"') fputc('"', o);
        fputc(*s, o);
    }
    fputc('"', o);
}

/* Runs in the child process only. It opens its OWN database connection: a MySQL
   connection must never be shared between a parent and a forked child. */
static void child_export(int wfd, const char *header, const char *sql, int ncols) {
    FILE *o = fdopen(wfd, "w");
    if (!o) _exit(2);
    MYSQL *c = db_connect();
    if (!c) _exit(3);
    if (mysql_query(c, sql)) {
        LOG_ERROR("export query failed: %s", mysql_error(c));
        _exit(4);
    }
    MYSQL_RES *r = mysql_store_result(c);
    if (!r) _exit(4);

    fputs(header, o);
    fputs("\r\n", o);
    MYSQL_ROW row;
    while ((row = mysql_fetch_row(r))) {
        for (int i = 0; i < ncols; i++) {
            if (i) fputc(',', o);
            csv_field(o, row[i]);
        }
        fputs("\r\n", o);
    }
    mysql_free_result(r);
    db_close(c);
    fclose(o);          /* flushes and closes the write end: the parent sees EOF */
    _exit(0);           /* _exit: do not flush the stdio buffers copied from the parent */
}

static void export_csv(const char *filename, const char *header, const char *sql,
                       int ncols, long uid) {
    int fd[2];
    if (pipe(fd) == -1) html_fatal("Could not create pipe");

    fflush(stdout);                      /* nothing buffered may be duplicated into the child */
    pid_t pid = fork();
    if (pid < 0) html_fatal("Could not fork");
    if (pid == 0) {                      /* ----- child ----- */
        close(fd[0]);
        child_export(fd[1], header, sql, ncols);
    }
    /* ----- parent ----- */
    close(fd[1]);                        /* keep only the read end, or we would never see EOF */
    printf("Content-Type: text/csv; charset=utf-8\r\n"
           "Content-Disposition: attachment; filename=\"%s\"\r\n\r\n", filename);
    fflush(stdout);

    char buf[4096];
    for (;;) {
        ssize_t n = read(fd[0], buf, sizeof buf);
        if (n == 0) break;               /* EOF: the child closed its end */
        if (n < 0) { if (errno == EINTR) continue; break; }
        fwrite(buf, 1, (size_t)n, stdout);
    }
    close(fd[0]);

    int status = 0;
    waitpid(pid, &status, 0);            /* reap the child: no zombie process */
    if (WIFEXITED(status) && WEXITSTATUS(status) == 0)
        LOG_INFO("admin uid=%ld exported %s (child pid=%d)", uid, filename, (int)pid);
    else
        LOG_ERROR("export %s failed (child pid=%d status=%d)", filename, (int)pid, status);
}

/* ---------- HTML report ---------- */

/* Prints one query as a table. Bit i of 'money' set => column i is prefixed "Rs. ". */
static void print_table(MYSQL *c, const char *title, const char *sql, const char *heads[],
                        int ncols, unsigned money, const char *empty) {
    printf("<h3>%s</h3>", title);
    if (mysql_query(c, sql)) {
        LOG_ERROR("report '%s': %s", title, mysql_error(c));
        printf("<p class=\"error\">Could not load this report.</p>");
        return;
    }
    MYSQL_RES *r = mysql_store_result(c);
    if (!r) { printf("<p class=\"error\">Could not load this report.</p>"); return; }
    if (mysql_num_rows(r) == 0) {
        printf("<p>%s</p>", empty);
        mysql_free_result(r);
        return;
    }
    printf("<table><tr>");
    for (int i = 0; i < ncols; i++) printf("<th>%s</th>", heads[i]);
    printf("</tr>");
    MYSQL_ROW row;
    while ((row = mysql_fetch_row(r))) {
        printf("<tr>");
        for (int i = 0; i < ncols; i++) {
            printf("<td>");
            if ((money >> i) & 1u) printf("Rs. ");
            html_escape(row[i]);
            printf("</td>");
        }
        printf("</tr>");
    }
    printf("</table>");
    mysql_free_result(r);
}

static void show_summary(MYSQL *c, int th) {
    char q[900];
    snprintf(q, sizeof q,
        "SELECT "
        "(SELECT COUNT(*) FROM orders WHERE status <> 'CANCELLED'), "
        "(SELECT COUNT(*) FROM orders WHERE status = 'CANCELLED'), "
        "(SELECT COALESCE(SUM(p.amount),0) FROM payments p JOIN orders o ON o.id = p.order_id "
        "   WHERE p.status = 'SUCCESS' AND o.status <> 'CANCELLED'), "
        "(SELECT COALESCE(SUM(oi.qty),0) FROM order_items oi JOIN orders o ON o.id = oi.order_id "
        "   WHERE o.status <> 'CANCELLED'), "
        "(SELECT COUNT(*) FROM users WHERE role = 'customer'), "
        "(SELECT COUNT(*) FROM products WHERE is_active = 1 AND stock < %d)", th);
    if (mysql_query(c, q)) html_fatal("Query error");
    MYSQL_RES *r = mysql_store_result(c);
    MYSQL_ROW row = r ? mysql_fetch_row(r) : NULL;
    if (!row) html_fatal("Query error");

    printf("<h3>Summary</h3><table class=\"summary\">"
           "<tr><td>Orders (not cancelled)</td><td>%s</td></tr>"
           "<tr><td>Cancelled orders</td><td>%s</td></tr>"
           "<tr><td>Revenue</td><td>Rs. %s</td></tr>"
           "<tr><td>Units sold</td><td>%s</td></tr>"
           "<tr><td>Customers</td><td>%s</td></tr>"
           "<tr><td>Low-stock products (below %d)</td><td>%s</td></tr></table>",
           row[0], row[1], row[2], row[3], row[4], th, row[5]);
    mysql_free_result(r);
}

int main(void) {
    cgi_init();
    Session s;
    auth_require(&s, "admin");

    /* Export branch runs BEFORE any DB connection exists in this process,
       so the child never inherits a live MySQL connection. */
    const char *ex = cgi_get("export");
    if (ex && !strcmp(ex, "sales")) {
        export_csv("sales.csv",
            "Order,Date,Customer,Email,Product,Qty,Unit price,Subtotal,Order status",
            "SELECT o.id, o.created_at, u.name, u.email, p.name, oi.qty, oi.unit_price, "
            "ROUND(oi.qty*oi.unit_price,2), o.status FROM order_items oi "
            "JOIN orders o ON o.id = oi.order_id JOIN users u ON u.id = o.user_id "
            "JOIN products p ON p.id = oi.product_id ORDER BY o.id, oi.id",
            9, s.uid);
        return 0;
    }
    if (ex && !strcmp(ex, "inventory")) {
        export_csv("inventory.csv", "ID,Product,Category,Price,Stock,Status",
            "SELECT p.id, p.name, c.name, p.price, p.stock, "
            "IF(p.is_active=1,'Active','Deleted') FROM products p "
            "JOIN categories c ON c.id = p.category_id ORDER BY p.id",
            6, s.uid);
        return 0;
    }

    MYSQL *c = db_connect();
    if (!c) html_fatal("Database unavailable");

    long th = cgi_get_int("t", 10);
    if (th < 1 || th > 1000) th = 10;

    html_begin("Reports", NULL);
    printf("<h2>Reports</h2>"
           "<p><a class=\"btn\" href=\"/cgi-bin/admin_reports.cgi?export=sales\">Download sales CSV</a> "
           "<a class=\"btn\" href=\"/cgi-bin/admin_reports.cgi?export=inventory\">Download inventory CSV</a></p>");
    show_summary(c, (int)th);

    {
        const char *h[] = { "Status", "Orders", "Order value" };
        print_table(c, "Orders by status",
            "SELECT status, COUNT(*), COALESCE(SUM(total),0) FROM orders GROUP BY status "
            "ORDER BY FIELD(status,'PLACED','PAID','PACKED','SHIPPED','DELIVERED','CANCELLED')",
            h, 3, 1u << 2, "No orders yet.");
    }
    {
        const char *h[] = { "Date", "Payments", "Revenue" };
        print_table(c, "Revenue by day (last 14 days with sales)",
            "SELECT DATE(p.created_at), COUNT(*), SUM(p.amount) FROM payments p "
            "JOIN orders o ON o.id = p.order_id WHERE p.status = 'SUCCESS' AND o.status <> 'CANCELLED' "
            "GROUP BY DATE(p.created_at) ORDER BY 1 DESC LIMIT 14",
            h, 3, 1u << 2, "No revenue yet.");
        const char *h2[] = { "Month", "Payments", "Revenue" };
        print_table(c, "Revenue by month",
            "SELECT DATE_FORMAT(p.created_at, '%Y-%m'), COUNT(*), SUM(p.amount) FROM payments p "
            "JOIN orders o ON o.id = p.order_id WHERE p.status = 'SUCCESS' AND o.status <> 'CANCELLED' "
            "GROUP BY 1 ORDER BY 1 DESC LIMIT 12",
            h2, 3, 1u << 2, "No revenue yet.");
    }
    {
        const char *h[] = { "Product", "Units sold", "Sales value" };
        print_table(c, "Top 5 products",
            "SELECT p.name, SUM(oi.qty), SUM(oi.qty*oi.unit_price) FROM order_items oi "
            "JOIN orders o ON o.id = oi.order_id JOIN products p ON p.id = oi.product_id "
            "WHERE o.status <> 'CANCELLED' GROUP BY p.id, p.name ORDER BY 2 DESC, 3 DESC LIMIT 5",
            h, 3, 1u << 2, "Nothing sold yet.");
    }
    {
        char q[400];
        snprintf(q, sizeof q,
            "SELECT p.id, p.name, c.name, p.stock FROM products p "
            "JOIN categories c ON c.id = p.category_id "
            "WHERE p.is_active = 1 AND p.stock < %ld ORDER BY p.stock, p.name", th);
        const char *h[] = { "ID", "Product", "Category", "Stock" };
        printf("<form method=\"get\" action=\"/cgi-bin/admin_reports.cgi\" class=\"toolbar\">"
               "Low-stock threshold: <input name=\"t\" type=\"number\" min=\"1\" max=\"1000\" "
               "value=\"%ld\" class=\"qty\"> <button>Apply</button></form>", th);
        print_table(c, "Low-stock products", q, h, 4, 0, "No products below the threshold.");
    }
    {
        const char *h[] = { "Category", "Products", "Units in stock", "Stock value" };
        print_table(c, "Inventory by category (active products)",
            "SELECT c.name, COUNT(p.id), COALESCE(SUM(p.stock),0), "
            "COALESCE(ROUND(SUM(p.stock*p.price),2),0) FROM categories c "
            "LEFT JOIN products p ON p.category_id = c.id AND p.is_active = 1 "
            "GROUP BY c.id, c.name ORDER BY c.name",
            h, 4, 1u << 3, "No categories.");
    }
    db_close(c);
    html_end();
    return 0;
}
