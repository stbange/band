#ifndef BAND_UI_H
#define BAND_UI_H

#include "band_bridge.h"
#include "engine/eng_asset.h"
#include "engine/eng_gl.h"
#include "engine/eng_input.h"
#include "engine/eng_ui.h"
#include "engine/eng_vfs.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    BAND_MODAL_NONE = 0,
    BAND_MODAL_CAMP,
    BAND_MODAL_CREATOR,
    BAND_MODAL_SETTINGS
} band_modal_t;

enum {
    BAND_KEY_BACKSPACE = 1,
    BAND_KEY_ENTER = 2,
    BAND_KEY_DEL = 3
};

typedef struct band_ui_s band_ui_t;

band_ui_t *band_ui_create(void);
void band_ui_destroy(band_ui_t *ui);

void band_ui_load_presets(band_ui_t *ui, eng_vfs_t *vfs, eng_asset_cache_t *assets);
bool band_ui_upload_custom_rgba(band_ui_t *ui, uint32_t char_uid, const uint8_t *rgba,
                                int w, int h, bool animated);
bool band_ui_resolve_portrait_uv(const band_ui_t *ui, const band_char_t *c, float anim_time,
                                 uint32_t *out_tex, int *out_w, int *out_h, float out_rect[4]);

void band_ui_open_modal(band_ui_t *ui, band_modal_t m);
band_modal_t band_ui_active_modal(const band_ui_t *ui);
void band_ui_set_touch_mode(band_ui_t *ui, bool enabled);
bool band_ui_is_editing(const band_ui_t *ui);

void band_ui_inject_text(band_ui_t *ui, const char *utf8);
void band_ui_inject_key(band_ui_t *ui, int nk_key);
bool band_ui_handle_drop_file(band_ui_t *ui, band_bridge_t *b, const char *path);

bool band_ui_combat_btn(band_ui_t *ui, band_bridge_t *b, band_action_kind_t kind, uint16_t spell_id);
bool band_ui_camp_swap(band_ui_t *ui, band_bridge_t *b, int slot_idx, int member_idx);
bool band_ui_camp_chat(band_ui_t *ui, band_bridge_t *b, int member_idx, const char *msg);
bool band_ui_creator_adjust_stat(band_ui_t *ui, int stat_idx, int delta);
bool band_ui_creator_set_tier(band_ui_t *ui, band_portrait_tier_t tier);
bool band_ui_creator_confirm_portrait_job(band_ui_t *ui, band_bridge_t *b);
bool band_ui_creator_recruit(band_ui_t *ui, band_bridge_t *b);
bool band_ui_creator_export_card(band_ui_t *ui, band_bridge_t *b, int member_idx, const char *path);
void band_ui_select_provider(band_ui_t *ui, band_bridge_t *b, int provider_idx);
void band_ui_start_skirmish(band_ui_t *ui, band_bridge_t *b);
void band_ui_camp_assign_next(band_ui_t *ui, band_bridge_t *b, int member_idx);
void band_ui_camp_equip_member(band_ui_t *ui, band_bridge_t *b, int member_idx);

void band_ui_draw(band_ui_t *ui, eng_ui_t *eui, band_bridge_t *b, eng_input_t *inp, float dt);

#ifdef __cplusplus
}
#endif

#endif /* BAND_UI_H */
