-- Low-res realistic retro-3D world renderer (meshes + voxels + sprites + water + blackbody fire + eng.sim)
local M = {}

local TILE = 4.0

local function spawn_static_box(eng_root, pk, name, mesh, x, y, z, sx, sy, sz, opts)
    local e = eng_root.scene.spawn(name)
    eng_root.scene.set_pocket(e, pk)
    eng_root.scene.set_pos(e, x, y, z)
    eng_root.scene.set_scale(e, sx, sy, sz)
    eng_root.scene.set_mesh(e, mesh, opts)
    eng_root.physics.add_body(e, {
        shape = "aabb",
        motion = "static",
        pocket = pk,
        half_extents = { sx * 0.5, sy * 0.5, sz * 0.5 },
    })
    return e
end

function M.build_world_scene(eng_root, W, sim_seed)
    local box_mesh = eng_root.asset.box(1, 1, 1)
    local cyl_mesh = eng_root.asset.cylinder(0.45, 0.55, 1.0, 10)
    local altar_vox = eng_root.asset.voxel_ascii({
        "####", "#..#", "#..#", "####",
        ".##.", ".##.", ".##.", ".##.",
    }, 4, 2, 4, 0.45)

    local grass_tex  = eng_root.procgen.texture("grass",       W.seed + 1, 64)
    local cobble_tex = eng_root.procgen.texture("cobble",      W.seed + 2, 64)
    local stone_tex  = eng_root.procgen.texture("stone_brick", W.seed + 3, 64)
    local ember_tex  = eng_root.procgen.texture("lava_cracks", W.seed + 4, 64)
    local tree_mesh  = eng_root.procgen.tree(W.seed + 5, 3, 2.8, 0.22)

    eng_root.fx.sky(eng_root, "alpine_day", { pocket = 0 })
    eng_root.fx.water(eng_root, "coastal_clear", { level = -0.18, flow = { 0.85, 0.25 } })
    eng_root.render.add_light({
        type = "dir", pocket = 0,
        dir = { -0.45, -0.82, -0.35 },
        color = { 1.35, 1.24, 1.05 },
        shadow = true,
    })

    -- Main overworld ground spanning grid 1..14 (4..56 m)
    spawn_static_box(eng_root, 0, "ow_ground", box_mesh, 30.0, -0.25, 30.0, 58.0, 0.50, 58.0, {
        tex = grass_tex, roughness = 0.86,
    })
    -- Perimeter boundary walls at grid 0 and 15
    spawn_static_box(eng_root, 0, "ow_wall_n", box_mesh, 30.0, 1.5,  0.0, 64.0, 3.0, 1.6, { tex = stone_tex, roughness = 0.85 })
    spawn_static_box(eng_root, 0, "ow_wall_s", box_mesh, 30.0, 1.5, 60.0, 64.0, 3.0, 1.6, { tex = stone_tex, roughness = 0.85 })
    spawn_static_box(eng_root, 0, "ow_wall_w", box_mesh,  0.0, 1.5, 30.0, 1.6, 3.0, 64.0, { tex = stone_tex, roughness = 0.85 })
    spawn_static_box(eng_root, 0, "ow_wall_e", box_mesh, 60.0, 1.5, 30.0, 1.6, 3.0, 64.0, { tex = stone_tex, roughness = 0.85 })

    local ow_pillars = W.zones.overworld.pillars
    for i = 1, #ow_pillars do
        local p = ow_pillars[i]
        spawn_static_box(eng_root, 0, "ow_pil_" .. i, cyl_mesh, p.gx * TILE, 1.6, p.gz * TILE, 1.3, 3.2, 1.3, {
            tex = stone_tex, roughness = 0.82,
        })
    end

    -- Roadside flora outside collision lanes
    for i = 1, 4 do
        local te = eng_root.scene.spawn("ow_tree_" .. i)
        eng_root.scene.set_pocket(te, 0)
        eng_root.scene.set_pos(te, 2.0 + i * 11.5, 0.0, 2.0)
        eng_root.scene.set_mesh(te, tree_mesh, { roughness = 0.85 })
    end

    -- Sanctum Town Gate shrine (4,2), Deep Vault Obelisk (8,3), Dimensional Rift (13,13)
    spawn_static_box(eng_root, 0, "gate_town", box_mesh, 4 * TILE, 0.8, 2 * TILE, 1.6, 1.6, 1.6, {
        tex = cobble_tex, roughness = 0.72,
    })
    local altar_e = eng_root.scene.spawn("vault_vox_altar")
    eng_root.scene.set_pocket(altar_e, 0)
    eng_root.scene.set_pos(altar_e, 8 * TILE - 0.9, 0.0, 3 * TILE - 0.9)
    eng_root.scene.set_mesh(altar_e, altar_vox, { tex = stone_tex, roughness = 0.78 })

    local fire_x, fire_z = 5 * TILE, 3 * TILE
    local fire_em = eng_root.fx.spawn(eng_root, "fire", fire_x, 0.8, fire_z, 0)
    local fire_lt = eng_root.render.add_light({
        type = "point", pocket = 0,
        pos = { fire_x, 1.5, fire_z },
        color = { 2.8, 1.4, 0.5 },
        range = 16.0,
    })

    -- Pocket 1: Sanctum Town & Pocket 2: Deep Vault (lit cleanly)
    eng_root.scene.register_pocket("sanctum_town")
    eng_root.fx.sky(eng_root, "sunset_mountains", { pocket = 1 })
    eng_root.render.add_light({ type = "dir", pocket = 1, dir = { -0.3, -0.9, -0.3 }, color = { 1.25, 1.15, 0.95 }, shadow = true })
    spawn_static_box(eng_root, 1, "tw_floor", box_mesh, 16.0, -0.25, 16.0, 32.0, 0.5, 32.0, { tex = cobble_tex, roughness = 0.75 })
    for i = 1, #W.zones.town.pillars do
        local p = W.zones.town.pillars[i]
        spawn_static_box(eng_root, 1, "tw_pil_" .. i, box_mesh, p.gx * TILE, 1.5, p.gz * TILE, 1.8, 3.0, 1.8, { tex = stone_tex, roughness = 0.80 })
    end

    eng_root.scene.register_pocket("deep_vault")
    eng_root.fx.sky(eng_root, "starry_night", { pocket = 2 })
    eng_root.render.add_light({ type = "point", pocket = 2, pos = { 20.0, 3.2, 20.0 }, color = { 2.2, 1.6, 1.2 }, range = 36.0 })
    spawn_static_box(eng_root, 2, "dg_floor", box_mesh, 20.0, -0.25, 20.0, 44.0, 0.5, 44.0, { tex = stone_tex, roughness = 0.90 })
    for i = 1, #W.zones.dungeon.pillars do
        local p = W.zones.dungeon.pillars[i]
        spawn_static_box(eng_root, 2, "dg_pil_" .. i, box_mesh, p.gx * TILE, 1.5, p.gz * TILE, 3.2, 3.0, 3.2, { tex = stone_tex, roughness = 0.88 })
    end

    -- Systemic chemistry crucible at courtyard plaza for live combat elemental reactions
    eng_root.sim.init({
        pocket = 0, gx = 10, gy = 6, gz = 10, cell_size = 0.5,
        origin = { 6.0, 0.05, 12.0 }, ambient_c = 20.0, seed = sim_seed,
    })
    eng_root.sim.fill_box(0, 0, 0, 9, 0, 9, "soil", 0)
    eng_root.sim.fill_box(2, 1, 2, 4, 1, 4, "water", 0)
    eng_root.sim.fill_box(2, 2, 2, 4, 2, 4, "oil", 0)
    eng_root.sim.fill_box(5, 1, 3, 7, 2, 5, "wood", 0)
    eng_root.sim.fill_box(8, 1, 2, 9, 1, 6, "copper", 0)
    eng_root.sim.ignite(6, 2, 4, 0)

    local sim_ent = eng_root.scene.spawn("band_sim_cells")
    eng_root.scene.set_pocket(sim_ent, 0)
    eng_root.scene.set_pos(sim_ent, 6.0, 0.05, 12.0)
    eng_root.scene.set_scale(sim_ent, 0.5, 0.5, 0.5)
    eng_root.scene.set_mesh(sim_ent, eng_root.sim.build_mesh(true, 0), { roughness = 0.76 })

    return {
        fire_light = fire_lt,
        fire_emitter = fire_em,
        sim_ent = sim_ent,
        ember_tex = ember_tex,
        altar_vox = altar_vox,
        sim_timer = 0.0,
    }
