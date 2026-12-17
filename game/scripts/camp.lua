-- Infinite-roster camp economics, tavern mercenary generation & mod hooks
local M = {}

local ARCHETYPES = { "Knight", "Ranger", "Cleric", "Sorcerer", "Rogue", "Paladin", "Bard" }
local PRESETS    = { "knight", "ranger", "cleric", "sorceress", "rogue", "brawler", "cleric" }
local VOICES     = { "Stoic vow", "Sharp scout", "Gentle psalm", "Arcane wit", "Sly whisper" }

function M.daily_upkeep(roster_count, total_wages)
    return {
        rations = math.max(0, roster_count or 0),
        gold = math.max(0, total_wages or 0),
    }
end

function M.generate_tavern_recruits(eng_root, seed, sector, count)
    local out = {}
    local n = count or 3
    for i = 1, n do
        local rseed = eng_root.gen.seed_derive(seed, "recruit", i + (sector or 1) * 7)
        local idx = 1 + (rseed % #ARCHETYPES)
        local name = eng_root.gen.name(rseed, "person")
        local v_idx = 1 + ((rseed + 3) % #VOICES)
        table.insert(out, {
            name = name,
            archetype = ARCHETYPES[idx],
            preset_id = PRESETS[idx],
            personality = "Frontier wanderer sworn to coin and steel",
            voice_style = VOICES[v_idx],
            daily_wage = 4 + (sector or 1) + (i % 3),
            stats = { 12, 11, 11, 12, 11, 12, 11 },
        })
    end
    return out
end

function M.emit_hook(eng_root, name, payload)
    if eng_root and eng_root.mod and eng_root.mod.emit then
        eng_root.mod.emit(name, payload)
        return true
    end
    return false
end

band_mod = band_mod or {}
band_mod.camp = M
