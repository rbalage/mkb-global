# mkb-global payload (S1/S2 + future input loop)
# Build: PS5_PAYLOAD_SDK=/opt/ps5-payload-sdk make
# Shape follows ps5-payload-sdk samples (GPL-3.0).

PS5_HOST ?=
PS5_PORT ?= 9021

ifdef PS5_PAYLOAD_SDK
    include $(PS5_PAYLOAD_SDK)/toolchain/prospero.mk
else
    $(error PS5_PAYLOAD_SDK is undefined — use scripts/build.sh)
endif

ELF  := mkb.elf
ROOT := ..
SRC  := main.c \
        $(ROOT)/app/gta6.c \
        $(ROOT)/app/state.c \
        $(ROOT)/app/title.c \
        $(ROOT)/common/json_tree.c \
        $(ROOT)/common/log.c \
        $(ROOT)/common/notify.c \
        $(ROOT)/config/config.c \
        $(ROOT)/config/apply.c \
        $(ROOT)/config/bindings.c \
        $(ROOT)/mapping/mapping.c \
        $(ROOT)/input/hid.c \
        $(ROOT)/input/hid_desc.c \
        $(ROOT)/input/usb.c \
        $(ROOT)/mapping/guards.c \
        $(ROOT)/net/http.c \
        $(ROOT)/net/json.c \
        $(ROOT)/net/webui.c \
        $(ROOT)/vpad/vpad.c

CFLAGS := -Wall -Wextra -O2 -g -I$(ROOT) -pthread -DMKB_PS5=1
LDLIBS := -L$(PS5_PAYLOAD_SDK)/target/lib -lSceSystemService

all: $(ELF)

$(ELF): $(SRC)
	$(CC) $(CFLAGS) -o $@ $(SRC) $(LDLIBS)

clean:
	rm -f $(ELF)

test: $(ELF)
	@test -n "$(PS5_HOST)" || { echo "set PS5_HOST to your console address"; exit 1; }
	$(PS5_DEPLOY) -h $(PS5_HOST) -p $(PS5_PORT) $^

.PHONY: all clean test
