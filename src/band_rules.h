#ifndef BAND_RULES_H
#define BAND_RULES_H

#include "band_emotions.h"
#include "engine/eng_math.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define BAND_STAT_COUNT        7
#define BAND_STAT_MIN          6
#define BAND_STAT_MAX_CREATE   20
#define BAND_STAT_HARD_CAP     99
#define BAND_POINT_BUY_BUDGET  80
#define BAND_POINTS_PER_LEVEL  2

#define BAND_ACTIVE_SLOTS      6
#define BAND_MAX_BAG           12
#define BAND_MAX_SPELLS        8
#define BAND_MAX_MEMORIES      6
#define BAND_MAX_ENEMIES       8
#define BAND_MAX_LEGAL_ACTIONS 64
#define BAND_CHAN_COUNT        8

typedef enum {
    BAND_STAT_MIGHT = 0,
    BAND_STAT_INTELLECT,
    BAND_STAT_PERSONALITY,
    BAND_STAT_ENDURANCE,
    BAND_STAT_ACCURACY,
    BAND_STAT_SPEED,
    BAND_STAT_LUCK
} band_stat_t;

typedef enum {
    BAND_ARCH_KNIGHT = 0,
    BAND_ARCH_PALADIN,
    BAND_ARCH_ARCHER,
    BAND_ARCH_CLERIC,
    BAND_ARCH_SORCERER,
    BAND_ARCH_ROGUE,
    BAND_ARCH_COUNT
} band_archetype_t;

typedef enum {
    BAND_CHAN_PHYSICAL = 0,
    BAND_CHAN_FIRE,
    BAND_CHAN_COLD,
    BAND_CHAN_LIGHTNING,
    BAND_CHAN_POISON,
    BAND_CHAN_ACID,
    BAND_CHAN_ARCANE,
    BAND_CHAN_DIVINE
} band_channel_t;

enum {
    BAND_COND_NONE        = 0u,
    BAND_COND_POISONED    = (1u << 0),
    BAND_COND_ASLEEP      = (1u << 1),
    BAND_COND_WEAK        = (1u << 2),
    BAND_COND_CURSED      = (1u << 3),
    BAND_COND_INSANE      = (1u << 4),
    BAND_COND_UNCONSCIOUS = (1u << 5),
    BAND_COND_DEAD        = (1u << 6)
};

typedef enum {
    BAND_ITEM_NONE = 0,
    BAND_ITEM_WEAPON_MELEE,
    BAND_ITEM_WEAPON_RANGED,
    BAND_ITEM_ARMOR,
    BAND_ITEM_POTION_HP,
    BAND_ITEM_POTION_SP,
    BAND_ITEM_POTION_CURE,
    BAND_ITEM_RATION,
    BAND_ITEM_MISC
} band_item_kind_t;

typedef enum {
    BAND_PORTRAIT_PRESET = 0,
    BAND_PORTRAIT_CUSTOM_STATIC,
    BAND_PORTRAIT_CUSTOM_VARIANTS,
    BAND_PORTRAIT_CUSTOM_ANIM
} band_portrait_mode_t;

typedef struct {
    uint16_t id;
    char name[48];
    band_item_kind_t kind;
    int power;
    int ac_bonus;
    int value;
    float weight;
    band_channel_t channel;
    int resist[BAND_CHAN_COUNT];
    uint32_t allowed_arch_mask; /* 0 = usable by all archetypes */
} band_item_t;

typedef struct {
    uint16_t id;
    char name[40];
    int sp_cost;
    int power;
    band_channel_t channel;
    bool is_heal;
    bool is_cure;
    bool aoe;
    char sim_effect[24];
} band_spell_t;

typedef struct {
    uint32_t uid;
    char name[48];
    char description[256];
    char personality[128];
    char voice_style[64];
    band_archetype_t archetype;
    int level;
    int xp;
    int stats[BAND_STAT_COUNT];
    int hp;
    int max_hp;
    int sp;
    int max_sp;
    uint32_t conditions;
    int morale; /* 0..100 */
    int trust;  /* 0..100 */
    int daily_wage;
    int unpaid_days;
    int hungry_days;
    bool is_player;
    bool back_row;
    bool guarding;
    bool using_ranged;
    float courage;    /* 0..1 */
    float greed;      /* 0..1 */
    float altruism;   /* 0..1 */
    float discipline; /* 0..1 */
    band_item_t melee;
    band_item_t ranged;
    band_item_t armor;
    band_item_t bag[BAND_MAX_BAG];
    int bag_count;
    uint16_t spell_ids[BAND_MAX_SPELLS];
    int spell_count;
    band_portrait_mode_t portrait_mode;
    char preset_id[32];
    band_emotion_t emotion;
    char memories[BAND_MAX_MEMORIES][128];
    int memory_count;
} band_char_t;

typedef struct {
    char name[48];
    char description[256];
    char personality[128];
    char voice_style[64];
    band_archetype_t archetype;
    int level;
    int stats[BAND_STAT_COUNT];
    bool is_player;
    float courage;
    float greed;
    float altruism;
    float discipline;
    int daily_wage;
    band_portrait_mode_t portrait_mode;
    char preset_id[32];
} band_char_spec_t;

