#ifndef STRONG_AUDIO_H
#define STRONG_AUDIO_H

/*
 * Audio & music manager prototypes (src/audio.c).
 */

#include "types.h"

void ovr11_poll_sound(void);
u8   ovr11_purge_sound(char force);
void ovr11_stop_all(void);
i16  ovr11_any_playing(void);
u8   ovr11_sound_playing(void);
void ovr11_play_sound_pan(u8 snd_id, i16 mode, u16 pan);
void ovr11_play_music(u8 track, i16 loop_flag);
void ovr11_play_midi(u8 snd_id, i16 mode);
void ovr11_init_digpak(void);
void ovr11_init_midpak(void);
i16  ovr11_screen_x_to_pan(i16 *screen_x);

#endif /* STRONG_AUDIO_H */
