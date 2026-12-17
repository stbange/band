-- Deterministic automated bootstrap playtest for Band (Milestone 1)

function playtest_frame(f)
    local S = game.state
    if f <= 20 then
        eng.input.inject("up", true)
    else
        eng.input.inject("up", false)
    end
    if f >= 60 then
        S.playtest_done = true
    end
end

function playtest_verify()
    local S = game.state
    eng.test.assert_true(eng, S.frames >= 60, "Bootstrap courtyard must advance >= 60 frames")
    eng.test.assert_true(eng, S.pz < 4.5, "Forward input must advance camera along -Z")
    local cx, cy, cz, pocket = eng.camera.get()
    eng.test.assert_near(eng, cx, S.px, 0.01, "Camera X must match player X")
    eng.test.assert_near(eng, cy, S.py, 0.01, "Camera Y must match player Y")
    eng.test.assert_near(eng, cz, S.pz, 0.01, "Camera Z must match player Z")
    eng.test.assert_eq(eng, pocket, 0, "Courtyard must remain in pocket 0")
end
