# Stronghold (1993, SSI) — Dual-Target Modern C++26 Build System
#
# Targets:
#   make host     -> build/host/strong_test  (macOS/POSIX Clang++ C++26, ASan + UBSan)
#   make dos32    -> build/dos32/STRONG.EXE  (32-bit DOS DJGPP g++ C++26 + CWSDSTUB + AIL/32)
#   make test     -> run C++26 unit tests under Clang++ ASan + UBSan
#   make verify32 -> run headless DOSBox-X 32-bit pixel/save/audio verification
#   make verify   -> run full host + dos32 build, unit tests, host E2E, and DOSBox-X suite
#   make play32   -> launch build/dos32/STRONG.EXE interactively in DOSBox-X
#   make clean    -> remove build/

HOST_CXX      := clang++
HOST_CXXFLAGS := -std=c++26 -Wall -Wextra -Werror -g -O1 \
                 -fsanitize=address,undefined -fno-omit-frame-pointer \
                 -Iinclude -Isrc/plat
HOST_LDFLAGS  := -fsanitize=address,undefined

DOS_CXX       := toolchain/djgpp/bin/i586-pc-msdosdjgpp-g++
DOS_CC        := toolchain/djgpp/bin/i586-pc-msdosdjgpp-gcc
DOS_EXE2COFF  := toolchain/djgpp/bin/i586-pc-msdosdjgpp-exe2coff
DOS_STUB      := toolchain/djgpp/share/cwsdpmi/bin/CWSDSTUB.EXE
JWASM         ?= toolchain/jwasm/jwasm
AIL32_DIR     := toolchain/ail32
DOS_CXXFLAGS  := -std=c++26 -Wall -Wextra -Werror -O2 -march=i586 \
                 -Iinclude -Isrc/plat
DOS_LDFLAGS   ?= -s

# Set DOS32_NULL_AUDIO=1 for silent fallback build (no AIL/32 or JWasm required)
DOS32_NULL_AUDIO ?= 0
ifeq ($(DOS32_NULL_AUDIO),1)
DOS32_AUDIO_SRC ?= src/plat/host/plat_audio_null.cpp
DOS_AIL32_OBJS  :=
else
DOS32_AUDIO_SRC ?= src/plat/dos/plat_audio_ail32.cpp
DOS_AIL32_OBJS  := build/dos32/obj/ail32/ail32.o build/dos32/obj/ail32/dllload.o
endif

