#pragma once

/*
 * RAII STRONG.DAT archive, file-table I/O, flat allocator, temp string ring,
 * bitmap fonts, animation tables, and named asset handles.
 */

#include <array>
#include <cstdarg>
#include <cstddef>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

#include "types.hpp"
#include "ability_defs.hpp"
#include "game_types.hpp"
#include "asset_types.hpp"
#include "platform.hpp"
#include "rgba_sprite.hpp"

namespace stronghold {

class AssetStore {
public:
    static constexpr size_t kFileTableCount    = 544U;
    static constexpr size_t kTempStrSlots      = 8U;
    static constexpr size_t kMaxAnimTables     = 79U;
    static constexpr size_t kSoundCount        = 138U;
    static constexpr size_t kAbilityStripCount = static_cast<size_t>(AbilityId::Count);

    static constexpr std::array<u8, 3> kBldgAnimFrameCounts = { 5U, 7U, 7U };

    /* Manifest file IDs for all 138 .VOC / .XMI audio resources */
    static constexpr std::array<i16, kSoundCount> kSndFileIds = {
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

    /* 1 = PCM .VOC (95 entries), 0 = XMIDI .XMI (43 entries) */
    static constexpr std::array<u8, kSoundCount> kSndIsVoc = {
        0, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 1, 1,
        1, 1, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1,
        1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
        1, 1, 1, 1, 1, 1, 0, 0, 0, 1, 1, 1,
        1, 1, 1, 1, 1, 0, 0, 0, 0, 0, 0, 0,
        0, 1, 0, 0, 0, 0, 0, 1, 1, 1, 1, 1,
        1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
        1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
        1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
        1, 1, 1, 1, 1, 1
    };

    AssetStore(IVideo &video, IFileSystem &fs, IFatalHandler *fatal = nullptr);
    AssetStore(IVideo &video, IFileSystem &fs, IFatalHandler &fatal)
        : AssetStore(video, fs, &fatal)
    {
    }
    ~AssetStore();

    AssetStore(const AssetStore &) = delete;
    AssetStore &operator=(const AssetStore &) = delete;
    AssetStore(AssetStore &&) = delete;
    AssetStore &operator=(AssetStore &&) = delete;

    /* Injected platform & fatal helpers for pure render/asset code */
    IVideo            &video() noexcept { return video_; }
    IFileSystem       &fs() noexcept { return fs_; }
    IFatalHandler     *fatal() const noexcept { return fatal_; }
    [[noreturn]] void  fatal_error(int err) const { trigger_fatal(err); }

    /* STRONG.DAT archive lifecycle */
    void      init_files();
    u32       load_dat_directory();
    void      alloc_pack_directory(u32 count);
    void      shutdown();
    DatEntry *next_dat_entry();

    /* Animation table & building anim frame initialization */
    void alloc_anim_tables();
    void init_bldg_anim_frames();

    /* Flat allocator & resource loading */
    void *alloc(u32 size);
    void *alloc_cache(u32 size);
    void *realloc(void *ptr, u32 new_size);
    void  free(void *ptr);
    void *load(DatEntry *entry);
    void *load_copy(DatEntry *entry);
    void *get_frame(void *entry_or_list, u16 idx);
    void  evict_all();

    /* Lazy external 32-bit RGBA ability animation strip cache (ANIM/ANM01.TGA..ANM55.TGA) */
    const RgbaSprite *get_ability_strip(u8 ability_id);

    /* Resolve unit animation table from pure (unit_type, anim_variant) pair */
    AnimTable *resolve_anim_table(u8 unit_type, u8 anim_variant) const noexcept
    {
        if (unit_type >= unit_rt.size() || anim_variant >= 6U) {
            return nullptr;
        }
        const UnitRuntime &rt = unit_rt[unit_type];
        return (anim_variant >= 3U) ? rt.anim_var[anim_variant - 3U] : rt.anim_base[anim_variant];
    }

    /* File table I/O (0..543, slot 0 backed by in-RAM dat_image_) */
    int  open_file(i16 file_id);
    void close_file(i16 file_id);
    u32  read_file(i16 file_id, void *buf, u32 count);
    void seek_file(i16 file_id, u32 pos);
    u32  tell_file(i16 file_id) const;
    u32  get_file_size(i16 file_id);
    void reset_file_sizes();

    /* Temp formatted string ring & sprintf */
#if defined(__GNUC__) || defined(__clang__)
    [[gnu::format(printf, 2, 3)]]
#endif
    char        *fmt_temp(const char *fmt, ...);
    char        *vfmt_temp(const char *fmt, va_list ap);
#if defined(__GNUC__) || defined(__clang__)
    [[gnu::format(printf, 2, 3)]]
#endif
    static char *sprintf(char *dst, const char *fmt, ...);
    void         flush_temp_strings();

    /* Accessors for RAII-owned STRONG.DAT archive state */
    u8             *dat_image_data() { return dat_image_.empty() ? nullptr : dat_image_.data(); }
    const u8       *dat_image_data() const { return dat_image_.empty() ? nullptr : dat_image_.data(); }
    u32             dat_image_size() const { return static_cast<u32>(dat_image_.size()); }
    DatEntry       *dat_entries_data() { return dat_entries_.empty() ? nullptr : dat_entries_.data(); }
    const DatEntry *dat_entries_data() const { return dat_entries_.empty() ? nullptr : dat_entries_.data(); }
    u32             dat_entry_count() const { return dat_entry_count_; }
    u32             dat_write_pos() const { return dat_write_pos_; }
    void            set_dat_write_pos(u32 pos) { dat_write_pos_ = pos; }
    void            advance_dat_write_pos(u32 delta) { dat_write_pos_ += delta; }
    DatEntry       *dat_cursor() const { return dat_cursor_; }
    u16             dat_count() const { return dat_count_; }
    int             dat_fd() const { return dat_fd_; }
    void            set_dat_fd(int fd) { dat_fd_ = fd; }
    int             dat_out_fd() const { return dat_out_fd_; }
    void            set_dat_out_fd(int fd) { dat_out_fd_ = fd; }
    bool            is_loaded() const { return !dat_image_.empty() || !dat_entries_.empty(); }

    /* Open file table state (indexed 0..543) */
    std::array<u8, kFileTableCount>  file_flags{};
    std::array<u32, kFileTableCount> file_sizes{};
    std::array<u32, kFileTableCount> file_pos{};
    std::array<u32, kFileTableCount> file_aux{};
    std::array<int, kFileTableCount> file_handles{};

    u8        allow_oom_null  = 0U;
    DatEntry *demo_save_entry = nullptr;

    /* Unit & building animation tables + sprite pointer tables */
    std::vector<AnimTable>              anim_tables;
    AnimTable                          *fx_anim_table    = nullptr;
    u16                                 anim_table_count = 0U;
    std::array<UnitRuntime, 42>         unit_rt{};
    u8                                  bldg_anim_flags[248][3]{};
    void                               *bldg_sprites_a[248][3]{};
    void                               *bldg_sprites_b[248][3]{};
    std::array<std::vector<void *>, 3>  bldg_anim_frames;

    /* Bitmap fonts */
    void     *font           = nullptr;
    void     *font_2         = nullptr;
    void     *font_3         = nullptr;
    void     *font_4         = nullptr;
    DatEntry *font_entry_1   = nullptr;
    DatEntry *font_entry_2   = nullptr;
    DatEntry *font_entry_3   = nullptr;
    u32       last_font_size = 0U;
    void     *glyph_7f_sprite = nullptr;

    /* Named STRONG.DAT handles: cursors, palettes, skies, HUD, workers, scenes, help, audio */
    DatEntry *cursor_entries[4]{};
    DatEntry *pal_hdr_entry = nullptr;
    DatEntry *pal_entry     = nullptr;
    DatEntry *season_pals[9]{};
    DatEntry *sky_banners[18]{};
    void     *backdrop_sprite    = nullptr;
    void     *hud_frame_sprite   = nullptr;
    void     *hud_overlay_sprite = nullptr;
    void     *bottom_bar_sprite  = nullptr;
    void     *msg_box_sprite     = nullptr;
    void     *portrait_sprites[8]{};
    DatEntry *hud_buttons[9]{};
    DatEntry *panel_bgs[3]{};
    DatEntry *mini_tri_bg    = nullptr;
    DatEntry *tri_corner     = nullptr;
    DatEntry *talkwin_bg     = nullptr;
    DatEntry *talkwin_parts[3]{};
    DatEntry *dialog_btns[7]{};
    DatEntry *powerbar_bg    = nullptr;
    DatEntry *msg_frame_icon = nullptr;
    void     *sun_anim_frames[6]{};
    void     *hourglass_frames[12]{};
    DatEntry *combat_stars[4]{};
    DatEntry *star_sparkle[4]{};
    DatEntry *spell_bolts[4]{};
    DatEntry *csite_crane[32]{};
    DatEntry *csite_wide[24]{};
    DatEntry *csite_small[23]{};
    DatEntry *worker_dig[5]{};
    DatEntry *worker_carry[8]{};
    DatEntry *worker_climb[7]{};
    DatEntry *worker_saw[7]{};
    DatEntry *worker_hammer[17]{};
    DatEntry *worker_walk[14]{};
    DatEntry *scene_sprites[31]{};
    DatEntry *title_screens[5]{};
    DatEntry *ssi_logo = nullptr;
    DatEntry *intro_assets[3]{};
    DatEntry *help_entries[34]{};

    /* Sound & legacy driver manifest entries */
    DatEntry *drv_cmidpak   = nullptr;
    DatEntry *drv_midpak_ad = nullptr;
    DatEntry *midi_drv_entries[11]{};
    DatEntry *dig_drv_entries[11]{};
    void     *snd_entries[138]{};

private:
    [[noreturn]] void trigger_fatal(int err) const;
    u32 non_heap_avail_bytes(const void *ptr) const;
    void clear_named_handles();

    IVideo        &video_;
    IFileSystem   &fs_;
    IFatalHandler *fatal_ = nullptr;

    std::vector<u8>       dat_image_;
    std::vector<DatEntry> dat_entries_;
    u32                   dat_entry_count_ = 0U;
    u32                   dat_write_pos_   = 0U;
    u16                   dat_count_       = 0U;
    DatEntry             *dat_cursor_      = nullptr;
    int                   dat_fd_          = -1;
    int                   dat_out_fd_      = -1;

    std::array<std::string, kTempStrSlots> temp_strs_{};
    u8                                     temp_str_idx_ = 0U;

    std::array<RgbaSprite, kAbilityStripCount> ability_strips_{};
    std::array<u8, kAbilityStripCount>         ability_strip_state_{};
};

/*
 * Non-copyable, movable RAII wrapper over AssetStore::alloc / realloc / free.
 * Safely frees heap buffers on normal exit and exception unwind (e.g. GameExit).
 */
template <typename T>
class ScopedAssetPtr {
public:
    ScopedAssetPtr() noexcept = default;

