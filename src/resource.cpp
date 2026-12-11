/*
 * resource.cpp: RAII AssetStore — flat-memory file I/O, in-RAM STRONG.DAT image,
 *               directory parser, allocator, temp string ring, and resource access.
 */
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "asset_store.hpp"
#include "engine_context.hpp"
#include "strong.hpp"
#include "globals.hpp"
#include "endian.hpp"

namespace stronghold {

namespace {

u32 range_avail_bytes(const void *ptr, const u8 *buf, u32 buf_size)
{
    if (ptr == nullptr || buf == nullptr || buf_size == 0U) {
        return 0U;
    }
    uintptr_t p    = reinterpret_cast<uintptr_t>(ptr);
    uintptr_t base = reinterpret_cast<uintptr_t>(buf);
    if (p >= base && p < base + static_cast<uintptr_t>(buf_size)) {
        return buf_size - static_cast<u32>(p - base);
    }
    return 0U;
}

} // namespace

AssetStore::AssetStore(IVideo &video, IFileSystem &fs)
    : video_(video)
    , fs_(fs)
    , rng_(nullptr)
{
    file_handles.fill(-1);
}

AssetStore::AssetStore(IVideo &video, IFileSystem &fs, Rng &rng)
    : video_(video)
    , fs_(fs)
    , rng_(&rng)
{
    file_handles.fill(-1);
}

AssetStore::~AssetStore()
{
    shutdown();
}

u32 AssetStore::non_heap_avail_bytes(const void *ptr) const
{
    u32 avail = range_avail_bytes(ptr, video_.scratch_fb(), kScreenFbSize);
    if (avail != 0U) {
        return avail;
    }
    avail = range_avail_bytes(ptr, video_.screen_fb(), kScreenFbSize);
    if (avail != 0U) {
        return avail;
    }
    return range_avail_bytes(ptr, dat_image_data(), dat_image_size());
}

void AssetStore::clear_named_handles()
{
    demo_save_entry = nullptr;
    font_entry_1    = nullptr;
    font_entry_2    = nullptr;
    font_entry_3    = nullptr;
    last_font_size  = 0U;
    glyph_7f_sprite = nullptr;

    for (auto &p : cursor_entries)   { p = nullptr; }
    pal_hdr_entry = nullptr;
    pal_entry     = nullptr;
    for (auto &p : season_pals)      { p = nullptr; }
    for (auto &p : sky_banners)      { p = nullptr; }
    backdrop_sprite    = nullptr;
    hud_frame_sprite   = nullptr;
    hud_overlay_sprite = nullptr;
    bottom_bar_sprite  = nullptr;
    msg_box_sprite     = nullptr;
    for (auto &p : portrait_sprites) { p = nullptr; }
    for (auto &p : hud_buttons)      { p = nullptr; }
    for (auto &p : panel_bgs)        { p = nullptr; }
    mini_tri_bg    = nullptr;
    tri_corner     = nullptr;
    talkwin_bg     = nullptr;
    for (auto &p : talkwin_parts)    { p = nullptr; }
    for (auto &p : dialog_btns)      { p = nullptr; }
    powerbar_bg    = nullptr;
    msg_frame_icon = nullptr;
    for (auto &p : sun_anim_frames)  { p = nullptr; }
    for (auto &p : hourglass_frames) { p = nullptr; }
    for (auto &p : combat_stars)     { p = nullptr; }
    for (auto &p : star_sparkle)     { p = nullptr; }
    for (auto &p : spell_bolts)      { p = nullptr; }
    for (auto &p : csite_crane)      { p = nullptr; }
    for (auto &p : csite_wide)       { p = nullptr; }
    for (auto &p : csite_small)      { p = nullptr; }
    for (auto &p : worker_dig)       { p = nullptr; }
    for (auto &p : worker_carry)     { p = nullptr; }
    for (auto &p : worker_climb)     { p = nullptr; }
    for (auto &p : worker_saw)       { p = nullptr; }
    for (auto &p : worker_hammer)    { p = nullptr; }
    for (auto &p : worker_walk)      { p = nullptr; }
    for (auto &p : scene_sprites)    { p = nullptr; }
    for (auto &p : title_screens)    { p = nullptr; }
    ssi_logo = nullptr;
    for (auto &p : intro_assets)     { p = nullptr; }
    for (auto &p : help_entries)     { p = nullptr; }

    drv_cmidpak   = nullptr;
    drv_midpak_ad = nullptr;
    for (auto &p : midi_drv_entries) { p = nullptr; }
    for (auto &p : dig_drv_entries)  { p = nullptr; }
    for (auto &p : snd_entries)      { p = nullptr; }

    unit_rt.fill(UnitRuntime{});
    std::memset(bldg_anim_flags, 0, sizeof(bldg_anim_flags));
    std::memset(bldg_sprites_a, 0, sizeof(bldg_sprites_a));
    std::memset(bldg_sprites_b, 0, sizeof(bldg_sprites_b));
}

int AssetStore::open_file(i16 file_id)
{
    if (file_id < 0 || static_cast<size_t>(file_id) >= kFileTableCount) {
        return -1;
    }
    const size_t idx = static_cast<size_t>(file_id);
    if (file_id == 0 && !dat_image_.empty()) {
        file_handles[0] = -1;
        file_sizes[0]   = dat_image_size();
        file_pos[0]     = 0U;
        return 0;
    }
    if (file_handles[idx] >= 0) {
        fs_.close(file_handles[idx]);
        file_handles[idx] = -1;
    }
    file_handles[idx] = fs_.open_read(g_file_names[idx]);
    file_pos[idx]     = 0U;
    if (file_handles[idx] >= 0 &&
        (file_sizes[idx] == 0U || file_sizes[idx] == 0x7FFFFFFFUL)) {
        i32 sz = fs_.size(file_handles[idx]);
        file_sizes[idx] = (sz > 0) ? static_cast<u32>(sz) : 0U;
    }
    return static_cast<int>(file_id);
}

void AssetStore::close_file(i16 file_id)
{
    if (file_id < 0 || static_cast<size_t>(file_id) >= kFileTableCount) {
        return;
    }
    const size_t idx = static_cast<size_t>(file_id);
    if (file_id == 0 && !dat_image_.empty()) {
        file_handles[0] = -1;
        return;
    }
    if (file_handles[idx] >= 0) {
        fs_.close(file_handles[idx]);
        file_handles[idx] = -1;
    }
}

u32 AssetStore::read_file(i16 file_id, void *buf, u32 count)
{
    const u32 orig_count = count;

    if (file_id < 0 || static_cast<size_t>(file_id) >= kFileTableCount || buf == nullptr) {
        return orig_count;
    }
    if (count == 0U) {
        return 0U;
    }

    const size_t idx = static_cast<size_t>(file_id);
    if (file_id == 0 && !dat_image_.empty()) {
        const u32 img_sz = dat_image_size();
        if (file_pos[0] >= img_sz) {
            return orig_count;
        }
        const u32 avail   = img_sz - file_pos[0];
        const u32 to_copy = (count <= avail) ? count : avail;
        std::memcpy(buf, dat_image_.data() + file_pos[0], static_cast<size_t>(to_copy));
        file_pos[0] += to_copy;
        return orig_count - to_copy;
    }

    if (file_handles[idx] < 0) {
        return orig_count;
    }
    if (file_pos[idx] >= file_sizes[idx]) {
        return orig_count;
    }
    const u32 avail   = file_sizes[idx] - file_pos[idx];
    const u32 to_copy = (count <= avail) ? count : avail;
    u8 *dst = static_cast<u8 *>(buf);
    u32 rem = to_copy;
    while (rem > 0U) {
        i32 got = fs_.read(file_handles[idx], dst, rem);
        if (got <= 0) {
            break;
        }
        dst += static_cast<u32>(got);
        file_pos[idx] += static_cast<u32>(got);
        rem -= static_cast<u32>(got);
    }
    return orig_count - (to_copy - rem);
}

void AssetStore::init_files()
{
    shutdown();

    file_handles.fill(-1);
    file_flags.fill(0U);
    file_sizes.fill(0U);
    file_pos.fill(0U);
    file_aux.fill(0U);

    int fd = fs_.open_read(g_file_names[0]);
    if (fd < 0) {
        fatal_error(0x47);
        return;
    }
    i32 fsize = fs_.size(fd);
    if (fsize <= 0) {
        fs_.close(fd);
        fatal_error(0x47);
        return;
    }

    dat_image_.resize(static_cast<size_t>(fsize));

    u32 total = 0U;
    while (total < static_cast<u32>(fsize)) {
        i32 got = fs_.read(fd, dat_image_.data() + total, static_cast<u32>(fsize) - total);
        if (got <= 0) {
            break;
        }
        total += static_cast<u32>(got);
    }
    fs_.close(fd);

    if (total != static_cast<u32>(fsize)) {
        dat_image_.clear();
        fatal_error(0x47);
        return;
    }

    file_sizes[0] = dat_image_size();
    file_pos[0]   = 0U;
}

u32 AssetStore::load_dat_directory()
{
    const u32 img_sz = dat_image_size();
    if (dat_image_.empty() || img_sz < 4U) {
        fatal_error(0x47);
        return 0U;
    }

    const u32 dir_off = rd_u32_le(dat_image_.data());
    if (dir_off < 4U || dir_off > img_sz) {
        fatal_error(0x47);
        return 0U;
    }

    const u32 entry_count = (img_sz - dir_off) / DAT_DISK_RECORD_SIZE;
    if (entry_count == 0U) {
        fatal_error(0x47);
        return 0U;
    }

    const u32 alloc_count = (entry_count > DAT_MAX_ENTRIES) ? entry_count : DAT_MAX_ENTRIES;
    dat_entries_.assign(static_cast<size_t>(alloc_count), DatEntry{});

    for (u32 i = 0U; i < entry_count; i++) {
        const u8 *rec = dat_image_.data() + dir_off + i * DAT_DISK_RECORD_SIZE;
        dat_entries_[i].flag   = rec[0];
        dat_entries_[i].offset = rd_u32_le(rec + 1);
        dat_entries_[i].size   = rd_u32_le(rec + 5);
        dat_entries_[i].data   = nullptr;
    }

    dat_write_pos_   = dir_off;
    dat_entry_count_ = entry_count;
    dat_cursor_      = dat_entries_.data();
    dat_count_       = 0U;
    return entry_count;
}

void AssetStore::alloc_pack_directory(u32 count)
{
    dat_entries_.assign(static_cast<size_t>(count), DatEntry{});
    dat_cursor_      = dat_entries_.empty() ? nullptr : dat_entries_.data();
    dat_count_       = 0U;
    dat_entry_count_ = 0U;
}

DatEntry *AssetStore::next_dat_entry()
{
    if (dat_count_ < DAT_MAX_ENTRIES && dat_cursor_ != nullptr) {
        DatEntry *entry = dat_cursor_;
        dat_count_++;
        dat_cursor_++;
        return entry;
    }
    fatal_error(0x24);
    return nullptr;
}

void AssetStore::alloc_anim_tables()
{
    anim_tables.assign(kMaxAnimTables, AnimTable{});
    anim_table_count = 0U;
    fx_anim_table    = nullptr;
}

void AssetStore::init_bldg_anim_frames()
{
    for (size_t i = 0U; i < 3U; i++) {
        bldg_anim_frames[i].assign(static_cast<size_t>(anim_counts[i]), nullptr);
    }
}

void AssetStore::shutdown()
{
    for (size_t i = 0U; i < kFileTableCount; i++) {
        if (file_handles[i] >= 0) {
            fs_.close(file_handles[i]);
            file_handles[i] = -1;
        }
    }
    if (dat_out_fd_ >= 0) {
        fs_.close(dat_out_fd_);
        dat_out_fd_ = -1;
    }
    dat_fd_ = -1;

    flush_temp_strings();

    /* Free parsed bitmap fonts while dat_image_ bounds are still valid */
    if (font != nullptr) {
        free(font);
        font = nullptr;
    }
    if (font_2 != nullptr) {
        free(font_2);
        font_2 = nullptr;
    }
    if (font_3 != nullptr) {
        if (font_4 == font_3) {
            font_4 = nullptr;
        }
        free(font_3);
        font_3 = nullptr;
    }
    if (font_4 != nullptr) {
        free(font_4);
        font_4 = nullptr;
    }

    for (auto &frames : bldg_anim_frames) {
        frames.clear();
    }
    anim_tables.clear();
    anim_table_count = 0U;
    fx_anim_table    = nullptr;

    dat_entries_.clear();
    dat_cursor_      = nullptr;
    dat_count_       = 0U;
    dat_entry_count_ = 0U;

    dat_image_.clear();
    dat_write_pos_ = 0U;

    clear_named_handles();
}

void AssetStore::seek_file(i16 file_id, u32 pos)
{
    if (file_id < 0 || static_cast<size_t>(file_id) >= kFileTableCount) {
        return;
    }
    const size_t idx = static_cast<size_t>(file_id);
    if (file_id == 0 && !dat_image_.empty()) {
        file_pos[0] = pos;
        return;
    }
    if (file_handles[idx] >= 0) {
        fs_.seek(file_handles[idx], static_cast<i32>(pos), SEEK_SET);
    }
    file_pos[idx] = pos;
}

u32 AssetStore::tell_file(i16 file_id) const
{
    if (file_id < 0 || static_cast<size_t>(file_id) >= kFileTableCount) {
        return 0U;
    }
    return file_pos[static_cast<size_t>(file_id)];
}

void AssetStore::free(void *ptr)
{
    if (ptr == nullptr || non_heap_avail_bytes(ptr) != 0U) {
        return;
    }
    std::free(ptr);
}

void *AssetStore::alloc(u32 size)
{
    if (size == 0xFA0FUL) {
        return video_.scratch_fb();
    }
    if (size == 0U) {
        fatal_error(0x1C);
        return nullptr;
    }
    void *p = std::malloc(static_cast<size_t>(size));
    if (p == nullptr && allow_oom_null == 0U) {
        fatal_error(0x14);
    }
    return p;
}

void *AssetStore::realloc(void *ptr, u32 new_size)
{
    if (ptr == nullptr) {
        return alloc(new_size);
    }
    if (new_size == 0U) {
        fatal_error(0x13);
        return nullptr;
    }
    if (ptr == static_cast<void *>(video_.scratch_fb()) && new_size == 0xFA0FUL) {
        return video_.scratch_fb();
    }
    u32 avail = non_heap_avail_bytes(ptr);
    if (avail != 0U) {
        u32 copy_len = (new_size < avail) ? new_size : avail;
        void *p = std::malloc(static_cast<size_t>(new_size));
        if (p == nullptr) {
            if (allow_oom_null == 0U) {
                fatal_error(0x14);
            }
            return nullptr;
        }
        std::memcpy(p, ptr, static_cast<size_t>(copy_len));
        return p;
    }
    void *p = std::realloc(ptr, static_cast<size_t>(new_size));
    if (p == nullptr && allow_oom_null == 0U) {
        fatal_error(0x14);
    }
    return p;
}

void *AssetStore::alloc_cache(u32 size)
{
    if (size == 0U) {
        fatal_error(0x1C);
        return nullptr;
    }
    void *p = std::malloc(static_cast<size_t>(size));
    if (p == nullptr && allow_oom_null == 0U) {
        fatal_error(0x15);
    }
    return p;
}

char *AssetStore::vfmt_temp(const char *fmt, va_list ap)
{
    char buf[256];
    buf[0] = '\0';
    temp_str_idx_ = static_cast<u8>((temp_str_idx_ + 1U) & 7U);
    (void)std::vsnprintf(buf, sizeof(buf), fmt, ap);
    temp_strs_[temp_str_idx_] = buf;
    return temp_strs_[temp_str_idx_].data();
}

char *AssetStore::fmt_temp(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    char *slot = vfmt_temp(fmt, ap);
    va_end(ap);
    return slot;
}

char *AssetStore::sprintf(char *dst, const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    (void)std::vsnprintf(dst, 4096U, fmt, ap);
    va_end(ap);
    return dst;
}

void AssetStore::flush_temp_strings()
{
    for (auto &s : temp_strs_) {
        s.clear();
    }
}

void AssetStore::reset_file_sizes()
{
    file_flags.fill(0U);
    file_sizes.fill(0x7FFFFFFFUL);
    if (!dat_image_.empty()) {
        file_sizes[0] = dat_image_size();
    }
}

u32 AssetStore::get_file_size(i16 file_id)
{
    if (file_id < 0 || static_cast<size_t>(file_id) >= kFileTableCount) {
        return 0U;
    }
    const size_t idx = static_cast<size_t>(file_id);
    if (file_id == 0 && !dat_image_.empty()) {
        file_sizes[0] = dat_image_size();
        return file_sizes[0];
    }
    if (file_sizes[idx] == 0x7FFFFFFFUL) {
        int fd = fs_.open_read(g_file_names[idx]);
        if (fd < 0) {
            file_sizes[idx] = 0U;
        } else {
            i32 sz = fs_.size(fd);
            file_sizes[idx] = (sz > 0) ? static_cast<u32>(sz) : 0U;
            fs_.close(fd);
        }
    }
    return file_sizes[idx];
}

u16 AssetStore::rand_range(i16 max_val)
{
    if (rng_ == nullptr) {
        return 0U;
    }
    return rng_->range(static_cast<u16>(max_val));
}

void *AssetStore::load(DatEntry *entry)
{
    if (entry == nullptr) {
        fatal_error(0x47);
        return nullptr;
    }
    if (entry->flag != 0U) {
        return entry;
    }
    if (entry->data == nullptr) {
        const u32 img_sz = dat_image_size();
        if (dat_image_.empty() ||
            entry->size == 0U ||
            entry->offset >= img_sz ||
            entry->size > img_sz - entry->offset) {
            fatal_error(0x47);
            return nullptr;
        }
        entry->data = dat_image_.data() + entry->offset;
    }
    return entry->data;
}

void *AssetStore::load_copy(DatEntry *entry)
{
    if (entry == nullptr) {
        fatal_error(0x47);
        return nullptr;
    }
    if (entry->flag != 0U) {
        return entry;
    }
    void *src = load(entry);
    if (src == nullptr) {
        return nullptr;
    }
    void *copy = alloc_cache(entry->size);
    if (copy == nullptr) {
        return nullptr;
    }
    std::memcpy(copy, src, static_cast<size_t>(entry->size));
    return copy;
}

void *AssetStore::get_frame(void *entry_or_list, u16 idx)
{
    u8 *p = static_cast<u8 *>(entry_or_list);

    if (p == nullptr) {
        fatal_error(0x0B);
        return nullptr;
    }
    if (p[0] == 0U) {
        return load(static_cast<DatEntry *>(entry_or_list) + idx);
    }
    for (u16 i = 0U; i < idx; i++) {
        u8 *next = nullptr;
        std::memcpy(&next, p + 1, sizeof(next));
        p = next;
        if (p == nullptr) {
            fatal_error(0x0B);
            return nullptr;
        }
    }
    return p;
}

void AssetStore::evict_all()
{
    /* No-op: STRONG.DAT stays resident in flat RAM with no LRU eviction. */
}

/* =========================================================================
 * Transitional Wave 3-4 free-function forwarding wrappers (removed in Task 5)
 * ========================================================================= */

int res_open_file(i16 file_id)
{
    return engine_ctx().assets.open_file(file_id);
}

void res_close_file(i16 file_id)
{
    engine_ctx().assets.close_file(file_id);
}

u32 res_read_file(i16 file_id, void *buf, u32 count)
{
    return engine_ctx().assets.read_file(file_id, buf, count);
}

void res_init_files(void)
{
    engine_ctx().assets.init_files();
}

u32 res_load_dat_directory(void)
{
    return engine_ctx().assets.load_dat_directory();
}

void res_shutdown(void)
{
    engine_ctx().assets.shutdown();
}

void res_seek_file(i16 file_id, u32 pos)
{
    engine_ctx().assets.seek_file(file_id, pos);
}

u32 res_tell_file(i16 file_id)
{
    return engine_ctx().assets.tell_file(file_id);
}

void res_free(void *ptr)
{
    engine_ctx().assets.free(ptr);
}

void *res_alloc(u32 size)
{
    return engine_ctx().assets.alloc(size);
}

void *res_realloc(void *ptr, u32 new_size)
{
    return engine_ctx().assets.realloc(ptr, new_size);
}

void *res_alloc_cache(u32 size)
{
    return engine_ctx().assets.alloc_cache(size);
}

char *res_fmt_temp(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    char *slot = engine_ctx().assets.vfmt_temp(fmt, ap);
    va_end(ap);
    return slot;
}

char *res_sprintf(char *dst, const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    (void)std::vsnprintf(dst, 4096U, fmt, ap);
    va_end(ap);
    return dst;
}

void res_flush_msg(void)
{
    engine_ctx().assets.flush_temp_strings();
}

void res_reset_file_sizes(void)
{
    engine_ctx().assets.reset_file_sizes();
}

u32 res_get_file_size(i16 file_id)
{
    return engine_ctx().assets.get_file_size(file_id);
}

u16 res_rand_range(i16 max_val)
{
    return engine_ctx().rng.range(static_cast<u16>(max_val));
}

void *res_load(DatEntry *entry)
{
    return engine_ctx().assets.load(entry);
}

void *res_load_copy(DatEntry *entry)
{
    return engine_ctx().assets.load_copy(entry);
}

void *res_get_frame(void *entry_or_list, u8 idx)
{
    return engine_ctx().assets.get_frame(entry_or_list, static_cast<u16>(idx));
}

void res_evict_all(void)
{
    engine_ctx().assets.evict_all();
}

} // namespace stronghold
