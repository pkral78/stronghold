#pragma once

/*
 * app_bootstrap.hpp: Application bootstrap, directory setup, config loading,
 *                    manual copy-protection check, asset gfx init & demo loader.
 */

#include "types.hpp"

namespace stronghold {

class UiController;

class AppBootstrap {
public:
    explicit AppBootstrap(UiController &ui) noexcept
        : ui_(ui)
    {
    }

    ~AppBootstrap() = default;

    AppBootstrap(const AppBootstrap &) = delete;
    AppBootstrap &operator=(const AppBootstrap &) = delete;
    AppBootstrap(AppBootstrap &&) = delete;
    AppBootstrap &operator=(AppBootstrap &&) = delete;

    char *replace_fname(char *path, const char *fname);
    static char *strip_slash(char *path);
    static char *add_slash(char *path);
    static void  cleanup(char *path);

    void setup_dirs();
    void enable_mouse();
    void load_config();
    void init();
    void alloc_world();
    void free_temp_buffers();
    void check_manual();
    u8   load_demo_world();
    void init_gfx_ui();

    u8          cp_passed = 0U;
    const char *argv0     = "";
    const char *argv1     = "";

private:
    UiController &ui_;
};

} // namespace stronghold
