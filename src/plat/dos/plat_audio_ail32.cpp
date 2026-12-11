/*
 * DOS 32-bit (DJGPP + CWSDPMI) audio backend via Miles AIL/32
 * (volkertb/ail32-djgpp + WR-variant driver DLLs).
 *
 * Uses #pragma pack(push, 2) strictly around ail32.h / dll.h to match Watcom
 * C/386 struct packing expected by pre-compiled AIL/32 WR driver DLLs
 * (sizeof(sound_buff) == 22) while keeping DJGPP system headers (e.g.
 * __dpmi_regs) at their native ABI alignment.
 * Uses __dpmi_allocate_dos_memory() + dosmemput() without enabling nearptrs.
 */
#ifdef __STRICT_ANSI__
#undef __STRICT_ANSI__
#endif

#include "../plat_audio.hpp"

#include <cctype>
#include <cstdarg>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <dpmi.h>
#include <go32.h>

extern "C" {
#pragma pack(push, 2)
#include "ail32.h"
#include "dll.h"
#pragma pack(pop)
}

namespace stronghold {

STATIC_ASSERT(sizeof(sound_buff) == 22, "sound_buff must be 22 bytes for AIL/32 WR DLLs");
STATIC_ASSERT(sizeof(__dpmi_regs) == 52, "__dpmi_regs must retain native DJGPP ABI");
STATIC_ASSERT(sizeof(PlatAudioConfig) == 2, "PlatAudioConfig ABI must match callers");
STATIC_ASSERT(offsetof(PlatAudioConfig, enable_midi) == 1, "PlatAudioConfig field layout");

#define DMA_BUF_PRIMARY_BYTES   65536UL
#define DMA_BUF_FALLBACK_BYTES  32768UL
#define MAX_TIMBRE_INSTALLS     256U

static bool      s_initialized       = false;
static bool      s_ail_started       = false;
static bool      s_atexit_registered = false;

static bool      s_has_dig           = false;
static HDRIVER   s_dig_drvr          = -1;
static void     *s_dig_mem           = NULL;
static int       s_dma_seg           = -1;
static int       s_dma_sel           = -1;
static u32       s_dma_cap           = 0U;

static bool      s_has_midi          = false;
static HDRIVER   s_midi_drvr         = -1;
static void     *s_midi_mem          = NULL;
static void     *s_timbre_cache      = NULL;
static void     *s_midi_state        = NULL;
static HSEQUENCE s_midi_seq          = -1;

static u8       *s_gtl_data          = NULL;
static u32       s_gtl_len           = 0U;

static u8       *s_xmi_buf           = NULL;
static u32       s_xmi_cap           = 0U;

static u32       s_pcm_play_count    = 0U;
static u32       s_xmi_play_count    = 0U;
static u32       s_timbre_count      = 0U;
static u32       s_dig_active_polls  = 0U;
static u32       s_midi_active_polls = 0U;

static void audio_log(const char *fmt, ...)
{
    const char *path = getenv("STRONG_AUDIO_LOG");
    FILE *fp;
    va_list ap;

    if (path == NULL || path[0] == '\0') {
        return;
    }
    fp = fopen(path, "a");
    if (fp == NULL) {
        return;
    }
    va_start(ap, fmt);
    vfprintf(fp, fmt, ap);
    va_end(ap);
    fputc('\n', fp);
    fclose(fp);
}

static void parse_blaster_env(unsigned *io, unsigned *irq, unsigned *dma, bool *has_io)
{
    const char *env = getenv("BLASTER");
    const char *p;

    *has_io = false;
    if (env == NULL) {
        return;
    }

    p = env;
    while (*p != '\0') {
        char key;
        char *end = NULL;

        while (*p != '\0' && isspace((unsigned char)*p)) {
            p++;
        }
        if (*p == '\0') {
            break;
        }
        key = (char)toupper((unsigned char)*p++);
        if (key == 'A') {
            unsigned long v = strtoul(p, &end, 16);
            if (end != p) {
                *io = (unsigned)v;
                *has_io = true;
                p = end;
            }
        } else if (key == 'I') {
            unsigned long v = strtoul(p, &end, 10);
            if (end != p) {
                *irq = (unsigned)v;
                p = end;
            }
        } else if (key == 'D') {
            unsigned long v = strtoul(p, &end, 10);
            if (end != p) {
                *dma = (unsigned)v;
                p = end;
            }
        } else {
            while (*p != '\0' && !isspace((unsigned char)*p)) {
                p++;
            }
        }
    }
}

static void *load_ail_dll(const char *filename)
{
    char name_buf[64];
    void *raw;
    void *image;
    size_t len = strlen(filename);

    if (len == 0U || len >= sizeof(name_buf)) {
        return NULL;
    }
    memcpy(name_buf, filename, len + 1U);

    raw = FILE_read(name_buf, NULL);
    if (raw == NULL) {
        return NULL;
    }
    image = DLL_load(raw, DLLMEM_ALLOC | DLLSRC_MEM, NULL);
    free(raw);
    return image;
}

static bool load_gtl_path(const char *path)
{
    FILE *fp;
    long sz;
    u8 *buf;

    fp = fopen(path, "rb");
    if (fp == NULL) {
        return false;
    }
    if (fseek(fp, 0L, SEEK_END) != 0) {
        fclose(fp);
        return false;
    }
    sz = ftell(fp);
    if (sz <= 0L || sz > 262144L || fseek(fp, 0L, SEEK_SET) != 0) {
        fclose(fp);
        return false;
    }
    buf = (u8 *)malloc((size_t)sz);
    if (buf == NULL) {
        fclose(fp);
        return false;
    }
    if (fread(buf, 1U, (size_t)sz, fp) != (size_t)sz) {
        free(buf);
        fclose(fp);
        return false;
    }
    fclose(fp);
    s_gtl_data = buf;
    s_gtl_len  = (u32)sz;
    return true;
}

static const char *load_gtl_for_suffix(const char *suffix)
{
    static char path_buf[32];

    if (suffix != NULL && suffix[0] != '\0') {
        snprintf(path_buf, sizeof(path_buf), "SAMPLE.%.3s", suffix);
        if (load_gtl_path(path_buf)) {
            return path_buf;
        }
    }
    if (load_gtl_path("SAMPLE.OPL")) {
        return "SAMPLE.OPL";
    }
    if (load_gtl_path("SAMPLE.AD")) {
        return "SAMPLE.AD";
    }
    return NULL;
}

static void *find_gtl_timbre(u8 bank, u8 patch)
{
    u32 off = 0U;

    if (s_gtl_data == NULL || s_gtl_len < 6U) {
        return NULL;
    }

    while (off + 6U <= s_gtl_len) {
        u8 ent_patch = s_gtl_data[off + 0U];
        u8 ent_bank  = s_gtl_data[off + 1U];
        u32 data_off;

        if (ent_bank == 0xFFU) {
            return NULL;
        }
        if (ent_bank == bank && ent_patch == patch) {
            u16 tlen;
            data_off = (u32)s_gtl_data[off + 2U]
                     | ((u32)s_gtl_data[off + 3U] << 8)
                     | ((u32)s_gtl_data[off + 4U] << 16)
                     | ((u32)s_gtl_data[off + 5U] << 24);
            if (data_off > s_gtl_len || s_gtl_len - data_off < 2U) {
                return NULL;
            }
            tlen = (u16)((u16)s_gtl_data[data_off] | ((u16)s_gtl_data[data_off + 1U] << 8));
            if (tlen < 2U || (u32)tlen > s_gtl_len - data_off) {
                return NULL;
            }
            return (void *)(s_gtl_data + data_off);
        }
        off += 6U;
    }

    return NULL;
}

static bool alloc_dma_buffer(void)
{
    int sel = -1;
    int seg;

    seg = __dpmi_allocate_dos_memory((int)(DMA_BUF_PRIMARY_BYTES / 16UL), &sel);
    if (seg >= 0) {
        s_dma_seg = seg;
        s_dma_sel = sel;
        s_dma_cap = (u32)DMA_BUF_PRIMARY_BYTES;
        return true;
    }

    seg = __dpmi_allocate_dos_memory((int)(DMA_BUF_FALLBACK_BYTES / 16UL), &sel);
    if (seg >= 0) {
        s_dma_seg = seg;
        s_dma_sel = sel;
        s_dma_cap = (u32)DMA_BUF_FALLBACK_BYTES;
        return true;
    }

    return false;
}

static bool init_digital_driver(void)
{
    static const char *const k_dig_dlls[] = {
        "A32SBPDG.DLL",
        "A32SBDG.DLL"
    };
    size_t i;

    for (i = 0U; i < sizeof(k_dig_dlls) / sizeof(k_dig_dlls[0]); i++) {
        void *drvr = load_ail_dll(k_dig_dlls[i]);
        HDRIVER h;
        drvr_desc *desc;
        unsigned io, irq, dma, drq;
        bool has_io = false;

        if (drvr == NULL) {
            continue;
        }
        h = AIL_register_driver(drvr);
        if (h < 0) {
            free(drvr);
            continue;
        }
        desc = AIL_describe_driver(h);
        if (desc == NULL || desc->drvr_type != DSP_DRVR) {
            AIL_release_driver_handle(h);
            free(drvr);
            continue;
        }

        io  = (unsigned)desc->default_IO;
        irq = (unsigned)desc->default_IRQ;
        dma = (unsigned)desc->default_DMA;
        drq = (unsigned)desc->default_DRQ;
        parse_blaster_env(&io, &irq, &dma, &has_io);

        if (!AIL_detect_device(h, io, irq, dma, drq)) {
            AIL_release_driver_handle(h);
            free(drvr);
            continue;
        }

        if (!alloc_dma_buffer()) {
            AIL_release_driver_handle(h);
            free(drvr);
            return false;
        }

        AIL_init_driver(h, io, irq, dma, drq);
        AIL_set_digital_playback_volume(h, 127U);
        AIL_set_digital_playback_panpot(h, 64U);

        s_dig_drvr = h;
        s_dig_mem  = drvr;
        s_has_dig  = true;
        audio_log("DIG_INIT dll=%s io=0x%X irq=%u dma=%u dma_buf=%lu",
                  k_dig_dlls[i], io, irq, dma, (unsigned long)s_dma_cap);
        return true;
    }

    audio_log("DIG_INIT none");
    return false;
}

static bool init_midi_driver(void)
{
    static const char *const k_midi_dlls[] = {
        "A32SP2FM.DLL",
        "A32SBFM.DLL",
        "A32ADLIB.DLL"
    };
    size_t i;

    for (i = 0U; i < sizeof(k_midi_dlls) / sizeof(k_midi_dlls[0]); i++) {
        void *drvr = load_ail_dll(k_midi_dlls[i]);
        HDRIVER h;
        drvr_desc *desc;
        unsigned io, irq, dma, drq;
        unsigned b_io = 0U, b_irq = 0U, b_dma = 0U;
        bool has_io = false;
        unsigned tc_size;
        unsigned state_size;
        const char *gtl_name;

        if (drvr == NULL) {
            continue;
        }
        h = AIL_register_driver(drvr);
        if (h < 0) {
            free(drvr);
            continue;
        }
        desc = AIL_describe_driver(h);
        if (desc == NULL || desc->drvr_type != XMIDI_DRVR) {
            AIL_release_driver_handle(h);
            free(drvr);
            continue;
        }

        io  = (unsigned)desc->default_IO;
        irq = (unsigned)desc->default_IRQ;
        dma = (unsigned)desc->default_DMA;
        drq = (unsigned)desc->default_DRQ;
        parse_blaster_env(&b_io, &b_irq, &b_dma, &has_io);
        if (desc->default_IO == 0x220 && has_io) {
            io = b_io;
        }

        if (!AIL_detect_device(h, io, irq, dma, drq)) {
            AIL_release_driver_handle(h);
            free(drvr);
            continue;
        }

        AIL_init_driver(h, io, irq, dma, drq);

        state_size = AIL_state_table_size(h);
        if (state_size == 0U) {
            AIL_shutdown_driver(h, NULL);
            AIL_release_driver_handle(h);
            free(drvr);
            continue;
        }
        s_midi_state = malloc(state_size);
        if (s_midi_state == NULL) {
            AIL_shutdown_driver(h, NULL);
            AIL_release_driver_handle(h);
            free(drvr);
            return false;
        }

        tc_size = AIL_default_timbre_cache_size(h);
        if (tc_size > 0U) {
            s_timbre_cache = malloc(tc_size);
            if (s_timbre_cache == NULL) {
                free(s_midi_state);
                s_midi_state = NULL;
                AIL_shutdown_driver(h, NULL);
                AIL_release_driver_handle(h);
                free(drvr);
                return false;
            }
            AIL_define_timbre_cache(h, s_timbre_cache, tc_size);
        }

        gtl_name = load_gtl_for_suffix(desc->data_suffix);

        s_midi_drvr = h;
        s_midi_mem  = drvr;
        s_midi_seq  = -1;
        s_has_midi  = true;
        audio_log("MIDI_INIT dll=%s io=0x%X tc=%u state=%u gtl=%s",
                  k_midi_dlls[i], io, tc_size, state_size,
                  gtl_name != NULL ? gtl_name : "none");
        return true;
    }

    audio_log("MIDI_INIT none");
    return false;
}

static unsigned rate_hz_to_sb_tc(u16 rate_hz)
{
    u32 hz = (u32)rate_hz;
    u32 div;

    if (hz < 4000U) {
        hz = 4000U;
    } else if (hz > 44100U) {
        hz = 44100U;
    }
    div = (1000000UL + (hz / 2UL)) / hz;
    if (div >= 256UL) {
        return 0U;
    }
    return (unsigned)(256UL - div);
}

bool plat_audio_init(const PlatAudioConfig *cfg)
{
    bool want_dig  = (cfg != NULL) ? cfg->enable_dig  : true;
    bool want_midi = (cfg != NULL) ? cfg->enable_midi : true;

    if (s_initialized) {
        return true;
    }

    s_pcm_play_count    = 0U;
    s_xmi_play_count    = 0U;
    s_timbre_count      = 0U;
    s_dig_active_polls  = 0U;
    s_midi_active_polls = 0U;

    if (!want_dig && !want_midi) {
        s_initialized = true;
        audio_log("INIT disabled");
        return true;
    }

    AIL_startup();
    s_ail_started = true;
    if (!s_atexit_registered) {
        atexit(plat_audio_shutdown);
        s_atexit_registered = true;
    }

    if (want_dig) {
        (void)init_digital_driver();
    }
    if (want_midi) {
        (void)init_midi_driver();
    }

    if (!s_has_dig && !s_has_midi) {
        AIL_shutdown(NULL);
        s_ail_started = false;
    }

    s_initialized = true;
    return true;
}

void plat_audio_shutdown(void)
{
    if (!s_initialized && !s_ail_started) {
        return;
    }

    if (s_has_dig && s_dig_drvr >= 0) {
        AIL_stop_digital_playback(s_dig_drvr);
    }
    if (s_has_midi && s_midi_drvr >= 0 && s_midi_seq >= 0) {
        AIL_stop_sequence(s_midi_drvr, s_midi_seq);
        AIL_release_sequence_handle(s_midi_drvr, s_midi_seq);
        s_midi_seq = -1;
    }

    if (s_ail_started) {
        AIL_shutdown(NULL);
        s_ail_started = false;
    }

    if (s_dma_sel >= 0) {
        (void)__dpmi_free_dos_memory(s_dma_sel);
        s_dma_sel = -1;
        s_dma_seg = -1;
        s_dma_cap = 0U;
    }

    free(s_dig_mem);
    s_dig_mem = NULL;
    free(s_midi_mem);
    s_midi_mem = NULL;
    free(s_timbre_cache);
    s_timbre_cache = NULL;
    free(s_midi_state);
    s_midi_state = NULL;
    free(s_gtl_data);
    s_gtl_data = NULL;
    s_gtl_len = 0U;
    free(s_xmi_buf);
    s_xmi_buf = NULL;
    s_xmi_cap = 0U;

    audio_log("SHUTDOWN pcm=%lu xmi=%lu timbres=%lu dig_polls=%lu midi_polls=%lu",
              (unsigned long)s_pcm_play_count,
              (unsigned long)s_xmi_play_count,
              (unsigned long)s_timbre_count,
              (unsigned long)s_dig_active_polls,
              (unsigned long)s_midi_active_polls);

    s_has_dig     = false;
    s_has_midi    = false;
    s_dig_drvr    = -1;
    s_midi_drvr   = -1;
    s_midi_seq    = -1;
    s_initialized = false;
}

bool plat_audio_has_dig(void)
{
    return s_has_dig;
}

bool plat_audio_has_midi(void)
{
    return s_has_midi;
}

bool plat_audio_dig_playing(void)
{
    if (!s_has_dig || s_dig_drvr < 0) {
        return false;
    }
    if (AIL_sound_buffer_status(s_dig_drvr, 0U) != DAC_DONE) {
        s_dig_active_polls++;
        return true;
    }
    return false;
}

bool plat_audio_midi_playing(void)
{
    unsigned st;

    if (!s_has_midi || s_midi_drvr < 0 || s_midi_seq < 0) {
        return false;
    }
    st = AIL_sequence_status(s_midi_drvr, s_midi_seq);
    if (st == SEQ_PLAYING) {
        s_midi_active_polls++;
        return true;
    }
    if (st == SEQ_DONE) {
        AIL_release_sequence_handle(s_midi_drvr, s_midi_seq);
        s_midi_seq = -1;
    }
    return false;
}

void plat_audio_play_pcm(const u8 *pcm, u32 len, u16 rate_hz, u8 pan)
{
    sound_buff sb;
    unsigned sb_tc;

    if (!s_has_dig || s_dig_drvr < 0 || s_dma_seg < 0 || pcm == NULL || len == 0U) {
        return;
    }

    AIL_stop_digital_playback(s_dig_drvr);

    if (len > s_dma_cap) {
        len = s_dma_cap;
    }
    dosmemput(pcm, len, (unsigned long)s_dma_seg * 16UL);

    sb_tc = rate_hz_to_sb_tc(rate_hz);
    memset(&sb, 0, sizeof(sb));
    sb.pack_type   = 0U; /* 8-bit unsigned mono PCM */
    sb.sample_rate = sb_tc;
    sb.sel_data    = (void *)0;
    sb._sel        = (unsigned short)s_dma_sel;
    sb.seg_data    = ((unsigned)s_dma_seg) << 16;
    sb.len         = (unsigned)len;

    AIL_register_sound_buffer(s_dig_drvr, 0U, &sb);
    AIL_format_sound_buffer(s_dig_drvr, &sb);
    if (pan > 127U) {
        pan = 127U;
    }
    AIL_set_digital_playback_panpot(s_dig_drvr, (unsigned)pan);
    AIL_start_digital_playback(s_dig_drvr);

    s_pcm_play_count++;
    if (s_pcm_play_count <= 8U) {
        audio_log("PLAY_PCM #%lu len=%lu rate=%u tc=%u pan=%u",
                  (unsigned long)s_pcm_play_count,
                  (unsigned long)len,
                  (unsigned)rate_hz,
                  sb_tc,
                  (unsigned)pan);
    }
}

void plat_audio_stop_dig(void)
{
    if (!s_has_dig || s_dig_drvr < 0) {
        return;
    }
    AIL_stop_digital_playback(s_dig_drvr);
}

void plat_audio_set_pan(u8 pan)
{
    if (!s_has_dig || s_dig_drvr < 0) {
        return;
    }
    if (pan > 127U) {
        pan = 127U;
    }
    AIL_set_digital_playback_panpot(s_dig_drvr, (unsigned)pan);
}

void plat_audio_play_xmi(const u8 *xmi, u32 len, u8 vol)
{
    unsigned treq;
    unsigned installed = 0U;
    unsigned guard = 0U;

    if (!s_has_midi || s_midi_drvr < 0 || s_midi_state == NULL || xmi == NULL || len < 12U) {
        return;
    }

    plat_audio_stop_midi();

    if (len > s_xmi_cap) {
        u8 *nbuf = (u8 *)realloc(s_xmi_buf, (size_t)len);
        if (nbuf == NULL) {
            return;
        }
        s_xmi_buf = nbuf;
        s_xmi_cap = len;
    }
    memcpy(s_xmi_buf, xmi, (size_t)len);

    s_midi_seq = AIL_register_sequence(s_midi_drvr, s_xmi_buf, 0U, s_midi_state, NULL);
    if (s_midi_seq < 0) {
        return;
    }

    while (guard < MAX_TIMBRE_INSTALLS) {
        u8 bank;
        u8 patch;
        void *timb;

        treq = AIL_timbre_request(s_midi_drvr, s_midi_seq);
        if (treq == 0xFFFFFFFFU || treq == 0xFFFFU) {
            break;
        }
        bank  = (u8)((treq >> 8) & 0xFFU);
        patch = (u8)(treq & 0xFFU);
        timb  = find_gtl_timbre(bank, patch);

        if (timb == NULL) {
            break;
        }
        AIL_install_timbre(s_midi_drvr, (int)bank, (int)patch, timb);
        installed++;
        s_timbre_count++;
        guard++;
    }

    if (vol > 100U) {
        vol = 100U;
    }
    AIL_start_sequence(s_midi_drvr, s_midi_seq);
    AIL_set_relative_volume(s_midi_drvr, s_midi_seq, (unsigned)vol, 0U);

    s_xmi_play_count++;
    if (s_xmi_play_count <= 8U) {
        audio_log("PLAY_XMI #%lu len=%lu vol=%u timbres=%u status=%u",
                  (unsigned long)s_xmi_play_count,
                  (unsigned long)len,
                  (unsigned)vol,
                  installed,
                  AIL_sequence_status(s_midi_drvr, s_midi_seq));
    }
}

void plat_audio_stop_midi(void)
{
    if (!s_has_midi || s_midi_drvr < 0 || s_midi_seq < 0) {
        return;
    }
    AIL_stop_sequence(s_midi_drvr, s_midi_seq);
    AIL_release_sequence_handle(s_midi_drvr, s_midi_seq);
    s_midi_seq = -1;
}

void plat_audio_set_midi_vol(u8 vol)
{
    if (!s_has_midi || s_midi_drvr < 0 || s_midi_seq < 0) {
        return;
    }
    if (vol > 100U) {
        vol = 100U;
    }
    AIL_set_relative_volume(s_midi_drvr, s_midi_seq, (unsigned)vol, 0U);
}

} // namespace stronghold
