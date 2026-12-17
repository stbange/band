-- Deterministic automated playtest for Band (worldgen, tile-step, bump, combat, camp, rift)

function playtest_frame(f)
    local S = game.state
    eng.input.inject("left", false)
    eng.input.inject("right", false)
    eng.input.inject("up", false)
    eng.input.inject("down", false)
    eng.input.inject("fire", false)
    eng.input.inject("jump", false)
    eng.input.inject("interact", false)
    eng.input.inject("switch_crew", false)

    if f == 2 then
        eng.input.inject("left", true)
    elseif f == 12 then
        eng.input.inject("up", true)
    elseif f == 20 then
        eng.input.inject("up", true)
    elseif f == 28 then
        eng.input.inject("right", true)
    elseif f == 36 then
        eng.input.inject("up", true)
    elseif f == 42 then
        eng.input.inject("switch_crew", true)
    elseif f == 46 then
        eng.input.inject("jump", true)
    elseif f == 52 and band_trigger_encounter then
        band_trigger_encounter("overworld")
    elseif f >= 56 and f <= 84 then
        if S._band_state and S._band_state.in_combat and S._band_state.current_actor == 0 then
            eng.input.inject("fire", true)
        end
    elseif f == 88 and band_enter_zone then
        band_enter_zone("town")
    elseif f == 92 and band_enter_zone then
        band_enter_zone("dungeon")
    elseif f == 96 and band_enter_rift then
        band_enter_rift()
    elseif f >= 104 then
        S.playtest_done = true
    end
end

function playtest_verify()
    local S = game.state
    eng.test.assert_true(eng, S.frames >= 100, "Band playtest must run >= 100 frames")
    local cx, cy, cz, pocket = eng.camera.get()
    eng.test.assert_near(eng, cx, S.px, 0.05, "Camera X must sync with player X")
    eng.test.assert_near(eng, cy, S.py, 0.05, "Camera Y must sync with player Y")
    eng.test.assert_near(eng, cz, S.pz, 0.05, "Camera Z must sync with player Z")
    eng.test.assert_eq(eng, pocket, S.pocket or 0, "Camera pocket must match player zone pocket")

    if band_mod and S.world then
        eng.test.assert_true(eng, S.steps_taken >= 2, "M&M tile-step must advance")
        eng.test.assert_true(eng, S.turns_90 >= 2, "90-degree turns must execute")
        eng.test.assert_true(eng, S.bumps >= 1, "Solid pillar must block movement and count bump")
        eng.test.assert_true(eng, S.sector >= 2, "Rift transition must advance to sector 2")
        if S._band_native_ui then
            eng.test.assert_true(eng, S._band_state.day >= 2, "Camp rest must advance day counter")
        end
    end
end
