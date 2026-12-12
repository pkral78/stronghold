#pragma once

/*
 * AudioEngine: digital PCM (.VOC) and XMIDI (.XMI) playback manager backed by
 * IAudio and AssetStore.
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
    static constexpr size_t kSoundCount = AssetStore::kSoundCount;

    /* Manifest file IDs & VOC flags live on AssetStore (zero audio.hpp in render/) */
    static constexpr const auto &kSndFileIds = AssetStore::kSndFileIds;
    static constexpr const auto &kSndIsVoc   = AssetStore::kSndIsVoc;

    AudioEngine(IAudio &hw, AssetStore &assets, IInput *input = nullptr,
                IFatalHandler *fatal = nullptr);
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
    [[noreturn]] void trigger_fatal(int err) const;
    u32 elapsed_ticks(u32 start_tick) const;
    u16 rand_range(u16 max_val);

    IAudio        &hw_;
    AssetStore    &assets_;
    IInput        *input_ = nullptr;
    IFatalHandler *fatal_ = nullptr;
    Rng            audio_rng_{};

    bool initialized_     = false;
    u8   sfx_enabled_     = 0U;
    u8   music_enabled_   = 0U;
    bool sound_active_    = false;
    bool dig_active_      = false;
    i8   midi_loop_track_ = -1;
    i8   dig_loop_track_  = -1;
    u8   last_dig_id_     = 0U;
    u8   last_midi_id_    = 0U;
    u32  ambient_tick_    = 0U;
    u16  ambient_delay_   = 0U;
};

} // namespace stronghold
