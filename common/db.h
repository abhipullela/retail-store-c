#ifndef DB_H
#define DB_H
#include <mysql/mysql.h>
MYSQL *db_connect(void);     /* NULL on failure (already logged) */
void   db_close(MYSQL *c);
#endif
