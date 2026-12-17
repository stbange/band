-- Band main Lua entrypoint: M&M 4/5 tile-step, procedural world/story/sandbox & C bridge sync
-- Strict Lua 5.1 + bit.*, right-handed (+X right, +Y up, -Z forward, 1.0 = 1m).

local TACTICS = { "none", "aggressive", "defensive", "heal", "focus_target" }

local function push_cmd(cmd, fields)
    local M = band_mod
    if M and M.ai_prompts then
        M.ai_prompts.outbox_push(game.state, M.ai_prompts.build_cmd(cmd, fields))
    end
end

function band_enter_zone(zone_name)
    local S = game.state
    local M = band_mod
    if not M or not S.world then return false end
    local z = S.world.zones[zone_name]
    if not z then return false end
    S.zone = zone_name
    S.pocket = (zone_name == "town" and 1) or (zone_name == "dungeon" and 2) or 0
    M.movement.warp(S.mover, z.start[1], z.start[2], z.start[3])
    S.px, S.pz = S.mover.vis_x, S.mover.vis_z
    S.gx, S.gz, S.facing = S.mover.gx, S.mover.gz, S.mover.facing
    M.audio.play(eng, S.sfx, "portal", S.px, S.py, S.pz, S.pocket)
    push_cmd("sync_world", {
        zone = S.zone,
        seed = S.seed,
        sector = S.sector,
        tile_x = S.gx,
        tile_z = S.gz,
        facing = S.facing,
        world_name = S.world.world_name,
        quest_title = S.story.title,
        quest_act = S.story.act,
    })
    return true
end

function band_trigger_encounter(zone_key)
    local S = game.state
    if not S.world then return false end
    local enc = S.world.encounters[zone_key or "overworld"] or S.world.encounters.overworld
    push_cmd("start_combat", { seed = S.seed + S.frames, enemies = enc.enemies })
    return true
end

function band_enter_rift()
    local S = game.state
    local M = band_mod
    if not M or not S.world then return false end
    local nseed, nsec = M.story.cross_rift(S.seed, S.sector)
    S.seed = nseed
    S.sector = nsec
    S.world = M.worldgen.generate_world(eng, S.seed, S.sector)
    S.story = M.story.create(S.world)
    M.story.advance_act(S.story, eng)
    M.story.next_contract(S.story, eng, S.seed, S.sector)
    S.recruits = M.camp.generate_tavern_recruits(eng, S.seed, S.sector, 3)
    band_enter_zone("overworld")
    S.banner = eng.i18n.t("rift_entered")
    return true
end

local function handle_interact()
    local S = game.state
    local gx, gz = S.mover.gx, S.mover.gz
    if S.zone == "overworld" then
        if gx == 4 and gz == 2 then
            band_enter_zone("town")
        elseif gx == 8 and gz == 8 then
            band_enter_zone("dungeon")
        elseif gx == 13 and gz == 13 then
            band_enter_rift()
        else
            band_trigger_encounter("overworld")
        end
    elseif S.zone == "town" then
        if gx == 4 and gz == 7 then
            band_enter_zone("overworld")
        else
            push_cmd("camp_rest", {})
        end
    elseif S.zone == "dungeon" then
        if gx == 5 and gz == 1 then
            band_enter_zone("overworld")
        else
            band_trigger_encounter("dungeon")
        end
    end
end

function init()
    local S = game.state
    eng.math.seed(42)
    eng.render.set_pipeline("forward")
    eng.render.set_retro("lowres_realism")
    eng.xr.set_mode("first_person")

    S.time = 0.0
    S.frames = 0
    S.py = 1.65
    S.pitch_deg = -4.5
    S.seed = S.seed or 42
    S.sector = S.sector or 1
    S.zone = "overworld"
    S.pocket = 0
    S.tactic_idx = 1
    S.steps_taken = 0
    S.turns_90 = 0
    S.bumps = 0
    S._band_outbox = S._band_outbox or {}
    S._band_state = S._band_state or {
        gold = 90, rations = 16, day = 1, roster_count = 4, active_count = 4,
        in_combat = false, combat_phase = 0, current_actor = -1, sim_fx = "",
    }

    local M = band_mod
    if M and M.worldgen and M.render_world and M.movement and M.story and M.audio and M.camp then
        S.world = M.worldgen.generate_world(eng, S.seed, S.sector)
        S.story = M.story.create(S.world)
        S.sfx = M.audio.init(eng)
        S.gfx = M.render_world.build_world_scene(eng, S.world, S.seed)
        S.recruits = M.camp.generate_tavern_recruits(eng, S.seed, S.sector, 3)
        local st = S.world.zones.overworld.start
        S.mover = M.movement.create(st[1], st[2], st[3])
        S.px, S.pz = S.mover.vis_x, S.mover.vis_z
        S.gx, S.gz, S.facing = S.mover.gx, S.mover.gz, S.mover.facing
        S.yaw_deg = S.mover.vis_yaw
        S.banner = S.story.title
        push_cmd("sync_world", {
            zone = S.zone, seed = S.seed, sector = S.sector,
            tile_x = S.gx, tile_z = S.gz, facing = S.facing,
            world_name = S.world.world_name, quest_title = S.story.title, quest_act = S.story.act,
        })
        M.camp.emit_hook(eng, "post_init", { world = S.world.world_name })
    else
        -- Standalone fallback for bare engine --doctor / --game invocations
        local box_mesh = eng.asset.box(1, 1, 1)
        local cobble_tex = eng.procgen.texture("cobble", 42, 64)
        eng.fx.sky(eng, "alpine_day", { pocket = 0 })
        eng.render.add_light({ type = "dir", pocket = 0, dir = { -0.45, -0.82, -0.35 }, color = { 1.35, 1.25, 1.08 }, shadow = true })
        local floor_e = eng.scene.spawn("standalone_floor")
        eng.scene.set_pos(floor_e, 24.0, -0.25, 16.0)
        eng.scene.set_scale(floor_e, 24.0, 0.5, 24.0)
        eng.scene.set_mesh(floor_e, box_mesh, { tex = cobble_tex, roughness = 0.85 })
        local pil_e = eng.scene.spawn("standalone_pillar")
        eng.scene.set_pos(pil_e, 24.0, 1.5, 12.0)
        eng.scene.set_scale(pil_e, 1.2, 3.0, 1.2)
        eng.scene.set_mesh(pil_e, box_mesh, { tex = cobble_tex, roughness = 0.85 })
        S.px, S.pz, S.gx, S.gz, S.facing, S.yaw_deg = 24.0, 20.0, 6, 5, 0, 0.0
    end

    eng.camera.set(S.px, S.py, S.pz, S.pitch_deg, S.yaw_deg, 0.0, S.pocket)
