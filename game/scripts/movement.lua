-- Might & Magic IV/V smooth-tweened tile-step and 90-degree turn controller
local M = {}

M.TILE_SIZE = 4.0
M.DIR_DX = { [0] = 0, [1] = 1, [2] = 0, [3] = -1 }
M.DIR_DZ = { [0] = -1, [1] = 0, [2] = 1, [3] = 0 }
M.DIR_NAMES = { [0] = "N", [1] = "E", [2] = "S", [3] = "W" }

function M.key(gx, gz)
    return tostring(gx) .. ":" .. tostring(gz)
end

function M.tile_world(gx, gz)
    return gx * M.TILE_SIZE, gz * M.TILE_SIZE
end

function M.create(gx, gz, facing)
    local x, z = M.tile_world(gx, gz)
    local f = (facing or 0) % 4
    local yaw = -90.0 * f
    return {
        gx = gx,
        gz = gz,
        facing = f,
        vis_x = x,
        vis_z = z,
        vis_yaw = yaw,
        target_yaw = yaw,
        steps = 0,
        turns = 0,
        bumps = 0,
        cooldown = 0.0,
    }
end

function M.facing_name(facing)
    return M.DIR_NAMES[facing % 4] or "N"
end

function M.turn(st, delta)
    st.facing = (st.facing + delta) % 4
    st.target_yaw = st.target_yaw - (delta * 90.0)
    st.turns = st.turns + 1
    return st.facing
end

function M.can_enter(grid, gx, gz)
    if not grid then return false end
    return grid[M.key(gx, gz)] == true
end

function M.step(st, sign, grid)
    local d = st.facing % 4
    local ngx = st.gx + M.DIR_DX[d] * sign
    local ngz = st.gz + M.DIR_DZ[d] * sign
    if not M.can_enter(grid, ngx, ngz) then
        st.bumps = st.bumps + 1
        return false, st.gx, st.gz
    end
    st.gx = ngx
    st.gz = ngz
    st.steps = st.steps + 1
    return true, st.gx, st.gz
end

function M.warp(st, gx, gz, facing)
    st.gx = gx
    st.gz = gz
    if facing ~= nil then
        st.facing = facing % 4
        st.target_yaw = -90.0 * st.facing
        st.vis_yaw = st.target_yaw
    end
    st.vis_x, st.vis_z = M.tile_world(gx, gz)
end

function M.update_tween(st, dt)
    if st.cooldown > 0.0 then
        st.cooldown = math.max(0.0, st.cooldown - dt)
    end
    local tx, tz = M.tile_world(st.gx, st.gz)
    local blend = math.min(1.0, dt * 16.0)
    st.vis_x = st.vis_x + (tx - st.vis_x) * blend
    st.vis_z = st.vis_z + (tz - st.vis_z) * blend
    st.vis_yaw = st.vis_yaw + (st.target_yaw - st.vis_yaw) * blend
    return st.vis_x, st.vis_z, st.vis_yaw
end

band_mod = band_mod or {}
band_mod.movement = M
