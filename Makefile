# Stronghold (1993, SSI) — Dual-Target Portable Flat C11 Build System
#
# Targets:
#   make host   -> build/host/strong_test  (macOS/POSIX Clang, ASan + UBSan)
#   make dos32    -> build/dos32/STRONG.EXE  (32-bit DOS DJGPP GCC + CWSDSTUB)
#   make test     -> run C unit tests under Clang ASan + UBSan
#   make verify32 -> run headless DOSBox-X 32-bit pixel/save verification
#   make play32   -> launch build/dos32/STRONG.EXE interactively in DOSBox-X
#   make clean    -> remove build/

HOST_CC      := clang
HOST_CFLAGS  := -std=c11 -Wall -Wextra -Werror -g -O1 \
                -fsanitize=address,undefined -fno-omit-frame-pointer \
                -Iinclude -Isrc/plat
HOST_LDFLAGS := -fsanitize=address,undefined

DOS_CC       := toolchain/djgpp/bin/i586-pc-msdosdjgpp-gcc
DOS_EXE2COFF := toolchain/djgpp/bin/i586-pc-msdosdjgpp-exe2coff
DOS_STUB     := toolchain/djgpp/share/cwsdpmi/bin/CWSDSTUB.EXE
DOS_CFLAGS   := -std=c11 -Wall -Wextra -Werror -O2 -march=i586 \
                -Iinclude -Isrc/plat
DOS_LDFLAGS  ?=

# Task 9 swaps DOS32_AUDIO_SRC to src/plat/dos/plat_audio_ail32.c (or DOS32_NULL_AUDIO=0)
DOS32_NULL_AUDIO ?= 1
ifeq ($(DOS32_NULL_AUDIO),1)
DOS32_AUDIO_SRC ?= src/plat/host/plat_audio_null.c
else
DOS32_AUDIO_SRC ?= src/plat/dos/plat_audio_ail32.c
endif

