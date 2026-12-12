#pragma once

/*
 * AssetPacker: DeluxePaint LBM/PBM loader, STRONG.DAT asset packer/compiler,
 * master manifest loader (core, buildings, UI, help texts, sounds, drivers),
 * unit/FX animation table slicer/packer, and runtime font/palette bootstrap.
 *
 * Strictly acyclic: depends on SpriteBlitter & PaletteFader, and calls
 * static FontRenderer::parse() without holding a FontRenderer reference.
 */

#include "types.hpp"
#include "plat_video.hpp"
#include "i_file_system.hpp"
#include "world_state.hpp"
#include "engine_config.hpp"
#include "asset_types.hpp"
#include "asset_store.hpp"
#include "hud_state.hpp"
#include "sprite_blitter.hpp"
#include "palette_fader.hpp"

namespace stronghold {

class AssetPacker {
public:
    AssetPacker(AssetStore &assets, IVideo &video, IFileSystem &fs,
                HudState &hud, const WorldState &world, const EngineConfig &config,
                SpriteBlitter &blitter, PaletteFader &palette) noexcept
        : assets_(assets)
        , video_(video)
        , fs_(fs)
        , hud_(hud)
        , world_(world)
        , config_(config)
        , blitter_(blitter)
        , palette_(palette)
    {
    }

    ~AssetPacker() = default;

    AssetPacker(const AssetPacker &) = delete;
    AssetPacker &operator=(const AssetPacker &) = delete;
    AssetPacker(AssetPacker &&) = delete;
    AssetPacker &operator=(AssetPacker &&) = delete;

    /* DeluxePaint LBM / PBM image loader (src/render/lbm_loader.cpp) */
    LbmImage  *load_lbm(i16 file_id, i16 off_x, i16 off_y);
    LbmImage  *load_lbm(i16 file_id, i16 off_x, i16 off_y, u8 debug_flag);

    /* Asset packer & font/palette bootstrap (src/render/asset_packer.cpp) */
    static void remap_lbm_palette(LbmImage *lbm) noexcept;
    LbmImage   *load_sprite_lbm(i16 res_id);
    void        free_lbm(LbmImage *lbm);
    void        copy_bldg_3x3(i16 src_row, i16 dst_row);
    void        copy_bldg_row(i16 src_row, i16 dst_row);
    void        mirror_bldg_row(i16 row);
    void        mirror_bldg_3x3(i16 row);
    void        write_large(int fd, void *buf, u32 len);
    void        read_large(int fd, void *buf, u32 len);
    AnimTable  *build_anim_table(const AnimSpec *specs, u16 count);
    DatEntry   *pack_raw(void *buf, u32 size);
    DatEntry   *pack_typed(void *buf);
    static u16  voc_sample_rate(u8 sr_byte) noexcept;
    void        load_sounds(char pack_mode);
    DatEntry   *alloc_dat_entry(u32 size);
    DatEntry   *write_dat_blob(void *buf, u32 size);
    DatEntry   *pack_file(const char *path, char pad_para);
    void        unload_entry(DatEntry *entry);
    static void detach_entry(DatEntry *entry) noexcept;
    void        init_gfx();
    void        load_sound_drivers(char pack_mode);
    void        pack_bldg_pair(i16 lbm1_id, i16 lbm2_id, i16 base_row);

    /* STRONG.DAT manifest loaders (manifest_core.cpp, manifest_bldg.cpp, manifest_ui.cpp) */
    DatEntry   *next_dat_entry();
    void        load_bldg_a(i16 base_row);
    void        load_bldg_ab(i16 base_row);
    void        init_dat(char pack_mode);
    void        load_buildings(char pack_mode);
    void        load_help_texts(char pack_mode);
    void        load_assets(char pack_mode);
    void        pack_bldg_col1(i16 base_row, i16 lbm1, i16 lbm2);
    void        load_bldg_col1(i16 base_row);

    /* Unit & spell FX animation table slicing & packing (src/render/unit_anims.cpp) */
    AnimTable  *slice_anim_table(u8 *pixels, const AnimSpec *specs, u16 count);
    AnimTable  *load_anim_table(i16 lbm_id, const AnimSpec *specs, u8 count, char pack_mode);
    void        alloc_anim_tables();
    void        load_unit_anims(char pack_mode);
    void        pack_anim_table(AnimTable *tbl, const AnimSpec *specs, i16 count);

    const WorldState &world() const noexcept { return world_; }

private:
    AssetStore         &assets_;
    IVideo             &video_;
    IFileSystem        &fs_;
    HudState           &hud_;
    const WorldState   &world_;
    const EngineConfig &config_;
    SpriteBlitter      &blitter_;
    PaletteFader       &palette_;
};

} // namespace stronghold
