#ifndef CARTVIEW_H
#define CARTVIEW_H
#include <mysql/mysql.h>
/* Prints the cart table + total. Returns number of lines (0 = empty, -1 = error).
   *problem is set to 1 if any line is unavailable or exceeds stock. */
int cart_render(MYSQL *c, long uid, int editable, int *problem);
#endif
