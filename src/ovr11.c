/*
 * OVR_11: DIGPAK / MIDPAK sound effect & MIDI music driver manager
 * Original STRONG.EXE overlay 11 (seg[40], 2,859 bytes, 13 functions).
 */
#include <ctype.h>
#include <dos.h>
#include <mem.h>
#include <stdio.h>
#include <stdlib.h>
#include "strong.h"
#include "globals.h"

/* 0x0000: Poll looping music & ambient sound effects */
void far ovr11_poll_sound(void)
{
    byte snd_id;

    if (g_suppress_msgs != 0) {
        if (!ovr11_any_playing()) {
            g_suppress_msgs = 0;
            ovr11_play_music(0x2e, 0);
            g_suppress_msgs = 1;
        }
        return;
    }

    if (g_sound_active != 0 && g_midi_loop_track != -1 && !ovr11_any_playing()) {
        ovr11_play_music((byte)g_midi_loop_track, 0);
    }

    if (g_dig_active != 0 && g_dig_loop_track != -1 && !ovr00_dig_status()) {
        snd_id = (byte)g_dig_loop_track;

        if (snd_id == 0x80) {
            snd_id = (byte)(0x80 + ovr17_rand_range(3));
        } else if (snd_id == 0x83) {
            snd_id = (byte)(0x83 + ovr17_rand_range(3));
        } else if (snd_id == 0x76) {
            if (ovr14_elapsed_ticks(g_ambient_tick) < (dword)g_ambient_delay) {
                return;
            }
            snd_id = (byte)(0x76 + ovr17_rand_range(4));
            if (((long)rand() * 2L) / 32768L == 0L) {
                g_ambient_delay = 0;
            } else {
                g_ambient_delay = (word)(0x80 + ovr17_rand_range(0x48));
            }
            g_ambient_tick = *g_bios_ticks;
        } else if (snd_id == 0x70) {
            snd_id = (byte)(0x70 + ovr17_rand_range(3));
        } else if (snd_id == 0x86) {
            snd_id = (byte)(0x86 + ovr17_rand_range(3));
        } else if (snd_id == 0x7a) {
            snd_id = (byte)(0x7a + ovr17_rand_range(3));
        } else if (snd_id == 0x7d) {
            snd_id = (byte)(0x7d + ovr17_rand_range(3));
        } else if (snd_id == 0x6a) {
            snd_id = (byte)(0x6a + ovr17_rand_range(3));
        } else if (snd_id == 0x64) {
            snd_id = (byte)(0x64 + ovr17_rand_range(3));
        } else if (snd_id == 0x67) {
            snd_id = (byte)(0x67 + ovr17_rand_range(3));
        } else if (snd_id == 0x5e) {
            snd_id = (byte)(0x5e + ovr17_rand_range(3));
        } else if (snd_id == 0x61) {
            snd_id = (byte)(0x5e + ovr17_rand_range(6));
        } else if (snd_id == 0x73) {
            snd_id = (byte)(0x73 + ovr17_rand_range(6));
        } else if (snd_id == 0x6f) {
            snd_id = (byte)(0x6d + ovr17_rand_range(3));
        }

        ovr11_play_music(snd_id, 4);
    }
}

/* 0x026f: Free idle (or forced-stopped) DIGPAK & MIDPAK playback buffers */
byte far ovr11_purge_sound(char force)
{
    byte freed = 0;

    if (g_dig_active != 0 && g_snd_buf_1 != NULL &&
        (force != 0 || !ovr00_dig_status()) && g_dig_busy_lock == 0) {
        if (ovr00_dig_status()) {
            ovr00_dig_stop();
        }
        ovr17_free(g_snd_buf_1);
        g_snd_buf_1 = NULL;
        freed = 1;
    }

    if (g_sound_active != 0 && g_snd_buf_2 != NULL && g_midi_busy_lock == 0) {
        if (force == 0 && ovr00_midi_status() == 1) {
            return freed;
        }
        if (ovr00_midi_status() == 1) {
            ovr00_sound_shutdown();
        }
        ovr17_free(g_snd_buf_2);
        g_snd_buf_2 = NULL;
        freed = 1;
    }

    return freed;
}

/* 0x032e: Stop all playing audio and clear ambient loop */
void far ovr11_stop_all(void)
{
    if (g_suppress_msgs == 0) {
        ovr11_purge_sound(1);
        g_dig_loop_track = -1;
    }
}

