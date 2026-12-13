#ifndef RND_H
#define RND_H
#include <stddef.h>
int rnd_bytes(void *buf, size_t n);   /* 0 = ok, -1 = failure */
#endif
