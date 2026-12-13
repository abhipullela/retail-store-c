#include <stdio.h>
#include <string.h>
#include "cgi.h"
#include "html.h"
#include "auth.h"

int main(void) {
    cgi_init();
    Session s;
    auth_require(&s, NULL);

    html_begin("Home", NULL);
    printf("<h2>Welcome, ");
    html_escape(s.name);
    printf("!</h2><p>Logged in as <b>");
    html_escape(s.role);
    printf("</b> (user id %ld).</p>", s.uid);

    if (strcmp(s.role, "admin") == 0)
        printf("<div class=\"card\"><h3>Admin dashboard</h3><ul>"
               "<li><a href=\"/cgi-bin/admin_products.cgi\">Manage products</a></li>"
               "<li><a href=\"/cgi-bin/admin_orders.cgi\">Manage orders</a></li>"
               "<li><a href=\"/cgi-bin/products.cgi\">View shop as customer</a></li>"
               "<li><a href=\"/cgi-bin/admin_reports.cgi\">Reports</a></li></ul></div>");
    else
        printf("<div class=\"card\"><h3>Customer area</h3><ul>"
               "<li><a href=\"/cgi-bin/products.cgi\">Browse products</a></li>"
               "<li><a href=\"/cgi-bin/cart.cgi\">My cart</a></li>"
               "<li><a href=\"/cgi-bin/myorders.cgi\">My orders</a></li>"
               "</ul></div>");
    html_end();
    return 0;
}
