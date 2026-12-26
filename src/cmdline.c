#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "cmdline.h"

static int hexNumber(const char *text, unsigned long *out) {
    char *end;

    if (text == NULL || *text == '\0') {
        return -1;
    }
    *out = strtoul(text, &end, 16);
    if (*end != '\0') {
        return -1;
    }
    return 0;
}

static int longNumber(const char *text, long *out) {
    char *end;

    if (text == NULL || *text == '\0') {
        return -1;
    }
    *out = strtol(text, &end, 10);
    if (*end != '\0') {
        return -1;
    }
    return 0;
}

static int speedNumber(const char *text, double *out) {
    char *end;

    if (text == NULL || *text == '\0') {
        return -1;
    }
    *out = strtod(text, &end);
    if (*end != '\0' || *out <= 0.0) {
        return -1;
    }
    return 0;
}

static const char *takeValue(int argc, char **argv, int *index) {
    if (*index + 1 >= argc) {
        return NULL;
    }
    (*index)++;
    return argv[*index];
}

int frameFromSpec(const char *text, struct CanFrame *out) {
    if (text == NULL) {
        return PARSEERRSYNTAX;
    }
    return parseFrame(text, strlen(text), out);
}

static int modeWord(const char *word) {
    if (strcmp(word, "-h") == 0) {
        return CLIMODEHELP;
    }
    if (strcmp(word, "-version") == 0) {
        return CLIMODEVERSION;
    }
    if (strcmp(word, "send") == 0) {
        return CLIMODESEND;
    }
    if (strcmp(word, "sniff") == 0) {
        return CLIMODESNIFF;
    }
    if (strcmp(word, "log") == 0) {
        return CLIMODELOG;
    }
    if (strcmp(word, "replay") == 0) {
        return CLIMODEREPLAY;
    }
    if (strcmp(word, "parse") == 0) {
        return CLIMODEPARSE;
    }
    if (strcmp(word, "decode") == 0) {
        return CLIMODEDECODE;
    }
    if (strcmp(word, "diff") == 0) {
        return CLIMODEDIFF;
    }
    return CLIMODENONE;
}

int parseArgs(int argc, char **argv, struct CliOpts *out) {
    const char *pos[2];
    int npos = 0;
    int sawfilter = 0;
    int sawmask = 0;
    int i;

    memset(out, 0, sizeof *out);
    out->count = -1;
    out->speed = 1.0;
    if (argc < 2) {
        return -1;
    }
    out->mode = modeWord(argv[1]);
    if (out->mode == CLIMODENONE) {
        return -1;
    }
    if (out->mode == CLIMODEHELP || out->mode == CLIMODEVERSION) {
        return 0;
    }
    for (i = 2; i < argc; i++) {
        const char *arg = argv[i];
        if (strcmp(arg, "-i") == 0) {
            out->iface = takeValue(argc, argv, &i);
            if (out->iface == NULL) {
                return -1;
            }
        } else if (strcmp(arg, "-f") == 0) {
            out->infile = takeValue(argc, argv, &i);
            if (out->infile == NULL) {
                return -1;
            }
        } else if (strcmp(arg, "-o") == 0) {
            out->outfile = takeValue(argc, argv, &i);
            if (out->outfile == NULL) {
                return -1;
            }
        } else if (strcmp(arg, "-a") == 0) {
            out->filea = takeValue(argc, argv, &i);
            if (out->filea == NULL) {
                return -1;
            }
        } else if (strcmp(arg, "-b") == 0) {
            out->fileb = takeValue(argc, argv, &i);
            if (out->fileb == NULL) {
                return -1;
            }
        } else if (strcmp(arg, "--filter") == 0) {
            if (hexNumber(takeValue(argc, argv, &i), &out->filter) != 0) {
                return -1;
            }
            sawfilter = 1;
        } else if (strcmp(arg, "--mask") == 0) {
            if (hexNumber(takeValue(argc, argv, &i), &out->mask) != 0) {
                return -1;
            }
            sawmask = 1;
        } else if (strcmp(arg, "--count") == 0) {
            if (longNumber(takeValue(argc, argv, &i), &out->count) != 0 || out->count < 0) {
                return -1;
            }
        } else if (strcmp(arg, "--speed") == 0) {
            if (speedNumber(takeValue(argc, argv, &i), &out->speed) != 0) {
                return -1;
            }
        } else if (strcmp(arg, "--json") == 0) {
            out->json = 1;
        } else if (strcmp(arg, "-q") == 0) {
            out->quiet = 1;
        } else if (arg[0] == '-') {
            return -1;
        } else {
            if (npos >= 2) {
                return -1;
            }
            pos[npos++] = arg;
        }
    }
    if (sawfilter && !sawmask) {
        out->mask = out->filter <= IDSTDMAX ? (unsigned long)IDSTDMAX : (unsigned long)IDEFFMAX;
    }
    switch (out->mode) {
    case CLIMODESEND:
        if (npos != 1 || out->iface == NULL) {
            return -1;
        }
        out->spec = pos[0];
        break;
    case CLIMODESNIFF:
        if (npos != 0 || out->iface == NULL) {
            return -1;
        }
        break;
    case CLIMODELOG:
        if (npos != 0 || out->iface == NULL || out->outfile == NULL) {
            return -1;
        }
        break;
    case CLIMODEREPLAY:
        if (npos != 0 || out->iface == NULL || out->infile == NULL) {
            return -1;
        }
        break;
    case CLIMODEPARSE:
        if (npos != 1) {
            return -1;
        }
        out->spec = pos[0];
        break;
    case CLIMODEDECODE:
        if (npos != 0 || out->infile == NULL) {
            return -1;
        }
        break;
    case CLIMODEDIFF:
        if (npos != 0 || out->filea == NULL || out->fileb == NULL) {
            return -1;
        }
        break;
    default:
        return -1;
    }
    return 0;
}

