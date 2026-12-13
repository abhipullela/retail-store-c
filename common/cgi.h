#ifndef CGI_H
#define CGI_H
#include <stddef.h>

void        cgi_init(void);                          /* parse GET + POST */
const char *cgi_get(const char *key);                /* NULL if missing */
long        cgi_get_int(const char *key, long def);  /* strict integer parse */
int         cgi_cookie(const char *name, char *out, size_t outsz);
void        cgi_redirect(const char *url, const char *extra_headers);
#endif
