# mkb-global S0 probe
# Build: PS5_PAYLOAD_SDK=/opt/ps5-payload-sdk make
# The Makefile shape follows ps5-payload-sdk samples/hello_world (GPL-3.0).

PS5_HOST ?=
PS5_PORT ?= 9021

ifdef PS5_PAYLOAD_SDK
    include $(PS5_PAYLOAD_SDK)/toolchain/prospero.mk
else
    $(error PS5_PAYLOAD_SDK is undefined — use scripts/build.sh)
endif

ELF := mkb-probe.elf
CFLAGS := -Wall -Wextra -O2 -g

all: $(ELF)

$(ELF): main.c
	$(CC) $(CFLAGS) -o $@ $^

clean:
	rm -f $(ELF)

test: $(ELF)
	@test -n "$(PS5_HOST)" || { echo "set PS5_HOST to your console address"; exit 1; }
	$(PS5_DEPLOY) -h $(PS5_HOST) -p $(PS5_PORT) $^

.PHONY: all clean test
