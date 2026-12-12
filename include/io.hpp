#pragma once

/*
 * File I/O, setup/config, demo save loader, and UI-layer asset bootstrap prototypes.
 * Pure STRONG.DAT manifest/packer APIs live in include/render/gfx.hpp.
 */

#include "types.hpp"
#include "game_types.hpp"
#include "asset_types.hpp"

namespace stronghold {

class GameApp;

/* Demo world loader & runtime graphics/cursor bootstrap (src/app_boot.cpp) */
u8   save_load_demo_world(GameApp &app);
void assets_init_gfx(GameApp &app);

/* Debug DAT stats dump (src/hud_input.cpp) */
void packer_dump_lru_lists(GameApp &app);

/* Setup / config (src/config.cpp) */
int  cfg_file_create(GameApp &app, const char *path);
int  cfg_file_open(GameApp &app, const char *path);
u8   cfg_file_exists(GameApp &app, const char *path);
u8   cfg_write(GameApp &app, char dig_ch, char midi_ch, char irq_ch);
char cfg_read_char(GameApp &app, int fd);
u8   cfg_valid_path_char(char *buf, char ch);
void cfg_read_path_line(GameApp &app, char *buf);
u8   cfg_find_or_prompt(GameApp &app);
void cfg_detect_env(GameApp &app);
void cfg_check_memory(void);

} // namespace stronghold
