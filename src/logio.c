#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "logio.h"

static int isBlankLine(const char *line) {
    size_t i;
    for (i = 0; line[i] != '\0'; i++) {
        if (line[i] != ' ' && line[i] != '\t' && line[i] != '\r' && line[i] != '\n') {
            return 0;
        }
    }
    return 1;
}

int parseLogLine(const char *line, struct LogEntry *out) {
    const char *p = line;
    char *end = NULL;
    char frametext[FRAMETEXTMAX + 2];
    size_t n = 0;
    size_t k = 0;

    memset(out, 0, sizeof *out);
    while (*p == ' ' || *p == '\t') {
        p++;
    }
    if (*p != '(') {
        return -1;
    }
    p++;
    out->stamp = strtod(p, &end);
    if (end == p) {
        return -1;
    }
    p = end;
    if (*p != ')') {
        return -1;
    }
    p++;
    if (*p != ' ') {
        return -1;
    }
    p++;
    while (*p != '\0' && *p != ' ' && *p != '\t' && *p != '\r' && *p != '\n') {
        if (k + 1u >= LOGIFACEMAX) {
            return -1;
        }
        out->iface[k++] = *p++;
    }
    out->iface[k] = '\0';
    if (k == 0u || *p != ' ') {
        return -1;
    }
    p++;
    while (*p != '\0' && *p != '\n' && *p != '\r') {
        if (n + 1u >= sizeof frametext) {
            return -1;
        }
        frametext[n++] = *p++;
    }
    frametext[n] = '\0';
    return parseFrame(frametext, n, &out->frame);
}

int writeLogLine(FILE *out, const struct LogEntry *entry) {
    char text[FRAMETEXTMAX];

    if (formatFrame(&entry->frame, text) != 0) {
        return -1;
    }
    if (fprintf(out, "(%.6f) %s %s\n", entry->stamp, entry->iface, text) < 0) {
        return -1;
    }
    return 0;
}

int writeLog(const char *path, const struct LogEntry *entries, unsigned count) {
    FILE *out = fopen(path, "w");
    unsigned i;

    if (out == NULL) {
        return -1;
    }
    for (i = 0; i < count; i++) {
        if (writeLogLine(out, &entries[i]) != 0) {
            fclose(out);
            return -1;
        }
    }
    if (fclose(out) != 0) {
        return -1;
    }
    return 0;
}

static int readLogInner(const char *path, unsigned filter, unsigned mask,
                        struct LogEntry *out, unsigned max, unsigned *count) {
    FILE *in = fopen(path, "r");
    char line[512];
    unsigned stored = 0;
    int lineno = 0;

    if (in == NULL) {
        return -1;
    }
    while (fgets(line, sizeof line, in) != NULL) {
        struct LogEntry entry;
        int rc;
        lineno++;
        if (isBlankLine(line)) {
            continue;
        }
        rc = parseLogLine(line, &entry);
        if (rc != 0) {
            fclose(in);
            return -lineno;
        }
        if (mask != 0u && !frameMatches(&entry.frame, filter, mask)) {
            continue;
        }
        if (stored >= max) {
            fclose(in);
            return -lineno;
        }
        out[stored++] = entry;
    }
    fclose(in);
    *count = stored;
    return 0;
}

int readLog(const char *path, struct LogEntry *out, unsigned max, unsigned *count) {
    return readLogInner(path, 0u, 0u, out, max, count);
}

int readLogFiltered(const char *path, unsigned filter, unsigned mask,
                    struct LogEntry *out, unsigned max, unsigned *count) {
    return readLogInner(path, filter, mask, out, max, count);
}

static void tableData(const struct CanFrame *frame, char *out, size_t cap) {
    unsigned k;
    size_t pos = 0;

    if (frame->rtr) {
        snprintf(out, cap, "R%u", (unsigned)frame->dlc);
        return;
    }
    if (frame->dlc == 0u) {
        snprintf(out, cap, "-");
        return;
    }
    out[0] = '\0';
    for (k = 0; k < frame->dlc; k++) {
        if (k > 0u && pos + 1u < cap) {
            out[pos++] = ' ';
        }
        if (pos + 3u <= cap) {
            snprintf(out + pos, cap - pos, "%02X", frame->data[k]);
            pos += 2u;
        }
    }
}

void writeTable(FILE *out, const struct LogEntry *entries, unsigned count) {
    unsigned i;

    fprintf(out, "%4s %-17s %-8s %-8s %3s %s\n", "seq", "time", "iface", "id", "dlc", "data");
    for (i = 0; i < count; i++) {
        const struct LogEntry *e = &entries[i];
        char idtext[16];
        char datatext[32];

        if (e->frame.extended) {
            snprintf(idtext, sizeof idtext, "%08X", e->frame.id);
        } else {
            snprintf(idtext, sizeof idtext, "%03X", e->frame.id);
        }
        tableData(&e->frame, datatext, sizeof datatext);
        fprintf(out, "%4u %-17.6f %-8s %-8s %3u %s\n",
                i + 1u, e->stamp, e->iface, idtext, (unsigned)e->frame.dlc, datatext);
    }
}

static void sortTexts(char texts[][DIFFTEXTMAX], unsigned n) {
    unsigned i;
    unsigned j;

    for (i = 1; i < n; i++) {
        char key[DIFFTEXTMAX];
        memcpy(key, texts[i], sizeof key);
        j = i;
        while (j > 0u && strcmp(texts[j - 1u], key) > 0) {
            memcpy(texts[j], texts[j - 1u], sizeof key);
            j--;
        }
        memcpy(texts[j], key, sizeof key);
    }
}

static int textInSet(const struct LogEntry *entries, unsigned count, const char *text) {
    unsigned i;

    for (i = 0; i < count; i++) {
        char other[DIFFTEXTMAX];
        if (formatFrame(&entries[i].frame, other) == 0 && strcmp(other, text) == 0) {
            return 1;
        }
    }
    return 0;
}

static int collectSide(const struct LogEntry *side, unsigned sideCount,
                       const struct LogEntry *other, unsigned otherCount,
                       char out[][DIFFTEXTMAX], unsigned *outCount) {
    unsigned i;
    int overflow = 0;

    *outCount = 0;
    for (i = 0; i < sideCount; i++) {
        char text[DIFFTEXTMAX];
        if (formatFrame(&side[i].frame, text) != 0) {
            continue;
        }
        if (!textInSet(side, i, text) && !textInSet(other, otherCount, text)) {
            if (*outCount < LOGDIFFMAX) {
                memcpy(out[*outCount], text, DIFFTEXTMAX);
                (*outCount)++;
            } else {
                overflow = 1;
            }
        }
    }
    sortTexts(out, *outCount);
    return overflow;
}

int diffLogs(const struct LogEntry *entriesA, unsigned countA,
             const struct LogEntry *entriesB, unsigned countB, struct LogDiff *out) {
    int overflow;

    memset(out, 0, sizeof *out);
    overflow = collectSide(entriesA, countA, entriesB, countB, out->removed, &out->removedCount);
    overflow |= collectSide(entriesB, countB, entriesA, countA, out->added, &out->addedCount);
    return overflow ? -1 : 0;
}
