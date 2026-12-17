-- Band procedural retro audio bank (init-time synth + runtime spatial triggers)
local M = {}

function M.init(eng_root)
    return {
        step   = eng_root.audio.synth("noise",    150, 0.05,  85),
        turn   = eng_root.audio.synth("triangle", 280, 0.04, 320),
        bump   = eng_root.audio.synth("square",   110, 0.11,  65),
        sword  = eng_root.audio.synth("saw",      380, 0.11, 140),
        spell  = eng_root.audio.synth("sine",     540, 0.22, 920),
        portal = eng_root.audio.synth("triangle", 320, 0.26, 780),
        camp   = eng_root.audio.synth("sine",     440, 0.18, 660),
    }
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
