#ifndef CANCODEHEADER
#define CANCODEHEADER

#include <stddef.h>
#include <stdio.h>

struct CanFrame {
    unsigned id;
    unsigned char dlc;
    unsigned char data[8];
    int extended;
    int rtr;
};

#define FRAMETEXTMAX 32
#define IDSTDMAX 0x7FFu
#define IDEFFMAX 0x1FFFFFFFu

#define PARSEOK 0
#define PARSEERRSYNTAX (-1)
#define PARSEERRID (-2)
#define PARSEERRDATA (-3)
#define PARSEERRRTR (-4)

int parseFrame(const char *text, size_t len, struct CanFrame *out);
int formatFrame(const struct CanFrame *frame, char *out);
void printFrameJson(const struct CanFrame *frame, FILE *out);
int frameMatches(const struct CanFrame *frame, unsigned filter, unsigned mask);
int frameEqual(const struct CanFrame *a, const struct CanFrame *b);

#endif
