#define _POSIX_C_SOURCE 200809L

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "suites.h"
#include "../src/logio.h"
#include "../src/cmdline.h"

static struct LogEntry mkEntry(double stamp, const char *iface, const char *spec) {
    struct LogEntry e;

    memset(&e, 0, sizeof e);
    e.stamp = stamp;
    snprintf(e.iface, sizeof e.iface, "%s", iface);
    if (parseFrame(spec, strlen(spec), &e.frame) != PARSEOK) {
        fprintf(stderr, "bad fixture spec: %s\n", spec);
        exit(2);
    }
    return e;
}

static double stampGap(double a, double b) {
    double d = a - b;
    return d < 0.0 ? -d : d;
}

static int entryRoundTrips(const struct LogEntry *e, double stamp, const char *iface,
                           const char *spec) {
    struct CanFrame want;
    char text[FRAMETEXTMAX];

    if (parseFrame(spec, strlen(spec), &want) != PARSEOK) {
        return 0;
    }
    if (formatFrame(&e->frame, text) != 0) {
        return 0;
    }
    return stampGap(e->stamp, stamp) < 1e-6
        && strcmp(e->iface, iface) == 0
        && strcmp(text, spec) == 0
        && frameEqual(&e->frame, &want);
}

static int makeTemp(char *path, size_t cap) {
    int fd;

    snprintf(path, cap, "/tmp/canpeekXXXXXX");
    fd = mkstemp(path);
    return fd;
}

static void testWriteRead(void) {
    char path[64];
    int fd = makeTemp(path, sizeof path);
    struct LogEntry entries[3];
    struct LogEntry back[3];
    unsigned count = 0u;

    CHECK(fd >= 0);
    if (fd < 0) {
        return;
    }
    close(fd);
    entries[0] = mkEntry(1700000000.123456, "vcan0", "123#DEADBEEF");
    entries[1] = mkEntry(1700000000.223456, "vcan1", "1A2B3C4D#0102");
    entries[2] = mkEntry(1700000000.323456, "vcan0", "456#R");
    CHECKMSG(writeLog(path, entries, 3u) == 0, "writeLog stores three frames");
    CHECKMSG(readLog(path, back, 3u, &count) == 0 && count == 3u,
             "readLog restores three frames");
    if (count == 3u) {
        CHECKMSG(entryRoundTrips(&back[0], 1700000000.123456, "vcan0", "123#DEADBEEF"),
                 "entry 0 ids data stamp iface roundtrip");
        CHECKMSG(entryRoundTrips(&back[1], 1700000000.223456, "vcan1", "1A2B3C4D#0102"),
                 "entry 1 ids data stamp iface roundtrip");
        CHECKMSG(entryRoundTrips(&back[2], 1700000000.323456, "vcan0", "456#R"),
                 "entry 2 remote request roundtrip");
    }
    {
        FILE *mem = NULL;
        char *buf = NULL;
        size_t len = 0u;

        mem = open_memstream(&buf, &len);
        if (mem == NULL) {
            CHECKMSG(0, "open_memstream available");
        } else {
            writeLogLine(mem, &entries[0]);
            fclose(mem);
            CHECKMSG(strcmp(buf, "(1700000000.123456) vcan0 123#DEADBEEF\n") == 0,
                     "log line matches candump style exactly");
            free(buf);
        }
    }
    unlink(path);
}

