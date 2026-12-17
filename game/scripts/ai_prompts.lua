-- Command mailbox builder and contextual LLM prompt templates
local M = {}

local function clean_str(v)
    local s = tostring(v or "")
    s = string.gsub(s, '"', "'")
    s = string.gsub(s, "\n", " ")
    return s
end

function M.json_val(v)
    local t = type(v)
    if t == "number" or t == "boolean" then
        return tostring(v)
    end
    if t == "table" then
        local parts = {}
        if #v > 0 then
            for i = 1, #v do
                table.insert(parts, M.json_val(v[i]))
            end
            return "[" .. table.concat(parts, ",") .. "]"
        end
        for k, val in pairs(v) do
            table.insert(parts, '"' .. clean_str(k) .. '":' .. M.json_val(val))
        end
        return "{" .. table.concat(parts, ",") .. "}"
    end
    return '"' .. clean_str(v) .. '"'
end

function M.build_cmd(cmd_name, fields)
    local parts = { '"cmd":"' .. clean_str(cmd_name) .. '"' }
    if fields then
        for k, v in pairs(fields) do
            table.insert(parts, '"' .. clean_str(k) .. '":' .. M.json_val(v))
        end
    end
    return "{" .. table.concat(parts, ",") .. "}"
end

function M.outbox_push(state, json_cmd)
    if not state then return false end
    state._band_outbox = state._band_outbox or {}
    if #state._band_outbox >= 32 then
        table.remove(state._band_outbox, 1)
    end
    table.insert(state._band_outbox, json_cmd)
    return true
end

function M.banter_prompt(zone, world_name, quest_title, act)
    return "Zone=" .. tostring(zone) .. " World=" .. tostring(world_name) ..
           " Quest=" .. tostring(quest_title) .. " Act=" .. tostring(act)
end

band_mod = band_mod or {}
band_mod.ai_prompts = M
