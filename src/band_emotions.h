#ifndef BAND_EMOTIONS_H
#define BAND_EMOTIONS_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define BAND_EMOTION_COUNT 27
#define BAND_ATLAS_COLS    6
#define BAND_ATLAS_ROWS    5
#define BAND_ATLAS_SLOTS   30 /* 0..26 emotions + 27 poisoned + 28 unconscious + 29 dead */

/* Exact 27 emotion categories from Cowen & Keltner (UC Berkeley / PNAS 2017). */
typedef enum {
    BAND_EMO_ADMIRATION = 0,
    BAND_EMO_ADORATION,
    BAND_EMO_AESTHETIC_APPRECIATION,
    BAND_EMO_AMUSEMENT,
    BAND_EMO_ANGER,
    BAND_EMO_ANXIETY,
    BAND_EMO_AWE,
    BAND_EMO_AWKWARDNESS,
    BAND_EMO_BOREDOM,
    BAND_EMO_CALMNESS,
    BAND_EMO_CONFUSION,
    BAND_EMO_CRAVING,
    BAND_EMO_DISGUST,
    BAND_EMO_EMPATHIC_PAIN,
    BAND_EMO_ENTRANCEMENT,
    BAND_EMO_EXCITEMENT,
    BAND_EMO_FEAR,
    BAND_EMO_HORROR,
    BAND_EMO_INTEREST,
    BAND_EMO_JOY,
    BAND_EMO_NOSTALGIA,
    BAND_EMO_RELIEF,
    BAND_EMO_ROMANCE,
    BAND_EMO_SADNESS,
    BAND_EMO_SATISFACTION,
    BAND_EMO_SEXUAL_DESIRE,
    BAND_EMO_SURPRISE
} band_emotion_t;

#define BAND_EMO_DEFAULT BAND_EMO_CALMNESS

/* Condition mask bits aligned with band_rules.h */
#define BAND_EMO_COND_POISONED    (1u << 0)
#define BAND_EMO_COND_UNCONSCIOUS (1u << 5)
#define BAND_EMO_COND_DEAD        (1u << 6)

typedef enum {
    BAND_EMO_EVT_CRIT = 0,
    BAND_EMO_EVT_KILL,
    BAND_EMO_EVT_HEAVY_DAMAGE,
    BAND_EMO_EVT_ALLY_DOWN,
    BAND_EMO_EVT_ALLY_DEAD,
    BAND_EMO_EVT_HEAL,
    BAND_EMO_EVT_HUNGRY,
    BAND_EMO_EVT_UNPAID,
    BAND_EMO_EVT_LOOT,
    BAND_EMO_EVT_DISCOVERY,
    BAND_EMO_EVT_SPELL_CAST,
    BAND_EMO_EVT_AMBUSH,
    BAND_EMO_EVT_CAMP_REST,
    BAND_EMO_EVT_SUGGESTION_REFUSED
} band_emo_event_t;

const char *band_emotion_id(band_emotion_t emo);
const char *band_emotion_label(band_emotion_t emo);
bool band_emotion_from_str(const char *str, band_emotion_t *out);
int band_emotion_atlas_slot(band_emotion_t emo, uint32_t cond_mask);
void band_emotion_atlas_uv(int slot, float out_uv[4]); /* u0, v0, u1, v1 */
band_emotion_t band_emotion_from_event(band_emo_event_t evt);

#ifdef __cplusplus
}
#endif

#endif /* BAND_EMOTIONS_H */
