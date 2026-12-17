-- Unit test & line-coverage driver for all game/scripts/*.lua modules
local ROOT = BAND_SOURCE_DIR .. "/game/scripts/"

local pressed_keys = {}
local down_keys = {}
local cam_state = { x = 0, y = 0, z = 0, pocket = 0 }
local fire_count = 0
local id_seq = 0
local function next_id()
    id_seq = id_seq + 1
    return id_seq
end

eng = {
    math = {
        seed = function(s) eng._seed = s end,
        range = function(a, b) return a + (b - a) * 0.5 end,
    },
    render = {
        set_pipeline = function() end,
        set_retro = function() end,
        add_light = function() return next_id() end,
        set_light = function() end,
        draw_sprite = function() end,
    },
    xr = { set_mode = function() end },
    asset = {
        box = function() return next_id() end,
        cylinder = function() return next_id() end,
        voxel_ascii = function() return next_id(), next_id() end,
    },
    procgen = {
        texture = function() return next_id() end,
        tree = function() return next_id() end,
    },
    fx = {
        sky = function() end,
        water = function() end,
        spawn = function() return next_id() end,
    },
    scene = {
        spawn = function() return next_id() end,
        register_pocket = function() return 1 end,
        set_pocket = function() end,
        set_pos = function() end,
        set_scale = function() end,
        set_mesh = function() end,
    },
    physics = { add_body = function() return next_id() end },
    sim = {
        init = function() end,
        fill_box = function() end,
        ignite = function() end,
        set_temp = function() end,
        set_voltage = function() end,
        step = function() end,
        build_mesh = function() return next_id() end,
        active_fires = function() fire_count = 1 return fire_count, 10, 1, 10 end,
    },
    sim_ext = {
        update_firelight = function() end,
    },
    audio = {
        synth = function() return next_id() end,
        play = function() end,
    },
    input = {
        pressed = function(k) return pressed_keys[k] == true end,
        down = function(k) return down_keys[k] == true end,
    },
    camera = {
        set = function(x, y, z, _, _, _, pk)
            cam_state = { x = x, y = y, z = z, pocket = pk }
        end,
    },
    ui = { label = function() end },
    i18n = { t = function(k) return "str_" .. tostring(k) end },
    mod = { emit = function() end },
    gen = {
        seed_derive = function(s, _, i) return ((s * 1103515245 + (i or 1) * 12345) % 2147483647) end,
        planet = function(opts) return { seed = opts.seed } end,
        planet_climate = function() return { temp_c = 18 } end,
        history = function(opts) return { polities = { { name = "Polity" .. tostring(opts.seed % 9) } } } end,
        name = function(s, kind) return tostring(kind) .. "_" .. tostring(s % 997) end,
        spell = function(opts) return { seed = opts.seed, essence = opts.essence } end,
        loot_roll = function(s) return { value = s % 50 } end,
    },
}

game = { state = {} }
band_mod = nil

local mods = { "audio", "movement", "worldgen", "story", "render_world", "ai_prompts", "camp" }
for i = 1, #mods do
    band_cov_dofile(ROOT .. mods[i] .. ".lua")
end
band_cov_dofile(ROOT .. "main.lua")
band_cov_scan_globals()

-- 1. audio.lua
local sfx = band_mod.audio.init(eng)
assert(band_mod.audio.play(eng, sfx, "step", 1, 2, 3, 0))
assert(not band_mod.audio.play(eng, nil, "step"))
assert(not band_mod.audio.play(eng, sfx, "missing"))
band_sfx_clips = { step = 777, sword = 778 }
local pre_sfx = band_mod.audio.init(eng)
assert(pre_sfx.step == 777 and pre_sfx.sword == 778)
band_sfx_clips = nil

-- 2. movement.lua
local mv = band_mod.movement.create(6, 5, 0)
assert(band_mod.movement.facing_name(mv.facing) == "N")
assert(not band_mod.movement.can_enter(nil, 1, 1))
assert(band_mod.movement.turn(mv, 1) == 1)
assert(band_mod.movement.turn(mv, -1) == 0)
band_mod.movement.warp(mv, 6, 5, nil)
band_mod.movement.warp(mv, 6, 5, 0)
mv.cooldown = 0.02
band_mod.movement.update_tween(mv, 0.05)

-- 3. worldgen.lua determinism across seed 42 vs seed 99
local w1 = band_mod.worldgen.generate_world(eng, 42, 1)
local w2 = band_mod.worldgen.generate_world(eng, 42, 1)
local w3 = band_mod.worldgen.generate_world(eng, 99, 1)
assert(w1.world_name == w2.world_name and w1.world_name ~= w3.world_name)

-- 4. story.lua
local st = band_mod.story.create(w1)
for _ = 1, 4 do band_mod.story.advance_act(st, eng) end
assert(st.sandbox_unlocked)
band_mod.story.next_contract(st, eng, 42, 1)
local ns, nsec = band_mod.story.cross_rift(0, 0)
assert(ns >= 100 and nsec == 1)

-- 5. ai_prompts.lua
local js = band_mod.ai_prompts.build_cmd("recruit", { name = 'A"B', ok = true, stats = { 10, 12 }, nest = { k = 5 } })
assert(string.find(js, "recruit") ~= nil)
assert(not band_mod.ai_prompts.outbox_push(nil, js))
local box = {}
for _ = 1, 35 do band_mod.ai_prompts.outbox_push(box, js) end
assert(#box._band_outbox == 32)
assert(band_mod.ai_prompts.banter_prompt("town", w1.world_name, st.title, 1) ~= "")

-- 6. camp.lua
local up = band_mod.camp.daily_upkeep(5, 22)
assert(up.rations == 5 and up.gold == 22)
local recs = band_mod.camp.generate_tavern_recruits(eng, 42, 1, 3)
assert(#recs == 3)
assert(band_mod.camp.emit_hook(eng, "test_ev", {}))
assert(not band_mod.camp.emit_hook({}, "test_ev", {}))

-- 7. render_world.lua
local rw = band_mod.render_world.build_world_scene(eng, w1, 42)
assert(not band_mod.render_world.trigger_sim_fx(eng, rw, "", 0))
assert(band_mod.render_world.trigger_sim_fx(eng, rw, "fire", 0))
assert(band_mod.render_world.trigger_sim_fx(eng, rw, "ice", 0))
assert(band_mod.render_world.trigger_sim_fx(eng, rw, "voltage", 0))
assert(band_mod.render_world.trigger_sim_fx(eng, rw, "acid", 0))
band_mod.render_world.step(eng, rw, 0.5, 1.0, 0)
assert(band_mod.render_world.draw_markers(eng, rw, w1, "overworld", 0))
assert(band_mod.render_world.draw_markers(eng, rw, w1, "dungeon", 2))
assert(band_mod.render_world.draw_markers(eng, rw, w1, "town", 1))
assert(not band_mod.render_world.draw_markers(eng, rw, w1, "none", -1))

-- 8. main.lua with full band_mod
game.state = {}
init()
game.state._band_state.sim_fx = "voltage"
update(0.016)

local function tap(key)
    pressed_keys = { [key] = true }
    if game.state.mover then game.state.mover.cooldown = 0.0 end
    update(0.016)
    pressed_keys = {}
end

tap("left")
tap("right")
tap("up")
tap("down")
-- Bump west pillar at (4,5): move left, step (5,5), step (4,5) -> bump
tap("left")
tap("up")
tap("up")
assert(game.state.bumps >= 1)

-- Interact branches across overworld, town, dungeon, and rift
band_mod.movement.warp(game.state.mover, 4, 2, 0)
tap("interact") -- town
assert(game.state.zone == "town")
band_mod.movement.warp(game.state.mover, 4, 3, 0)
tap("interact") -- town rest
band_mod.movement.warp(game.state.mover, 4, 7, 0)
tap("interact") -- back to overworld
assert(game.state.zone == "overworld")
band_mod.movement.warp(game.state.mover, 8, 8, 0)
tap("interact") -- dungeon
assert(game.state.zone == "dungeon")
band_mod.movement.warp(game.state.mover, 5, 8, 0)
tap("interact") -- dungeon ambush
band_mod.movement.warp(game.state.mover, 5, 1, 0)
tap("interact") -- exit dungeon
band_mod.movement.warp(game.state.mover, 13, 13, 0)
tap("interact") -- dimensional rift
assert(game.state.sector >= 2)
band_mod.movement.warp(game.state.mover, 6, 5, 0)
tap("interact") -- overworld skirmish

-- Fire in combat vs out-of-combat, jump (rest), switch_crew
game.state._band_state.in_combat = true
game.state._band_state.current_actor = 0
tap("fire")
game.state._band_state.in_combat = false
tap("fire")
tap("jump")
tap("switch_crew")
game.state._band_native_ui = true
game.state._band_state.in_combat = true
tap("fire")
tap("jump")
game.state._band_native_ui = false
draw()

-- Also test invalid zone & standalone fallback (band_mod == nil)
assert(not band_enter_zone("bogus"))
local saved_mod = band_mod
band_mod = nil
game.state = {}
init()
down_keys = { up = true }
update(0.016)
down_keys = {}
draw()
band_mod = saved_mod

print("[PASS] test_band_lua")
