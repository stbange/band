#include "band_emotions.h"

#include <ctype.h>
#include <string.h>

typedef struct {
    const char *id;
    const char *label;
} emo_meta_t;

static const emo_meta_t K_EMOTIONS[BAND_EMOTION_COUNT] = {
    { "admiration",             "Admiration" },
    { "adoration",              "Adoration" },
    { "aesthetic_appreciation", "Aesthetic Appreciation" },
    { "amusement",              "Amusement" },
    { "anger",                  "Anger" },
    { "anxiety",                "Anxiety" },
    { "awe",                    "Awe" },
    { "awkwardness",            "Awkwardness" },
    { "boredom",                "Boredom" },
    { "calmness",               "Calmness" },
    { "confusion",              "Confusion" },
    { "craving",                "Craving" },
    { "disgust",                "Disgust" },
    { "empathic_pain",          "Empathic Pain" },
    { "entrancement",           "Entrancement" },
    { "excitement",             "Excitement" },
    { "fear",                   "Fear" },
    { "horror",                 "Horror" },
    { "interest",               "Interest" },
    { "joy",                    "Joy" },
    { "nostalgia",              "Nostalgia" },
    { "relief",                 "Relief" },
    { "romance",                "Romance" },
    { "sadness",                "Sadness" },
    { "satisfaction",           "Satisfaction" },
    { "sexual_desire",          "Sexual Desire" },
    { "surprise",               "Surprise" }
};

typedef struct {
    const char *alias;
    band_emotion_t emo;
} emo_alias_t;

static const emo_alias_t K_ALIASES[] = {
    { "neutral",    BAND_EMO_CALMNESS },
    { "peaceful",   BAND_EMO_CALMNESS },
    { "calm",       BAND_EMO_CALMNESS },
    { "happy",      BAND_EMO_JOY },
    { "angry",      BAND_EMO_ANGER },
    { "furious",    BAND_EMO_ANGER },
    { "fierce",     BAND_EMO_ANGER },
    { "afraid",     BAND_EMO_FEAR },
    { "scared",     BAND_EMO_FEAR },
    { "fearful",    BAND_EMO_FEAR },
    { "hurt",       BAND_EMO_EMPATHIC_PAIN },
    { "sympathy",   BAND_EMO_EMPATHIC_PAIN },
    { "pain",       BAND_EMO_EMPATHIC_PAIN },
    { "focused",    BAND_EMO_INTEREST },
    { "determined", BAND_EMO_INTEREST },
    { "casting",    BAND_EMO_ENTRANCEMENT },
    { "proud",      BAND_EMO_SATISFACTION },
    { "desire",     BAND_EMO_SEXUAL_DESIRE },
    { "lust",       BAND_EMO_SEXUAL_DESIRE },
    { "hungry",     BAND_EMO_CRAVING },
    { "sad",        BAND_EMO_SADNESS },
    { "amazed",     BAND_EMO_AWE },
    { "surprised",  BAND_EMO_SURPRISE }
};

const char *band_emotion_id(band_emotion_t emo) {
    if ((int)emo < 0 || (int)emo >= BAND_EMOTION_COUNT) {
        return K_EMOTIONS[BAND_EMO_DEFAULT].id;
    }
    return K_EMOTIONS[(int)emo].id;
}

const char *band_emotion_label(band_emotion_t emo) {
    if ((int)emo < 0 || (int)emo >= BAND_EMOTION_COUNT) {
        return K_EMOTIONS[BAND_EMO_DEFAULT].label;
    }
    return K_EMOTIONS[(int)emo].label;
}

bool band_emotion_from_str(const char *str, band_emotion_t *out) {
    if (!str || !str[0]) {
        if (out) *out = BAND_EMO_DEFAULT;
        return false;
    }
    char norm[48];
    size_t n = 0;
    for (size_t i = 0; str[i] && n + 1 < sizeof(norm); i++) {
        unsigned char c = (unsigned char)str[i];
        if (c == ' ' || c == '-') {
            norm[n++] = '_';
        } else if (c != '\t' && c != '\n' && c != '\r') {
            norm[n++] = (char)tolower(c);
        }
    }
    norm[n] = '\0';

    for (int i = 0; i < BAND_EMOTION_COUNT; i++) {
        if (strcmp(norm, K_EMOTIONS[i].id) == 0) {
            if (out) *out = (band_emotion_t)i;
            return true;
        }
    }
    size_t ac = sizeof(K_ALIASES) / sizeof(K_ALIASES[0]);
    for (size_t i = 0; i < ac; i++) {
        if (strcmp(norm, K_ALIASES[i].alias) == 0) {
            if (out) *out = K_ALIASES[i].emo;
            return true;
        }
    }
    if (out) *out = BAND_EMO_DEFAULT;
    return false;
}

int band_emotion_atlas_slot(band_emotion_t emo, uint32_t cond_mask) {
    if (cond_mask & BAND_EMO_COND_DEAD) return 29;
    if (cond_mask & BAND_EMO_COND_UNCONSCIOUS) return 28;
    if (cond_mask & BAND_EMO_COND_POISONED) return 27;
    if ((int)emo < 0 || (int)emo >= BAND_EMOTION_COUNT) return (int)BAND_EMO_DEFAULT;
    return (int)emo;
}

void band_emotion_atlas_uv(int slot, float out_uv[4]) {
    if (!out_uv) return;
    if (slot < 0 || slot >= BAND_ATLAS_SLOTS) slot = (int)BAND_EMO_DEFAULT;
    int col = slot % BAND_ATLAS_COLS;
    int row = slot / BAND_ATLAS_COLS;
    float cw = 1.0f / (float)BAND_ATLAS_COLS;
    float ch = 1.0f / (float)BAND_ATLAS_ROWS;
    out_uv[0] = (float)col * cw;
    out_uv[1] = (float)row * ch;
    out_uv[2] = (float)(col + 1) * cw;
    out_uv[3] = (float)(row + 1) * ch;
}

band_emotion_t band_emotion_from_event(band_emo_event_t evt) {
    switch (evt) {
    case BAND_EMO_EVT_CRIT:               return BAND_EMO_EXCITEMENT;
    case BAND_EMO_EVT_KILL:               return BAND_EMO_SATISFACTION;
    case BAND_EMO_EVT_HEAVY_DAMAGE:       return BAND_EMO_FEAR;
    case BAND_EMO_EVT_ALLY_DOWN:          return BAND_EMO_EMPATHIC_PAIN;
    case BAND_EMO_EVT_ALLY_DEAD:          return BAND_EMO_HORROR;
    case BAND_EMO_EVT_HEAL:               return BAND_EMO_RELIEF;
    case BAND_EMO_EVT_HUNGRY:             return BAND_EMO_CRAVING;
    case BAND_EMO_EVT_UNPAID:             return BAND_EMO_ANGER;
    case BAND_EMO_EVT_LOOT:               return BAND_EMO_JOY;
    case BAND_EMO_EVT_DISCOVERY:          return BAND_EMO_AWE;
    case BAND_EMO_EVT_SPELL_CAST:         return BAND_EMO_ENTRANCEMENT;
    case BAND_EMO_EVT_AMBUSH:             return BAND_EMO_SURPRISE;
    case BAND_EMO_EVT_CAMP_REST:          return BAND_EMO_CALMNESS;
    case BAND_EMO_EVT_SUGGESTION_REFUSED: return BAND_EMO_DISGUST;
    default:                              return BAND_EMO_DEFAULT;
    }
}
