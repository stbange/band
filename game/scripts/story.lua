-- Procedural multi-act main storyline + endless frontier sandbox & rifts
local M = {}

local TITLES = {
    "Seek Signs in ",
    "Unseal the ",
    "Confront the Rift Beneath ",
    "Endless Frontier: ",
}

function M.create(world)
    local act = 1
    return {
        act = act,
        world_name = world.world_name,
        polity_name = world.polity_name,
        relic_name = world.relic_name,
        vault_name = world.vault_name,
        title = TITLES[act] .. world.world_name,
        sandbox_unlocked = false,
        contracts_done = 0,
        active_contract = "Clear " .. world.encounters.overworld.name,
    }
end

function M.advance_act(st, eng_root)
    if st.act < 4 then
        st.act = st.act + 1
    end
    if st.act >= 4 then
        st.sandbox_unlocked = true
    end
    st.title = (TITLES[st.act] or TITLES[4]) .. (st.act == 2 and st.vault_name or st.world_name)
    if eng_root and eng_root.mod and eng_root.mod.emit then
        eng_root.mod.emit("story_act", { act = st.act, title = st.title })
    end
    return st.act, st.title
end

function M.next_contract(st, eng_root, seed, sector)
    st.contracts_done = st.contracts_done + 1
    local cseed = eng_root.gen.seed_derive(seed, "contract", st.contracts_done + (sector or 1))
    local foe = eng_root.gen.name(cseed, "person")
    st.active_contract = "Bounty: " .. foe .. " Raid (Tier " .. tostring(sector or 1) .. ")"
    return st.active_contract
end

function M.cross_rift(current_seed, current_sector)
    local mixed = bit.bxor((current_seed * 1664525) + 1013904223, (current_sector or 1) * 2654435761)
    local next_seed = bit.band(mixed, 0x7FFFFFFF)
    if next_seed < 100 then
        next_seed = next_seed + 101
    end
    return next_seed, (current_sector or 1) + 1
end

band_mod = band_mod or {}
band_mod.story = M
