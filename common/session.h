#ifndef SESSION_H
#define SESSION_H
#include <stddef.h>

#define SESSION_TTL 3600            /* idle timeout in seconds */
#define COOKIE_NAME "retail_sid"

typedef struct {
    long uid;
    char role[16];
    char name[101];
    char token[65];
} Session;

int  session_create(const Session *s, char token_out[65]);
int  session_load(Session *out);    /* 1 = valid session, 0 = none */
void session_destroy(void);
void session_cookie_header(const char *token, char *out, size_t outsz);
void session_clear_cookie_header(char *out, size_t outsz);
#endif
