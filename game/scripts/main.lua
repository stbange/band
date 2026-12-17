-- Band (Milestone 1 bootstrap courtyard)
-- Strict Lua 5.1 + bit.*, right-handed (+X right, +Y up, -Z forward, 1.0 = 1m).

local function spawn_static_box(name, mesh, tex, x, y, z, sx, sy, sz)
    local e = eng.scene.spawn(name)
    eng.scene.set_pocket(e, 0)
    eng.scene.set_pos(e, x, y, z)
    eng.scene.set_scale(e, sx, sy, sz)
    eng.scene.set_mesh(e, mesh, { tex = tex, roughness = 0.82 })
    eng.physics.add_body(e, {
        shape = "aabb",
        motion = "static",
        pocket = 0,
        half_extents = { sx * 0.5, sy * 0.5, sz * 0.5 },
    })
    return e
end

function init()
    local S = game.state
    eng.math.seed(42)
    eng.render.set_pipeline("forward")
    eng.render.set_retro("lowres_realism")
    eng.xr.set_mode("first_person")

    S.time = 0.0
    S.px = 0.0
    S.py = 1.65
    S.pz = 4.5
    S.yaw = 0.0
    S.pitch = -0.08
    S.frames = 0

    local box_mesh = eng.asset.box(1, 1, 1)
    local cobble_tex = eng.procgen.texture("cobble", 42, 64)
    local stone_tex = eng.procgen.texture("stone_brick", 43, 64)

    eng.fx.sky(eng, "alpine_day")
    eng.render.add_light({
        type = "dir",
        pocket = 0,
        dir = { -0.45, -0.82, -0.35 },
        color = { 1.35, 1.25, 1.08 },
        shadow = true,
    })

    spawn_static_box("courtyard_floor", box_mesh, cobble_tex, 0.0, -0.25, 0.0, 24.0, 0.5, 24.0)
    spawn_static_box("pillar_west", box_mesh, stone_tex, -3.5, 1.5, -3.0, 1.2, 3.0, 1.2)
    spawn_static_box("pillar_east", box_mesh, stone_tex, 3.5, 1.5, -3.0, 1.2, 3.0, 1.2)
    spawn_static_box("brazier_pedestal", box_mesh, stone_tex, 0.0, 0.5, -3.5, 1.0, 1.0, 1.0)

    S.brazier_light = eng.render.add_light({
        type = "point",
        pocket = 0,
        pos = { 0.0, 1.45, -3.5 },
        color = { 2.8, 1.45, 0.55 },
        range = 10.0,
    })
    S.flame = eng.fx.spawn(eng, "fire", 0.0, 1.1, -3.5, 0)

    eng.camera.set(S.px, S.py, S.pz, S.pitch * 57.2958, S.yaw * 57.2958, 0.0, 0)
end

function update(dt)
    local S = game.state
    S.time = S.time + dt
    S.frames = S.frames + 1

    local nx, nz = S.px, S.pz
    local mx, my = eng.input.axis2d("left", "right", "down", "up")
    if mx ~= 0.0 or my ~= 0.0 then
        local speed = 3.5 * dt
        local sx = -math.sin(S.yaw) * my + math.cos(S.yaw) * mx
        local sz = -math.cos(S.yaw) * my - math.sin(S.yaw) * mx
        nx, nz = eng.physics.slide_move(0, S.px, S.py, S.pz, sx * speed, sz * speed, 0.35)
    end
    S.px, S.pz = nx, nz

    local flicker = 2.6 + 0.35 * math.sin(S.time * 9.0)
    eng.render.set_light(S.brazier_light, {
        pos = { 0.0, 1.45, -3.5 },
        color = { flicker, flicker * 0.52, flicker * 0.20 },
    })

    eng.camera.set(S.px, S.py, S.pz, S.pitch * 57.2958, S.yaw * 57.2958, 0.0, 0)
end

function draw()
    eng.ui.label(16, 16, eng.i18n.t("title"), 1.0, { 0.94, 0.90, 0.78, 1.0 })
end
