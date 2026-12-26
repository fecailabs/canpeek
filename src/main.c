#include <stdio.h>
#include <string.h>

#define CANPEEKVERSION "0.1.0"

static void printBanner(FILE *out) {
    fprintf(out, "usage: canpeek <mode> [flags]\n");
    fprintf(out, "modes: send sniff log replay parse decode diff\n");
    fprintf(out, "try: canpeek -h\n");
}

int main(int argc, char **argv) {
    int help = argc >= 2 && strcmp(argv[1], "-h") == 0;
    if (argc >= 2 && strcmp(argv[1], "-version") == 0) {
        printf("canpeek %s\n", CANPEEKVERSION);
        return 0;
    }
    printBanner(help ? stdout : stderr);
    return help ? 0 : 2;
}
