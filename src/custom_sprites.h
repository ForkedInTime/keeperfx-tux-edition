/******************************************************************************/
// Free implementation of Bullfrog's Dungeon Keeper strategy game.
/******************************************************************************/
/** @file custom_sprites.h
 *     Loads custom sprites (creature, object and GUI) from mod and level folders.
 * @par Comment:
 *     None.
 * @author   KeeperFX Team
 * @date     06 Apr 2021
 * @par  Copying and copyrights:
 *     This program is free software; you can redistribute it and/or modify
 *     it under the terms of the GNU General Public License as published by
 *     the Free Software Foundation; either version 2 of the License, or
 *     (at your option) any later version.
 */
/******************************************************************************/

#ifndef GIT_CUSTOM_SPRITES_H
#define GIT_CUSTOM_SPRITES_H

#include "globals.h"

#ifdef __cplusplus
extern "C" {
#endif
struct ObjectConfigStats;
struct TbHugeSprite;

#define SPRITE_LAST_LEVEL -1
#define CUSTOM_ENSIGN_BASE 50

/* Custom sprites are numbered in this order, and a thing's anim_sprite is saved as that number. A
 * zip added anywhere but the end renumbers every zip after it, so objects in a game saved before
 * the change come back drawing some other sprite (cat.zip, inserted second by the team's #5633, did
 * that to every fern, statue, mushroom and the like). New zips go at the end; keep it so when a
 * sync brings a new one. Sprite zips of campaigns, maps and mods load after all of these, so any
 * new zip here still renumbers theirs: the shipped payload carries none, third-party ones do. */
static const char * const required_sprite_zips[] = {
    "colored_sprites.zip",
    "creatures.zip",
    "decorative_objects.zip",
    "druid.zip",
    "effects.zip",
    "maiden.zip",
    "natural_features.zip",
    "time_mage.zip",
    "trapsdoors.zip",
    "cat.zip",
    "firefly.zip",
};

#define REQUIRED_SPRITE_ZIP_COUNT (sizeof(required_sprite_zips) / sizeof(required_sprite_zips[0]))

void init_custom_sprites(LevelNumber level_no);
void init_custom_campaign_sprites(const char *dir_path, const char *dir_desc);
void show_ignored_fxdata_zip_messages(void);
void load_sprites_for_multi_front(LevelNumber lvnum);

int32_t get_anim_id(const char *name, struct ObjectConfigStats* objst);
int32_t get_anim_id_(const char* name);
int32_t get_icon_id(const char *name);
short get_ensign_id(const char *name);
struct TbSpriteSheet *load_custom_ensigns_into_sheet(struct TbSpriteSheet *sheet, const unsigned char *palette);
const struct TbSprite *get_custom_ensign_sprite(struct TbSpriteSheet *sheet, short ensign_id, int frame);
const struct TbSprite *get_button_sprite_for_player(short sprite_idx, PlayerNumber plyr_idx);
const struct TbSprite *get_button_sprite(short sprite_idx);
const struct TbSprite *get_frontend_sprite(short sprite_idx);
const struct TbSprite *get_new_icon_sprite(short sprite_idx);
const struct TbSprite *get_panel_sprite(short sprite_idx);
/** True for an index the engine reserves (below GUI_PANEL_SPRITES_COUNT) that
 *  the loaded panel sheet does not contain -- art an engine update added before
 *  the data package caught up. get_panel_sprite() returns &bad_icon for these
 *  and logs once; the draw helpers skip them rather than show the checkerboard. */
TbBool panel_sprite_is_unshipped(short sprite_idx);
struct TbSpriteSheet *load_custom_sheet_from_zip(const char *path, const unsigned char *palette);
int is_custom_icon(short icon_idx);
int get_custom_icon_frame_count(short icon_idx);

/** The named kinds of graphics that mod files add. */
enum CustomGraphicsKind {
    /** A sprite animation, from sprites.json. */
    CGK_Animation,
    /** A GUI icon, from icons.json. */
    CGK_Icon,
};

/** One named mod animation or icon, and the numbers this run gave it. */
struct CustomGraphicsEntry {
    const char *name;
    /** Animation: its first top-down frame. Icon: its first frame. */
    int32_t first_id;
    /** Animation: its first first-person frame. Icon: 0. */
    int32_t fp_first_id;
    /** Frames of each view. */
    int32_t frames;
};

int custom_graphics_count(enum CustomGraphicsKind kind);
/** Entry idx (0..count-1) of a kind; false when idx is out of range. */
TbBool custom_graphics_at(enum CustomGraphicsKind kind, int idx, struct CustomGraphicsEntry *entry);
/** The entry with this name; false when there is none. */
TbBool custom_graphics_find(enum CustomGraphicsKind kind, const char *name, struct CustomGraphicsEntry *entry);
/** Largest output compress_raw can write for a w x h block. */
size_t compress_raw_max_size(int w, int h);
/** RLE-encodes a w x h block of RGBA pixels into sprite->Data; sprite->SWidth is the source stride.
 *  Returns the bytes written, or 0 with nothing written if capacity is below compress_raw_max_size or there is no table.
 *  Given a conversion table it touches no shared state, so the creature frame loader may call it. */
size_t compress_raw(struct TbHugeSprite *sprite, unsigned char *src_buf, int x, int y, int w, int h, const uint8_t *conversion_table, size_t capacity);
// Lens overlay data structure
struct LensOverlayData {
    char *name;
    unsigned char *data;
    int width;
    int height;
};

// Lens mist data structure
struct LensMistData {
    char *name;
    unsigned char *data;  // 256x256 mist texture
};

// Get lens overlay data by name (returns NULL if not found)
const struct LensOverlayData* get_lens_overlay_data(const char *name);

// Get lens mist data by name (returns NULL if not found)
const struct LensMistData* get_lens_mist_data(const char *name);

extern short bad_icon_id;
// The sentinel sprite returned by get_panel_sprite()/get_button_sprite() when the
// requested index is not present in the loaded spritesheet. It draws as a
// checkerboard, which is how a mod's misspelt icon name shows up; the panel draw
// helpers in gui_draw.c skip it only for panel_sprite_is_unshipped() indices.
extern const struct TbSprite bad_icon;
#ifdef __cplusplus
}
#endif

#endif //GIT_CUSTOM_SPRITES_H