HEADERS := $(wildcard include/*.hpp src/plat/*.hpp src/plat/host/*.hpp src/plat/dos/*.hpp)

COMMON_SRCS := \
	src/main.cpp \
	src/globals.cpp \
	src/data_defs.cpp \
	src/data_files.cpp \
	src/data_rules.cpp \
	src/rng.cpp \
	src/gfx_prim.cpp \
	src/gfx_rle.cpp \
	src/gfx_fli.cpp \
	src/gfx_geom.cpp \
	src/mouse_cursor.cpp \
	src/font_msg.cpp \
	src/lbm_loader.cpp \
	src/sprite_blit.cpp \
	src/render_3d.cpp \
	src/render_2d.cpp \
	src/cutscene_fade.cpp \
	src/video_fli.cpp \
	src/audio.cpp \
	src/resource.cpp \
	src/save_load.cpp \
	src/config.cpp \
	src/asset_packer.cpp \
	src/manifest_core.cpp \
	src/manifest_bldg.cpp \
	src/manifest_ui.cpp \
	src/world_gen.cpp \
	src/sim_orders.cpp \
	src/unit_mgr.cpp \
	src/entity_anim.cpp \
	src/stronghold_place.cpp \
	src/economy.cpp \
	src/construction.cpp \
	src/battle_offscreen.cpp \
	src/ai_strategy.cpp \
	src/pathfind.cpp \
	src/spells.cpp \
	src/enemy_spawn.cpp \
	src/visibility_cmd.cpp \
	src/seasons_victory.cpp \
	src/combat_hud.cpp \
	src/battle_ai.cpp \
	src/hud_input.cpp \
	src/ui_dialog.cpp \
	src/ui_kingdom.cpp \
	src/ui_menu.cpp \
	src/ui_unit_card.cpp \
	src/build_select.cpp \
	src/build_menu.cpp \
	src/highscores.cpp \
	src/advisor_help.cpp \
	src/title_demo.cpp \
	src/ui_inspector.cpp

HOST_SRCS := $(COMMON_SRCS) \
	src/plat/host/plat_video_host.cpp \
	src/plat/host/plat_input_host.cpp \
	src/plat/host/plat_fs_host.cpp \
	src/plat/host/plat_audio_null.cpp \
	src/plat/host/host_driver.cpp

DOS_SRCS := $(COMMON_SRCS) \
	src/plat/dos/plat_video_dos.cpp \
	src/plat/dos/plat_input_dos.cpp \
	src/plat/dos/plat_fs_dos.cpp \
	$(DOS32_AUDIO_SRC)

HOST_OBJS := $(patsubst %.cpp,build/host/obj/%.o,$(HOST_SRCS))
DOS_OBJS  := $(patsubst %.cpp,build/dos32/obj/%.o,$(DOS_SRCS)) $(DOS_AIL32_OBJS)

.PHONY: all host dos32 test verify32 verify play32 clean

all: host dos32

# --- Host target (Clang++ C++26 ASan + UBSan + scripted driver) ---

host: build/host/strong_test

build/host/obj/%.o: %.cpp $(HEADERS)
	@mkdir -p $(dir $@)
	$(HOST_CXX) $(HOST_CXXFLAGS) -DSTRONGHOLD_HOST_DRIVER -c $< -o $@

build/host/strong_test: $(HOST_OBJS)
	@mkdir -p $(dir $@)
	$(HOST_CXX) $(HOST_LDFLAGS) -o $@ $(HOST_OBJS)

# --- 32-bit DOS target (DJGPP g++ C++26 + embedded CWSDSTUB) ---

dos32: build/dos32/STRONG.EXE

build/dos32/obj/src/plat/dos/plat_audio_ail32.o: src/plat/dos/plat_audio_ail32.cpp $(HEADERS) $(AIL32_DIR)/ail32.h $(AIL32_DIR)/dll.h
	@mkdir -p $(dir $@)
	$(DOS_CXX) $(DOS_CXXFLAGS) -DDPMI -I$(AIL32_DIR) -c $< -o $@

build/dos32/obj/ail32/dllload.o: $(AIL32_DIR)/dllload.c $(AIL32_DIR)/dll.h
	@mkdir -p $(dir $@)
	$(DOS_CC) -O2 -march=i586 -fpack-struct=2 -DDPMI -I$(AIL32_DIR) -c $< -o $@

build/dos32/obj/ail32/ail32.o: $(AIL32_DIR)/ail32.asm $(AIL32_DIR)/ail32.inc $(AIL32_DIR)/386.mac
	@mkdir -p $(dir $@)
	$(JWASM) -q -djgpp -DDPMI -DDJGPP -I$(AIL32_DIR) -Fo$@ $<

build/dos32/obj/%.o: %.cpp $(HEADERS)
	@mkdir -p $(dir $@)
	$(DOS_CXX) $(DOS_CXXFLAGS) -c $< -o $@

build/dos32/STRONG.EXE: $(DOS_OBJS) $(DOS_STUB)
	@mkdir -p $(dir $@)
	$(DOS_CXX) $(DOS_CXXFLAGS) -o build/dos32/strong_raw.exe $(DOS_OBJS) $(DOS_LDFLAGS)
	$(DOS_EXE2COFF) build/dos32/strong_raw.exe
	cat $(DOS_STUB) build/dos32/strong_raw > $@.tmp && mv -f $@.tmp $@
	rm -f build/dos32/strong_raw.exe build/dos32/strong_raw

# --- Host C++26 unit tests ---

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

build/tests/test_plat: tests/test_plat.cpp src/plat/host/plat_video_host.cpp src/plat/host/plat_input_host.cpp src/plat/host/plat_fs_host.cpp src/plat/host/plat_audio_null.cpp $(HEADERS)
	@mkdir -p $(dir $@)
	$(HOST_CXX) $(HOST_CXXFLAGS) -o $@ \
		tests/test_plat.cpp \
		src/plat/host/plat_video_host.cpp \
		src/plat/host/plat_input_host.cpp \
		src/plat/host/plat_fs_host.cpp \
		src/plat/host/plat_audio_null.cpp

build/tests/test_gfx_rng: tests/test_gfx_rng.cpp src/rng.cpp src/gfx_prim.cpp src/gfx_rle.cpp src/gfx_fli.cpp src/plat/host/plat_video_host.cpp $(HEADERS)
	@mkdir -p $(dir $@)
	$(HOST_CXX) $(HOST_CXXFLAGS) -o $@ \
		tests/test_gfx_rng.cpp \
		src/rng.cpp src/gfx_prim.cpp src/gfx_rle.cpp src/gfx_fli.cpp \
		src/plat/host/plat_video_host.cpp

build/tests/test_dat_load: tests/test_dat_load.cpp src/resource.cpp src/globals.cpp src/data_defs.cpp src/data_files.cpp src/data_rules.cpp src/rng.cpp src/gfx_prim.cpp src/plat/host/plat_video_host.cpp src/plat/host/plat_fs_host.cpp $(HEADERS)
	@mkdir -p $(dir $@)
	$(HOST_CXX) $(HOST_CXXFLAGS) -o $@ \
		tests/test_dat_load.cpp \
		src/resource.cpp src/globals.cpp \
		src/data_defs.cpp src/data_files.cpp src/data_rules.cpp \
		src/rng.cpp src/gfx_prim.cpp \
		src/plat/host/plat_video_host.cpp \
		src/plat/host/plat_fs_host.cpp

build/tests/test_cursor_sync: tests/test_cursor_sync.cpp src/mouse_cursor.cpp src/render_3d.cpp src/globals.cpp src/data_defs.cpp src/data_files.cpp src/data_rules.cpp src/rng.cpp src/gfx_prim.cpp src/gfx_rle.cpp src/plat/host/plat_video_host.cpp src/plat/host/plat_input_host.cpp $(HEADERS)
	@mkdir -p $(dir $@)
	$(HOST_CXX) $(HOST_CXXFLAGS) -o $@ \
		tests/test_cursor_sync.cpp \
		src/mouse_cursor.cpp src/render_3d.cpp \
		src/globals.cpp \
		src/data_defs.cpp src/data_files.cpp src/data_rules.cpp \
		src/rng.cpp src/gfx_prim.cpp src/gfx_rle.cpp \
		src/plat/host/plat_video_host.cpp \
		src/plat/host/plat_input_host.cpp

clean:
	rm -rf build
