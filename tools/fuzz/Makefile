# Parser fuzzing (ASan + UBSan). No console, no SDK.
#
#   make -C tools/fuzz check
#   FUZZ_ITERS=20000 make -C tools/fuzz check

CC ?= cc
FUZZ_ITERS ?= 100000

CFLAGS := -std=c11 -Wall -Wextra -Werror -O1 -g \
          -fsanitize=address,undefined -fno-omit-frame-pointer -I../../src

SRC := fuzz_parsers.c \
       ../../src/common/json_tree.c \
       ../../src/net/json.c \
       ../../src/input/hid.c \
       ../../src/input/hid_desc.c \
       ../../src/config/bindings.c \
       ../../src/mapping/mapping.c \
       ../../src/net/http.c

fuzz: $(SRC)
	$(CC) $(CFLAGS) -pthread -o $@ $(SRC) -pthread

check: fuzz
	./fuzz $(FUZZ_ITERS)

clean:
	rm -f fuzz

.PHONY: check clean
