#ifndef SUITESHEADER
#define SUITESHEADER

#include <stdio.h>

extern int suiteChecks;
extern int suiteFails;

#define CHECKMSG(cond, label) \
    do { \
        suiteChecks++; \
        if (cond) { \
            printf("pass: %s\n", (label)); \
        } else { \
            suiteFails++; \
            printf("FAIL: %s (line %d)\n", (label), __LINE__); \
        } \
    } while (0)

#define CHECK(cond) CHECKMSG((cond), #cond)

int codecSuite(void);
int logSuite(void);
int cliSuite(void);

#endif
