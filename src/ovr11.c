/*
 * OVR_11: Portable audio & music manager backed by plat_audio.h
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "plat_audio.h"
#include "plat_input.h"
#include "strong.h"
#include "globals.h"

static bool s_audio_inited = false;

static void ensure_audio_init(void)
{
    PlatAudioConfig cfg;

    if (s_audio_inited) {
        return;
    }
    cfg.enable_dig  = (g_cfg_dig_char != '3' && g_cfg_dig_char != 'B' && g_cfg_dig_char != 'b');
    cfg.enable_midi = (g_cfg_midi_char != '1' && g_cfg_midi_char != '3' && g_cfg_midi_char != '4');
    (void)plat_audio_init(&cfg);
    s_audio_inited = true;
}

/* Poll looping music & ambient sound effects */
void ovr11_poll_sound(void)
{
    u8 snd_id;

    if (g_suppress_msgs != 0) {
        if (!ovr11_any_playing()) {
            g_suppress_msgs = 0;
            ovr11_play_music(0x2E, 0);
            g_suppress_msgs = 1;
        }
        return;
    }

    if (g_sound_active != 0 && g_midi_loop_track != -1 && !ovr11_any_playing()) {
        ovr11_play_music((u8)g_midi_loop_track, 0);
    }

    if (g_dig_active != 0 && g_dig_loop_track != -1 && !plat_audio_dig_playing()) {
        snd_id = (u8)g_dig_loop_track;

        if (snd_id == 0x80) {
            snd_id = (u8)(0x80 + ovr17_rand_range(3));
        } else if (snd_id == 0x83) {
            snd_id = (u8)(0x83 + ovr17_rand_range(3));
        } else if (snd_id == 0x76) {
            if (ovr14_elapsed_ticks(g_ambient_tick) < (u32)g_ambient_delay) {
                return;
            }
            snd_id = (u8)(0x76 + ovr17_rand_range(4));
            if (((i32)rand() * 2L) / 32768L == 0L) {
                g_ambient_delay = 0;
            } else {
                g_ambient_delay = (u16)(0x80 + ovr17_rand_range(0x48));
            }
            g_ambient_tick = plat_ticks();
        } else if (snd_id == 0x70) {
            snd_id = (u8)(0x70 + ovr17_rand_range(3));
        } else if (snd_id == 0x86) {
            snd_id = (u8)(0x86 + ovr17_rand_range(3));
        } else if (snd_id == 0x7A) {
            snd_id = (u8)(0x7A + ovr17_rand_range(3));
        } else if (snd_id == 0x7D) {
            snd_id = (u8)(0x7D + ovr17_rand_range(3));
        } else if (snd_id == 0x6A) {
            snd_id = (u8)(0x6A + ovr17_rand_range(3));
        } else if (snd_id == 0x64) {
            snd_id = (u8)(0x64 + ovr17_rand_range(3));
        } else if (snd_id == 0x67) {
            snd_id = (u8)(0x67 + ovr17_rand_range(3));
        } else if (snd_id == 0x5E) {
            snd_id = (u8)(0x5E + ovr17_rand_range(3));
        } else if (snd_id == 0x61) {
            snd_id = (u8)(0x5E + ovr17_rand_range(6));
        } else if (snd_id == 0x73) {
            snd_id = (u8)(0x73 + ovr17_rand_range(6));
        } else if (snd_id == 0x6F) {
            snd_id = (u8)(0x6D + ovr17_rand_range(3));
        }

        ovr11_play_music(snd_id, 4);
    }
}

/* Stop active audio playback (when forced or idle) */
u8 ovr11_purge_sound(char force)
{
    u8 freed = 0;

    if (g_dig_active != 0 && (force != 0 || !plat_audio_dig_playing()) && g_dig_busy_lock == 0) {
        if (plat_audio_dig_playing()) {
            plat_audio_stop_dig();
            freed = 1;
        }
        if (g_snd_buf_1 != NULL) {
            ovr17_free(g_snd_buf_1);
            g_snd_buf_1 = NULL;
            freed = 1;
        }
    }

    if (g_sound_active != 0 && g_midi_busy_lock == 0) {
        if (force == 0 && plat_audio_midi_playing()) {
            return freed;
        }
        if (plat_audio_midi_playing()) {
            plat_audio_stop_midi();
            freed = 1;
        }
        if (g_snd_buf_2 != NULL) {
            ovr17_free(g_snd_buf_2);
            g_snd_buf_2 = NULL;
            freed = 1;
        }
    }

    return freed;
}

