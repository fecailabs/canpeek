#define _POSIX_C_SOURCE 200809L

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "cmdline.h"
#include "live.h"
#include "logio.h"

#define CANPEEKVERSION "0.1.0"
#define LOGCAPACITY 4096u

static struct LogEntry logbuffer[LOGCAPACITY];
static struct LogEntry diffbuffer[LOGCAPACITY];

static int openLive(const char *iface) {
    int fd = liveOpen(iface);

    if (fd < 0) {
        fprintf(stderr, "canpeek: cannot open CAN interface '%s': %s\n",
                iface, strerror(errno));
        exit(3);
    }
    return fd;
}

static int loadLogInto(const char *path, unsigned filter, unsigned mask,
                       struct LogEntry *buf, unsigned *count) {
    int rc = readLogFiltered(path, filter, mask, buf, LOGCAPACITY, count);

    if (rc == 0) {
        return 0;
    }
    if (rc == -1) {
        fprintf(stderr, "canpeek: cannot read log file '%s'\n", path);
    } else {
        fprintf(stderr, "canpeek: bad log line %d in '%s'\n", -rc, path);
    }
    return -1;
}

static int cmdSend(const struct CliOpts *o) {
    struct CanFrame frame;
    int fd;

    if (frameFromSpec(o->spec, &frame) != PARSEOK) {
        fprintf(stderr, "canpeek: bad frame spec '%s'\n", o->spec);
        return 1;
    }
    fd = openLive(o->iface);
    if (liveSend(fd, &frame) != 0) {
        fprintf(stderr, "canpeek: send failed on '%s': %s\n", o->iface, strerror(errno));
        liveClose(fd);
        return 1;
    }
    liveClose(fd);
    return 0;
}

static int cmdSniff(const struct CliOpts *o) {
    struct SniffOpts so;
    int fd;
    long n;

    memset(&so, 0, sizeof so);
    so.filter = o->filter;
    so.mask = o->mask;
    so.count = o->count;
    so.format = o->json ? SNIFFJSON : SNIFFTEXT;
    so.quiet = o->quiet;
    so.iface = o->iface;
    so.out = NULL;
    fd = openLive(o->iface);
    liveInstallHandlers();
    n = liveSniff(fd, &so);
    liveClose(fd);
    if (n < 0) {
        fprintf(stderr, "canpeek: read error on '%s': %s\n", o->iface, strerror(errno));
        return 1;
    }
    return 0;
}

static int cmdLog(const struct CliOpts *o) {
    struct SniffOpts so;
    FILE *out;
    int fd;
    long n;

    out = fopen(o->outfile, "w");
    if (out == NULL) {
        fprintf(stderr, "canpeek: cannot open '%s' for writing\n", o->outfile);
        return 1;
    }
    memset(&so, 0, sizeof so);
    so.filter = o->filter;
    so.mask = o->mask;
    so.count = o->count;
    so.format = SNIFFLOG;
    so.quiet = o->quiet;
    so.iface = o->iface;
    so.out = out;
    fd = openLive(o->iface);
    liveInstallHandlers();
    n = liveSniff(fd, &so);
    liveClose(fd);
    fclose(out);
    if (n < 0) {
        fprintf(stderr, "canpeek: read error on '%s': %s\n", o->iface, strerror(errno));
        return 1;
    }
    if (!o->quiet) {
        printf("logged %ld frames to %s\n", n, o->outfile);
    }
    return 0;
}

static void sleepSeconds(double seconds) {
    struct timespec ts;

    while (seconds > 0.0 && !liveInterrupted()) {
        double step = seconds > 0.2 ? 0.2 : seconds;
        ts.tv_sec = (time_t)step;
        ts.tv_nsec = (long)((step - (double)ts.tv_sec) * 1e9);
        nanosleep(&ts, NULL);
        seconds -= step;
    }
}

static int cmdReplay(const struct CliOpts *o) {
    unsigned count = 0u;
    unsigned i = 0u;
    int fd;

    if (loadLogInto(o->infile, 0u, 0u, logbuffer, &count) != 0) {
        return 1;
    }
    fd = openLive(o->iface);
    liveInstallHandlers();
    for (i = 0; i < count; i++) {
        if (i > 0u) {
            double delta = (logbuffer[i].stamp - logbuffer[i - 1u].stamp) / o->speed;
            if (delta < 0.0) {
                delta = 0.0;
            }
            sleepSeconds(delta);
        }
        if (liveInterrupted()) {
            break;
        }
        if (liveSend(fd, &logbuffer[i].frame) != 0) {
            fprintf(stderr, "canpeek: send failed on '%s': %s\n", o->iface, strerror(errno));
            liveClose(fd);
            return 1;
        }
    }
    liveClose(fd);
    if (!o->quiet) {
        printf("replayed %u frames\n", i);
    }
    return 0;
}

static int cmdParse(const struct CliOpts *o) {
    struct CanFrame frame;
    char text[FRAMETEXTMAX];

    if (frameFromSpec(o->spec, &frame) != PARSEOK) {
        fprintf(stderr, "canpeek: bad frame spec '%s'\n", o->spec);
        return 1;
    }
    if (o->json) {
        printFrameJson(&frame, stdout);
        return 0;
    }
    if (formatFrame(&frame, text) != 0) {
        fprintf(stderr, "canpeek: cannot format frame\n");
        return 1;
    }
    printf("%s\n", text);
    return 0;
}

static int cmdDecode(const struct CliOpts *o) {
    unsigned count = 0u;
    unsigned i;

    if (loadLogInto(o->infile, (unsigned)o->filter, (unsigned)o->mask, logbuffer, &count) != 0) {
        return 1;
    }
    if (o->json) {
        for (i = 0; i < count; i++) {
            printFrameJson(&logbuffer[i].frame, stdout);
        }
        return 0;
    }
    writeTable(stdout, logbuffer, count);
    return 0;
}

static int cmdDiff(const struct CliOpts *o) {
    unsigned counta = 0u;
    unsigned countb = 0u;
    struct LogDiff diff;
    unsigned i;

    if (loadLogInto(o->filea, 0u, 0u, logbuffer, &counta) != 0) {
        return 1;
    }
    if (loadLogInto(o->fileb, 0u, 0u, diffbuffer, &countb) != 0) {
        return 1;
    }
    if (diffLogs(logbuffer, counta, diffbuffer, countb, &diff) != 0) {
        fprintf(stderr, "canpeek: difference set too large\n");
        return 1;
    }
    for (i = 0; i < diff.addedCount; i++) {
        printf("+ %s\n", diff.added[i]);
    }
    for (i = 0; i < diff.removedCount; i++) {
        printf("- %s\n", diff.removed[i]);
    }
    return 0;
}

int main(int argc, char **argv) {
    struct CliOpts opts;

    if (parseArgs(argc, argv, &opts) != 0) {
        printUsage(stderr);
        return 2;
    }
    switch (opts.mode) {
    case CLIMODEHELP:
        printUsage(stdout);
        return 0;
    case CLIMODEVERSION:
        printf("canpeek %s\n", CANPEEKVERSION);
        return 0;
    case CLIMODESEND:
        return cmdSend(&opts);
    case CLIMODESNIFF:
        return cmdSniff(&opts);
    case CLIMODELOG:
        return cmdLog(&opts);
    case CLIMODEREPLAY:
        return cmdReplay(&opts);
    case CLIMODEPARSE:
        return cmdParse(&opts);
    case CLIMODEDECODE:
        return cmdDecode(&opts);
    case CLIMODEDIFF:
        return cmdDiff(&opts);
    default:
        printUsage(stderr);
        return 2;
    }
}
