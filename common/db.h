#ifndef DB_H
#define DB_H
#include <string.h>
#include <mysql/mysql.h>

MYSQL *db_connect(void);     /* NULL on failure (already logged) */
void   db_close(MYSQL *c);
unsigned db_exec(MYSQL *c, const char *sql, MYSQL_BIND *binds);  /* 0 = ok, else MySQL errno */

/* Bind helpers for prepared statements: fewer lines, fewer mistakes */
static inline void db_bind_str(MYSQL_BIND *b, const char *s) {
    memset(b, 0, sizeof *b);
    b->buffer_type   = MYSQL_TYPE_STRING;
    b->buffer        = (void *)s;
    b->buffer_length = (unsigned long)strlen(s);
}

static inline void db_bind_int(MYSQL_BIND *b, long long *v) {
    memset(b, 0, sizeof *b);
    b->buffer_type = MYSQL_TYPE_LONGLONG;
    b->buffer      = v;
}

#endif
