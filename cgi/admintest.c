#include <stdio.h>
#include "cgi.h"
#include "html.h"
#include "auth.h"

int main(void) {
    cgi_init();
    Session s;
    auth_require(&s, "admin");              /* customers get a 403 */
    html_begin("Admin test", NULL);
    printf("<h2>Admin-only page</h2><p class=\"ok\">Access granted.</p>");
    html_end();
    return 0;
}