static void testFilter(void) {
    char path[64];
    int fd = makeTemp(path, sizeof path);
    struct LogEntry entries[5];
    struct LogEntry back[8];
    unsigned count = 0u;

    CHECK(fd >= 0);
    if (fd < 0) {
        return;
    }
    close(fd);
    entries[0] = mkEntry(1700000000.000001, "vcan0", "100#01");
    entries[1] = mkEntry(1700000000.000002, "vcan0", "123#DEADBEEF");
    entries[2] = mkEntry(1700000000.000003, "vcan0", "124#FF");
    entries[3] = mkEntry(1700000000.000004, "vcan0", "123#CAFEBABE");
    entries[4] = mkEntry(1700000000.000005, "vcan0", "200#AA");
    writeLog(path, entries, 5u);
    CHECKMSG(readLog(path, back, 8u, &count) == 0 && count == 5u,
             "unfiltered read keeps five entries");
    CHECKMSG(readLogFiltered(path, 0x123u, 0x7FFu, back, 8u, &count) == 0 && count == 2u,
             "filter 123 mask 7FF keeps two entries");
    if (count == 2u) {
        int ok = back[0].frame.id == 0x123u && back[0].frame.data[0] == 0xDE
              && back[1].frame.id == 0x123u && back[1].frame.data[1] == 0xFE;
        CHECKMSG(ok, "kept entries are the two id 123 frames in order");
    }
    CHECKMSG(readLogFiltered(path, 0x100u, 0x700u, back, 8u, &count) == 0 && count == 4u,
             "filter 100 mask 700 keeps four entries");
    unlink(path);
}

static void testDiff(void) {
    struct LogEntry a[3];
    struct LogEntry b[3];
    struct LogDiff d;
    int ok;

    a[0] = mkEntry(1700000000.1, "vcan0", "100#01");
    a[1] = mkEntry(1700000000.2, "vcan0", "123#DEADBEEF");
    a[2] = mkEntry(1700000000.3, "vcan0", "123#CAFE");
    b[0] = mkEntry(1700000009.9, "vcan0", "123#DEADBEEF");
    b[1] = mkEntry(1700000009.8, "vcan0", "100#02");
    b[2] = mkEntry(1700000009.7, "vcan0", "200#AA");
    CHECKMSG(diffLogs(a, 3u, b, 3u, &d) == 0, "diffLogs runs");
    ok = d.removedCount == 2u && d.addedCount == 2u
      && strcmp(d.removed[0], "100#01") == 0
      && strcmp(d.removed[1], "123#CAFE") == 0
      && strcmp(d.added[0], "100#02") == 0
      && strcmp(d.added[1], "200#AA") == 0;
    CHECKMSG(ok, "diff reports exact sorted added and removed sets");
    CHECKMSG(diffLogs(a, 3u, a, 3u, &d) == 0 && d.addedCount == 0u && d.removedCount == 0u,
             "diff of identical sets is empty");
}

static void testTable(void) {
    struct LogEntry entries[2];
    FILE *mem = NULL;
    char *buf = NULL;
    size_t len = 0u;
    static const char expected[] =
        " seq time              iface    id       dlc data\n"
        "   1 1700000000.123456 vcan0    123        4 DE AD BE EF\n"
        "   2 1700000001.654321 vcan0    1A2B3C4D   2 01 02\n";

    entries[0] = mkEntry(1700000000.123456, "vcan0", "123#DEADBEEF");
    entries[1] = mkEntry(1700000001.654321, "vcan0", "1A2B3C4D#0102");
    mem = open_memstream(&buf, &len);
    if (mem == NULL) {
        CHECKMSG(0, "open_memstream available");
        return;
    }
    writeTable(mem, entries, 2u);
    fclose(mem);
    if (strcmp(buf, expected) != 0) {
        printf("expected table:\n%s", expected);
        printf("actual table:\n%s", buf);
    }
    CHECKMSG(strcmp(buf, expected) == 0, "decode table output exact for fixture log");
    free(buf);
}

static void testParseLogLine(void) {
    struct LogEntry e;

    CHECKMSG(parseLogLine("(1700000000.123456) vcan0 123#DEADBEEF", &e) == 0
          && e.frame.id == 0x123u && e.frame.dlc == 4u
          && strcmp(e.iface, "vcan0") == 0,
         "parseLogLine accepts candump line");
    CHECKMSG(parseLogLine("garbage", &e) != 0, "parseLogLine rejects garbage");
    CHECKMSG(parseLogLine("(1.0) vcan0", &e) != 0, "parseLogLine rejects missing frame");
    CHECKMSG(parseLogLine("(1.0) vcan0 800#01", &e) != 0, "parseLogLine rejects bad frame id");
    CHECKMSG(parseLogLine("(1.0)", &e) != 0, "parseLogLine rejects truncated line");
    CHECKMSG(parseLogLine("(1.0) vcan0 123#DEADBEEF extra", &e) != 0,
             "parseLogLine rejects trailing junk");
}