    explicit ScopedAssetPtr(AssetStore *assets, T *ptr = nullptr) noexcept
        : assets_(assets)
        , ptr_(ptr)
    {
    }

    explicit ScopedAssetPtr(AssetStore &assets, T *ptr = nullptr) noexcept
        : assets_(&assets)
        , ptr_(ptr)
    {
    }

    ~ScopedAssetPtr() noexcept
    {
        reset();
    }

    ScopedAssetPtr(const ScopedAssetPtr &) = delete;
    ScopedAssetPtr &operator=(const ScopedAssetPtr &) = delete;

    ScopedAssetPtr(ScopedAssetPtr &&other) noexcept
        : assets_(other.assets_)
        , ptr_(other.release())
    {
    }

    ScopedAssetPtr &operator=(ScopedAssetPtr &&other) noexcept
    {
        if (this != &other) {
            reset();
            assets_ = other.assets_;
            ptr_ = other.release();
        }
        return *this;
    }

    [[nodiscard]] static ScopedAssetPtr alloc(AssetStore &assets, u32 size)
    {
        return ScopedAssetPtr(assets, static_cast<T *>(assets.alloc(size)));
    }

    T *get() const noexcept { return ptr_; }
    explicit operator bool() const noexcept { return ptr_ != nullptr; }

