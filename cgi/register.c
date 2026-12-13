#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <mysql/mysql.h>
#include "cgi.h"
#include "db.h"
#include "html.h"
#include "log.h"
#include "auth.h"

static void show_form(const char *err) {
    html_begin("Register", NULL);
    printf("<div class=\"card\"><h2>Create account</h2>");
    if (err) { printf("<p class=\"error\">"); html_escape(err); printf("</p>"); }
    printf("<form method=\"post\" action=\"/cgi-bin/register.cgi\">"
           "<label>Name<input name=\"name\" maxlength=\"100\" required></label>"
           "<label>Email<input type=\"email\" name=\"email\" maxlength=\"150\" required></label>"
           "<label>Password (min 8 chars)<input type=\"password\" name=\"password\" required></label>"
           "<label>Confirm password<input type=\"password\" name=\"password2\" required></label>"
           "<label>Phone<input name=\"phone\" maxlength=\"20\"></label>"
           "<label>Address<input name=\"address\" maxlength=\"255\"></label>"
           "<button>Register</button></form>"
           "<p>Already registered? <a href=\"/cgi-bin/login.cgi\">Log in</a></p></div>");
    html_end();
}

static int has_ctrl(const char *s) {
    for (; *s; s++) if ((unsigned char)*s < 32 || *s == 127) return 1;
    return 0;
}

static int valid_email(const char *e) {
    size_t n = strlen(e);
    if (n < 5 || n > 150 || has_ctrl(e) || strchr(e, ' ')) return 0;
    const char *at = strchr(e, '@');
    if (!at || at == e || strchr(at + 1, '@')) return 0;
    const char *dot = strchr(at + 1, '.');
    return dot && dot[1] != '\0' && dot > at + 1;
}

int main(void) {
    cgi_init();
    const char *method = getenv("REQUEST_METHOD");
    if (!method || strcmp(method, "POST") != 0) { show_form(NULL); return 0; }

    const char *name  = cgi_get("name"),     *email = cgi_get("email");
    const char *pw    = cgi_get("password"), *pw2   = cgi_get("password2");
    const char *phone = cgi_get("phone"),    *addr  = cgi_get("address");
    if (!name || !email || !pw || !pw2) { show_form("Please fill in all required fields."); return 0; }
    if (!phone) phone = "";
    if (!addr)  addr  = "";

    if (!*name || strlen(name) > 100 || has_ctrl(name)) { show_form("Invalid name."); return 0; }
    if (!valid_email(email))                            { show_form("Invalid email address."); return 0; }
    if (strlen(pw) < 8 || strlen(pw) > 128)             { show_form("Password must be 8 to 128 characters."); return 0; }
    if (strcmp(pw, pw2) != 0)                           { show_form("Passwords do not match."); return 0; }
    if (strlen(phone) > 20 || has_ctrl(phone))          { show_form("Invalid phone number."); return 0; }
    if (strlen(addr) > 255 || has_ctrl(addr))           { show_form("Invalid address."); return 0; }

    char hash[256];
    if (auth_hash_password(pw, hash, sizeof hash) != 0) html_fatal("Could not hash password");

    MYSQL *c = db_connect();
    if (!c) html_fatal("Database unavailable");

    /* the role is hard-coded: a user can never choose to become an admin */
    const char *sql = "INSERT INTO users (name,email,password_hash,role,phone,address) "
                      "VALUES (?,?,?,'customer',?,?)";
    MYSQL_STMT *st = mysql_stmt_init(c);
    if (!st || mysql_stmt_prepare(st, sql, strlen(sql))) {
        LOG_ERROR("register prepare: %s", mysql_error(c));
        html_fatal("Query error");
    }
    MYSQL_BIND b[5];
    db_bind_str(&b[0], name);
    db_bind_str(&b[1], email);
    db_bind_str(&b[2], hash);
    db_bind_str(&b[3], phone);
    db_bind_str(&b[4], addr);
    mysql_stmt_bind_param(st, b);

    if (mysql_stmt_execute(st)) {
        unsigned err = mysql_stmt_errno(st);
        if (err != 1062) LOG_ERROR("register execute: %s", mysql_stmt_error(st));
        mysql_stmt_close(st);
        db_close(c);
        if (err == 1062) { show_form("That email is already registered."); return 0; }
        html_fatal("Could not create account");
    }
    mysql_stmt_close(st);
    db_close(c);

    LOG_INFO("registered new customer email=%s", email);
    cgi_redirect("/cgi-bin/login.cgi?registered=1", NULL);
    return 0;
}