end

function update(dt)
    local S = game.state
    local M = band_mod
    S.time = S.time + dt
    S.frames = S.frames + 1

    if M and S.mover and S.world then
        if S._band_state and S._band_state.sim_fx and S._band_state.sim_fx ~= "" then
            M.render_world.trigger_sim_fx(eng, S.gfx, S._band_state.sim_fx, S.pocket)
            S._band_state.sim_fx = ""
        end

        local grid = S.world.zones[S.zone].grid
        if S.mover.cooldown <= 0.0 then
            if eng.input.pressed("left") then
                M.movement.turn(S.mover, -1)
                M.audio.play(eng, S.sfx, "turn", S.px, S.py, S.pz, S.pocket)
                S.mover.cooldown = 0.04
            elseif eng.input.pressed("right") then
                M.movement.turn(S.mover, 1)
                M.audio.play(eng, S.sfx, "turn", S.px, S.py, S.pz, S.pocket)
                S.mover.cooldown = 0.04
            elseif eng.input.pressed("up") then
                local moved = M.movement.step(S.mover, 1, grid)
                M.audio.play(eng, S.sfx, moved and "step" or "bump", S.px, S.py, S.pz, S.pocket)
                S.mover.cooldown = 0.04
            elseif eng.input.pressed("down") then
                local moved = M.movement.step(S.mover, -1, grid)
                M.audio.play(eng, S.sfx, moved and "step" or "bump", S.px, S.py, S.pz, S.pocket)
                S.mover.cooldown = 0.04
            elseif eng.input.pressed("interact") then
                handle_interact()
                S.mover.cooldown = 0.06
            elseif eng.input.pressed("fire") then
                if S._band_state and S._band_state.in_combat and S._band_state.current_actor == 0 then
                    push_cmd("player_action", { action = "attack_melee", target_idx = 0 })
                    if not S._band_native_ui then M.audio.play(eng, S.sfx, "sword", S.px, S.py, S.pz, S.pocket) end
                else
                    M.render_world.trigger_sim_fx(eng, S.gfx, "fire", S.pocket)
                    M.audio.play(eng, S.sfx, "spell", S.px, S.py, S.pz, S.pocket)
                end
                S.mover.cooldown = 0.06
            elseif eng.input.pressed("jump") then
                push_cmd("camp_rest", {})
                if not S._band_native_ui then M.audio.play(eng, S.sfx, "camp", S.px, S.py, S.pz, S.pocket) end
                S.mover.cooldown = 0.06
            elseif eng.input.pressed("switch_crew") then
                S.tactic_idx = (S.tactic_idx % #TACTICS) + 1
                push_cmd("set_suggestion", { kind = TACTICS[S.tactic_idx], target_idx = 0 })
                S.mover.cooldown = 0.06
            end
        end

        local vx, vz, vyaw = M.movement.update_tween(S.mover, dt)
        S.px, S.pz, S.yaw_deg = vx, vz, vyaw
        S.gx, S.gz, S.facing = S.mover.gx, S.mover.gz, S.mover.facing
        S.steps_taken, S.turns_90, S.bumps = S.mover.steps, S.mover.turns, S.mover.bumps
        M.render_world.step(eng, S.gfx, dt, S.time, S.pocket)
    else
        if eng.input.down("up") then
            S.pz = S.pz - 3.5 * dt
            S.steps_taken = S.steps_taken + 1
        end
    end

    eng.camera.set(S.px, S.py, S.pz, S.pitch_deg, S.yaw_deg, 0.0, S.pocket)
end

function draw()
    local S = game.state
    local M = band_mod
    if M and M.render_world and S.gfx and S.world then
        M.render_world.draw_markers(eng, S.gfx, S.world, S.zone, S.pocket)
    end
    if not S._band_native_ui then
        local title = S.world and (S.world.world_name .. " [" .. S.zone .. "]") or eng.i18n.t("title")
        eng.ui.label(16, 14, title, 1.0, { 0.94, 0.90, 0.78, 1.0 })
    end
end
