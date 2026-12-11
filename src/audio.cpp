/*
 * audio.cpp: AudioEngine class backed by IAudio & AssetStore, plus Wave 3-4 wrappers.
 */
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "audio.hpp"
#include "engine_context.hpp"
#include "strong.hpp"
#include "globals.hpp"

namespace stronghold {

namespace {

constexpr size_t count_voc_entries()
{
    size_t n = 0U;
    for (u8 v : AudioEngine::kSndIsVoc) {
        n += (v != 0U) ? 1U : 0U;
    }
    return n;
}

static_assert(count_voc_entries() == 95U, "Expected 95 PCM .VOC entries");
static_assert(AudioEngine::kSoundCount - count_voc_entries() == 43U, "Expected 43 XMIDI .XMI entries");

AudioConfig config_from_game_cfg()
{
    AudioConfig cfg{};
    cfg.enable_dig  = (g_cfg_dig_char != '3' && g_cfg_dig_char != 'B' && g_cfg_dig_char != 'b');
    cfg.enable_midi = (g_cfg_midi_char != '1' && g_cfg_midi_char != '3' && g_cfg_midi_char != '4');
    return cfg;
}

} // namespace

AudioEngine::AudioEngine(IAudio &hw, AssetStore &assets, IInput *input, Rng *rng)
    : hw_(hw)
    , assets_(assets)
    , input_(input)
    , rng_(rng)
{
}

AudioEngine::~AudioEngine()
{
    shutdown();
}

u32 AudioEngine::elapsed_ticks(u32 start_tick) const
{
    u32 now = (input_ != nullptr) ? input_->ticks() : 0U;
    if (start_tick > now) {
        return (now + 0x1800B0UL) - start_tick;
    }
    return now - start_tick;
}

u16 AudioEngine::rand_range(u16 max_val)
{
    if (rng_ != nullptr) {
        return rng_->range(max_val);
    }
    return 0U;
}

void AudioEngine::init(const AudioConfig &cfg)
{
    if (initialized_) {
        return;
    }
    (void)hw_.init(cfg);
    initialized_ = true;
}

void AudioEngine::init_dig(const AudioConfig &cfg)
{
    init(cfg);
    dig_active_ = hw_.has_dig();
}

void AudioEngine::init_midi(const AudioConfig &cfg)
{
    init(cfg);
    sound_active_ = hw_.has_midi();
}

void AudioEngine::shutdown()
{
    if (dig_active_ && hw_.dig_playing()) {
        hw_.stop_dig();
    }
    if (dig_pcm_buf_ != nullptr) {
        assets_.free(dig_pcm_buf_);
        dig_pcm_buf_ = nullptr;
    }
    if (sound_active_ && hw_.midi_playing()) {
        hw_.stop_midi();
    }
    if (midi_xmi_buf_ != nullptr) {
        assets_.free(midi_xmi_buf_);
        midi_xmi_buf_ = nullptr;
    }
    if (initialized_) {
        hw_.shutdown();
        initialized_ = false;
    }
    dig_active_      = false;
    sound_active_    = false;
    midi_loop_track_ = -1;
    dig_loop_track_  = -1;
}

void AudioEngine::poll(bool suppress_msgs)
{
    if (suppress_msgs) {
        if (!any_playing()) {
            play_music(0x2E, 0);
        }
        return;
    }

    if (sound_active_ && midi_loop_track_ != -1 && !any_playing()) {
        play_music(static_cast<u8>(midi_loop_track_), 0);
    }

    if (dig_active_ && dig_loop_track_ != -1 && !hw_.dig_playing()) {
        u8 snd_id = static_cast<u8>(dig_loop_track_);

        if (snd_id == 0x80) {
            snd_id = static_cast<u8>(0x80U + rand_range(3U));
        } else if (snd_id == 0x83) {
            snd_id = static_cast<u8>(0x83U + rand_range(3U));
        } else if (snd_id == 0x76) {
            if (elapsed_ticks(ambient_tick_) < static_cast<u32>(ambient_delay_)) {
                return;
            }
            snd_id = static_cast<u8>(0x76U + rand_range(4U));
            if (std::rand() <= (RAND_MAX / 2)) {
                ambient_delay_ = 0U;
            } else {
                ambient_delay_ = static_cast<u16>(0x80U + rand_range(0x48U));
            }
            ambient_tick_ = (input_ != nullptr) ? input_->ticks() : 0U;
        } else if (snd_id == 0x70) {
            snd_id = static_cast<u8>(0x70U + rand_range(3U));
        } else if (snd_id == 0x86) {
            snd_id = static_cast<u8>(0x86U + rand_range(3U));
        } else if (snd_id == 0x7A) {
            snd_id = static_cast<u8>(0x7AU + rand_range(3U));
        } else if (snd_id == 0x7D) {
            snd_id = static_cast<u8>(0x7DU + rand_range(3U));
        } else if (snd_id == 0x6A) {
            snd_id = static_cast<u8>(0x6AU + rand_range(3U));
        } else if (snd_id == 0x64) {
            snd_id = static_cast<u8>(0x64U + rand_range(3U));
        } else if (snd_id == 0x67) {
            snd_id = static_cast<u8>(0x67U + rand_range(3U));
        } else if (snd_id == 0x5E) {
            snd_id = static_cast<u8>(0x5EU + rand_range(3U));
        } else if (snd_id == 0x61) {
            snd_id = static_cast<u8>(0x5EU + rand_range(6U));
        } else if (snd_id == 0x73) {
            snd_id = static_cast<u8>(0x73U + rand_range(6U));
        } else if (snd_id == 0x6F) {
            snd_id = static_cast<u8>(0x6DU + rand_range(3U));
        }

        play_music(snd_id, 4);
    }
}

u8 AudioEngine::purge(char force)
{
    u8 freed = 0U;

    if (dig_active_ && (force != 0 || !hw_.dig_playing()) && dig_busy_lock_ == 0U) {
        if (hw_.dig_playing()) {
            hw_.stop_dig();
            freed = 1U;
        }
        if (dig_pcm_buf_ != nullptr) {
            assets_.free(dig_pcm_buf_);
            dig_pcm_buf_ = nullptr;
            freed = 1U;
        }
    }

    if (sound_active_ && midi_busy_lock_ == 0U) {
        if (force == 0 && hw_.midi_playing()) {
            return freed;
        }
        if (hw_.midi_playing()) {
            hw_.stop_midi();
            freed = 1U;
        }
        if (midi_xmi_buf_ != nullptr) {
            assets_.free(midi_xmi_buf_);
            midi_xmi_buf_ = nullptr;
            freed = 1U;
        }
    }

    return freed;
}

void AudioEngine::stop_sfx()
{
    if (dig_active_ && hw_.dig_playing()) {
        hw_.stop_dig();
    }
    if (dig_pcm_buf_ != nullptr) {
        assets_.free(dig_pcm_buf_);
        dig_pcm_buf_ = nullptr;
    }
    dig_loop_track_ = -1;
}

void AudioEngine::stop_music()
{
    if (sound_active_ && hw_.midi_playing()) {
        hw_.stop_midi();
    }
    if (midi_xmi_buf_ != nullptr) {
        assets_.free(midi_xmi_buf_);
        midi_xmi_buf_ = nullptr;
    }
    midi_loop_track_ = -1;
}

void AudioEngine::stop_all()
{
    (void)purge(1);
    dig_loop_track_ = -1;
}

bool AudioEngine::any_playing() const
{
    if (dig_active_ && hw_.dig_playing()) {
        return true;
    }
    if (sound_active_ && hw_.midi_playing()) {
        return true;
    }
    return false;
}

bool AudioEngine::midi_playing() const
{
    return sound_active_ && hw_.midi_playing();
}

void AudioEngine::play_sfx(u8 snd_id, i16 mode, u16 pan)
{
    if (snd_id == 0xFFU) {
        return;
    }

    if (snd_id > 0x89U || assets_.snd_entries[snd_id] == nullptr) {
        fatal_error(0x22);
        return;
    }

    if (kSndIsVoc[snd_id] == 0U) {
        play_midi(snd_id, mode);
        return;
    }

    if (sfx_enabled_ == 0U || !dig_active_) {
        return;
    }
    if (last_dig_id_ != snd_id && mode == 1 && hw_.dig_playing()) {
        return;
    }

    while (mode == 2 && hw_.dig_playing()) {
        if (input_ != nullptr) {
            input_->idle();
        }
    }
    if (hw_.dig_playing()) {
        hw_.stop_dig();
    }

    const u8 *blob = static_cast<const u8 *>(
        assets_.load(static_cast<DatEntry *>(assets_.snd_entries[snd_id])));
    if (blob == nullptr) {
        return;
    }

    SoundHdr hdr;
    std::memcpy(&hdr, blob, sizeof(SoundHdr));
    const u32 len = static_cast<u32>(hdr.sndlen);

    if (pan >= 0x3DU && pan <= 0x3FU) {
        pan = 0x3CU;
    } else if (pan >= 0x40U && pan <= 0x42U) {
        pan = 0x43U;
    }
    if (pan > 0x7FU) {
        pan = 0x7FU;
    }

    hw_.play_pcm(blob + sizeof(SoundHdr), len, hdr.frequency, static_cast<u8>(pan));
    hw_.set_pan(static_cast<u8>(pan));

    if (mode == 3) {
        dig_loop_track_ = static_cast<i8>(snd_id);
    }
    last_dig_id_ = snd_id;
}

void AudioEngine::play_music(u8 track, i16 loop_flag)
{
    play_sfx(track, loop_flag, 0x40U);
}

void AudioEngine::play_midi(u8 snd_id, i16 mode)
{
    if (!sound_active_ || music_enabled_ == 0U) {
        return;
    }
    if (last_midi_id_ != snd_id && mode == 1 && hw_.midi_playing()) {
        return;
    }

    while (mode == 2 && hw_.midi_playing()) {
        if (input_ != nullptr) {
            input_->idle();
        }
    }
    hw_.stop_midi();

    const u8 *blob = static_cast<const u8 *>(
        assets_.load(static_cast<DatEntry *>(assets_.snd_entries[snd_id])));
    if (blob == nullptr) {
        return;
    }

    SoundHdr hdr;
    std::memcpy(&hdr, blob, sizeof(SoundHdr));
    hw_.play_xmi(blob + sizeof(SoundHdr), static_cast<u32>(hdr.sndlen), 100U);
    last_midi_id_ = snd_id;
}

i16 AudioEngine::screen_x_to_pan(i16 screen_x)
{
    i32 p = (static_cast<i32>(screen_x) * 127L) / 210L;
    if (p < 0) {
        p = 0;
    }
    if (p > 127L) {
        p = 127L;
    }
    return static_cast<i16>(127 - static_cast<i16>(p));
}

/* =========================================================================
 * Transitional Wave 3-4 free-function forwarding wrappers (removed in Task 5)
 * ========================================================================= */

void audio_poll(void)
{
    engine_ctx().audio.poll(g_suppress_msgs != 0);
}

u8 audio_purge(char force)
{
    return engine_ctx().audio.purge(force);
}

void audio_stop_all(void)
{
    if (g_suppress_msgs == 0) {
        engine_ctx().audio.stop_all();
    }
}

i16 audio_any_playing(void)
{
    return engine_ctx().audio.any_playing() ? 1 : 0;
}

u8 audio_midi_playing(void)
{
    return engine_ctx().audio.midi_playing() ? 1U : 0U;
}

void audio_play_sfx_pan(u8 snd_id, i16 mode, u16 pan)
{
    if (g_suppress_msgs != 0 || snd_id == 0xFFU) {
        return;
    }
    engine_ctx().audio.play_sfx(snd_id, mode, pan);
}

void audio_play_music(u8 track, i16 loop_flag)
{
    audio_play_sfx_pan(track, loop_flag, 0x40U);
}

void audio_play_midi(u8 snd_id, i16 mode)
{
    engine_ctx().audio.play_midi(snd_id, mode);
}

void audio_init_dig(void)
{
    engine_ctx().audio.init_dig(config_from_game_cfg());
}

void audio_init_midi(void)
{
    engine_ctx().audio.init_midi(config_from_game_cfg());
}

i16 audio_screen_x_to_pan(i16 *screen_x)
{
    return AudioEngine::screen_x_to_pan(*screen_x);
}

} // namespace stronghold
