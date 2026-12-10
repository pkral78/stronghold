#ifndef PLAT_AUDIO_H
#define PLAT_AUDIO_H

#include "types.h"

typedef struct {
    bool enable_dig;
    bool enable_midi;
} PlatAudioConfig;

bool plat_audio_init(const PlatAudioConfig *cfg);
void plat_audio_shutdown(void);
bool plat_audio_has_dig(void);
bool plat_audio_has_midi(void);
bool plat_audio_dig_playing(void);
bool plat_audio_midi_playing(void);
void plat_audio_play_pcm(const u8 *pcm, u32 len, u16 rate_hz, u8 pan);
void plat_audio_stop_dig(void);
void plat_audio_set_pan(u8 pan);
void plat_audio_play_xmi(const u8 *xmi, u32 len, u8 vol);
void plat_audio_stop_midi(void);
void plat_audio_set_midi_vol(u8 vol);

#endif /* PLAT_AUDIO_H */
