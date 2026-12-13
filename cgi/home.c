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
        printf("<div class=\"card\"><h3>Admin dashboard</h3>"
               "<p>Products, orders and reports arrive in Phases 4 to 7.</p>"
               "<p><a href=\"/cgi-bin/admintest.cgi\">Admin-only test page</a></p></div>");
    else
        printf("<div class=\"card\"><h3>Customer area</h3>"
               "<p>Shopping arrives in Phase 4.</p>"
               "<p><a href=\"/cgi-bin/admintest.cgi\">Try the admin page</a> (should be denied)</p></div>");
    html_end();
    return 0;
}