/* Stop all playing audio and clear ambient loop */
void ovr11_stop_all(void)
{
    if (g_suppress_msgs == 0) {
        ovr11_purge_sound(1);
        g_dig_loop_track = -1;
    }
}

/* Return 1 if either digital PCM or MIDI sequence is currently playing */
i16 ovr11_any_playing(void)
{
    if (g_dig_active != 0 && plat_audio_dig_playing()) {
        return 1;
    }
    if (g_sound_active != 0 && plat_audio_midi_playing()) {
        return 1;
    }
    return 0;
}

/* Return 1 if MIDI sequence is currently playing */
u8 ovr11_sound_playing(void)
{
    if (g_sound_active != 0 && plat_audio_midi_playing()) {
        return 1;
    }
    return 0;
}

/* Play a .VOC digital PCM sound effect (or dispatch .XMI) with stereo pan */
void ovr11_play_sound_pan(u8 snd_id, i16 mode, u16 pan)
{
    const u8 *blob;
    SoundHdr hdr;
    u32 len;

    if (g_suppress_msgs != 0 || snd_id == 0xFF) {
        return;
    }

    if (snd_id > 0x89 || g_snd_entries[snd_id] == NULL) {
        fatal_error(0x22);
    }

    if (g_snd_is_voc[snd_id] == 0) {
        ovr11_play_midi(snd_id, mode);
        return;
    }

    if (g_snd_flag_1 == 0 || g_dig_active == 0) {
        return;
    }
    if (g_last_dig_id != snd_id && mode == 1 && plat_audio_dig_playing()) {
        return;
    }

    while (mode == 2 && plat_audio_dig_playing()) {
        /* wait for previous sound to finish */
    }
    if (plat_audio_dig_playing()) {
        plat_audio_stop_dig();
    }

    blob = (const u8 *)ovr17_load_res((DatEntry *)g_snd_entries[snd_id]);
    if (blob == NULL) {
        return;
    }

    memcpy(&hdr, blob, sizeof(SoundHdr));
    len = (u32)hdr.sndlen;

    if (pan >= 0x3D && pan <= 0x3F) {
        pan = 0x3C;
    } else if (pan >= 0x40 && pan <= 0x42) {
        pan = 0x43;
    }
    if (pan > 0x7FU) {
        pan = 0x7FU;
    }

    plat_audio_play_pcm(blob + sizeof(SoundHdr), len, hdr.frequency, (u8)pan);
    plat_audio_set_pan((u8)pan);

    if (mode == 3) {
        g_dig_loop_track = (i8)snd_id;
    }
    g_last_dig_id = snd_id;
}

/* Play sound/music centered (pan = 0x40) */
void ovr11_play_music(u8 track, i16 loop_flag)
{
    ovr11_play_sound_pan(track, loop_flag, 0x40);
}

/* Play a .XMI MIDI sequence via plat_audio */
void ovr11_play_midi(u8 snd_id, i16 mode)
{
    const u8 *blob;
    SoundHdr hdr;

    if (g_sound_active == 0 || g_snd_flag_2 == 0) {
        return;
    }
    if (g_last_midi_id != snd_id && mode == 1 && plat_audio_midi_playing()) {
        return;
    }

    while (mode == 2 && plat_audio_midi_playing()) {
        /* wait for previous sequence */
    }
    plat_audio_stop_midi();

    blob = (const u8 *)ovr17_load_res((DatEntry *)g_snd_entries[snd_id]);
    if (blob == NULL) {
        return;
    }

    memcpy(&hdr, blob, sizeof(SoundHdr));
    plat_audio_play_xmi(blob + sizeof(SoundHdr), (u32)hdr.sndlen, 100);
    g_last_midi_id = snd_id;
}

/* Initialize digital audio via plat_audio */
void ovr11_init_digpak(void)
{
    ensure_audio_init();
    g_dig_active = plat_audio_has_dig() ? 1 : 0;
}

/* Initialize MIDI audio via plat_audio */
void ovr11_init_midpak(void)
{
    ensure_audio_init();
    g_sound_active = plat_audio_has_midi() ? 1 : 0;
}

/* Map viewport X coordinate (0..210) to stereo pan (0x7f..0x00) */
i16 ovr11_screen_x_to_pan(i16 *screen_x)
{
    i32 p = ((i32)(*screen_x) * 127L) / 210L;
    if (p < 0) {
        p = 0;
    }
    if (p > 127L) {
        p = 127L;
    }
    return (i16)(127 - (i16)p);
}