/* 0x034e: Return 1 if either DIGPAK or MIDPAK is currently playing */
int far ovr11_any_playing(void)
{
    if (g_dig_active != 0 && ovr00_dig_status() != 0) {
        return 1;
    }
    if (g_sound_active != 0 && ovr00_midi_status() == 1) {
        return 1;
    }
    return 0;
}

/* 0x037e: Return 1 if MIDPAK is currently playing a sequence */
byte far ovr11_sound_playing(void)
{
    if (g_sound_active != 0 && ovr00_midi_status() == 1) {
        return 1;
    }
    return 0;
}

/* 0x039a: Play a .VOC sound effect (or dispatch .XMI) with stereo pan */
void far ovr11_play_sound_pan(byte snd_id, int mode, word pan)
{
    SoundHdr far *hdr;
    dword len;

    if (g_suppress_msgs != 0 || snd_id == 0xff) {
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
    if (g_last_dig_id != snd_id && mode == 1 && ovr00_dig_status() != 0) {
        return;
    }
    if ((g_cfg_dig_char == '1' || g_cfg_dig_char == '4' || g_cfg_dig_char == '9') &&
        (mode == 3 || mode == 4)) {
        return;
    }

    while (mode == 2 && ovr00_dig_status() != 0) {
        /* wait for previous sound to finish */
    }
    if (ovr00_dig_status() != 0) {
        ovr00_dig_stop();
    }

    g_dig_busy_lock  = 1;
    g_allow_oom_null = 1;
    if (g_snd_buf_1 != NULL) {
        ovr17_free(g_snd_buf_1);
    }
    g_snd_buf_1 = NULL;
    g_snd_buf_1 = ovr17_load_res_copy((DatEntry far *)g_snd_entries[snd_id]);
    g_allow_oom_null = 0;

    if (g_snd_buf_1 == NULL) {
        g_dig_busy_lock = 0;
        return;
    }

    hdr = (SoundHdr far *)g_snd_buf_1;
    if (g_cfg_dig_char == '1' || g_cfg_dig_char == '4' || g_cfg_dig_char == '9') {
        len = (dword)hdr->sndlen;
        if (len > 30000UL) {
            len = 30000UL;
        }
    } else {
        len = (dword)hdr->sndlen;
    }

    g_snd_buf_1 = ovr17_realloc(g_snd_buf_1, len + (dword)sizeof(SoundHdr));
    g_dig_busy_lock = 0;

    hdr = (SoundHdr far *)g_snd_buf_1;
    hdr->sound     = (byte far *)g_snd_buf_1 + sizeof(SoundHdr);
    hdr->isplaying = &g_dig_playing;
    hdr->sndlen    = (word)len;

    ovr00_dig_post_audio((byte far *)g_snd_buf_1 + 1);
    ovr00_dig_play((byte far *)g_snd_buf_1 + 1);

    if (pan >= 0x3d && pan <= 0x3f) {
        pan = 0x3c;
    } else if (pan >= 0x40 && pan <= 0x42) {
        pan = 0x43;
    }
    ovr00_dig_set_pan(pan);

    if (mode == 3) {
        g_dig_loop_track = (signed char)snd_id;
    }
    g_last_dig_id = snd_id;
}

/* 0x0633: Play sound/music centered (pan = 0x40) */
void far ovr11_play_music(byte track, int loop_flag)
{
    ovr11_play_sound_pan(track, loop_flag, 0x40);
}

/* 0x0648: Play a .XMI MIDI sequence via MIDPAK */
void far ovr11_play_midi(byte snd_id, int mode)
{
    SoundHdr far *hdr;

    if (g_sound_active == 0 || g_snd_flag_2 == 0) {
        return;
    }
    if (g_last_midi_id != snd_id && mode == 1 && ovr00_midi_status() == 1) {
        return;
    }

    while (mode == 2 && ovr00_midi_status() == 1) {
        /* wait for previous sequence */
    }
    ovr00_sound_shutdown();

    g_allow_oom_null = 1;
    g_midi_busy_lock = 1;
    if (g_snd_buf_2 != NULL) {
        ovr17_free(g_snd_buf_2);
    }
    g_snd_buf_2 = NULL;
    g_snd_buf_2 = ovr17_load_res_copy((DatEntry far *)g_snd_entries[snd_id]);
    g_allow_oom_null = 0;

    if (g_snd_buf_2 == NULL) {
        g_midi_busy_lock = 0;
        return;
    }

    g_midi_busy_lock = 0;
    hdr = (SoundHdr far *)g_snd_buf_2;
    if (ovr00_midi_register_xmi((byte far *)g_snd_buf_2 + sizeof(SoundHdr), hdr->sndlen, 0) == 0) {
        printf("Midi error\r");
    } else {
        ovr00_midi_set_vol(100, 0);
        ovr00_midi_play_seq(0);
    }
    g_last_midi_id = snd_id;
}

/* 0x0761: Shift a padded sound driver image up to a 16-byte paragraph boundary */
void far * far ovr11_align_copy(void far *ptr, dword size)
{
    void far *dst;

    if ((FP_OFF(ptr) & 0x0f) == 0) {
        return ovr03_align_seg(ptr);
    }
    dst = MK_FP(FP_SEG(ptr) + 1, FP_OFF(ptr) & 0xfff0U);
    memmove(dst, ptr, (word)size - 15U);
    return ovr03_align_seg(dst);
}

/* 0x07c2: Patch DIGPAK driver IRQ override byte at +0x108 from config hex char */
void far ovr11_patch_irq(byte far *drv, char irq_hex)
{
    if (irq_hex != '0' && (signed char)drv[0x108] != -1) {
        if (isdigit(irq_hex)) {
            drv[0x108] = (byte)(irq_hex - '0');
        } else {
            drv[0x108] = (byte)(irq_hex - 0x37);
        }
        drv[0x109] = 0;
    }
}

/* 0x081e: Load and initialize the configured DIGPAK digital audio driver */
void far ovr11_init_digpak(void)
{
    int idx = 0;
    DatEntry far *drv_ent;

    if (ovr00_dig_installed() != 0) {
        g_dig_active = 1;
        return;
    }

    if (g_cfg_dig_char >= '1' && g_cfg_dig_char <= '9') {
        idx = g_cfg_dig_char - '1';
    } else if (g_cfg_dig_char >= 'A' && g_cfg_dig_char <= 'F') {
        idx = g_cfg_dig_char - 0x38;
    }

    drv_ent = g_dig_drv_entries[idx];
    if (drv_ent != NULL) {
        g_dig_drv_raw = ovr17_load_res(drv_ent);
        g_buf2 = ovr11_align_copy(g_dig_drv_raw, drv_ent->size);
        ovr11_patch_irq((byte far *)g_buf2, g_cfg_irq_char);
        ovr20_detach_entry(drv_ent);
        if (snd_drv_init(FP_SEG(g_buf2)) == 0) {
            g_buf2 = NULL;
            fatal_error(0x81);
        } else {
            g_dig_active = 1;
        }
    }
}

/* 0x0956: Load and initialize CMIDPAK + configured .ADV MIDI driver + MIDPAK.AD */
void far ovr11_init_midpak(void)
{
    int idx = 0;
    DatEntry far *adv_ent;

    if (ovr00_midi_installed() != 0) {
        g_sound_active = 1;
        return;
    }

    if (g_cfg_midi_char >= '1' && g_cfg_midi_char <= '9') {
        idx = g_cfg_midi_char - '1';
    } else if (g_cfg_midi_char >= 'A' && g_cfg_midi_char <= 'F') {
        idx = g_cfg_midi_char - 0x38;
    }

    adv_ent = g_midi_drv_entries[idx];
    if (adv_ent != NULL) {
        g_cmidpak_raw = ovr17_load_res(g_drv_cmidpak);
        g_buf1 = ovr11_align_copy(g_cmidpak_raw, g_drv_cmidpak->size);
        ovr20_detach_entry(g_drv_cmidpak);

        g_midi_adv_raw = ovr17_load_res(adv_ent);
        g_midi_adv_aligned = ovr11_align_copy(g_midi_adv_raw, adv_ent->size);
        ovr20_detach_entry(adv_ent);

        g_midpak_ad_buf = ovr17_load_res(g_drv_midpak_ad);
        ovr20_detach_entry(g_drv_midpak_ad);

        if (snd_drv_init(FP_SEG(g_buf1)) == 0) {
            g_buf1 = NULL;
            fatal_error(0x82);
        } else {
            ovr00_midi_init_drv(g_midi_adv_aligned, g_midpak_ad_buf);
            g_sound_active = 1;
        }
    }
}

/* 0x0afd: Map viewport X coordinate (0..210) to stereo pan (0x7f..0x00) */
int far ovr11_screen_x_to_pan(int far *screen_x)
{
    word p = (word)(((long)(*screen_x) * 127L) / 210L);
    if (p > 127U) {
        p = 127U;
    }
    return 127 - (int)p;
}
