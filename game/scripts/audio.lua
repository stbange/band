-- Band external ElevenLabs OGG audio bank with procedural synth fallback
local M = {}

local FALLBACK = {
    step      = { "noise",    150, 0.05,   85 },
    turn      = { "triangle", 280, 0.04,  320 },
    bump      = { "square",   110, 0.11,   65 },
    sword     = { "saw",      380, 0.11,  140 },
    bow       = { "triangle", 460, 0.12,  180 },
    spell     = { "sine",     540, 0.22,  920 },
    potion    = { "sine",     520, 0.16,  860 },
    guard     = { "square",   220, 0.09,  140 },
    enemy_hit = { "saw",      180, 0.12,   75 },
    portal    = { "triangle", 320, 0.26,  780 },
    camp      = { "sine",     440, 0.18,  660 },
    gold      = { "sine",     880, 0.12, 1320 },
    victory   = { "triangle", 440, 0.30,  880 },
    defeat    = { "saw",      220, 0.35,   90 },
}

function M.init(eng_root)
    local out = {}
    local pre = band_sfx_clips
    for k, s in pairs(FALLBACK) do
        if pre and pre[k] and pre[k] > 0 then
            out[k] = pre[k]
        else
            out[k] = eng_root.audio.synth(s[1], s[2], s[3], s[4])
        end
    end
    return out
end

function M.play(eng_root, handles, key, x, y, z, pocket)
    if not handles then return false end
    local id = handles[key]
    if not id then return false end
    eng_root.audio.play(id, x or 0.0, y or 1.4, z or 0.0, pocket or 0)
    return true
end

band_mod = band_mod or {}
band_mod.audio = M