void printUsage(FILE *stream) {
    fprintf(stream, "usage: canpeek <mode> [flags]\n");
    fprintf(stream, "\n");
    fprintf(stream, "modes:\n");
    fprintf(stream, "  send -i IFACE FRAMESPEC            send one frame\n");
    fprintf(stream, "  sniff -i IFACE [--filter ID] [--mask M] [--count N] [--json] [-q]\n");
    fprintf(stream, "  log -i IFACE -o FILE [--count N] [--filter ID] [--mask M] [-q]\n");
    fprintf(stream, "  replay -f FILE -i IFACE [--speed S] [-q]\n");
    fprintf(stream, "  parse FRAMESPEC [--json]\n");
    fprintf(stream, "  decode -f FILE [--filter ID] [--mask M] [--json]\n");
    fprintf(stream, "  diff -a FILE -b FILE\n");
    fprintf(stream, "\n");
    fprintf(stream, "frame spec: ID#DATA (123#DEADBEEF), extended (1A2B3C4D#0102),\n");
    fprintf(stream, "remote request (123#R or 123#R5), empty data (123#)\n");
    fprintf(stream, "\n");
    fprintf(stream, "flags:\n");
    fprintf(stream, "  -i IFACE     SocketCAN interface\n");
    fprintf(stream, "  -f FILE      input log file\n");
    fprintf(stream, "  -o FILE      output log file\n");
    fprintf(stream, "  -a/-b FILE   diff inputs\n");
    fprintf(stream, "  --filter ID  hex id filter (default mask 7FF or 1FFFFFFF)\n");
    fprintf(stream, "  --mask M     hex id mask\n");
    fprintf(stream, "  --count N    stop after N frames (0 or more)\n");
    fprintf(stream, "  --speed S    replay time factor, greater than 0\n");
    fprintf(stream, "  --json       one JSON object per frame\n");
    fprintf(stream, "  -q           quiet\n");
    fprintf(stream, "  -version     print version\n");
    fprintf(stream, "  -h           help\n");
    fprintf(stream, "\n");
    fprintf(stream, "exit codes: 0 ok, 1 runtime error, 2 usage, 3 CAN interface unavailable\n");
}
