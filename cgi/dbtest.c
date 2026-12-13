#include <stdio.h>
#include <mysql/mysql.h>

int main(void) {
    printf("Content-Type: text/plain\r\n\r\n");
    MYSQL *c = mysql_init(NULL);
    if (!mysql_real_connect(c, "localhost", "retail", "retail123", "retail", 0, NULL, 0)) {
        printf("DB connect failed: %s\n", mysql_error(c));
        return 1;
    }
    if (mysql_query(c, "SELECT VERSION()")) {
        printf("Query failed: %s\n", mysql_error(c));
        return 1;
    }
    MYSQL_RES *r = mysql_store_result(c);
    MYSQL_ROW row = mysql_fetch_row(r);
    printf("Connected! MySQL version: %s\n", row[0]);
    mysql_free_result(r);
    mysql_close(c);
    return 0;
}
