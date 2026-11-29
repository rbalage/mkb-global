# Host simulator (no console). Builds against the real mapping engine.
#
#   make -C tools/sim
#   make -C tools/sim check     # regenerate diff against golden output

CC     ?= cc
CFLAGS := -std=c11 -Wall -Wextra -Werror -O2 -I../../src

SRC := sim.c ../../src/mapping/mapping.c ../../src/config/config.c ../../src/config/apply.c
BIN := sim
FIXTURE := ../../tests/golden/aim-default.in
GOLDEN := ../../tests/golden/aim-default.out

all: $(BIN)

$(BIN): $(SRC)
	$(CC) $(CFLAGS) -o $@ $(SRC)

check: $(BIN)
	@./$(BIN) $(FIXTURE) | diff -u $(GOLDEN) - && echo "sim golden: OK"

regen: $(BIN)
	./$(BIN) $(FIXTURE) > $(GOLDEN)

clean:
	rm -f $(BIN)

.PHONY: all check regen clean
