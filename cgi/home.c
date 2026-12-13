#include <stdio.h>
#include <string.h>
#include "cgi.h"
#include "html.h"
#include "auth.h"

int main(void) {
    cgi_init();
    Session s;
    auth_require(&s, NULL);                 /* any logged-in user */

    html_begin("Home", NULL);
    printf("<h2>Welcome, ");
    html_escape(s.name);
    printf("!</h2><p>Logged in as <b>");
    html_escape(s.role);
    printf("</b> (user id %ld).</p>", s.uid);

    if (strcmp(s.role, "admin") == 0)
        printf("<div class=\"card\"><h3>Admin dashboard</h3><ul>"
               "<li><a href=\"/cgi-bin/admin_products.cgi\">Manage products</a></li>"
               "<li><a href=\"/cgi-bin/products.cgi\">View shop as customer</a></li>"
               "</ul><p>Orders and reports arrive in Phases 5 to 7.</p></div>");
    else
        printf("<div class=\"card\"><h3>Customer area</h3><ul>"
               "<li><a href=\"/cgi-bin/products.cgi\">Browse products</a></li>"
               "</ul><p>Cart and checkout arrive in Phase 5.</p></div>");
    html_end();
    return 0;
}
