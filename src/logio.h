#ifndef LOGIOHEADER
#define LOGIOHEADER

#include <stdio.h>

#include "cancode.h"

#define LOGIFACEMAX 32
#define LOGDIFFMAX 128
#define DIFFTEXTMAX 40

struct LogEntry {
    double stamp;
    char iface[LOGIFACEMAX];
    struct CanFrame frame;
};

struct LogDiff {
    unsigned addedCount;
    unsigned removedCount;
    char added[LOGDIFFMAX][DIFFTEXTMAX];
    char removed[LOGDIFFMAX][DIFFTEXTMAX];
};

int writeLog(const char *path, const struct LogEntry *entries, unsigned count);
int writeLogLine(FILE *out, const struct LogEntry *entry);
int readLog(const char *path, struct LogEntry *out, unsigned max, unsigned *count);
int readLogFiltered(const char *path, unsigned filter, unsigned mask,
                    struct LogEntry *out, unsigned max, unsigned *count);
int parseLogLine(const char *line, struct LogEntry *out);
void writeTable(FILE *out, const struct LogEntry *entries, unsigned count);
int diffLogs(const struct LogEntry *entriesA, unsigned countA,
             const struct LogEntry *entriesB, unsigned countB, struct LogDiff *out);

#endif