typedef struct {
    band_char_t *members;
    size_t count;
    size_t cap;
    int active_slots[BAND_ACTIVE_SLOTS]; /* member indices, -1 if empty */
    uint32_t next_uid;
    int gold;
    int rations;
    int day;
} band_roster_t;

typedef struct {
    int rations_consumed;
    int gold_paid;
    int hungry_members;
    int unpaid_members;
    int deserted_count;
    char deserted_names[4][48];
} band_day_report_t;

typedef struct {
    char name[48];
    int hp;
    int max_hp;
    int attack;
    int ac;
    int speed;
    int xp_reward;
    int gold_reward;
    band_channel_t channel;
    int resist[BAND_CHAN_COUNT];
    bool can_poison;
    bool alive;
} band_enemy_t;

typedef enum {
    BAND_ACT_ATTACK_MELEE = 0,
    BAND_ACT_ATTACK_RANGED,
    BAND_ACT_CAST_SPELL,
    BAND_ACT_SWAP_WEAPON,
    BAND_ACT_USE_POTION,
    BAND_ACT_GUARD,
    BAND_ACT_REPOSITION,
    BAND_ACT_FLEE
} band_action_kind_t;

typedef struct {
    band_action_kind_t kind;
    int target_idx;   /* enemy index, ally slot (0..5), or bag index for SWAP_WEAPON */
    uint16_t spell_id;
    int bag_idx;
} band_action_t;

typedef struct {
    band_action_t items[BAND_MAX_LEGAL_ACTIONS];
    int count;
} band_legal_actions_t;

typedef enum {
    BAND_COMBAT_ACTIVE = 0,
    BAND_COMBAT_VICTORY,
    BAND_COMBAT_DEFEAT,
    BAND_COMBAT_FLED
} band_combat_phase_t;

typedef struct {
    bool ok;
    band_action_kind_t kind;
    int actor_id;     /* 0..5 for party slot, 100+i for enemy */
    int target_idx;
    int amount;       /* damage or healing applied */
    bool crit;
    bool killed;
    bool fled_success;
    char summary[160];
} band_action_result_t;

typedef struct {
    int id; /* 0..5 party slot, 100..107 enemy */
    int speed;
} band_turn_entry_t;

typedef struct {
    band_roster_t *roster;
    band_enemy_t enemies[BAND_MAX_ENEMIES];
    int enemy_count;
    band_turn_entry_t queue[BAND_ACTIVE_SLOTS + BAND_MAX_ENEMIES];
    int queue_len;
    int turn_cursor;
    int round;
    band_combat_phase_t phase;
    eng_rng_t rng;
} band_combat_t;

/* Archetypes, stats & spells */
const char *band_stat_name(band_stat_t s);
const char *band_archetype_name(band_archetype_t a);
bool band_archetype_from_str(const char *s, band_archetype_t *out);
const band_spell_t *band_rules_spell_by_id(uint16_t id);
const band_spell_t *band_rules_spells(size_t *out_count);
int band_rules_calc_ac(const band_char_t *c);

/* Hard validation & creation */
bool band_rules_validate_point_buy(const int stats[BAND_STAT_COUNT], int level, char *err, size_t cap);
void band_rules_recompute_derived(band_char_t *c);
bool band_rules_validate_char(const band_char_t *c, char *err, size_t cap);
bool band_rules_create_char(const band_char_spec_t *spec, band_char_t *out, char *err, size_t cap);

/* Infinite roster management */
void band_roster_init(band_roster_t *r);
void band_roster_destroy(band_roster_t *r);
int band_roster_add(band_roster_t *r, const band_char_t *c, char *err, size_t cap);
bool band_roster_remove(band_roster_t *r, int member_idx, char *err, size_t cap);
bool band_roster_set_active_slot(band_roster_t *r, int slot_idx, int member_idx, char *err, size_t cap);
int band_roster_active_count(const band_roster_t *r);
band_char_t *band_roster_active_char(band_roster_t *r, int slot_idx);
const band_char_t *band_roster_active_char_const(const band_roster_t *r, int slot_idx);
bool band_roster_add_item(band_char_t *c, const band_item_t *item);
bool band_roster_equip_from_bag(band_roster_t *r, int member_idx, int bag_idx, char *err, size_t cap);
void band_roster_add_memory(band_char_t *c, const char *note);
void band_roster_advance_day(band_roster_t *r, bool is_camp_rest, band_day_report_t *out_rep);

/* Hard turn-based combat */
bool band_combat_start(band_combat_t *cb, band_roster_t *r, const band_enemy_t *enemies,
                       int enemy_count, uint64_t seed);
int band_combat_current_actor(const band_combat_t *cb);
void band_combat_enumerate_legal(const band_combat_t *cb, int actor_slot, band_legal_actions_t *out);
bool band_combat_validate_action(const band_combat_t *cb, int actor_slot, const band_action_t *act,
                                 char *err, size_t cap);
bool band_combat_execute_action(band_combat_t *cb, int actor_slot, const band_action_t *act,
                                band_action_result_t *out_res, char *err, size_t cap);
bool band_combat_step_enemy_turn(band_combat_t *cb, band_action_result_t *out_res);

#ifdef __cplusplus
}
#endif

#endif /* BAND_RULES_H */
