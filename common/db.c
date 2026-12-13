#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include "config.h"
#include "db.h"
#include "log.h"

static struct { char host[128], user[64], pass[128], name[64]; } cfg;

static int load_config(void) {
    FILE *f = fopen(CONF_PATH, "r");
    if (!f) { LOG_ERROR("cannot open %s: %s", CONF_PATH, strerror(errno)); return -1; }

    char *line = NULL;
    size_t cap = 0;
    while (getline(&line, &cap, f) != -1) {
        line[strcspn(line, "\r\n")] = '\0';
        if (line[0] == '#' || line[0] == '\0') continue;
        char *eq = strchr(line, '=');
        if (!eq) continue;
        *eq = '\0';
        const char *k = line, *v = eq + 1;
        if      (!strcmp(k, "db_host")) snprintf(cfg.host, sizeof cfg.host, "%s", v);
        else if (!strcmp(k, "db_user")) snprintf(cfg.user, sizeof cfg.user, "%s", v);
        else if (!strcmp(k, "db_pass")) snprintf(cfg.pass, sizeof cfg.pass, "%s", v);
        else if (!strcmp(k, "db_name")) snprintf(cfg.name, sizeof cfg.name, "%s", v);
    }
    free(line);
    fclose(f);
    return 0;
}

MYSQL *db_connect(void) {
    if (load_config() != 0) return NULL;
    MYSQL *c = mysql_init(NULL);
    if (!c) return NULL;
    if (!mysql_real_connect(c, cfg.host, cfg.user, cfg.pass, cfg.name, 0, NULL, 0)) {
        LOG_ERROR("db connect failed: %s", mysql_error(c));
        mysql_close(c);
        return NULL;
    }
    mysql_set_character_set(c, "utf8mb4");
    return c;
}

void db_close(MYSQL *c) { if (c) mysql_close(c); }

unsigned db_exec(MYSQL *c, const char *sql, MYSQL_BIND *binds) {
    MYSQL_STMT *st = mysql_stmt_init(c);
    if (!st) return 1;
    unsigned e = 0;
    if (mysql_stmt_prepare(st, sql, strlen(sql))) {
        e = mysql_stmt_errno(st);
        LOG_ERROR("prepare failed: %s", mysql_stmt_error(st));
    } else if (binds && mysql_stmt_bind_param(st, binds)) {
        e = mysql_stmt_errno(st);
        LOG_ERROR("bind failed: %s", mysql_stmt_error(st));
    } else if (mysql_stmt_execute(st)) {
        e = mysql_stmt_errno(st);
        if (e != 1062 && e != 1452)          /* duplicate / bad foreign key: expected */
            LOG_ERROR("execute failed: %s", mysql_stmt_error(st));
    }
    mysql_stmt_close(st);
    return e;
}
