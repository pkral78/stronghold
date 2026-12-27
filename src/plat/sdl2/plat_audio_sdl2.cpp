/*
 * plat_audio_sdl2.cpp: Native SDL2 IAudio backend — mixes 8-bit unsigned mono
 *                      PCM (.VOC) with linear resampling & stereo pan alongside
 *                      OPL3 FM XMIDI (.XMI) playback via libADLMIDI.
 */
#include "plat_sdl2.hpp"

#include <algorithm>
#include <cstring>

#ifdef STRONGHOLD_HAVE_ADLMIDI
#include <adlmidi.h>
#endif

namespace stronghold {

namespace {

constexpr int kSampleRate = 44100;
constexpr Uint16 kBufferSamples = 1024U;

i16 clamp_s16(i32 v) noexcept
{
    if (v < -32768) return -32768;
    if (v >  32767) return  32767;
    return static_cast<i16>(v);
}

} // namespace

SdlAudio::~SdlAudio()
{
    shutdown();
}

void SDLCALL SdlAudio::audio_callback(void *userdata, Uint8 *stream, int len)
{
    auto *self = static_cast<SdlAudio *>(userdata);
    if (self == nullptr || stream == nullptr || len <= 0) {
        return;
    }
    const size_t frames = static_cast<size_t>(len) / (2U * sizeof(i16));
    self->mix_samples(reinterpret_cast<i16 *>(stream), frames);
}

void SdlAudio::mix_samples(i16 *out_stereo, size_t frames)
{
    std::memset(out_stereo, 0, frames * 2U * sizeof(i16));

    std::lock_guard<std::mutex> lock(mtx_);

#ifdef STRONGHOLD_HAVE_ADLMIDI
    if (adl_ != nullptr && midi_active_) {
        const size_t total_samples = frames * 2U;
        if (midi_scratch_.size() < total_samples) {
            midi_scratch_.resize(total_samples);
        }
        const int got = adl_play(adl_, static_cast<int>(total_samples), midi_scratch_.data());
        if (got > 0) {
            const i32 vol = static_cast<i32>(midi_vol_);
            const size_t count = std::min(total_samples, static_cast<size_t>(got));
            for (size_t i = 0U; i < count; i++) {
                /* Nuked OPL3 outputs conservatively (~-16 dBFS); 2x gain balances music with PCM SFX */
                const i32 s = (static_cast<i32>(midi_scratch_[i]) * vol * 2) / 100;
                out_stereo[i] = clamp_s16(s);
            }
        }
        if (got <= 0 || adl_atEnd(adl_) != 0) {
            midi_active_ = false;
        }
    }
#endif

    if (pcm_active_ && !pcm_data_.empty() && pcm_step_fp_ > 0ULL) {
        const u32 pan = std::min<u32>(127U, static_cast<u32>(pcm_pan_));
        const i32 left_gain  = static_cast<i32>(127U - pan);
        const i32 right_gain = static_cast<i32>(pan);
        const size_t src_len = pcm_data_.size();

        for (size_t f = 0U; f < frames; f++) {
            const size_t idx = static_cast<size_t>(pcm_pos_fp_ >> 16);
            if (idx >= src_len) {
                pcm_active_ = false;
                break;
            }
            const i32 s0 = (static_cast<i32>(pcm_data_[idx]) - 128) * 256;
            const i32 s1 = (idx + 1U < src_len) ? ((static_cast<i32>(pcm_data_[idx + 1U]) - 128) * 256) : s0;
            const i32 frac = static_cast<i32>(pcm_pos_fp_ & 0xFFFFULL);
            const i32 sample = s0 + (((s1 - s0) * frac) >> 16);

            /* Mix PCM at ~75% headroom so simultaneous SFX + OPL3 never hard-clips */
            const i32 l = (sample * left_gain)  / 140;
            const i32 r = (sample * right_gain) / 140;

            out_stereo[f * 2U + 0U] = clamp_s16(static_cast<i32>(out_stereo[f * 2U + 0U]) + l);
            out_stereo[f * 2U + 1U] = clamp_s16(static_cast<i32>(out_stereo[f * 2U + 1U]) + r);

            pcm_pos_fp_ += pcm_step_fp_;
        }
    }
}

bool SdlAudio::init(const AudioConfig &cfg)
{
    if (initialized_) {
        return true;
    }

    if (!cfg.enable_dig && !cfg.enable_midi) {
        initialized_ = true;
        return true;
    }

    if ((SDL_WasInit(SDL_INIT_AUDIO) & SDL_INIT_AUDIO) == 0U) {
        if (SDL_InitSubSystem(SDL_INIT_AUDIO) != 0) {
            initialized_ = true;
            return true;
        }
    }

    SDL_AudioSpec want{};
    want.freq     = kSampleRate;
    want.format   = AUDIO_S16SYS;
    want.channels = 2U;
    want.samples  = kBufferSamples;
    want.callback = &SdlAudio::audio_callback;
    want.userdata = this;

    SDL_AudioSpec have{};
    dev_id_ = SDL_OpenAudioDevice(nullptr, 0, &want, &have, 0);
    if (dev_id_ == 0U) {
        initialized_ = true;
        return true;
    }

    has_dig_ = cfg.enable_dig;

#ifdef STRONGHOLD_HAVE_ADLMIDI
    if (cfg.enable_midi) {
        adl_ = adl_init(kSampleRate);
        if (adl_ != nullptr) {
            adl_setNumChips(adl_, 2);
            /* Bank 0 in libADLMIDI is the authentic Miles AIL/32 GM OPL3 bank */
            adl_setBank(adl_, 0);
            adl_setLoopEnabled(adl_, 0);
            adl_setSoftPanEnabled(adl_, 1);
            has_midi_ = true;
        }
    }
#endif

    SDL_PauseAudioDevice(dev_id_, 0);
    initialized_ = true;
    return true;
}

void SdlAudio::shutdown()
{
    if (!initialized_) {
        return;
    }

    if (dev_id_ != 0U) {
        SDL_PauseAudioDevice(dev_id_, 1);
        SDL_CloseAudioDevice(dev_id_);
        dev_id_ = 0U;
    }

    {
        std::lock_guard<std::mutex> lock(mtx_);
        pcm_active_ = false;
        pcm_data_.clear();
        midi_active_ = false;
#ifdef STRONGHOLD_HAVE_ADLMIDI
        if (adl_ != nullptr) {
            adl_close(adl_);
            adl_ = nullptr;
        }
        midi_scratch_.clear();
#endif
    }

    has_dig_     = false;
    has_midi_    = false;
    initialized_ = false;
}

bool SdlAudio::has_dig() const
{
    return has_dig_;
}

bool SdlAudio::has_midi() const
{
    return has_midi_;
}

bool SdlAudio::dig_playing()
{
    if (!has_dig_) {
        return false;
    }
    std::lock_guard<std::mutex> lock(mtx_);
    return pcm_active_;
}

bool SdlAudio::midi_playing()
{
    if (!has_midi_) {
        return false;
    }
    std::lock_guard<std::mutex> lock(mtx_);
    return midi_active_;
}

void SdlAudio::play_pcm(const u8 *pcm, u32 len, u16 rate_hz, u8 pan)
{
    if (!has_dig_ || pcm == nullptr || len == 0U) {
        return;
    }
    u32 hz = static_cast<u32>(rate_hz);
    if (hz < 4000U) hz = 4000U;
    if (hz > 44100U) hz = 44100U;

    std::lock_guard<std::mutex> lock(mtx_);
    pcm_data_.assign(pcm, pcm + len);
    pcm_pos_fp_  = 0ULL;
    pcm_step_fp_ = (static_cast<u64>(hz) << 16) / static_cast<u64>(kSampleRate);
    pcm_pan_     = (pan > 127U) ? 127U : pan;
    pcm_active_  = true;
}

void SdlAudio::stop_dig()
{
    std::lock_guard<std::mutex> lock(mtx_);
    pcm_active_ = false;
}

void SdlAudio::set_pan(u8 pan)
{
    std::lock_guard<std::mutex> lock(mtx_);
    pcm_pan_ = (pan > 127U) ? 127U : pan;
}

void SdlAudio::play_xmi(const u8 *xmi, u32 len, u8 vol)
{
#ifdef STRONGHOLD_HAVE_ADLMIDI
    if (!has_midi_ || adl_ == nullptr || xmi == nullptr || len < 12U) {
        return;
    }
    std::lock_guard<std::mutex> lock(mtx_);
    midi_vol_ = (vol > 100U) ? 100U : vol;
    if (adl_openData(adl_, xmi, static_cast<unsigned long>(len)) == 0) {
        midi_active_ = true;
    } else {
        midi_active_ = false;
    }
#else
    (void)xmi;
    (void)len;
    (void)vol;
#endif
}

void SdlAudio::stop_midi()
{
    std::lock_guard<std::mutex> lock(mtx_);
    midi_active_ = false;
#ifdef STRONGHOLD_HAVE_ADLMIDI
    if (adl_ != nullptr) {
        adl_panic(adl_);
    }
#endif
}

void SdlAudio::set_midi_vol(u8 vol)
{
    std::lock_guard<std::mutex> lock(mtx_);
    midi_vol_ = (vol > 100U) ? 100U : vol;
}

} // namespace stronghold
