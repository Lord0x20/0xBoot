#ifndef CB_ASSERT_H
#define CB_ASSERT_H

void die(const char *msg) __attribute__((noreturn));

#define assert(x) do { if (!(x)) die("assert: " #x); } while (0)

#endif
