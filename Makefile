# Stronghold (1993, SSI) — Dual-Target Portable Flat C11 Build System
#
# Targets:
#   make host     -> build/host/strong_test  (macOS/POSIX Clang, ASan + UBSan)
#   make dos32    -> build/dos32/STRONG.EXE  (32-bit DOS DJGPP GCC + CWSDSTUB + AIL/32)
#   make test     -> run C unit tests under Clang ASan + UBSan
#   make verify32 -> run headless DOSBox-X 32-bit pixel/save/audio verification
#   make verify   -> run full host + dos32 build, unit tests, host E2E, and DOSBox-X suite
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
JWASM        ?= toolchain/jwasm/jwasm
AIL32_DIR    := toolchain/ail32
DOS_CFLAGS   := -std=c11 -Wall -Wextra -Werror -O2 -march=i586 \
                -Iinclude -Isrc/plat
DOS_LDFLAGS  ?=

# Set DOS32_NULL_AUDIO=1 for silent fallback build (no AIL/32 or JWasm required)
DOS32_NULL_AUDIO ?= 0
ifeq ($(DOS32_NULL_AUDIO),1)
DOS32_AUDIO_SRC ?= src/plat/host/plat_audio_null.c
DOS_AIL32_OBJS  :=
else
DOS32_AUDIO_SRC ?= src/plat/dos/plat_audio_ail32.c
DOS_AIL32_OBJS  := build/dos32/obj/ail32/ail32.o build/dos32/obj/ail32/dllload.o
endif

HEADERS := $(wildcard include/*.h src/plat/*.h src/plat/host/*.h src/plat/dos/*.h)

COMMON_SRCS := \
	src/main.c \
	src/globals.c \
	src/data_defs.c \
	src/data_files.c \
	src/data_rules.c \
	src/rng.c \
	src/gfx_prim.c \
	src/gfx_rle.c \
	src/gfx_fli.c \
	src/gfx_geom.c \
	src/mouse_cursor.c \
	src/font_msg.c \
	src/lbm_loader.c \
	src/sprite_blit.c \
	src/render_3d.c \
	src/render_2d.c \
	src/cutscene_fade.c \
	src/video_fli.c \
	src/audio.c \
	src/resource.c \
	src/save_load.c \
	src/config.c \
	src/asset_packer.c \
	src/manifest_core.c \
	src/manifest_bldg.c \
	src/manifest_ui.c \
	src/world_gen.c \
	src/sim_orders.c \
	src/unit_mgr.c \
	src/entity_anim.c \
	src/stronghold_place.c \
	src/economy.c \
	src/construction.c \
	src/battle_offscreen.c \
	src/ai_strategy.c \
	src/pathfind.c \
	src/spells.c \
	src/enemy_spawn.c \
	src/visibility_cmd.c \
	src/seasons_victory.c \
	src/combat_hud.c \
	src/battle_ai.c \
	src/hud_input.c \
	src/ui_dialog.c \
	src/ui_kingdom.c \
	src/ui_menu.c \
	src/ui_unit_card.c \
	src/build_select.c \
	src/build_menu.c \
	src/highscores.c \
	src/advisor_help.c \
	src/title_demo.c \
	src/ui_inspector.c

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
DOS_OBJS  := $(patsubst %.c,build/dos32/obj/%.o,$(DOS_SRCS)) $(DOS_AIL32_OBJS)

.PHONY: all host dos32 test verify32 verify play32 clean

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

build/dos32/obj/src/plat/dos/plat_audio_ail32.o: src/plat/dos/plat_audio_ail32.c $(HEADERS) $(AIL32_DIR)/ail32.h $(AIL32_DIR)/dll.h
	@mkdir -p $(dir $@)
	$(DOS_CC) $(DOS_CFLAGS) -DDPMI -I$(AIL32_DIR) -c $< -o $@

build/dos32/obj/ail32/dllload.o: $(AIL32_DIR)/dllload.c $(AIL32_DIR)/dll.h
	@mkdir -p $(dir $@)
	$(DOS_CC) -O2 -march=i586 -fpack-struct=2 -DDPMI -I$(AIL32_DIR) -c $< -o $@

build/dos32/obj/ail32/ail32.o: $(AIL32_DIR)/ail32.asm $(AIL32_DIR)/ail32.inc $(AIL32_DIR)/386.mac
	@mkdir -p $(dir $@)
	$(JWASM) -q -djgpp -DDPMI -DDJGPP -I$(AIL32_DIR) -Fo$@ $<

build/dos32/obj/%.o: %.c $(HEADERS)
	@mkdir -p $(dir $@)
	$(DOS_CC) $(DOS_CFLAGS) -c $< -o $@

build/dos32/STRONG.EXE: $(DOS_OBJS) $(DOS_STUB)
	@mkdir -p $(dir $@)
	$(DOS_CC) $(DOS_CFLAGS) -o build/dos32/strong_raw.exe $(DOS_OBJS) $(DOS_LDFLAGS)
	$(DOS_EXE2COFF) build/dos32/strong_raw.exe
	cat $(DOS_STUB) build/dos32/strong_raw > $@.tmp && mv -f $@.tmp $@
	rm -f build/dos32/strong_raw.exe build/dos32/strong_raw

# --- Host C unit tests ---

test: build/tests/test_plat build/tests/test_gfx_rng build/tests/test_dat_load build/tests/test_cursor_sync
	build/tests/test_plat
	build/tests/test_gfx_rng
	build/tests/test_dat_load
	build/tests/test_cursor_sync

verify32: dos32
	python3 tools/verify_dos32.py

verify: host dos32 test
	python3 tests/test_host_e2e.py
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

build/tests/test_dat_load: tests/test_dat_load.c src/resource.c src/globals.c src/data_defs.c src/data_files.c src/data_rules.c src/rng.c src/gfx_prim.c src/plat/host/plat_video_host.c src/plat/host/plat_fs_host.c $(HEADERS)
	@mkdir -p $(dir $@)
	$(HOST_CC) $(HOST_CFLAGS) -o $@ \
		tests/test_dat_load.c \
		src/resource.c src/globals.c \
		src/data_defs.c src/data_files.c src/data_rules.c \
		src/rng.c src/gfx_prim.c \
		src/plat/host/plat_video_host.c \
		src/plat/host/plat_fs_host.c

build/tests/test_cursor_sync: tests/test_cursor_sync.c src/mouse_cursor.c src/render_3d.c src/globals.c src/data_defs.c src/data_files.c src/data_rules.c src/rng.c src/gfx_prim.c src/gfx_rle.c src/plat/host/plat_video_host.c src/plat/host/plat_input_host.c $(HEADERS)
	@mkdir -p $(dir $@)
	$(HOST_CC) $(HOST_CFLAGS) -o $@ \
		tests/test_cursor_sync.c \
		src/mouse_cursor.c src/render_3d.c \
		src/globals.c \
		src/data_defs.c src/data_files.c src/data_rules.c \
		src/rng.c src/gfx_prim.c src/gfx_rle.c \
		src/plat/host/plat_video_host.c \
		src/plat/host/plat_input_host.c

clean:
	rm -rf build
