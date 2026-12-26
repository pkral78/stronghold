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

#include "dos_platform.hpp"

#include <cctype>
#include <cstdarg>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <dpmi.h>
#include <go32.h>
#include <type_traits>

extern "C" {
#pragma pack(push, 2)
#include "ail32.h"
#include "dll.h"
#pragma pack(pop)
}

namespace stronghold {

STATIC_ASSERT(sizeof(sound_buff) == 22, "sound_buff must be 22 bytes for AIL/32 WR DLLs");
STATIC_ASSERT(sizeof(__dpmi_regs) == 52, "__dpmi_regs must retain native DJGPP ABI");
STATIC_ASSERT(sizeof(AudioConfig) == 2, "AudioConfig ABI must match callers");
STATIC_ASSERT(offsetof(AudioConfig, enable_midi) == 1, "AudioConfig field layout");
static_assert(std::is_same_v<HDRIVER, int>, "HDRIVER must be int");
static_assert(std::is_same_v<HSEQUENCE, int>, "HSEQUENCE must be int");

namespace {

constexpr unsigned long kDmaBufPrimaryBytes  = 65536UL;
constexpr unsigned long kDmaBufFallbackBytes = 32768UL;
constexpr unsigned      kMaxTimbreInstalls   = 256U;

void audio_log(const char *fmt, ...)
{
    const char *path = std::getenv("STRONG_AUDIO_LOG");
    FILE *fp;
    va_list ap;

    if (path == nullptr || path[0] == '\0') {
        return;
    }
    fp = std::fopen(path, "a");
    if (fp == nullptr) {
        return;
    }
    va_start(ap, fmt);
    std::vfprintf(fp, fmt, ap);
    va_end(ap);
    std::fputc('\n', fp);
    std::fclose(fp);
}

void parse_blaster_env(unsigned *io, unsigned *irq, unsigned *dma, bool *has_io)
{
    const char *env = std::getenv("BLASTER");
    const char *p;

    *has_io = false;
    if (env == nullptr) {
        return;
    }

    p = env;
    while (*p != '\0') {
        char key;
        char *end = nullptr;

        while (*p != '\0' && std::isspace((unsigned char)*p)) {
            p++;
        }
        if (*p == '\0') {
            break;
        }
        key = (char)std::toupper((unsigned char)*p++);
        if (key == 'A') {
            unsigned long v = std::strtoul(p, &end, 16);
            if (end != p) {
                *io = (unsigned)v;
                *has_io = true;
                p = end;
            }
        } else if (key == 'I') {
            unsigned long v = std::strtoul(p, &end, 10);
            if (end != p) {
                *irq = (unsigned)v;
                p = end;
            }
        } else if (key == 'D') {
            unsigned long v = std::strtoul(p, &end, 10);
            if (end != p) {
                *dma = (unsigned)v;
                p = end;
            }
        } else {
            while (*p != '\0' && !std::isspace((unsigned char)*p)) {
                p++;
            }
        }
    }
}

void *load_ail_dll(const char *filename)
{
    char name_buf[64];
    void *raw;
    void *image;
    size_t len = std::strlen(filename);

    if (len == 0U || len >= sizeof(name_buf)) {
        return nullptr;
    }
    std::memcpy(name_buf, filename, len + 1U);

    raw = FILE_read(name_buf, nullptr);
    if (raw == nullptr) {
        return nullptr;
    }
    image = DLL_load(raw, DLLMEM_ALLOC | DLLSRC_MEM, nullptr);
    std::free(raw);
    return image;
}

unsigned rate_hz_to_sb_tc(u16 rate_hz)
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

} // namespace

Ail32Audio::~Ail32Audio()
{
    shutdown();
}

bool Ail32Audio::load_gtl_path(const char *path)
{
    FILE *fp = std::fopen(path, "rb");
    if (fp == nullptr) {
        return false;
    }
    if (std::fseek(fp, 0L, SEEK_END) != 0) {
        std::fclose(fp);
        return false;
    }
    long sz = std::ftell(fp);
    if (sz <= 0L || sz > 262144L || std::fseek(fp, 0L, SEEK_SET) != 0) {
        std::fclose(fp);
        return false;
    }
    u8 *buf = static_cast<u8 *>(std::malloc((size_t)sz));
    if (buf == nullptr) {
        std::fclose(fp);
        return false;
    }
    if (std::fread(buf, 1U, (size_t)sz, fp) != (size_t)sz) {
        std::free(buf);
        std::fclose(fp);
        return false;
    }
    std::fclose(fp);
    if (gtl_data_ != nullptr) {
        std::free(gtl_data_);
        gtl_data_ = nullptr;
        gtl_len_  = 0U;
    }
    gtl_data_ = buf;
    gtl_len_  = (u32)sz;
    return true;
}

const char *Ail32Audio::load_gtl_for_suffix(const char *suffix)
{
    if (suffix != nullptr && suffix[0] != '\0') {
        std::snprintf(gtl_path_buf_, sizeof(gtl_path_buf_), "SAMPLE.%.3s", suffix);
        if (load_gtl_path(gtl_path_buf_)) {
            return gtl_path_buf_;
        }
    }
    if (load_gtl_path("SAMPLE.OPL")) {
        return "SAMPLE.OPL";
    }
    if (load_gtl_path("SAMPLE.AD")) {
        return "SAMPLE.AD";
    }
    return nullptr;
}

void *Ail32Audio::find_gtl_timbre(u8 bank, u8 patch) const
{
    u32 off = 0U;

    if (gtl_data_ == nullptr || gtl_len_ < 6U) {
        return nullptr;
    }

    while (off + 6U <= gtl_len_) {
        u8 ent_patch = gtl_data_[off + 0U];
        u8 ent_bank  = gtl_data_[off + 1U];

        if (ent_bank == 0xFFU) {
            return nullptr;
        }
        if (ent_bank == bank && ent_patch == patch) {
            u32 data_off = (u32)gtl_data_[off + 2U]
                         | ((u32)gtl_data_[off + 3U] << 8)
                         | ((u32)gtl_data_[off + 4U] << 16)
                         | ((u32)gtl_data_[off + 5U] << 24);
            if (data_off > gtl_len_ || gtl_len_ - data_off < 2U) {
                return nullptr;
            }
            u16 tlen = (u16)((u16)gtl_data_[data_off] | ((u16)gtl_data_[data_off + 1U] << 8));
            if (tlen < 2U || (u32)tlen > gtl_len_ - data_off) {
                return nullptr;
            }
            return static_cast<void *>(gtl_data_ + data_off);
        }
        off += 6U;
    }

    return nullptr;
}

bool Ail32Audio::alloc_dma_buffer()
{
    int sel = -1;
    int seg = __dpmi_allocate_dos_memory((int)(kDmaBufPrimaryBytes / 16UL), &sel);
    if (seg >= 0) {
        dma_seg_ = seg;
        dma_sel_ = sel;
        dma_cap_ = (u32)kDmaBufPrimaryBytes;
        return true;
    }

    seg = __dpmi_allocate_dos_memory((int)(kDmaBufFallbackBytes / 16UL), &sel);
    if (seg >= 0) {
        dma_seg_ = seg;
        dma_sel_ = sel;
        dma_cap_ = (u32)kDmaBufFallbackBytes;
        return true;
    }

    return false;
}

bool Ail32Audio::init_digital_driver()
{
    static const char *const k_dig_dlls[] = {
        "A32SBPDG.DLL",
        "A32SBDG.DLL"
    };

    for (size_t i = 0U; i < sizeof(k_dig_dlls) / sizeof(k_dig_dlls[0]); i++) {
        void *drvr = load_ail_dll(k_dig_dlls[i]);
        if (drvr == nullptr) {
            continue;
        }
        HDRIVER h = AIL_register_driver(drvr);
        if (h < 0) {
            std::free(drvr);
            continue;
        }
        drvr_desc *desc = AIL_describe_driver(h);
        if (desc == nullptr || desc->drvr_type != DSP_DRVR) {
            AIL_release_driver_handle(h);
            std::free(drvr);
            continue;
        }

        unsigned io  = (unsigned)desc->default_IO;
        unsigned irq = (unsigned)desc->default_IRQ;
        unsigned dma = (unsigned)desc->default_DMA;
        unsigned drq = (unsigned)desc->default_DRQ;
        bool has_io = false;
        parse_blaster_env(&io, &irq, &dma, &has_io);

        if (!AIL_detect_device(h, io, irq, dma, drq)) {
            AIL_release_driver_handle(h);
            std::free(drvr);
            continue;
        }

        if (!alloc_dma_buffer()) {
            AIL_release_driver_handle(h);
            std::free(drvr);
            return false;
        }

        AIL_init_driver(h, io, irq, dma, drq);
        AIL_set_digital_playback_volume(h, 127U);
        AIL_set_digital_playback_panpot(h, 64U);

        dig_drvr_ = h;
        dig_mem_  = drvr;
        has_dig_  = true;
        audio_log("DIG_INIT dll=%s io=0x%X irq=%u dma=%u dma_buf=%lu",
                  k_dig_dlls[i], io, irq, dma, (unsigned long)dma_cap_);
        return true;
    }

    audio_log("DIG_INIT none");
    return false;
}

bool Ail32Audio::init_midi_driver()
{
    static const char *const k_midi_dlls[] = {
        "A32SP2FM.DLL",
        "A32SBFM.DLL",
        "A32ADLIB.DLL"
    };

    for (size_t i = 0U; i < sizeof(k_midi_dlls) / sizeof(k_midi_dlls[0]); i++) {
        void *drvr = load_ail_dll(k_midi_dlls[i]);
        if (drvr == nullptr) {
            continue;
        }
        HDRIVER h = AIL_register_driver(drvr);
        if (h < 0) {
            std::free(drvr);
            continue;
        }
        drvr_desc *desc = AIL_describe_driver(h);
        if (desc == nullptr || desc->drvr_type != XMIDI_DRVR) {
            AIL_release_driver_handle(h);
            std::free(drvr);
            continue;
        }

        unsigned io  = (unsigned)desc->default_IO;
        unsigned irq = (unsigned)desc->default_IRQ;
        unsigned dma = (unsigned)desc->default_DMA;
        unsigned drq = (unsigned)desc->default_DRQ;
        unsigned b_io = 0U, b_irq = 0U, b_dma = 0U;
        bool has_io = false;
        parse_blaster_env(&b_io, &b_irq, &b_dma, &has_io);
        if (desc->default_IO == 0x220 && has_io) {
            io = b_io;
        }

        if (!AIL_detect_device(h, io, irq, dma, drq)) {
            AIL_release_driver_handle(h);
            std::free(drvr);
            continue;
        }

        AIL_init_driver(h, io, irq, dma, drq);

        unsigned state_size = AIL_state_table_size(h);
        if (state_size == 0U) {
            AIL_shutdown_driver(h, nullptr);
            AIL_release_driver_handle(h);
            std::free(drvr);
            continue;
        }
        midi_state_ = std::malloc(state_size);
        if (midi_state_ == nullptr) {
            AIL_shutdown_driver(h, nullptr);
            AIL_release_driver_handle(h);
            std::free(drvr);
            return false;
        }

        unsigned tc_size = AIL_default_timbre_cache_size(h);
        if (tc_size > 0U) {
            timbre_cache_ = std::malloc(tc_size);
            if (timbre_cache_ == nullptr) {
                std::free(midi_state_);
                midi_state_ = nullptr;
                AIL_shutdown_driver(h, nullptr);
                AIL_release_driver_handle(h);
                std::free(drvr);
                return false;
            }
            AIL_define_timbre_cache(h, timbre_cache_, tc_size);
        }

        const char *gtl_name = load_gtl_for_suffix(desc->data_suffix);

        midi_drvr_ = h;
        midi_mem_  = drvr;
        midi_seq_  = -1;
        has_midi_  = true;
        audio_log("MIDI_INIT dll=%s io=0x%X tc=%u state=%u gtl=%s",
                  k_midi_dlls[i], io, tc_size, state_size,
                  gtl_name != nullptr ? gtl_name : "none");
        return true;
    }

    audio_log("MIDI_INIT none");
    return false;
}

bool Ail32Audio::init(const AudioConfig &cfg)
{
    if (initialized_) {
        return true;
    }

    pcm_play_count_    = 0U;
    xmi_play_count_    = 0U;
    timbre_count_      = 0U;
    dig_active_polls_  = 0U;
    midi_active_polls_ = 0U;

    if (!cfg.enable_dig && !cfg.enable_midi) {
        initialized_ = true;
        audio_log("INIT disabled");
        return true;
    }

    AIL_startup();
    ail_started_ = true;

    if (cfg.enable_dig) {
        (void)init_digital_driver();
    }
    if (cfg.enable_midi) {
        (void)init_midi_driver();
    }

    if (!has_dig_ && !has_midi_) {
        AIL_shutdown(nullptr);
        ail_started_ = false;
    }

    initialized_ = true;
    return true;
}

void Ail32Audio::shutdown()
{
    if (!initialized_ && !ail_started_) {
        return;
    }

    if (has_dig_ && dig_drvr_ >= 0) {
        AIL_stop_digital_playback(dig_drvr_);
    }
    if (has_midi_ && midi_drvr_ >= 0 && midi_seq_ >= 0) {
        AIL_stop_sequence(midi_drvr_, midi_seq_);
        AIL_release_sequence_handle(midi_drvr_, midi_seq_);
        midi_seq_ = -1;
    }

    if (ail_started_) {
        AIL_shutdown(nullptr);
        ail_started_ = false;
    }

    if (dma_sel_ >= 0) {
        (void)__dpmi_free_dos_memory(dma_sel_);
        dma_sel_ = -1;
        dma_seg_ = -1;
        dma_cap_ = 0U;
    }

    std::free(dig_mem_);
    dig_mem_ = nullptr;
    std::free(midi_mem_);
    midi_mem_ = nullptr;
    std::free(timbre_cache_);
    timbre_cache_ = nullptr;
    std::free(midi_state_);
    midi_state_ = nullptr;
    std::free(gtl_data_);
    gtl_data_ = nullptr;
    gtl_len_ = 0U;
    std::free(xmi_buf_);
    xmi_buf_ = nullptr;
    xmi_cap_ = 0U;

    audio_log("SHUTDOWN pcm=%lu xmi=%lu timbres=%lu dig_polls=%lu midi_polls=%lu",
              (unsigned long)pcm_play_count_,
              (unsigned long)xmi_play_count_,
              (unsigned long)timbre_count_,
              (unsigned long)dig_active_polls_,
              (unsigned long)midi_active_polls_);

    has_dig_     = false;
    has_midi_    = false;
    dig_drvr_    = -1;
    midi_drvr_   = -1;
    midi_seq_    = -1;
    initialized_ = false;
}

void Ail32Audio::emergency_shutdown() noexcept
{
    if (!initialized_ && !ail_started_) {
        return;
    }

    if (has_dig_ && dig_drvr_ >= 0) {
        AIL_stop_digital_playback(dig_drvr_);
    }
    if (has_midi_ && midi_drvr_ >= 0 && midi_seq_ >= 0) {
        AIL_stop_sequence(midi_drvr_, midi_seq_);
        AIL_release_sequence_handle(midi_drvr_, midi_seq_);
        midi_seq_ = -1;
    }
    if (ail_started_) {
        AIL_shutdown(nullptr);
        ail_started_ = false;
    }

    has_dig_     = false;
    has_midi_    = false;
    dig_drvr_    = -1;
    midi_drvr_   = -1;
    initialized_ = false;
}

bool Ail32Audio::has_dig() const
{
    return has_dig_;
}

bool Ail32Audio::has_midi() const
{
    return has_midi_;
}

bool Ail32Audio::dig_playing()
{
    if (!has_dig_ || dig_drvr_ < 0) {
        return false;
    }
    if (AIL_sound_buffer_status(dig_drvr_, 0U) != DAC_DONE) {
        dig_active_polls_++;
        return true;
    }
    return false;
}

bool Ail32Audio::midi_playing()
{
    if (!has_midi_ || midi_drvr_ < 0 || midi_seq_ < 0) {
        return false;
    }
    unsigned st = AIL_sequence_status(midi_drvr_, midi_seq_);
    if (st == SEQ_PLAYING) {
        midi_active_polls_++;
        return true;
    }
    if (st == SEQ_DONE) {
        AIL_release_sequence_handle(midi_drvr_, midi_seq_);
        midi_seq_ = -1;
    }
    return false;
}

void Ail32Audio::play_pcm(const u8 *pcm, u32 len, u16 rate_hz, u8 pan)
{
    sound_buff sb;
    unsigned sb_tc;

    if (!has_dig_ || dig_drvr_ < 0 || dma_seg_ < 0 || pcm == nullptr || len == 0U) {
        return;
    }

    AIL_stop_digital_playback(dig_drvr_);

    if (len > dma_cap_) {
        len = dma_cap_;
    }
    dosmemput(pcm, len, (unsigned long)dma_seg_ * 16UL);

    sb_tc = rate_hz_to_sb_tc(rate_hz);
    std::memset(&sb, 0, sizeof(sb));
    sb.pack_type   = 0U; /* 8-bit unsigned mono PCM */
    sb.sample_rate = sb_tc;
    sb.sel_data    = (void *)0;
    sb._sel        = (unsigned short)dma_sel_;
    sb.seg_data    = ((unsigned)dma_seg_) << 16;
    sb.len         = (unsigned)len;

    AIL_register_sound_buffer(dig_drvr_, 0U, &sb);
    AIL_format_sound_buffer(dig_drvr_, &sb);
    if (pan > 127U) {
        pan = 127U;
    }
    AIL_set_digital_playback_panpot(dig_drvr_, (unsigned)pan);
    AIL_start_digital_playback(dig_drvr_);

    pcm_play_count_++;
    if (pcm_play_count_ <= 8U) {
        audio_log("PLAY_PCM #%lu len=%lu rate=%u tc=%u pan=%u",
                  (unsigned long)pcm_play_count_,
                  (unsigned long)len,
                  (unsigned)rate_hz,
                  sb_tc,
                  (unsigned)pan);
    }
}

void Ail32Audio::stop_dig()
{
    if (!has_dig_ || dig_drvr_ < 0) {
        return;
    }
    AIL_stop_digital_playback(dig_drvr_);
}

void Ail32Audio::set_pan(u8 pan)
{
    if (!has_dig_ || dig_drvr_ < 0) {
        return;
    }
    if (pan > 127U) {
        pan = 127U;
    }
    AIL_set_digital_playback_panpot(dig_drvr_, (unsigned)pan);
}

void Ail32Audio::play_xmi(const u8 *xmi, u32 len, u8 vol)
{
    unsigned installed = 0U;
    unsigned guard = 0U;

    if (!has_midi_ || midi_drvr_ < 0 || midi_state_ == nullptr || xmi == nullptr || len < 12U) {
        return;
    }

    stop_midi();

    if (len > xmi_cap_) {
        u8 *nbuf = static_cast<u8 *>(std::realloc(xmi_buf_, (size_t)len));
        if (nbuf == nullptr) {
            return;
        }
        xmi_buf_ = nbuf;
        xmi_cap_ = len;
    }
    std::memcpy(xmi_buf_, xmi, (size_t)len);

    midi_seq_ = AIL_register_sequence(midi_drvr_, xmi_buf_, 0U, midi_state_, nullptr);
    if (midi_seq_ < 0) {
        return;
    }

    while (guard < kMaxTimbreInstalls) {
        unsigned treq = AIL_timbre_request(midi_drvr_, midi_seq_);
        if (treq == 0xFFFFFFFFU || treq == 0xFFFFU) {
            break;
        }
        u8 bank  = (u8)((treq >> 8) & 0xFFU);
        u8 patch = (u8)(treq & 0xFFU);
        void *timb = find_gtl_timbre(bank, patch);

        if (timb == nullptr) {
            break;
        }
        AIL_install_timbre(midi_drvr_, (int)bank, (int)patch, timb);
        installed++;
        timbre_count_++;
        guard++;
    }

    if (vol > 100U) {
        vol = 100U;
    }
    AIL_start_sequence(midi_drvr_, midi_seq_);
    AIL_set_relative_volume(midi_drvr_, midi_seq_, (unsigned)vol, 0U);

    xmi_play_count_++;
    if (xmi_play_count_ <= 8U) {
        audio_log("PLAY_XMI #%lu len=%lu vol=%u timbres=%u status=%u",
                  (unsigned long)xmi_play_count_,
                  (unsigned long)len,
                  (unsigned)vol,
                  installed,
                  AIL_sequence_status(midi_drvr_, midi_seq_));
    }
}

void Ail32Audio::stop_midi()
{
    if (!has_midi_ || midi_drvr_ < 0 || midi_seq_ < 0) {
        return;
    }
    AIL_stop_sequence(midi_drvr_, midi_seq_);
    AIL_release_sequence_handle(midi_drvr_, midi_seq_);
    midi_seq_ = -1;
}

void Ail32Audio::set_midi_vol(u8 vol)
{
    if (!has_midi_ || midi_drvr_ < 0 || midi_seq_ < 0) {
        return;
    }
    if (vol > 100U) {
        vol = 100U;
    }
    AIL_set_relative_volume(midi_drvr_, midi_seq_, (unsigned)vol, 0U);
}

} // namespace stronghold
