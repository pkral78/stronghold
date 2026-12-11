#include "../plat_audio.hpp"

namespace stronghold {

bool plat_audio_init(const PlatAudioConfig *cfg)
{
    (void)cfg;
    return true;
}

void plat_audio_shutdown(void)
{
}

bool plat_audio_has_dig(void)
{
    return false;
}

bool plat_audio_has_midi(void)
{
    return false;
}

bool plat_audio_dig_playing(void)
{
    return false;
}

bool plat_audio_midi_playing(void)
{
    return false;
}

void plat_audio_play_pcm(const u8 *pcm, u32 len, u16 rate_hz, u8 pan)
{
    (void)pcm;
    (void)len;
    (void)rate_hz;
    (void)pan;
}

void plat_audio_stop_dig(void)
{
}

void plat_audio_set_pan(u8 pan)
{
    (void)pan;
}

void plat_audio_play_xmi(const u8 *xmi, u32 len, u8 vol)
{
    (void)xmi;
    (void)len;
    (void)vol;
}

void plat_audio_stop_midi(void)
{
}

void plat_audio_set_midi_vol(u8 vol)
{
    (void)vol;
}

} // namespace stronghold
