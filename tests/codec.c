#include <stdio.h>
#include <string.h>

#include "suites.h"
#include "../src/cancode.h"

int suiteChecks;
int suiteFails;

static struct CanFrame parsed;

static int tryParse(const char *spec) {
    return parseFrame(spec, strlen(spec), &parsed) == PARSEOK;
}

static int fieldsMatch(unsigned id, unsigned char dlc, const unsigned char *data,
                       int extended, int rtr) {
    int ok = parsed.id == id && parsed.dlc == dlc
          && parsed.extended == extended && parsed.rtr == rtr;
    if (ok && dlc > 0u && rtr == 0 && data != 0) {
        ok = memcmp(parsed.data, data, dlc) == 0;
    }
    return ok;
}

static void vectorGood(const char *spec, unsigned id, unsigned char dlc,
                       const unsigned char *data, int extended, int rtr) {
    char label[128];
    char out[FRAMETEXTMAX];
    int ok = tryParse(spec) && fieldsMatch(id, dlc, data, extended, rtr)
          && formatFrame(&parsed, out) == 0 && strcmp(out, spec) == 0;

    snprintf(label, sizeof label, "codec vector %s", spec);
    CHECKMSG(ok, label);
}

static void vectorBad(const char *spec, int want, const char *label) {
    int rc = parseFrame(spec, strlen(spec), &parsed);

    CHECKMSG(rc == want, label);
}

static void vectorRoundtrip(const char *spec) {
    char label[160];
    char once[FRAMETEXTMAX];
    char twice[FRAMETEXTMAX];
    struct CanFrame first;

    snprintf(label, sizeof label, "roundtrip stable for %s", spec);
    if (!tryParse(spec)) {
        CHECKMSG(0, label);
        return;
    }
    first = parsed;
    CHECKMSG(formatFrame(&first, once) == 0
          && parseFrame(once, strlen(once), &parsed) == PARSEOK
          && frameEqual(&first, &parsed)
          && formatFrame(&parsed, twice) == 0
          && strcmp(once, twice) == 0, label);
}

static void testMatches(void) {
    struct CanFrame f;
    struct CanFrame g;

    if (parseFrame("123#DEADBEEF", 12, &f) != PARSEOK) {
        CHECKMSG(0, "fixture 123#DEADBEEF parses");
        return;
    }
    CHECKMSG(frameMatches(&f, 0x123u, 0x7FFu) == 1, "filter 123 mask 7FF matches id 123");
    CHECKMSG(frameMatches(&f, 0x124u, 0x7FFu) == 0, "filter 124 mask 7FF rejects id 123");
    CHECKMSG(frameMatches(&f, 0x100u, 0x700u) == 1, "filter 100 mask 700 matches id 123");
    CHECKMSG(frameMatches(&f, 0x123u, 0u) == 1, "mask 0 matches everything");
    if (parseFrame("456#AA", 6, &g) != PARSEOK) {
        CHECKMSG(0, "fixture 456#AA parses");
        return;
    }
    CHECKMSG(frameMatches(&g, 0x100u, 0x700u) == 0, "filter 100 mask 700 rejects id 456");
    CHECKMSG(frameEqual(&f, &f) == 1, "frameEqual self match");
    CHECKMSG(frameEqual(&f, &g) == 0, "frameEqual different ids");
    g = f;
    g.dlc = 5u;
    CHECKMSG(frameEqual(&f, &g) == 0, "frameEqual different dlc");
}

int codecSuite(void) {
    int start = suiteFails;
    static const unsigned char b4[4] = {0xDE, 0xAD, 0xBE, 0xEF};
    static const unsigned char b1[1] = {0x01};
    static const unsigned char b8[8] = {0xAA, 0xBB, 0xCC, 0xDD, 0xEE, 0xFF, 0x00, 0x11};
    static const unsigned char bff[1] = {0xFF};
    static const unsigned char b00[1] = {0x00};

    vectorGood("123#DEADBEEF", 0x123u, 4u, b4, 0, 0);
    vectorGood("1A2B3C4D#01", 0x1A2B3C4Du, 1u, b1, 1, 0);
    vectorGood("1FFFFFFF#AABBCCDDEEFF0011", 0x1FFFFFFFu, 8u, b8, 1, 0);
    vectorGood("7FF#FF", 0x7FFu, 1u, bff, 0, 0);
    vectorGood("000#00", 0u, 1u, b00, 0, 0);
    vectorGood("123#", 0x123u, 0u, b4, 0, 0);
    vectorGood("123#R", 0x123u, 0u, b4, 0, 1);
    vectorGood("123#R5", 0x123u, 5u, 0, 0, 1);

    {
        char norm[FRAMETEXTMAX];
        int ok = tryParse("1a2b3c4d#01") && parsed.extended == 1
              && formatFrame(&parsed, norm) == 0
              && strcmp(norm, "1A2B3C4D#01") == 0;
        CHECKMSG(ok, "lowercase hex accepted and normalised");
    }
    CHECKMSG(tryParse("123#DEADBEEF") && parsed.id == 0x123u && parsed.dlc == 4u
          && parsed.extended == 0 && parsed.rtr == 0, "parse standard 123#DEADBEEF exact fields");
    CHECKMSG(tryParse("1A2B3C4D#01") && parsed.id == 0x1A2B3C4Du && parsed.dlc == 1u
          && parsed.data[0] == 0x01 && parsed.extended == 1 && parsed.rtr == 0,
          "parse extended 1A2B3C4D#01 exact fields");

    vectorBad("123#010203040506070809", PARSEERRDATA, "reject dlc nine bytes");
    vectorBad("800#01", PARSEERRID, "reject standard id over 7FF");
    vectorBad("20000000#01", PARSEERRID, "reject extended id over 1FFFFFFF");
    vectorBad("123#ABC", PARSEERRDATA, "reject odd data nibble count");
    vectorBad("#DEADBEEF", PARSEERRID, "reject missing id");
    vectorBad("123456789#01", PARSEERRID, "reject id longer than eight digits");
    vectorBad("12G#01", PARSEERRSYNTAX, "reject non hex id digit");
    vectorBad("123#R9", PARSEERRRTR, "reject rtr dlc above eight");
    vectorBad("123#01#02", PARSEERRDATA, "reject second separator");
    vectorBad("123", PARSEERRSYNTAX, "reject missing separator");

    vectorRoundtrip("123#DEADBEEF");
    vectorRoundtrip("1A2B3C4D#0102030405060708");
    vectorRoundtrip("123#R");
    vectorRoundtrip("000#");
    vectorRoundtrip("7FF#80");

    testMatches();
    return suiteFails - start;
}

int main(void) {
    int failed = codecSuite();
    failed += logSuite();
    failed += cliSuite();

    printf("checks run: %d, checks failed: %d\n", suiteChecks, suiteFails);
    if (failed == 0) {
        printf("all suites passed\n");
        return 0;
    }
    printf("suites failed: %d\n", failed);
    return 1;
}