static void testReadLogErrors(void) {
    char path[64];
    int fd = makeTemp(path, sizeof path);
    struct LogEntry back[4];
    unsigned count = 0u;
    FILE *f;

    CHECK(fd >= 0);
    if (fd < 0) {
        return;
    }
    close(fd);
    CHECKMSG(readLog("/tmp/canpeek-nonexistent-log", back, 4u, &count) == -1,
             "readLog flags missing file");
    f = fopen(path, "w");
    if (f == NULL) {
        CHECKMSG(0, "temp file writable");
        unlink(path);
        return;
    }
    fputs("(1700000000.100000) vcan0 123#AA\n", f);
    fputs("\n", f);
    fputs("   \n", f);
    fputs("(1700000000.200000) vcan0 456#BB\n", f);
    fputs("broken line\n", f);
    fputs("(1700000000.300000) vcan0 789#CC\n", f);
    fclose(f);
    CHECKMSG(readLog(path, back, 4u, &count) == -5, "readLog reports bad line number five");
    {
        char path2[64];
        int fd2 = makeTemp(path2, sizeof path2);
        CHECK(fd2 >= 0);
        if (fd2 >= 0) {
            close(fd2);
            f = fopen(path2, "w");
            fputs("(1700000000.100000) vcan0 123#AA\n", f);
            fputs("   \n", f);
            fputs("(1700000000.200000) vcan0 456#BB\n", f);
            fclose(f);
            CHECKMSG(readLog(path2, back, 4u, &count) == 0 && count == 2u,
                     "blank lines are skipped");
            unlink(path2);
        }
    }
    unlink(path);
}

int logSuite(void) {
    int start = suiteFails;

    testWriteRead();
    testFilter();
    testDiff();
    testTable();
    testParseLogLine();
    testReadLogErrors();
    return suiteFails - start;
}

static void testSendSpec(void) {
    struct CliOpts o;
    struct CanFrame f;
    char *av1[] = {(char *)"canpeek", (char *)"send", (char *)"-i", (char *)"vcan0",
                   (char *)"123#DEADBEEF"};
    char *av2[] = {(char *)"canpeek", (char *)"send", (char *)"-i", (char *)"vcan0",
                   (char *)"800#01"};
    char *av3[] = {(char *)"canpeek", (char *)"send", (char *)"-i", (char *)"vcan0",
                   (char *)"1A2B3C4D#0102030405060708"};

    CHECKMSG(parseArgs(5, av1, &o) == 0 && o.mode == CLIMODESEND
          && strcmp(o.spec, "123#DEADBEEF") == 0 && strcmp(o.iface, "vcan0") == 0,
          "send args captured");
    CHECKMSG(frameFromSpec(o.spec, &f) == PARSEOK && f.id == 0x123u && f.dlc == 4u
          && f.data[0] == 0xDE && f.data[1] == 0xAD && f.data[2] == 0xBE && f.data[3] == 0xEF
          && f.extended == 0 && f.rtr == 0,
          "send arg builds exact frame through codec");
    CHECKMSG(parseArgs(5, av2, &o) == 0 && frameFromSpec(o.spec, &f) != PARSEOK,
          "send arg rejects oversized id via codec");
    CHECKMSG(parseArgs(5, av3, &o) == 0 && frameFromSpec(o.spec, &f) == PARSEOK
          && f.extended == 1 && f.dlc == 8u && f.data[7] == 0x08,
          "send arg builds extended frame");
}

