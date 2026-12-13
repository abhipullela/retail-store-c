#ifndef ORDERVIEW_H
#define ORDERVIEW_H
#include <stddef.h>
#include <mysql/mysql.h>

/* uid > 0: order must belong to that user. uid == 0: no restriction (admin).
   Returns 1 found, 0 not found, -1 error. */
int  order_lookup(MYSQL *c, long long oid, long uid, char *status, size_t ssz, int *cod_pending);

/* Prints header, tracker, items, payments. Call after order_lookup() returned 1
   and html_begin() was called. Returns 1 ok, 0 not found, -1 error. */
int  order_render(MYSQL *c, long long oid);
#endif
