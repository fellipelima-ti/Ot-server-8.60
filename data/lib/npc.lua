-- Sistema de conversa com NPCs (os NPCs ficam em data/npcs.lua).
--
-- Fluxo: "oi" começa a conversa; palavras-chave respondem; "loja" abre a loja;
-- "tchau" encerra. A conversa termina sozinha se o jogador se afastar ou ficar em silêncio.

local GREETINGS = { ["oi"] = true, ["olá"] = true, ["ola"] = true, ["bom dia"] = true,
                    ["boa tarde"] = true, ["boa noite"] = true, ["saudações"] = true }
local FAREWELLS = { ["tchau"] = true, ["adeus"] = true, ["até mais"] = true, ["ate mais"] = true,
                    ["até logo"] = true, ["ate logo"] = true }
local TRADE = { ["loja"] = true, ["comprar"] = true, ["vender"] = true, ["trocar"] = true, ["negociar"] = true }

local TALK_RANGE = 4
local IDLE_MS = 60000

NpcDefs = {}
for _, def in ipairs(npcs or {}) do NpcDefs[def.name] = def end

-- focus[npc][cid] = horário da última fala; talkingTo[cid] = npc
local focus = {}
local talkingTo = {}

local function fill(text, cid)
  return (text:gsub("|JOGADOR|", getName(cid) or "aventureiro"))
end

local function say(npc, text, cid)
  npcSay(npc, fill(text, cid), cid)
end

-- Para usar dentro de onSay dos NPCs: fala com o jogador trocando |JOGADOR| pelo nome.
npcReply = say

local function endTalk(npc, cid, text)
  if focus[npc] then focus[npc][cid] = nil end
  if talkingTo[cid] == npc then
    talkingTo[cid] = nil
    closeShop(cid)
  end
  if text then say(npc, text, cid) end
end

-- Chamado pelo servidor para cada NPC ao alcance (do mais próximo ao mais distante).
-- Devolve true quando o NPC respondeu, para os outros NPCs não responderem também.
function onNpcHear(npc, cid, text)
  local def = NpcDefs[getName(npc)]
  if not def then return false end
  local msg = text:lower():trim()
  focus[npc] = focus[npc] or {}

  if not focus[npc][cid] then
    if not GREETINGS[msg] then return false end
    local previous = talkingTo[cid]
    if previous and previous ~= npc then endTalk(previous, cid) end
    focus[npc][cid] = getTime()
    talkingTo[cid] = npc
    say(npc, def.greeting or "Olá, |JOGADOR|.", cid)
    return true
  end

  focus[npc][cid] = getTime()
  if FAREWELLS[msg] then
    endTalk(npc, cid, def.farewell or "Até mais, |JOGADOR|.")
    return true
  end
  if GREETINGS[msg] then
    say(npc, "Já estamos conversando, |JOGADOR|.", cid)
    return true
  end
  if def.onSay and def.onSay(npc, cid, msg) then return true end
  if TRADE[msg] then
    if def.shop and openShop(npc, cid) then
      say(npc, def.shopText or "Veja o que tenho.", cid)
    else
      say(npc, "Não tenho nada para negociar.", cid)
    end
    return true
  end
  for word, reply in pairs(def.keywords or {}) do
    if msg:find(word, 1, true) then
      say(npc, reply, cid)
      return true
    end
  end
  say(npc, def.unknown or "Hm? Disso eu não sei.", cid)
  return true
end

-- Chamado a cada segundo para cada NPC.
function onNpcThink(npc)
  local list = focus[npc]
  if not list then return end
  local now = getTime()
  for cid, last in pairs(list) do
    if not getName(cid) then
      list[cid] = nil
    elseif (getDistance(npc, cid) or 99) > TALK_RANGE then
      endTalk(npc, cid, "Até a próxima!")
    elseif now - last > IDLE_MS then
      endTalk(npc, cid, "Volte quando quiser, |JOGADOR|.")
    end
  end
end

registerEvent("logout", function(cid)
  local npc = talkingTo[cid]
  if npc and focus[npc] then focus[npc][cid] = nil end
  talkingTo[cid] = nil
end)
