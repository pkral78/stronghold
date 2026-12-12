#pragma once

/*
 * cutscene_player.hpp: Interactive VGA palette cross-fades & 5-layer parallax
 *                      promotion/victory/defeat cutscene player.
 */

#include "types.hpp"
#include "asset_types.hpp"

namespace stronghold {

class UiController;

class CutscenePlayer {
public:
    explicit CutscenePlayer(UiController &ui) noexcept
        : ui_(ui)
    {
    }

    ~CutscenePlayer() = default;

    CutscenePlayer(const CutscenePlayer &) = delete;
    CutscenePlayer &operator=(const CutscenePlayer &) = delete;
    CutscenePlayer(CutscenePlayer &&) = delete;
    CutscenePlayer &operator=(CutscenePlayer &&) = delete;

    void draw_banner_line(const char *text, const char *short_text, u8 line, u8 color);
    void fade_out_palette(u8 *pal);
    void fade_in_palette(u8 *pal);
    void fade_game_palette(i16 dir);
    void draw_parallax(u8 scene, i16 scroll_x, RectBuf *rect);
    void flush_input();
    u8   show_promotion(i16 scene_arg, const char *lord_name, const char *title, u8 mode);

private:
    UiController &ui_;
};

} // namespace stronghold
