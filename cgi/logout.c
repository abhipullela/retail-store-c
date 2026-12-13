#include <stdio.h>
#include "cgi.h"
#include "log.h"
#include "session.h"

int main(void) {
    Session s;
    if (session_load(&s)) LOG_INFO("logout uid=%ld", s.uid);
    session_destroy();                      /* delete the session file on the server */
    char hdr[160];
    session_clear_cookie_header(hdr, sizeof hdr);   /* and expire the cookie in the browser */
    cgi_redirect("/cgi-bin/login.cgi?out=1", hdr);
    return 0;
}
