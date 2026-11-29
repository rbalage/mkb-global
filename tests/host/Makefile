# Host unit tests (no console, no SDK). Runs on macOS and Linux CI.
#
#   make -C tests/host test          # plain
#   make -C tests/host clean test SAN=1   # with ASan + UBSan
#
# These cover the pure modules: mapping, guards, HID decoders, config parser.
# Hardware-facing code (vpad, ugen) is not host-testable by design.

CC     ?= cc
SAN    ?=
CFLAGS := -std=c11 -Wall -Wextra -Werror -O2 -I../../src
LDFLAGS :=

ifeq ($(SAN),1)
  CFLAGS  += -g -fsanitize=address,undefined -fno-omit-frame-pointer
  LDFLAGS += -fsanitize=address,undefined
endif

TESTS := test_mapping test_hid test_hid_desc test_config test_profile test_guards test_robust test_http test_webui test_json test_json_tree test_bindings

all: $(TESTS)

test_mapping: test_mapping.c ../../src/mapping/mapping.c
	$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS)

test_hid: test_hid.c ../../src/input/hid.c
	$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS)

test_hid_desc: test_hid_desc.c ../../src/input/hid_desc.c
	$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS)

test_config: test_config.c ../../src/config/config.c
	$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS)

test_profile: test_profile.c ../../src/config/config.c ../../src/config/apply.c ../../src/mapping/mapping.c
	$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS)

test_guards: test_guards.c ../../src/mapping/guards.c
	$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS)

test_robust: test_robust.c ../../src/input/hid.c ../../src/config/config.c
	$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS)

test_http: test_http.c ../../src/net/http.c
	$(CC) $(CFLAGS) -pthread -o $@ $^ $(LDFLAGS) -pthread

test_webui: test_webui.c ../../src/net/http.c ../../src/net/webui.c ../../src/app/state.c ../../src/net/json.c ../../src/config/config.c ../../src/config/bindings.c ../../src/common/json_tree.c ../../src/common/notify.c ../../src/common/log.c ../../src/mapping/mapping.c
	$(CC) $(CFLAGS) -pthread -o $@ $^ $(LDFLAGS) -pthread

test_json: test_json.c ../../src/net/json.c
	$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS)

test_json_tree: test_json_tree.c ../../src/common/json_tree.c
	$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS)

test_bindings: test_bindings.c ../../src/config/bindings.c ../../src/common/json_tree.c ../../src/mapping/mapping.c
	$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS)

test: $(TESTS)
	@for t in $(TESTS); do ./$$t || exit 1; done
	@echo "host tests: all OK"

clean:
	rm -f $(TESTS)

.PHONY: all test clean