static void testSniffArgs(void) {
    struct CliOpts o;
    char *av1[] = {(char *)"canpeek", (char *)"sniff", (char *)"-i", (char *)"vcan0",
                   (char *)"--filter", (char *)"123", (char *)"--mask", (char *)"7ff",
                   (char *)"--count", (char *)"5", (char *)"--json"};
    char *av2[] = {(char *)"canpeek", (char *)"sniff", (char *)"-i", (char *)"vcan0"};
    char *av3[] = {(char *)"canpeek", (char *)"sniff", (char *)"-i", (char *)"vcan0",
                   (char *)"--filter", (char *)"1a2b3c4d"};

    CHECKMSG(parseArgs(11, av1, &o) == 0 && o.mode == CLIMODESNIFF
          && strcmp(o.iface, "vcan0") == 0 && o.filter == 0x123u && o.mask == 0x7FFu
          && o.count == 5 && o.json == 1 && o.quiet == 0,
          "sniff args parsed exactly");
    CHECKMSG(parseArgs(4, av2, &o) == 0 && o.count == -1 && o.speed == 1.0
          && o.filter == 0u && o.mask == 0u && o.json == 0,
          "sniff defaults applied");
    CHECKMSG(parseArgs(6, av3, &o) == 0 && o.filter == 0x1A2B3C4Du && o.mask == IDEFFMAX,
          "filter default mask widens for extended id");
}

static void testModeArgs(void) {
    struct CliOpts o;
    char *av1[] = {(char *)"canpeek", (char *)"replay", (char *)"-f", (char *)"can.log",
                   (char *)"-i", (char *)"vcan0", (char *)"--speed", (char *)"2.5", (char *)"-q"};
    char *av2[] = {(char *)"canpeek", (char *)"diff", (char *)"-a", (char *)"x.log",
                   (char *)"-b", (char *)"y.log"};
    char *av3[] = {(char *)"canpeek", (char *)"log", (char *)"-i", (char *)"vcan0"};
    char *av4[] = {(char *)"canpeek", (char *)"sniff", (char *)"--bogus"};
    char *av5[] = {(char *)"canpeek", (char *)"sniff", (char *)"--filter"};
    char *av6[] = {(char *)"canpeek", (char *)"sniff"};
    char *av7[] = {(char *)"canpeek", (char *)"parse"};
    char *av8[] = {(char *)"canpeek", (char *)"-version"};
    char *av9[] = {(char *)"canpeek", (char *)"-h"};
    char *av10[] = {(char *)"canpeek", (char *)"bogusmode"};
    char *av11[] = {(char *)"canpeek", (char *)"decode", (char *)"-f", (char *)"can.log",
                    (char *)"--count", (char *)"-2"};

    CHECKMSG(parseArgs(9, av1, &o) == 0 && o.mode == CLIMODEREPLAY
          && strcmp(o.infile, "can.log") == 0 && o.speed == 2.5 && o.quiet == 1,
          "replay args parsed with speed and quiet");
    CHECKMSG(parseArgs(6, av2, &o) == 0 && o.mode == CLIMODEDIFF
          && strcmp(o.filea, "x.log") == 0 && strcmp(o.fileb, "y.log") == 0,
          "diff args parsed");
    CHECKMSG(parseArgs(4, av3, &o) != 0, "log without output file rejected");
    CHECKMSG(parseArgs(3, av4, &o) != 0, "unknown flag rejected");
    CHECKMSG(parseArgs(3, av5, &o) != 0, "missing flag value rejected");
    CHECKMSG(parseArgs(2, av6, &o) != 0, "sniff without iface rejected");
    CHECKMSG(parseArgs(2, av7, &o) != 0, "parse without spec rejected");
    CHECKMSG(parseArgs(2, av8, &o) == 0 && o.mode == CLIMODEVERSION, "version mode detected");
    CHECKMSG(parseArgs(2, av9, &o) == 0 && o.mode == CLIMODEHELP, "help mode detected");
    CHECKMSG(parseArgs(2, av10, &o) != 0, "unknown mode rejected");
    CHECKMSG(parseArgs(6, av11, &o) != 0, "negative count rejected");
}

int cliSuite(void) {
    int start = suiteFails;

    testSendSpec();
    testSniffArgs();
    testModeArgs();
    return suiteFails - start;
}
