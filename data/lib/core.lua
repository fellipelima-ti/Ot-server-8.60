-- Biblioteca base: despachante de eventos.
-- Cada script registra funções com registerEvent em vez de sobrescrever os eventos globais.

Events = { login = {}, logout = {}, say = {}, move = {}, kill = {}, death = {}, levelup = {}, useitem = {} }

function registerEvent(name, fn)
  local list = Events[name]
  assert(list, "evento desconhecido: " .. tostring(name))
  table.insert(list, fn)
end

local function dispatch(name, ...)
  for _, fn in ipairs(Events[name]) do
    local ok, result = pcall(fn, ...)
    if not ok then
      print("[lua] erro no evento " .. name .. ": " .. tostring(result))
    elseif result == true then
      return true
    end
  end
  return false
end

function onLogin(cid) dispatch("login", cid) end
function onLogout(cid) dispatch("logout", cid) end
function onSay(cid, text) return dispatch("say", cid, text) end
function onMove(cid, x, y) dispatch("move", cid, x, y) end
function onKill(cid, monster) dispatch("kill", cid, monster) end
function onDeath(cid) dispatch("death", cid) end
function onLevelUp(cid, level) dispatch("levelup", cid, level) end
-- Devolva true em um handler "useitem" para substituir o uso padrão do item.
function onUseItem(cid, item, slot) return dispatch("useitem", cid, item, slot) end

-- Utilidades
function string.trim(s) return (s:gsub("^%s+", ""):gsub("%s+$", "")) end

-- Controle de espera (cooldown) por jogador e chave.
local cooldowns = {}
function checkCooldown(cid, key, ms)
  cooldowns[cid] = cooldowns[cid] or {}
  local now = getTime()
  local last = cooldowns[cid][key]
  if last and now - last < ms then
    return false, math.ceil((ms - (now - last)) / 1000)
  end
  cooldowns[cid][key] = now
  return true
end

registerEvent("logout", function(cid) cooldowns[cid] = nil end)
