#pragma once

#include "types.hpp"

namespace stronghold {

struct AudioConfig {
    bool enable_dig;
    bool enable_midi;
};

class IAudio {
public:
    virtual ~IAudio() = default;
    virtual bool init(const AudioConfig &cfg) = 0;
    virtual void shutdown() = 0;
    virtual bool has_dig() const = 0;
    virtual bool has_midi() const = 0;
    virtual bool dig_playing() = 0;
    virtual bool midi_playing() = 0;
    virtual void play_pcm(const u8 *pcm, u32 len, u16 rate_hz, u8 pan) = 0;
    virtual void stop_dig() = 0;
    virtual void set_pan(u8 pan) = 0;
    virtual void play_xmi(const u8 *xmi, u32 len, u8 vol) = 0;
    virtual void stop_midi() = 0;
    virtual void set_midi_vol(u8 vol) = 0;
};

/* Silent audio implementation shared by Host backend and DOS32_NULL_AUDIO=1 builds */
class NullAudio final : public IAudio {
public:
    bool init(const AudioConfig &cfg) override;
    void shutdown() override;
    bool has_dig() const override;
    bool has_midi() const override;
    bool dig_playing() override;
    bool midi_playing() override;
    void play_pcm(const u8 *pcm, u32 len, u16 rate_hz, u8 pan) override;
    void stop_dig() override;
    void set_pan(u8 pan) override;
    void play_xmi(const u8 *xmi, u32 len, u8 vol) override;
    void stop_midi() override;
    void set_midi_vol(u8 vol) override;
};

} // namespace stronghold
