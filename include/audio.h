#ifndef STRONG_AUDIO_H
#define STRONG_AUDIO_H

/*
 * Audio & music manager prototypes (src/audio.c).
 */

#include "types.h"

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

#endif /* STRONG_AUDIO_H */