    T &operator[](size_t idx) const noexcept
        requires (!std::is_void_v<T>)
    {
        return ptr_[idx];
    }

    T &operator*() const noexcept
        requires (!std::is_void_v<T>)
    {
        return *ptr_;
    }

    T *operator->() const noexcept
        requires (!std::is_void_v<T>)
    {
        return ptr_;
    }

    T *realloc(u32 new_size)
    {
        if (assets_ == nullptr) {
            return nullptr;
        }
        T *p = static_cast<T *>(assets_->realloc(ptr_, new_size));
        if (p != nullptr) {
            ptr_ = p;
        }
        return p;
    }

    void reset(T *new_ptr = nullptr) noexcept
    {
        if (ptr_ == new_ptr) {
            return;
        }
        if (ptr_ != nullptr && assets_ != nullptr) {
            assets_->free(ptr_);
        }
        ptr_ = new_ptr;
    }

    void reset(AssetStore &assets, T *new_ptr = nullptr) noexcept
    {
        if (ptr_ != nullptr && assets_ != nullptr && ptr_ != new_ptr) {
            assets_->free(ptr_);
        }
        assets_ = &assets;
        ptr_ = new_ptr;
    }

    [[nodiscard]] T *release() noexcept
    {
        T *p = ptr_;
        ptr_ = nullptr;
        return p;
    }

private:
    AssetStore *assets_ = nullptr;
    T          *ptr_    = nullptr;
};

} // namespace stronghold
