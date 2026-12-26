#include <stdio.h>
#include <string.h>

#include "cancode.h"

static int hexVal(int c) {
    if (c >= '0' && c <= '9') {
        return c - '0';
    }
    if (c >= 'A' && c <= 'F') {
        return c - 'A' + 10;
    }
    if (c >= 'a' && c <= 'f') {
        return c - 'a' + 10;
    }
    return -1;
}

static unsigned idLimit(int extended) {
    return extended ? IDEFFMAX : IDSTDMAX;
}

int parseFrame(const char *text, size_t len, struct CanFrame *out) {
    size_t i = 0;
    size_t k;
    int digits = 0;
    int hi;
    int lo;
    unsigned id = 0;

    memset(out, 0, sizeof *out);
    while (i < len && text[i] != '#') {
        int v = hexVal((unsigned char)text[i]);
        if (v < 0) {
            return PARSEERRSYNTAX;
        }
        id = id * 16u + (unsigned)v;
        digits++;
        if (digits > 8 || id > IDEFFMAX) {
            return PARSEERRID;
        }
        i++;
    }
    if (digits == 0) {
        return PARSEERRID;
    }
    if (i == len) {
        return PARSEERRSYNTAX;
    }
    i++;
    out->extended = digits > 3 ? 1 : 0;
    if (id > idLimit(out->extended)) {
        return PARSEERRID;
    }
    out->id = id;
    if (i < len && text[i] == 'R') {
        out->rtr = 1;
        out->dlc = 0;
        i++;
        if (i < len) {
            if (text[i] < '0' || text[i] > '8') {
                return PARSEERRRTR;
            }
            out->dlc = (unsigned char)(text[i] - '0');
            i++;
        }
        if (i != len) {
            return PARSEERRRTR;
        }
        return PARSEOK;
    }
    if ((len - i) % 2u != 0u) {
        return PARSEERRDATA;
    }
    if (len - i > 16u) {
        return PARSEERRDATA;
    }
    out->dlc = (unsigned char)((len - i) / 2u);
    for (k = 0; k < out->dlc; k++) {
        hi = hexVal((unsigned char)text[i++]);
        lo = hexVal((unsigned char)text[i++]);
        if (hi < 0 || lo < 0) {
            return PARSEERRDATA;
        }
        out->data[k] = (unsigned char)(hi * 16 + lo);
    }
    return PARSEOK;
}

static void appendText(char *out, size_t *pos, const char *part) {
    while (*part != '\0' && *pos + 1u < FRAMETEXTMAX) {
        out[(*pos)++] = *part++;
    }
}

static void appendByteHex(char *out, size_t *pos, unsigned char b) {
    static const char digits[] = "0123456789ABCDEF";

    if (*pos + 2u < FRAMETEXTMAX) {
        out[(*pos)++] = digits[b >> 4];
        out[(*pos)++] = digits[b & 0x0Fu];
    }
}

int formatFrame(const struct CanFrame *frame, char *out) {
    size_t pos = 0;
    unsigned k;
    char numbuf[16];

    if (frame->dlc > 8u) {
        return -1;
    }
    if (frame->id > idLimit(frame->extended ? 1 : 0)) {
        return -1;
    }
    if (frame->extended) {
        snprintf(numbuf, sizeof numbuf, "%08X", frame->id);
    } else {
        snprintf(numbuf, sizeof numbuf, "%03X", frame->id);
    }
    appendText(out, &pos, numbuf);
    appendText(out, &pos, "#");
    if (frame->rtr) {
        appendText(out, &pos, "R");
        if (frame->dlc > 0u) {
            snprintf(numbuf, sizeof numbuf, "%X", frame->dlc);
            appendText(out, &pos, numbuf);
        }
    } else {
        for (k = 0; k < frame->dlc; k++) {
            appendByteHex(out, &pos, frame->data[k]);
        }
    }
    out[pos] = '\0';
    return 0;
}

void printFrameJson(const struct CanFrame *frame, FILE *out) {
    char idtext[16];
    char datatext[17];
    unsigned k;

    if (frame->extended) {
        snprintf(idtext, sizeof idtext, "%08X", frame->id);
    } else {
        snprintf(idtext, sizeof idtext, "%03X", frame->id);
    }
    datatext[0] = '\0';
    if (!frame->rtr) {
        for (k = 0; k < frame->dlc && k < 8u; k++) {
            snprintf(datatext + 2u * k, sizeof datatext - 2u * k, "%02X", frame->data[k]);
        }
    }
    fprintf(out, "{\"id\":\"%s\",\"dlc\":%u,\"data\":\"%s\",\"extended\":%s,\"rtr\":%s}\n",
            idtext, (unsigned)frame->dlc, datatext,
            frame->extended ? "true" : "false", frame->rtr ? "true" : "false");
}

int frameMatches(const struct CanFrame *frame, unsigned filter, unsigned mask) {
    return ((frame->id & mask) == (filter & mask)) ? 1 : 0;
}

int frameEqual(const struct CanFrame *a, const struct CanFrame *b) {
    if (a->id != b->id || a->dlc != b->dlc || a->extended != b->extended || a->rtr != b->rtr) {
        return 0;
    }
    return memcmp(a->data, b->data, sizeof a->data) == 0 ? 1 : 0;
}
