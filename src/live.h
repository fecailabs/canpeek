#ifndef LIVEHEADER
#define LIVEHEADER

#include <stdio.h>

#include "cancode.h"

enum SniffFormat {
    SNIFFTEXT,
    SNIFFJSON,
    SNIFFLOG
};

struct SniffOpts {
    unsigned long filter;
    unsigned long mask;
    long count;
    int format;
    int quiet;
    const char *iface;
    FILE *out;
};

int liveOpen(const char *iface);
int liveSend(int fd, const struct CanFrame *frame);
long liveSniff(int fd, const struct SniffOpts *opts);
void liveClose(int fd);
void liveInstallHandlers(void);
int liveInterrupted(void);

#endif
