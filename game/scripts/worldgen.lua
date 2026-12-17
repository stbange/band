-- Seeded procedural world, climate, history, dungeon/town grids, gear & encounters
local M = {}

local function key(gx, gz)
    return tostring(gx) .. ":" .. tostring(gz)
end

local function hash_u32(seed, a, b)
    local h = bit.bxor(seed, (a * 374761393) + (b * 668265263))
    h = bit.bxor(h, bit.rshift(h, 13))
    return bit.band(h, 0x7FFFFFFF)
end

local function build_overworld_grid(seed)
    local g = {}
    local pillars = {}
    for gz = 1, 14 do
        for gx = 1, 14 do
            local open = true
            if gx >= 4 and gx <= 11 and gz >= 4 and gz <= 11 then
                if (gx == 4 and gz == 5) or (gx == 8 and gz == 5) or
                   ((gx == 6 or gx == 10) and (gz == 6 or gz == 10)) then
                    open = false
                elseif (hash_u32(seed, gx, gz) % 13) == 0 then
                    open = false
                end
            end
            if (gx == 5 and gz >= 4 and gz <= 5) or (gx == 6 and gz >= 1 and gz <= 5) or
               (gx == 4 and gz == 2) or (gx == 8 and gz == 8) or (gx == 13 and gz == 13) then
                open = true
            end
            if open then
                g[key(gx, gz)] = true
            else
                table.insert(pillars, { gx = gx, gz = gz })
            end
        end
    end
    return g, pillars
end

local function build_dungeon_grid(seed)
    local g = {}
    local pillars = {}
    for gz = 1, 9 do
        for gx = 1, 9 do
            local h = hash_u32(seed + 77, gx, gz)
            local open = (gx == 5) or (gz == 5) or ((h % 3) ~= 0)
            if (gx == 5 and gz >= 1 and gz <= 9) or (gx == 3 and gz == 7) then
                open = true
            end
            if open then
                g[key(gx, gz)] = true
            else
                table.insert(pillars, { gx = gx, gz = gz })
            end
        end
    end
    return g, pillars
end

local function build_town_grid()
    local g = {}
    local pillars = {}
    for gz = 1, 7 do
        for gx = 1, 7 do
            if (gx == 2 or gx == 6) and (gz == 2 or gz == 6) then
                table.insert(pillars, { gx = gx, gz = gz })
            else
                g[key(gx, gz)] = true
            end
        end
    end
    return g, pillars
end

function M.generate_world(eng_root, base_seed, sector)
    local sec = sector or 1
    local wseed = eng_root.gen.seed_derive(base_seed, "sector", sec)
    local pseed = eng_root.gen.seed_derive(wseed, "planet", 1)
    local hseed = eng_root.gen.seed_derive(wseed, "history", 1)

    local planet = eng_root.gen.planet({ seed = pseed, tier = "climatic", radius_km = 6400 })
    local climate = eng_root.gen.planet_climate(planet, 28.0, 120.0, 12.0)
    local history = eng_root.gen.history({ seed = hseed, planet = planet, years = 320, polities = 4 })
    local world_name = eng_root.gen.name(wseed, "place")
    local town_name = eng_root.gen.name(eng_root.gen.seed_derive(wseed, "town", 1), "place")
    local vault_name = eng_root.gen.name(eng_root.gen.seed_derive(wseed, "vault", 1), "place") .. " Vault"
    local relic_name = eng_root.gen.name(hseed, "artifact")

    local polity = (history.polities and history.polities[1]) and history.polities[1].name or (world_name .. " Concord")
    local ow_grid, ow_pillars = build_overworld_grid(wseed)
    local dg_grid, dg_pillars = build_dungeon_grid(wseed)
    local tw_grid, tw_pillars = build_town_grid()

    local spells = {
        eng_root.gen.spell({ seed = wseed + 1, delivery = "projectile", essence = "pyro" }),
        eng_root.gen.spell({ seed = wseed + 2, delivery = "nova",       essence = "cryo" }),
        eng_root.gen.spell({ seed = wseed + 3, delivery = "beam",       essence = "voltaic" }),
    }
    local loot = eng_root.gen.loot_roll(wseed + 9, sec, 0.4)

    local foe_names = { "Ashen Marauder", "Cinder Hound", "Vault Stalker", "Rift Colossus" }
    local encounters = {
        overworld = {
            name = foe_names[1 + (wseed % 2)],
            gx = 6, gz = 2,
            enemies = {
                { name = foe_names[1], hp = 18 + sec * 4, attack = 6 + sec, ac = 4, speed = 10, xp = 25, gold = 14, can_poison = false },
                { name = foe_names[2], hp = 15 + sec * 3, attack = 5 + sec, ac = 3, speed = 12, xp = 20, gold = 11, can_poison = true },
            },
        },
        dungeon = {
            name = foe_names[3 + (wseed % 2)],
            gx = 5, gz = 8,
            enemies = {
                { name = foe_names[3], hp = 26 + sec * 6, attack = 8 + sec, ac = 5, speed = 11, xp = 45, gold = 26, can_poison = true },
                { name = foe_names[4], hp = 32 + sec * 7, attack = 9 + sec, ac = 6, speed = 9,  xp = 65, gold = 38, can_poison = false },
            },
        },
    }

    return {
        seed = wseed,
        sector = sec,
        world_name = world_name,
        town_name = town_name,
        vault_name = vault_name,
        relic_name = relic_name,
        polity_name = polity,
        climate = climate,
        history = history,
        spells = spells,
        loot = loot,
        encounters = encounters,
        zones = {
            overworld = { grid = ow_grid, pillars = ow_pillars, start = { 6, 5, 0 }, gate_town = { 4, 2 }, gate_dungeon = { 8, 8 }, rift = { 13, 13 } },
            town      = { grid = tw_grid, pillars = tw_pillars, start = { 4, 6, 0 }, gate_exit = { 4, 7 }, tavern = { 4, 3 }, guild = { 2, 4 } },
            dungeon   = { grid = dg_grid, pillars = dg_pillars, start = { 5, 1, 2 }, gate_exit = { 5, 1 }, relic = { 5, 9 } },
        },
    }
end

band_mod = band_mod or {}
band_mod.worldgen = M
