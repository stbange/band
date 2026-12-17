#include "band_emotions.h"

#undef NDEBUG
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

int main(void) {
    assert(BAND_EMOTION_COUNT == 27);

    const char *expected[27] = {
        "admiration", "adoration", "aesthetic_appreciation", "amusement", "anger", "anxiety",
        "awe", "awkwardness", "boredom", "calmness", "confusion", "craving",
        "disgust", "empathic_pain", "entrancement", "excitement", "fear", "horror",
        "interest", "joy", "nostalgia", "relief", "romance", "sadness",
        "satisfaction", "sexual_desire", "surprise"
    };

    for (int i = 0; i < 27; i++) {
        band_emotion_t e = (band_emotion_t)i;
        assert(strcmp(band_emotion_id(e), expected[i]) == 0);
        assert(band_emotion_label(e)[0] != '\0');

        band_emotion_t parsed = BAND_EMO_DEFAULT;
        assert(band_emotion_from_str(expected[i], &parsed));
        assert(parsed == e);
    }

    assert(strcmp(band_emotion_id((band_emotion_t)-1), "calmness") == 0);
    assert(strcmp(band_emotion_id((band_emotion_t)99), "calmness") == 0);
    assert(strcmp(band_emotion_label((band_emotion_t)-1), "Calmness") == 0);

    band_emotion_t out = BAND_EMO_ANGER;
    assert(band_emotion_from_str("Aesthetic-Appreciation\n", &out) && out == BAND_EMO_AESTHETIC_APPRECIATION);
    assert(band_emotion_from_str("NEUTRAL", &out) && out == BAND_EMO_CALMNESS);
    assert(band_emotion_from_str("Furious", &out) && out == BAND_EMO_ANGER);
    assert(band_emotion_from_str("casting", &out) && out == BAND_EMO_ENTRANCEMENT);
    assert(band_emotion_from_str("Sexual Desire\t", &out) && out == BAND_EMO_SEXUAL_DESIRE);
    assert(!band_emotion_from_str("", &out) && out == BAND_EMO_DEFAULT);
    assert(!band_emotion_from_str(NULL, &out) && out == BAND_EMO_DEFAULT);
    assert(!band_emotion_from_str("nonexistent_mood", &out) && out == BAND_EMO_DEFAULT);

    assert(band_emotion_atlas_slot(BAND_EMO_JOY, 0u) == (int)BAND_EMO_JOY);
    assert(band_emotion_atlas_slot(BAND_EMO_JOY, BAND_EMO_COND_POISONED) == 27);
    assert(band_emotion_atlas_slot(BAND_EMO_JOY, BAND_EMO_COND_UNCONSCIOUS) == 28);
    assert(band_emotion_atlas_slot(BAND_EMO_JOY, BAND_EMO_COND_DEAD | BAND_EMO_COND_POISONED) == 29);
    assert(band_emotion_atlas_slot((band_emotion_t)100, 0u) == (int)BAND_EMO_DEFAULT);

    float uv[4] = {0};
    band_emotion_atlas_uv(0, uv);
    assert(fabsf(uv[0] - 0.0f) < 1e-4f && fabsf(uv[2] - (1.0f / 6.0f)) < 1e-4f);
    band_emotion_atlas_uv(29, uv);
    assert(fabsf(uv[2] - 1.0f) < 1e-4f && fabsf(uv[3] - 1.0f) < 1e-4f);
    band_emotion_atlas_uv(-5, uv);
    band_emotion_atlas_uv(99, uv);
    band_emotion_atlas_uv(0, NULL);

    for (int ev = 0; ev <= (int)BAND_EMO_EVT_SUGGESTION_REFUSED + 1; ev++) {
        band_emotion_t r = band_emotion_from_event((band_emo_event_t)ev);
        assert((int)r >= 0 && (int)r < BAND_EMOTION_COUNT);
    }

    printf("test_emotions passed (27/27 emotions verified)\n");
    return 0;
}
