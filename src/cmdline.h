#ifndef CMDLINEHEADER
#define CMDLINEHEADER

#include <stdio.h>

#include "cancode.h"

enum CliMode {
    CLIMODENONE,
    CLIMODEHELP,
    CLIMODEVERSION,
    CLIMODESEND,
    CLIMODESNIFF,
    CLIMODELOG,
    CLIMODEREPLAY,
    CLIMODEPARSE,
    CLIMODEDECODE,
    CLIMODEDIFF
};

struct CliOpts {
    enum CliMode mode;
    const char *iface;
    const char *infile;
    const char *outfile;
    const char *filea;
    const char *fileb;
    const char *spec;
    unsigned long filter;
    unsigned long mask;
    long count;
    double speed;
    int json;
    int quiet;
};

int parseArgs(int argc, char **argv, struct CliOpts *out);
int frameFromSpec(const char *text, struct CanFrame *out);
void printUsage(FILE *stream);

#endif
