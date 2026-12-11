#pragma once

/*
 * Audio & music manager class and transitional forwarding prototypes (src/audio.cpp).
 */

#include <array>
#include <cstddef>

#include "types.hpp"
#include "platform.hpp"
#include "asset_store.hpp"
#include "rng.hpp"

namespace stronghold {

class AudioEngine {
public:
    static constexpr size_t kSoundCount = 138U;

    /* Manifest file IDs for all 138 .VOC / .XMI audio resources */
    static constexpr std::array<i16, kSoundCount> kSndFileIds = {
         18,  19,  20,  21,  22,  24,  25,  59,  66,  67,  68,  69,
         70,  71,  72,  73,  74,  75, 103, 104, 105, 106, 107, 108,
        109, 110, 111, 112, 113, 114, 136, 163, 204, 205, 206, 207,
        208, 209, 210, 211, 212, 213, 214, 215, 216, 217, 218, 223,
        227, 262, 254, 233, 235, 239, 239, 239, 239, 229, 230, 222,
        228, 231, 232, 279, 280, 253, 285, 286, 287, 239, 239, 268,
        269, 270, 271, 272, 273, 244, 245, 246, 247, 248, 249, 297,
        298, 226, 325, 297, 297, 334, 335, 336, 239, 338, 339, 340,
        341, 342, 343, 344, 345, 346, 347, 348, 349, 350, 351, 352,
        353, 354, 355, 356, 357, 358, 359, 360, 361, 362, 363, 364,
        365, 366, 367, 368, 369, 370, 371, 372, 373, 374, 375, 376,
        377, 378, 379, 380, 381, 418
    };

    /* 1 = PCM .VOC (95 entries), 0 = XMIDI .XMI (43 entries) */
    static constexpr std::array<u8, kSoundCount> kSndIsVoc = {
        0, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 1, 1,
        1, 1, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1,
        1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
        1, 1, 1, 1, 1, 1, 0, 0, 0, 1, 1, 1,
        1, 1, 1, 1, 1, 0, 0, 0, 0, 0, 0, 0,
        0, 1, 0, 0, 0, 0, 0, 1, 1, 1, 1, 1,
        1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
        1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
        1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
        1, 1, 1, 1, 1, 1
    };

    AudioEngine(IAudio &hw, AssetStore &assets, IInput *input = nullptr, Rng *rng = nullptr);
    ~AudioEngine();

    AudioEngine(const AudioEngine &) = delete;
    AudioEngine &operator=(const AudioEngine &) = delete;
    AudioEngine(AudioEngine &&) = delete;
    AudioEngine &operator=(AudioEngine &&) = delete;

    void init(const AudioConfig &cfg);
    void init_dig(const AudioConfig &cfg);
    void init_midi(const AudioConfig &cfg);
    void shutdown();

    void poll(bool suppress_msgs = false);
    u8   purge(char force);
    void stop_all();
    void stop_sfx();
    void stop_music();
    bool any_playing() const;
    bool midi_playing() const;

    void play_sfx(u8 snd_id, i16 mode = 0, u16 pan = 0x40);
    void play_music(u8 track, i16 loop_flag = 0);
    void play_midi(u8 snd_id, i16 mode = 0);

    static i16 screen_x_to_pan(i16 screen_x);

    u8   sfx_enabled() const { return sfx_enabled_; }
    void set_sfx_enabled(u8 v) { sfx_enabled_ = v; }
    u8   music_enabled() const { return music_enabled_; }
    void set_music_enabled(u8 v) { music_enabled_ = v; }
    bool sound_active() const { return sound_active_; }
    bool dig_active() const { return dig_active_; }
    i8   midi_loop_track() const { return midi_loop_track_; }
    void set_midi_loop_track(i8 track) { midi_loop_track_ = track; }
    i8   dig_loop_track() const { return dig_loop_track_; }
    void set_dig_loop_track(i8 track) { dig_loop_track_ = track; }

private:
    u32 elapsed_ticks(u32 start_tick) const;
    u16 rand_range(u16 max_val);

    IAudio     &hw_;
    AssetStore &assets_;
    IInput     *input_ = nullptr;
    Rng        *rng_   = nullptr;

    bool  initialized_     = false;
    u8    sfx_enabled_     = 0U;
    u8    music_enabled_   = 0U;
    bool  sound_active_    = false;
    bool  dig_active_      = false;
    u8    dig_busy_lock_   = 0U;
    u8    midi_busy_lock_  = 0U;
    i8    midi_loop_track_ = -1;
    i8    dig_loop_track_  = -1;
    u8    last_dig_id_     = 0U;
    u8    last_midi_id_    = 0U;
    u32   ambient_tick_    = 0U;
    u16   ambient_delay_   = 0U;
    void *dig_pcm_buf_     = nullptr;
    void *midi_xmi_buf_    = nullptr;
};

/* Transitional Wave 3-4 free-function forwarding wrappers (removed in Task 5) */
void audio_poll(void);
u8   audio_purge(char force);
void audio_stop_all(void);
i16  audio_any_playing(void);
u8   audio_midi_playing(void);
void audio_play_sfx_pan(u8 snd_id, i16 mode, u16 pan);
void audio_play_music(u8 track, i16 loop_flag);
void audio_play_midi(u8 snd_id, i16 mode);
void audio_init_dig(void);
void audio_init_midi(void);
i16  audio_screen_x_to_pan(i16 *screen_x);

} // namespace stronghold