end

function M.trigger_sim_fx(eng_root, R, kind, pocket)
    if not kind or kind == "" then return false end
    if kind == "fire" then
        eng_root.sim.set_temp(6, 2, 4, 540.0, 0)
        eng_root.sim.ignite(6, 2, 4, 0)
    elseif kind == "ice" then
        eng_root.sim.fill_box(2, 1, 2, 4, 1, 4, "ice", 0)
    elseif kind == "voltage" then
        eng_root.sim.set_voltage(8, 1, 2, 36.0, 0)
    elseif kind == "acid" then
        eng_root.sim.fill_box(5, 2, 6, 7, 2, 7, "acid", 0)
    end
    if eng_root.fx and eng_root.fx.spawn then
        eng_root.fx.spawn(eng_root, "fire", 8.0, 1.0, 13.5, pocket or 0)
    end
    return true
end

function M.step(eng_root, R, dt, total_time, pocket)
    eng_root.sim.step(dt)
    R.sim_timer = R.sim_timer + dt
    if R.sim_timer >= 0.45 then
        R.sim_timer = 0.0
        eng_root.scene.set_mesh(R.sim_ent, eng_root.sim.build_mesh(true, 0), { roughness = 0.76 })
    end
    if eng_root.sim_ext and eng_root.sim_ext.update_firelight and (pocket or 0) == 0 then
        eng_root.sim_ext.update_firelight(eng_root, R.fire_light, total_time, 0)
    end
end

function M.draw_markers(eng_root, R, W, zone, pocket)
    if zone == "overworld" then
        local enc = W.encounters.overworld
        eng_root.render.draw_sprite(enc.gx * TILE, 1.4, enc.gz * TILE, 0.9, 0.9, R.ember_tex)
        eng_root.render.draw_sprite(13 * TILE, 1.5, 13 * TILE, 1.1, 1.1, R.ember_tex)
    elseif zone == "dungeon" then
        local enc = W.encounters.dungeon
        eng_root.render.draw_sprite(enc.gx * TILE, 1.4, enc.gz * TILE, 0.9, 0.9, R.ember_tex)
    elseif zone == "town" then
        eng_root.render.draw_sprite(4 * TILE, 1.3, 3 * TILE, 0.85, 0.85, R.ember_tex)
    end
    if (pocket or 0) >= 0 then
        return true
    end
    return false
end

band_mod = band_mod or {}
band_mod.render_world = M
