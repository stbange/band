#ifndef BAND_DECISION_H
#define BAND_DECISION_H

#include "band_rules.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    BAND_SUG_NONE = 0,
    BAND_SUG_AGGRESSIVE,
    BAND_SUG_DEFENSIVE,
    BAND_SUG_HEAL,
    BAND_SUG_FOCUS_TARGET,
    BAND_SUG_CONSERVE_SP,
    BAND_SUG_FLEE
} band_suggestion_kind_t;

typedef struct {
    band_suggestion_kind_t kind;
    int target_idx;
} band_suggestion_t;

typedef enum {
    BAND_COMPLY_HEED = 0,
    BAND_COMPLY_DEBATE,
    BAND_COMPLY_REFUSE
} band_comply_t;

typedef struct {
    band_action_t action;
    band_comply_t comply;
    bool used_fallback;
    float score;
    char reason[128];
} band_decision_out_t;

band_comply_t band_decision_eval_suggestion(const band_char_t *c, const band_suggestion_t *sug);
bool band_decision_choose_local(const band_combat_t *cb, int actor_slot, const band_suggestion_t *sug,
                                band_decision_out_t *out);
int band_decision_pick_equipment(const band_char_t *c);
bool band_decision_parse_and_validate(const band_combat_t *cb, int actor_slot, const char *llm_text,
                                      const band_suggestion_t *sug, band_decision_out_t *out);

#ifdef __cplusplus
}
#endif

#endif /* BAND_DECISION_H */