HEADERS := $(wildcard include/*.h src/plat/*.h src/plat/host/*.h)

COMMON_SRCS := \
	src/main.c \
	src/res03.c \
	src/globals.c \
	src/farbss.c \
	src/dat12.c \
	src/dat13.c \
	src/dat15.c \
	src/dat16.c \
	src/dat18.c \
	src/rng.c \
	src/gfx_prim.c \
	src/gfx_rle.c \
	src/gfx_fli.c \
	src/ovr01.c \
	src/ovr02.c \
	src/ovr03.c \
	src/ovr04.c \
	src/ovr06.c \
	src/ovr07.c \
	src/ovr08.c \
	src/ovr09.c \
	src/ovr10.c \
	src/ovr11.c \
	src/ovr12.c \
	src/ovr13.c \
	src/ovr14.c \
	src/ovr15.c \
	src/ovr16.c \
	src/ovr17.c \
	src/ovr18.c \
	src/ovr19.c \
	src/ovr20.c \
	src/ovr21.c \
	src/ovr22.c \
	src/ovr23.c \
	src/ovr24.c \
	src/ovr25.c \
	src/ovr26.c \
	src/ovr27.c \
	src/ovr28.c \
	src/ovr29.c \
	src/ovr30.c \
	src/ovr31.c \
	src/ovr33.c \
	src/ovr34.c \
	src/ovr35.c \
	src/ovr36.c \
	src/ovr37.c \
	src/ovr38.c \
	src/ovr39.c \
	src/ovr40.c \
	src/ovr41.c \
	src/ovr42.c \
	src/ovr43.c \
	src/ovr44.c \
	src/ovr45.c \
	src/ovr46.c \
	src/ovr47.c \
	src/ovr48.c \
	src/ovr49.c \
	src/ovr50.c

HOST_SRCS := $(COMMON_SRCS) \
	src/plat/host/plat_video_host.c \
	src/plat/host/plat_input_host.c \
	src/plat/host/plat_fs_host.c \
	src/plat/host/plat_audio_null.c \
	src/plat/host/host_driver.c

DOS_SRCS := $(COMMON_SRCS) \
	src/plat/dos/plat_video_dos.c \
	src/plat/dos/plat_input_dos.c \
	src/plat/dos/plat_fs_dos.c \
	$(DOS32_AUDIO_SRC)

HOST_OBJS := $(patsubst %.c,build/host/obj/%.o,$(HOST_SRCS))
DOS_OBJS  := $(patsubst %.c,build/dos32/obj/%.o,$(DOS_SRCS))

.PHONY: all host dos32 test verify32 play32 clean

all: host dos32

# --- Host target (Clang ASan + UBSan + scripted driver) ---

host: build/host/strong_test

build/host/obj/%.o: %.c $(HEADERS)
	@mkdir -p $(dir $@)
	$(HOST_CC) $(HOST_CFLAGS) -DSTRONGHOLD_HOST_DRIVER -c $< -o $@

build/host/strong_test: $(HOST_OBJS)
	@mkdir -p $(dir $@)
	$(HOST_CC) $(HOST_LDFLAGS) -o $@ $(HOST_OBJS)

# --- 32-bit DOS target (DJGPP GCC + embedded CWSDSTUB) ---

dos32: build/dos32/STRONG.EXE

build/dos32/obj/%.o: %.c $(HEADERS)
	@mkdir -p $(dir $@)
	$(DOS_CC) $(DOS_CFLAGS) -c $< -o $@

build/dos32/STRONG.EXE: $(DOS_OBJS)
	@mkdir -p $(dir $@)
	$(DOS_CC) $(DOS_CFLAGS) -o build/dos32/strong_raw.exe $(DOS_OBJS) $(DOS_LDFLAGS)
	$(DOS_EXE2COFF) build/dos32/strong_raw.exe
	cat $(DOS_STUB) build/dos32/strong_raw > $@
	rm -f build/dos32/strong_raw.exe build/dos32/strong_raw

# --- Host C unit tests ---

test: build/tests/test_plat build/tests/test_gfx_rng build/tests/test_dat_load build/tests/test_cursor_sync
	build/tests/test_plat
	build/tests/test_gfx_rng
	build/tests/test_dat_load
	build/tests/test_cursor_sync

verify32: dos32
	python3 tools/verify_dos32.py

play32: dos32
	tools/run_dosbox32.sh

build/tests/test_plat: tests/test_plat.c src/plat/host/plat_video_host.c src/plat/host/plat_input_host.c src/plat/host/plat_fs_host.c src/plat/host/plat_audio_null.c $(HEADERS)
	@mkdir -p $(dir $@)
	$(HOST_CC) $(HOST_CFLAGS) -o $@ \
		tests/test_plat.c \
		src/plat/host/plat_video_host.c \
		src/plat/host/plat_input_host.c \
		src/plat/host/plat_fs_host.c \
		src/plat/host/plat_audio_null.c

build/tests/test_gfx_rng: tests/test_gfx_rng.c src/rng.c src/gfx_prim.c src/gfx_rle.c src/gfx_fli.c src/plat/host/plat_video_host.c $(HEADERS)
	@mkdir -p $(dir $@)
	$(HOST_CC) $(HOST_CFLAGS) -o $@ \
		tests/test_gfx_rng.c \
		src/rng.c src/gfx_prim.c src/gfx_rle.c src/gfx_fli.c \
		src/plat/host/plat_video_host.c

build/tests/test_dat_load: tests/test_dat_load.c src/ovr17.c src/globals.c src/farbss.c src/dat12.c src/dat13.c src/dat15.c src/dat16.c src/dat18.c src/rng.c src/gfx_prim.c src/plat/host/plat_video_host.c src/plat/host/plat_fs_host.c $(HEADERS)
	@mkdir -p $(dir $@)
	$(HOST_CC) $(HOST_CFLAGS) -o $@ \
		tests/test_dat_load.c \
		src/ovr17.c src/globals.c src/farbss.c \
		src/dat12.c src/dat13.c src/dat15.c src/dat16.c src/dat18.c \
		src/rng.c src/gfx_prim.c \
		src/plat/host/plat_video_host.c \
		src/plat/host/plat_fs_host.c

build/tests/test_cursor_sync: tests/test_cursor_sync.c src/res03.c src/ovr08.c src/ovr10.c src/globals.c src/farbss.c src/dat12.c src/dat13.c src/dat15.c src/dat16.c src/dat18.c src/rng.c src/gfx_prim.c src/gfx_rle.c src/plat/host/plat_video_host.c src/plat/host/plat_input_host.c $(HEADERS)
	@mkdir -p $(dir $@)
	$(HOST_CC) $(HOST_CFLAGS) -o $@ \
		tests/test_cursor_sync.c \
		src/res03.c src/ovr08.c src/ovr10.c \
		src/globals.c src/farbss.c \
		src/dat12.c src/dat13.c src/dat15.c src/dat16.c src/dat18.c \
		src/rng.c src/gfx_prim.c src/gfx_rle.c \
		src/plat/host/plat_video_host.c \
		src/plat/host/plat_input_host.c

clean:
	rm -rf build
