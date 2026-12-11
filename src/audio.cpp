/*
 * audio.c: Audio & music manager backed by plat_audio.h, plus sound asset ID table.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "plat_audio.hpp"
#include "plat_input.hpp"
#include "strong.hpp"
#include "globals.hpp"

namespace stronghold {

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
void audio_poll(void)
{
    u8 snd_id;

    if (g_suppress_msgs != 0) {
        if (!audio_any_playing()) {
            g_suppress_msgs = 0;
            audio_play_music(0x2E, 0);
            g_suppress_msgs = 1;
        }
        return;
    }

    if (g_sound_active != 0 && g_midi_loop_track != -1 && !audio_any_playing()) {
        audio_play_music((u8)g_midi_loop_track, 0);
    }

    if (g_dig_active != 0 && g_dig_loop_track != -1 && !plat_audio_dig_playing()) {
        snd_id = (u8)g_dig_loop_track;

        if (snd_id == 0x80) {
            snd_id = (u8)(0x80 + res_rand_range(3));
        } else if (snd_id == 0x83) {
            snd_id = (u8)(0x83 + res_rand_range(3));
        } else if (snd_id == 0x76) {
            if (sim_elapsed_ticks(g_ambient_tick) < (u32)g_ambient_delay) {
                return;
            }
            snd_id = (u8)(0x76 + res_rand_range(4));
            if (rand() <= (RAND_MAX / 2)) {
                g_ambient_delay = 0;
            } else {
                g_ambient_delay = (u16)(0x80 + res_rand_range(0x48));
            }
            g_ambient_tick = plat_ticks();
        } else if (snd_id == 0x70) {
            snd_id = (u8)(0x70 + res_rand_range(3));
        } else if (snd_id == 0x86) {
            snd_id = (u8)(0x86 + res_rand_range(3));
        } else if (snd_id == 0x7A) {
            snd_id = (u8)(0x7A + res_rand_range(3));
        } else if (snd_id == 0x7D) {
            snd_id = (u8)(0x7D + res_rand_range(3));
        } else if (snd_id == 0x6A) {
            snd_id = (u8)(0x6A + res_rand_range(3));
        } else if (snd_id == 0x64) {
            snd_id = (u8)(0x64 + res_rand_range(3));
        } else if (snd_id == 0x67) {
            snd_id = (u8)(0x67 + res_rand_range(3));
        } else if (snd_id == 0x5E) {
            snd_id = (u8)(0x5E + res_rand_range(3));
        } else if (snd_id == 0x61) {
            snd_id = (u8)(0x5E + res_rand_range(6));
        } else if (snd_id == 0x73) {
            snd_id = (u8)(0x73 + res_rand_range(6));
        } else if (snd_id == 0x6F) {
            snd_id = (u8)(0x6D + res_rand_range(3));
        }

        audio_play_music(snd_id, 4);
    }
}

/* Stop active audio playback (when forced or idle) */
u8 audio_purge(char force)
{
    u8 freed = 0;

    if (g_dig_active != 0 && (force != 0 || !plat_audio_dig_playing()) && g_dig_busy_lock == 0) {
        if (plat_audio_dig_playing()) {
            plat_audio_stop_dig();
            freed = 1;
        }
        if (g_dig_pcm_buf != NULL) {
            res_free(g_dig_pcm_buf);
            g_dig_pcm_buf = NULL;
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
        if (g_midi_xmi_buf != NULL) {
            res_free(g_midi_xmi_buf);
            g_midi_xmi_buf = NULL;
            freed = 1;
        }
    }

    return freed;
}

/* Stop all playing audio and clear ambient loop */
void audio_stop_all(void)
{
    if (g_suppress_msgs == 0) {
        audio_purge(1);
        g_dig_loop_track = -1;
    }
}

/* Return 1 if either digital PCM or MIDI sequence is currently playing */
i16 audio_any_playing(void)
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
u8 audio_midi_playing(void)
{
    if (g_sound_active != 0 && plat_audio_midi_playing()) {
        return 1;
    }
    return 0;
}

/* Play a .VOC digital PCM sound effect (or dispatch .XMI) with stereo pan */
void audio_play_sfx_pan(u8 snd_id, i16 mode, u16 pan)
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
        audio_play_midi(snd_id, mode);
        return;
    }

    if (g_sfx_enabled == 0 || g_dig_active == 0) {
        return;
    }
    if (g_last_dig_id != snd_id && mode == 1 && plat_audio_dig_playing()) {
        return;
    }

    while (mode == 2 && plat_audio_dig_playing()) {
        /* wait for previous sound to finish */
        plat_idle();
    }
    if (plat_audio_dig_playing()) {
        plat_audio_stop_dig();
    }

    blob = (const u8 *)res_load((DatEntry *)g_snd_entries[snd_id]);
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
void audio_play_music(u8 track, i16 loop_flag)
{
    audio_play_sfx_pan(track, loop_flag, 0x40);
}

/* Play a .XMI MIDI sequence via plat_audio */
void audio_play_midi(u8 snd_id, i16 mode)
{
    const u8 *blob;
    SoundHdr hdr;

    if (g_sound_active == 0 || g_music_enabled == 0) {
        return;
    }
    if (g_last_midi_id != snd_id && mode == 1 && plat_audio_midi_playing()) {
        return;
    }

    while (mode == 2 && plat_audio_midi_playing()) {
        /* wait for previous sequence */
        plat_idle();
    }
    plat_audio_stop_midi();

    blob = (const u8 *)res_load((DatEntry *)g_snd_entries[snd_id]);
    if (blob == NULL) {
        return;
    }

    memcpy(&hdr, blob, sizeof(SoundHdr));
    plat_audio_play_xmi(blob + sizeof(SoundHdr), (u32)hdr.sndlen, 100);
    g_last_midi_id = snd_id;
}

/* Initialize digital audio via plat_audio */
void audio_init_dig(void)
{
    ensure_audio_init();
    g_dig_active = plat_audio_has_dig() ? 1 : 0;
}

/* Initialize MIDI audio via plat_audio */
void audio_init_midi(void)
{
    ensure_audio_init();
    g_sound_active = plat_audio_has_midi() ? 1 : 0;
}

/* Map viewport X coordinate (0..210) to stereo pan (0x7f..0x00) */
i16 audio_screen_x_to_pan(i16 *screen_x)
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

/* Sound effect & music asset file-ID table (138 entries) */
i16 g_snd_file_ids[138] = {
     18,  19,  20,  21,  22,  24,  25,  59,  66,  67,  68,  69,
     70,  71,  72,  73,  74,  75, 103, 104, 105, 106, 107, 108,
    109, 110, 111, 112, 113, 114, 136, 163, 204, 205, 206, 207,
    208, 209, 210, 211, 212, 213, 214, 215, 216, 217, 218, 223,
    227, 262, 254, 233, 235, 239, 239, 239, 239, 229, 230, 222,
    228, 231, 232, 279, 280, 253, 285, 286, 287, 239, 239, 268,
    269, 270, 271, 272, 273, 244, 245, 246, 247, 248, 249, 297,
    298, 226, 325, 297, 297, 334, 335, 336, 239, 338, 339, 340,
    341, 342, 343, 344, 345, 346, 347, 348, 349, 350, 351, 352,
    353, 354, 355, 356, 357, 358, 359, 360, 361, 362, 363, 364,
    365, 366, 367, 368, 369, 370, 371, 372, 373, 374, 375, 376,
    377, 378, 379, 380, 381, 418
};

i16 g_snd_is_voc[138];

} // namespace stronghold
