#ifndef AUTH_H
#define AUTH_H
#include <stddef.h>
#include "session.h"

int  auth_hash_password(const char *pw, char *out, size_t outsz);  /* 0 = ok */
int  auth_verify_password(const char *pw, const char *hash);       /* 1 = match */
void auth_dummy_verify(const char *pw);
void auth_require(Session *s, const char *role);  /* role NULL = any logged-in user */
#endif
