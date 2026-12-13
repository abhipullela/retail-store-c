#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <mysql/mysql.h>
#include "cgi.h"
#include "db.h"
#include "html.h"
#include "log.h"
#include "auth.h"
#include "session.h"

static void show_form(void) {
    html_begin("Login", NULL);
    printf("<div class=\"card\"><h2>Login</h2>");
    if (cgi_get("err"))        printf("<p class=\"error\">Invalid email or password.</p>");
    if (cgi_get("registered")) printf("<p class=\"ok\">Account created. Please log in.</p>");
    if (cgi_get("out"))        printf("<p class=\"ok\">You have been logged out.</p>");
    printf("<form method=\"post\" action=\"/cgi-bin/login.cgi\">"
           "<label>Email<input type=\"email\" name=\"email\" required></label>"
           "<label>Password<input type=\"password\" name=\"password\" required></label>"
           "<button>Login</button></form>"
           "<p>New here? <a href=\"/cgi-bin/register.cgi\">Create an account</a></p></div>");
    html_end();
}

int main(void) {
    cgi_init();
    const char *method = getenv("REQUEST_METHOD");

    if (!method || strcmp(method, "POST") != 0) {
        Session s;
        if (session_load(&s)) { cgi_redirect("/cgi-bin/home.cgi", NULL); return 0; }
        show_form();
        return 0;
    }

    const char *email = cgi_get("email"), *pw = cgi_get("password");
    if (!email || !pw || !*email || !*pw) {
        cgi_redirect("/cgi-bin/login.cgi?err=1", NULL);
        return 0;
    }

    MYSQL *c = db_connect();
    if (!c) html_fatal("Database unavailable");

    const char *sql = "SELECT id, name, password_hash, role FROM users WHERE email = ?";
    MYSQL_STMT *st = mysql_stmt_init(c);
    if (!st || mysql_stmt_prepare(st, sql, strlen(sql))) {
        LOG_ERROR("login prepare: %s", mysql_error(c));
        html_fatal("Query error");
    }
    MYSQL_BIND in[1];
    db_bind_str(&in[0], email);
    mysql_stmt_bind_param(st, in);
    if (mysql_stmt_execute(st)) {
        LOG_ERROR("login execute: %s", mysql_stmt_error(st));
        html_fatal("Query error");
    }

    long long uid = 0;
    char name[101] = {0}, hash[256] = {0}, role[16] = {0};
    MYSQL_BIND out[4];
    memset(out, 0, sizeof out);
    out[0].buffer_type = MYSQL_TYPE_LONGLONG; out[0].buffer = &uid;
    out[1].buffer_type = MYSQL_TYPE_STRING;   out[1].buffer = name; out[1].buffer_length = sizeof name - 1;
    out[2].buffer_type = MYSQL_TYPE_STRING;   out[2].buffer = hash; out[2].buffer_length = sizeof hash - 1;
    out[3].buffer_type = MYSQL_TYPE_STRING;   out[3].buffer = role; out[3].buffer_length = sizeof role - 1;
    mysql_stmt_bind_result(st, out);

    int rc = mysql_stmt_fetch(st);
    int found = (rc == 0 || rc == MYSQL_DATA_TRUNCATED);
    mysql_stmt_close(st);
    db_close(c);

    int ok = 0;
    if (found) ok = auth_verify_password(pw, hash);
    else       auth_dummy_verify(pw);

    if (!ok) {
        LOG_WARN("login failed email=%s", email);
        cgi_redirect("/cgi-bin/login.cgi?err=1", NULL);   /* same message either way */
        return 0;
    }

    /* a brand-new token on every login (prevents session fixation) */
    Session ns;
    memset(&ns, 0, sizeof ns);
    ns.uid = (long)uid;
    snprintf(ns.role, sizeof ns.role, "%s", role);
    snprintf(ns.name, sizeof ns.name, "%s", name);
    char tok[65];
    if (session_create(&ns, tok) != 0) html_fatal("Could not create session");

    char hdr[256];
    session_cookie_header(tok, hdr, sizeof hdr);
    LOG_INFO("login ok uid=%lld role=%s", uid, role);
    cgi_redirect("/cgi-bin/home.cgi", hdr);
    return 0;
}
