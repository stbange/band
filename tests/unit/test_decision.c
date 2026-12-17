#include "band_decision.h"

#undef NDEBUG
#include <assert.h>
#include <stdio.h>
#include <string.h>

static band_char_t create_test_char(const char *name, band_archetype_t arch, bool player) {
    band_char_spec_t sp;
    memset(&sp, 0, sizeof(sp));
    snprintf(sp.name, sizeof(sp.name), "%s", name);
    sp.archetype = arch;
    sp.level = 1;
    int st[7] = { 12, 12, 12, 11, 11, 12, 10 };
    memcpy(sp.stats, st, sizeof(st));
    sp.is_player = player;
    sp.courage = 0.4f;
    sp.altruism = 0.8f;
    sp.discipline = 0.6f;
    band_char_t out;
    char err[128] = {0};
    assert(band_rules_create_char(&sp, &out, err, sizeof(err)));
    return out;
}

int main(void) {
    band_roster_t r;
    band_roster_init(&r);
    band_char_t hero = create_test_char("Lead", BAND_ARCH_KNIGHT, true);
    band_char_t mage = create_test_char("Lyra", BAND_ARCH_SORCERER, false);
    band_char_t heal = create_test_char("Alden", BAND_ARCH_CLERIC, false);
    band_char_t bow  = create_test_char("Fenn", BAND_ARCH_ARCHER, false);
    bow.back_row = true;

    band_item_t hp_pot = { 10, "Potion", BAND_ITEM_POTION_HP, 20, 0, 15, 0.2f, BAND_CHAN_DIVINE, {0}, 0u };
    band_item_t better_sword = { 11, "Mythril Blade", BAND_ITEM_WEAPON_MELEE, 19, 0, 200, 3.5f, BAND_CHAN_PHYSICAL, {0}, 0u };
    band_item_t better_bow   = { 12, "Elven Bow", BAND_ITEM_WEAPON_RANGED, 18, 0, 190, 2.0f, BAND_CHAN_PHYSICAL, {0}, 0u };
    band_item_t better_arm   = { 13, "Dragon Mail", BAND_ITEM_ARMOR, 0, 11, 300, 9.0f, BAND_CHAN_FIRE, { 10, 25, 0, 0, 0, 0, 0, 0 }, 0u };
    assert(band_roster_add_item(&hero, &better_sword));
    assert(band_roster_add_item(&hero, &better_arm));
    assert(band_roster_add_item(&bow, &better_bow));
    assert(band_roster_add_item(&mage, &hp_pot));

    assert(band_decision_pick_equipment(&hero) == 0);
    assert(band_decision_pick_equipment(&bow) == 0);
    assert(band_decision_pick_equipment(&mage) == -1);
    assert(band_decision_pick_equipment(NULL) == -1);

    assert(band_roster_add(&r, &hero, NULL, 0) == 0);
    assert(band_roster_add(&r, &mage, NULL, 0) == 1);
    assert(band_roster_add(&r, &heal, NULL, 0) == 2);
    assert(band_roster_add(&r, &bow, NULL, 0) == 3);

    /* Suggestion compliance: heed, debate, refuse + FLEE & CONSERVE_SP */
    band_suggestion_t sug_agg = { BAND_SUG_AGGRESSIVE, 0 };
    band_suggestion_t sug_flee = { BAND_SUG_FLEE, 0 };
    band_suggestion_t sug_csp = { BAND_SUG_CONSERVE_SP, 0 };
    r.members[1].courage = 0.95f;
    assert(band_decision_eval_suggestion(&r.members[1], &sug_flee) != BAND_COMPLY_REFUSE);
    r.members[1].courage = 0.4f;
    r.members[1].sp = 0;
    assert(band_decision_eval_suggestion(&r.members[1], &sug_csp) == BAND_COMPLY_HEED);
    r.members[1].sp = r.members[1].max_sp;
    assert(band_decision_eval_suggestion(&r.members[1], &sug_agg) == BAND_COMPLY_HEED);
    r.members[1].morale = 25; r.members[1].trust = 30; r.members[1].discipline = 0.2f;
    r.members[1].hp = 2;
    assert(band_decision_eval_suggestion(&r.members[1], &sug_agg) == BAND_COMPLY_REFUSE);
    r.members[1].morale = 55; r.members[1].trust = 50; r.members[1].discipline = 0.4f;
    r.members[1].hp = r.members[1].max_hp;
    assert(band_decision_eval_suggestion(&r.members[1], &sug_agg) == BAND_COMPLY_HEED);
    r.members[1].morale = 40; r.members[1].trust = 35; r.members[1].discipline = 0.35f;
    assert(band_decision_eval_suggestion(&r.members[1], &sug_agg) == BAND_COMPLY_DEBATE);

    /* Extra potions on mage for cure/SP scoring */
    band_item_t sp_pot = { 14, "SP Vial", BAND_ITEM_POTION_SP, 12, 0, 15, 0.2f, BAND_CHAN_ARCANE, {0}, 0u };
    band_item_t cu_pot = { 15, "Cure Vial", BAND_ITEM_POTION_CURE, 1, 0, 15, 0.2f, BAND_CHAN_DIVINE, {0}, 0u };
    assert(band_roster_add_item(&r.members[1], &sp_pot));
    assert(band_roster_add_item(&r.members[1], &cu_pot));

    band_enemy_t foes[2];
    memset(foes, 0, sizeof(foes));
    snprintf(foes[0].name, sizeof(foes[0].name), "Orc");
    foes[0].max_hp = 24; foes[0].hp = 24; foes[0].attack = 6; foes[0].speed = 10;
    snprintf(foes[1].name, sizeof(foes[1].name), "Ogre");
    foes[1].max_hp = 35; foes[1].hp = 35; foes[1].attack = 8; foes[1].speed = 8;

    band_combat_t cb;
    assert(band_combat_start(&cb, &r, foes, 2, 7u));
    while (band_combat_current_actor(&cb) >= 100) {
        band_action_result_t er;
        assert(band_combat_step_enemy_turn(&cb, &er));
    }

    int actor = band_combat_current_actor(&cb);
    band_decision_out_t dout;
    band_suggestion_t sug_def = { BAND_SUG_DEFENSIVE, 0 };
    band_suggestion_t sug_heal = { BAND_SUG_HEAL, 0 };
    band_suggestion_t sug_focus = { BAND_SUG_FOCUS_TARGET, 1 };

    /* Score all 4 party roles explicitly */
    r.members[0].hp = 2;
    r.members[0].conditions |= BAND_COND_POISONED;
    assert(band_decision_choose_local(&cb, 2, &sug_heal, &dout)); /* Cleric evaluates heal & cure */
    assert(band_decision_choose_local(&cb, 3, &sug_agg, &dout));  /* Archer evaluates ranged + swap */
    r.members[1].conditions |= BAND_COND_POISONED;
    r.members[1].sp = 1;
    assert(band_decision_choose_local(&cb, 1, &sug_csp, &dout));  /* Mage evaluates SP & cure potions */
    r.members[1].conditions &= ~BAND_COND_POISONED;
    r.members[1].sp = r.members[1].max_sp;

    /* Local decision across different suggestions & states */
    r.members[actor].hp = 2;
    assert(band_decision_choose_local(&cb, actor, &sug_heal, &dout));
    assert(band_decision_choose_local(&cb, actor, &sug_flee, &dout));
    r.members[actor].hp = r.members[actor].max_hp;
    assert(band_decision_choose_local(&cb, actor, &sug_def, &dout));
    assert(band_decision_choose_local(&cb, actor, &sug_focus, &dout));
    assert(band_decision_choose_local(&cb, actor, &sug_csp, &dout));

    /* LLM JSON parse: valid action_id, valid named action in markdown fence, invalid/illegal fallback */
    assert(band_decision_parse_and_validate(&cb, actor, "{\"action_id\":0,\"reason\":\"Strike foe\"}", &sug_agg, &dout));
    assert(!dout.used_fallback);

    assert(band_decision_parse_and_validate(&cb, actor,
           "```json\n{\"action\":\"guard\",\"target_idx\":0,\"reason\":\"Hold line\"}\n```", &sug_def, &dout));
    assert(!dout.used_fallback && dout.action.kind == BAND_ACT_GUARD);

    assert(band_decision_parse_and_validate(&cb, actor,
           "{\"action\":\"cast_spell\",\"spell_id\":999,\"target_idx\":0}", &sug_agg, &dout));
    assert(dout.used_fallback); /* illegal spell forced deterministic fallback */

    assert(band_decision_parse_and_validate(&cb, actor, "not json at all", NULL, &dout));
    assert(dout.used_fallback);

    for (int k = 0; k < 8; k++) {
        const char *kinds[8] = {
            "{\"action\":\"attack_melee\",\"target_idx\":0}",
            "{\"action\":\"attack_ranged\",\"target_idx\":0}",
            "{\"action\":\"cast_spell\",\"spell_id\":1,\"target_idx\":0}",
            "{\"action\":\"swap_weapon\",\"bag_idx\":-1}",
            "{\"action\":\"use_potion\",\"bag_idx\":0,\"target_idx\":0}",
            "{\"action\":\"reposition\",\"target_idx\":0}",
            "{\"action\":\"flee\"}",
            "{\"action\":\"unknown_action\"}"
        };
        assert(band_decision_parse_and_validate(&cb, actor, kinds[k], NULL, &dout));
    }

    band_roster_destroy(&r);
    printf("test_decision passed\n");
    return 0;
}
