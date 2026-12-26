CC ?= cc
CFLAGS ?= -std=c11 -Wall -Wextra -Werror -O2
SRC := $(wildcard src/*.c)
BIN := canpeek

check: $(BIN) runtests
	./runtests

runtests: $(SRC) $(wildcard tests/*.c)
	$(CC) $(CFLAGS) -o runtests $(wildcard tests/*.c) $(filter-out src/main.c,$(SRC))

$(BIN): $(SRC)
	$(CC) $(CFLAGS) -o $(BIN) $(SRC)

clean:
	rm -f $(BIN) runtests

.PHONY: check clean
