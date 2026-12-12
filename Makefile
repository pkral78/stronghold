# Stronghold (1993, SSI) — Dual-Target Modern C++26 3-Layer Build System
#
# Compile-time enforced layers:
#   Layer 1 (src/core/ -> libstronghold_core.a): CORE_CPPFLAGS   (-Iinclude/core -Isrc/plat/fs)
#   Layer 2 (src/render/):                       RENDER_CPPFLAGS (-Iinclude/core -Iinclude/render -Isrc/plat -Isrc/plat/fs)
#   Layer 3 (src/ui/ + src/main.cpp):            UI_CPPFLAGS     (-Iinclude -Iinclude/core -Iinclude/render -Iinclude/ui -Isrc/plat -Isrc/plat/fs)
#
# Targets:
#   make host     -> build/host/strong_test  (macOS/POSIX Clang++ C++26, ASan + UBSan)
#   make dos32    -> build/dos32/STRONG.EXE  (32-bit DOS DJGPP g++ C++26 + CWSDSTUB + AIL/32)
#   make test     -> run C++26 unit tests under Clang++ ASan + UBSan
#   make verify32 -> run headless DOSBox-X 32-bit pixel/save/audio verification
#   make verify   -> run full host + dos32 build, unit tests, host E2E, and DOSBox-X suite
#   make play32   -> launch build/dos32/STRONG.EXE interactively in DOSBox-X
#   make clean    -> remove build/

CORE_CPPFLAGS   := -Iinclude/core -Isrc/plat/fs
RENDER_CPPFLAGS := -Iinclude/core -Iinclude/render -Isrc/plat -Isrc/plat/fs
UI_CPPFLAGS     := -Iinclude -Iinclude/core -Iinclude/render -Iinclude/ui -Isrc/plat -Isrc/plat/fs

HOST_CXX             := clang++
HOST_CORE_CXXFLAGS   := -std=c++26 -Wall -Wextra -Werror -g -O1 \
                        -fsanitize=address,undefined -fno-omit-frame-pointer \
                        $(CORE_CPPFLAGS)
HOST_RENDER_CXXFLAGS := -std=c++26 -Wall -Wextra -Werror -g -O1 \
                        -fsanitize=address,undefined -fno-omit-frame-pointer \
                        $(RENDER_CPPFLAGS)
HOST_CXXFLAGS        := -std=c++26 -Wall -Wextra -Werror -g -O1 \
                        -fsanitize=address,undefined -fno-omit-frame-pointer \
                        $(UI_CPPFLAGS)
HOST_LDFLAGS         := -fsanitize=address,undefined

DOS_CXX             := toolchain/djgpp/bin/i586-pc-msdosdjgpp-g++
DOS_CC              := toolchain/djgpp/bin/i586-pc-msdosdjgpp-gcc
DOS_AR              := toolchain/djgpp/bin/i586-pc-msdosdjgpp-ar
DOS_EXE2COFF        := toolchain/djgpp/bin/i586-pc-msdosdjgpp-exe2coff
DOS_STUB            := toolchain/djgpp/share/cwsdpmi/bin/CWSDSTUB.EXE
JWASM               ?= toolchain/jwasm/jwasm
AIL32_DIR           := toolchain/ail32
DOS_CORE_CXXFLAGS   := -std=c++26 -Wall -Wextra -Werror -O2 -march=i586 $(CORE_CPPFLAGS)
DOS_RENDER_CXXFLAGS := -std=c++26 -Wall -Wextra -Werror -O2 -march=i586 $(RENDER_CPPFLAGS)
DOS_CXXFLAGS        := -std=c++26 -Wall -Wextra -Werror -O2 -march=i586 $(UI_CPPFLAGS)
DOS_LDFLAGS         ?= -s

# Set DOS32_NULL_AUDIO=1 for silent fallback build (no AIL/32 or JWasm required)
DOS32_NULL_AUDIO ?= 0
ifeq ($(DOS32_NULL_AUDIO),1)
DOS32_AUDIO_SRC ?= src/plat/host/plat_audio_null.cpp
DOS_AIL32_OBJS  :=
DOS_CXXFLAGS    += -DSTRONGHOLD_DOS32_NULL_AUDIO
else
DOS32_AUDIO_SRC ?= src/plat/dos/plat_audio_ail32.cpp
DOS_AIL32_OBJS  := build/dos32/obj/ail32/ail32.o build/dos32/obj/ail32/dllload.o
endif

