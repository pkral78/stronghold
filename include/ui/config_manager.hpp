#pragma once

/*
 * config_manager.hpp: Startup configuration (strong.sav/game.cfg) & audio selector state.
 */

#include "types.hpp"
#include "plat_audio.hpp"

namespace stronghold {

class UiController;

class ConfigManager {
public:
    explicit ConfigManager(UiController &ui) noexcept
        : ui_(ui)
    {
    }

    ~ConfigManager() = default;

    ConfigManager(const ConfigManager &) = delete;
    ConfigManager &operator=(const ConfigManager &) = delete;
    ConfigManager(ConfigManager &&) = delete;
    ConfigManager &operator=(ConfigManager &&) = delete;

    AudioConfig audio_config() const noexcept
    {
        AudioConfig cfg{};
        if (force_audio_override) {
            cfg.enable_dig  = default_audio_enabled;
            cfg.enable_midi = default_audio_enabled;
            return cfg;
        }
        cfg.enable_dig  = (cfg_dig_char != '3' && cfg_dig_char != 'B' && cfg_dig_char != 'b');
        cfg.enable_midi = (cfg_midi_char != '1' && cfg_midi_char != '3' && cfg_midi_char != '4');
        return cfg;
    }

    int  file_create(const char *path);
    int  file_open(const char *path);
    u8   file_exists(const char *path);
    u8   write(char dig_ch, char midi_ch, char irq_ch);
    char read_char(int fd);
    static u8 valid_path_char(char *buf, char ch);
    void read_path_line(char *buf);
    u8   find_or_prompt();
    void detect_env();
    static void check_memory();

    char cfg_irq_char  = 0;
    char cfg_midi_char = 0;
    char cfg_dig_char  = 0;
    char orig_cwd[80]{};
    bool skip_interactive_prompt = false;
    bool default_audio_enabled   = true;
    bool force_audio_override    = false;

private:
    UiController &ui_;
};

} // namespace stronghold
