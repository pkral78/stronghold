#include "../plat_audio.hpp"

namespace stronghold {

bool NullAudio::init(const AudioConfig &cfg)
{
    (void)cfg;
    return true;
}

void NullAudio::shutdown()
{
}

bool NullAudio::has_dig() const
{
    return false;
}

bool NullAudio::has_midi() const
{
    return false;
}

bool NullAudio::dig_playing()
{
    return false;
}

bool NullAudio::midi_playing()
{
    return false;
}

void NullAudio::play_pcm(const u8 *pcm, u32 len, u16 rate_hz, u8 pan)
{
    (void)pcm;
    (void)len;
    (void)rate_hz;
    (void)pan;
}

void NullAudio::stop_dig()
{
}

void NullAudio::set_pan(u8 pan)
{
    (void)pan;
}

void NullAudio::play_xmi(const u8 *xmi, u32 len, u8 vol)
{
    (void)xmi;
    (void)len;
    (void)vol;
}

void NullAudio::stop_midi()
{
}

void NullAudio::set_midi_vol(u8 vol)
{
    (void)vol;
}

} // namespace stronghold