CORE_HEADERS   := $(wildcard include/core/*.hpp src/plat/fs/*.hpp)
RENDER_HEADERS := $(wildcard include/core/*.hpp include/render/*.hpp src/plat/*.hpp src/plat/fs/*.hpp)
HEADERS        := $(wildcard include/*.hpp include/core/*.hpp include/render/*.hpp include/ui/*.hpp src/plat/*.hpp src/plat/fs/*.hpp src/plat/host/*.hpp src/plat/dos/*.hpp)

# Layer 1: Headless Core Engine (compiled strictly with CORE_CPPFLAGS into libstronghold_core.a)
CORE_SRCS := \
	src/core/game_engine.cpp \
	src/core/rng.cpp \
	src/core/data_defs.cpp \
	src/core/data_files.cpp \
	src/core/data_rules.cpp \
	src/core/terrain_query.cpp \
	src/core/core_helpers.cpp \
	src/core/pathfind.cpp \
	src/core/world_gen.cpp \
	src/core/construction.cpp \
	src/core/stronghold_place.cpp \
	src/core/economy.cpp \
	src/core/ai_strategy.cpp \
	src/core/enemy_spawn.cpp \
	src/core/seasons_victory.cpp \
	src/core/save_load.cpp \
	src/core/combat_rules.cpp \
	src/core/battle_entities.cpp \
	src/core/battle_ai.cpp \
	src/core/battle_offscreen.cpp \
	src/core/spells.cpp \
	src/core/unit_mgr.cpp \
	src/core/unit_commands.cpp \
	src/core/sim_orders.cpp

# Layer 2: Read-Only Rendering & Asset Layer (compiled strictly with RENDER_CPPFLAGS, zero ui/)
RENDER_SRCS := \
	src/render/gfx_prim.cpp \
	src/render/gfx_geom.cpp \
	src/render/gfx_rle.cpp \
	src/render/gfx_fli.cpp \
	src/render/lbm_loader.cpp \
	src/render/sprite_blit.cpp \
	src/render/font_render.cpp \
	src/render/palette_fade.cpp \
	src/render/resource.cpp \
	src/render/asset_packer.cpp \
	src/render/manifest_core.cpp \
	src/render/manifest_bldg.cpp \
	src/render/manifest_ui.cpp \
	src/render/unit_anims.cpp \
	src/render/projection.cpp \
	src/render/terrain_3d_renderer.cpp \
	src/render/map_2d_renderer.cpp \
	src/render/render_bldg.cpp \
	src/render/entity_renderer.cpp \
	src/render/hud_renderer.cpp \
	src/render/game_renderer.cpp

# Layer 3: Interactive UI, Audio, Cursor & Composition Root (linked against libstronghold_core.a)
UI_SRCS := \
	src/main.cpp \
	src/ui/ui_controller.cpp \
	src/ui/app_boot.cpp \
	src/ui/mouse_cursor.cpp \
	src/ui/audio.cpp \
	src/ui/config.cpp \
	src/ui/msg_wait.cpp \
	src/ui/cutscene_player.cpp \
	src/ui/fli_player.cpp \
	src/ui/combat_hud_input.cpp \
	src/ui/cmd_controller.cpp \
	src/ui/hud_input.cpp \
	src/ui/ui_dialog.cpp \
	src/ui/ui_kingdom.cpp \
	src/ui/ui_menu.cpp \
	src/ui/ui_unit_card.cpp \
	src/ui/build_select.cpp \
	src/ui/build_menu.cpp \
	src/ui/highscores.cpp \
	src/ui/advisor_help.cpp \
	src/ui/title_demo.cpp \
	src/ui/ui_inspector.cpp

COMMON_SRCS := $(RENDER_SRCS) $(UI_SRCS)

HOST_PLAT_SRCS := \
	src/plat/host/plat_video_host.cpp \
	src/plat/host/plat_input_host.cpp \
	src/plat/host/plat_fs_host.cpp \
	src/plat/host/plat_audio_null.cpp

HOST_SRCS := $(COMMON_SRCS) $(HOST_PLAT_SRCS) \
	src/plat/host/host_driver.cpp

DOS_SRCS := $(COMMON_SRCS) \
	src/plat/dos/plat_video_dos.cpp \
	src/plat/dos/plat_input_dos.cpp \
	src/plat/dos/plat_fs_dos.cpp \
	$(DOS32_AUDIO_SRC)

HOST_CORE_OBJS   := $(patsubst %.cpp,build/host/obj/%.o,$(CORE_SRCS))
DOS_CORE_OBJS    := $(patsubst %.cpp,build/dos32/obj/%.o,$(CORE_SRCS))
HOST_CORE_LIB    := build/host/libstronghold_core.a
DOS_CORE_LIB     := build/dos32/libstronghold_core.a

HOST_RENDER_OBJS := $(patsubst %.cpp,build/host/obj/%.o,$(RENDER_SRCS))
HOST_UI_OBJS     := $(patsubst %.cpp,build/host/obj/%.o,$(UI_SRCS))
HOST_PLAT_OBJS   := $(patsubst %.cpp,build/host/obj/%.o,$(HOST_PLAT_SRCS))
HOST_OBJS        := $(patsubst %.cpp,build/host/obj/%.o,$(HOST_SRCS))
DOS_OBJS         := $(patsubst %.cpp,build/dos32/obj/%.o,$(DOS_SRCS)) $(DOS_AIL32_OBJS)

.PHONY: all host dos32 test verify32 verify play32 clean

all: host dos32

# --- Host target (Clang++ C++26 ASan + UBSan + scripted driver) ---

host: build/host/strong_test

build/host/obj/src/core/%.o: src/core/%.cpp $(CORE_HEADERS)
	@mkdir -p $(dir $@)
	$(HOST_CXX) $(HOST_CORE_CXXFLAGS) -c $< -o $@

$(HOST_CORE_LIB): $(HOST_CORE_OBJS)
	@mkdir -p $(dir $@)
	rm -f $@
	ar rcs $@ $(HOST_CORE_OBJS)

build/host/obj/src/render/%.o: src/render/%.cpp $(RENDER_HEADERS)
	@mkdir -p $(dir $@)
	$(HOST_CXX) $(HOST_RENDER_CXXFLAGS) -c $< -o $@

build/host/obj/%.o: %.cpp $(HEADERS)
	@mkdir -p $(dir $@)
	$(HOST_CXX) $(HOST_CXXFLAGS) -DSTRONGHOLD_HOST_DRIVER -c $< -o $@

build/host/strong_test: $(HOST_OBJS) $(HOST_CORE_LIB)
	@mkdir -p $(dir $@)
	$(HOST_CXX) $(HOST_LDFLAGS) -o $@ $(HOST_OBJS) $(HOST_CORE_LIB)

# --- 32-bit DOS target (DJGPP g++ C++26 + embedded CWSDSTUB) ---

dos32: build/dos32/STRONG.EXE

build/dos32/obj/src/core/%.o: src/core/%.cpp $(CORE_HEADERS)
	@mkdir -p $(dir $@)
	$(DOS_CXX) $(DOS_CORE_CXXFLAGS) -c $< -o $@

$(DOS_CORE_LIB): $(DOS_CORE_OBJS)
	@mkdir -p $(dir $@)
	rm -f $@
	$(DOS_AR) rcs $@ $(DOS_CORE_OBJS)

build/dos32/obj/src/render/%.o: src/render/%.cpp $(RENDER_HEADERS)
	@mkdir -p $(dir $@)
	$(DOS_CXX) $(DOS_RENDER_CXXFLAGS) -c $< -o $@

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

build/dos32/STRONG.EXE: $(DOS_OBJS) $(DOS_CORE_LIB) $(DOS_STUB)
	@mkdir -p $(dir $@)
	$(DOS_CXX) $(DOS_CXXFLAGS) -o build/dos32/strong_raw.exe $(DOS_OBJS) $(DOS_CORE_LIB) $(DOS_LDFLAGS)
	$(DOS_EXE2COFF) build/dos32/strong_raw.exe
	cat $(DOS_STUB) build/dos32/strong_raw > $@.tmp && mv -f $@.tmp $@
	rm -f build/dos32/strong_raw.exe build/dos32/strong_raw

# --- Host C++26 unit tests ---

test: build/tests/test_plat build/tests/test_gfx_rng build/tests/test_dat_load build/tests/test_cursor_sync build/tests/test_core_sim
	build/tests/test_plat
	build/tests/test_gfx_rng
	build/tests/test_dat_load
	build/tests/test_cursor_sync
	build/tests/test_core_sim

verify32: dos32
	python3 tools/verify_dos32.py

verify: host dos32 test
	python3 tests/test_host_e2e.py
	python3 tools/verify_dos32.py

play32: dos32
	tools/run_dosbox32.sh

build/tests/test_plat: tests/test_plat.cpp $(HOST_PLAT_OBJS) $(HOST_CORE_LIB) $(HEADERS)
	@mkdir -p $(dir $@)
	$(HOST_CXX) $(HOST_CXXFLAGS) -o $@ \
		tests/test_plat.cpp \
		$(HOST_PLAT_OBJS) \
		$(HOST_CORE_LIB)

build/tests/test_gfx_rng: tests/test_gfx_rng.cpp build/host/obj/src/render/gfx_prim.o build/host/obj/src/render/gfx_rle.o build/host/obj/src/render/gfx_fli.o $(HOST_PLAT_OBJS) $(HOST_CORE_LIB) $(HEADERS)
	@mkdir -p $(dir $@)
	$(HOST_CXX) $(HOST_CXXFLAGS) -o $@ \
		tests/test_gfx_rng.cpp \
		build/host/obj/src/render/gfx_prim.o build/host/obj/src/render/gfx_rle.o build/host/obj/src/render/gfx_fli.o \
		$(HOST_PLAT_OBJS) \
		$(HOST_CORE_LIB)

build/tests/test_dat_load: tests/test_dat_load.cpp $(HOST_RENDER_OBJS) $(HOST_UI_OBJS) $(HOST_PLAT_OBJS) $(HOST_CORE_LIB) $(HEADERS)
	@mkdir -p $(dir $@)
	$(HOST_CXX) $(HOST_CXXFLAGS) -o $@ \
		tests/test_dat_load.cpp \
		$(HOST_RENDER_OBJS) $(HOST_UI_OBJS) $(HOST_PLAT_OBJS) \
		$(HOST_CORE_LIB)

build/tests/test_cursor_sync: tests/test_cursor_sync.cpp build/host/obj/src/ui/mouse_cursor.o build/host/obj/src/ui/audio.o build/host/obj/src/render/resource.o build/host/obj/src/render/gfx_prim.o build/host/obj/src/render/gfx_rle.o $(HOST_PLAT_OBJS) $(HOST_CORE_LIB) $(HEADERS)
	@mkdir -p $(dir $@)
	$(HOST_CXX) $(HOST_CXXFLAGS) -o $@ \
		tests/test_cursor_sync.cpp \
		build/host/obj/src/ui/mouse_cursor.o build/host/obj/src/ui/audio.o build/host/obj/src/render/resource.o \
		build/host/obj/src/render/gfx_prim.o build/host/obj/src/render/gfx_rle.o \
		$(HOST_PLAT_OBJS) \
		$(HOST_CORE_LIB)

build/tests/obj/plat_fs_host.o: src/plat/host/plat_fs_host.cpp src/plat/host/plat_fs_host.hpp $(CORE_HEADERS)
	@mkdir -p $(dir $@)
	$(HOST_CXX) $(HOST_CORE_CXXFLAGS) -Isrc/plat/host -c $< -o $@

build/tests/test_core_sim: tests/test_core_sim.cpp build/tests/obj/plat_fs_host.o $(HOST_CORE_LIB) $(CORE_HEADERS) src/plat/host/plat_fs_host.hpp
	@mkdir -p $(dir $@)
	$(HOST_CXX) $(HOST_CORE_CXXFLAGS) -Isrc/plat/host -o $@ \
		tests/test_core_sim.cpp \
		build/tests/obj/plat_fs_host.o \
		$(HOST_CORE_LIB)

clean:
	rm -rf build
