-- Comandos de chat que começam com "!".

local commands = {}

commands["!ajuda"] = function(cid)
  sendMessage(cid, "Comandos: !online, !pos, !templo, !magias", "info")
  sendMessage(cid, "Mova com as setas ou WASD. Clique em um monstro para atacar; Esc cancela o alvo.", "info")
end

commands["!online"] = function(cid)
  local names = {}
  for _, pid in ipairs(getOnlinePlayers()) do
    table.insert(names, getName(pid) .. " [" .. getLevel(pid) .. "]")
  end
  sendMessage(cid, #names .. " jogador(es) online: " .. table.concat(names, ", "), "info")
end

commands["!pos"] = function(cid)
  local x, y = getPosition(cid)
  sendMessage(cid, "Sua posição: " .. x .. ", " .. y, "info")
end

commands["!templo"] = function(cid)
  local ok, wait = checkCooldown(cid, "templo", 60000)
  if not ok then
    sendMessage(cid, "Aguarde " .. wait .. "s para usar !templo de novo.", "warning")
    return
  end
  local tx, ty = getTemplePosition()
  teleport(cid, tx, ty)
end

commands["!magias"] = function(cid)
  local vocation = getVocation(cid)
  for _, spell in ipairs(SpellList or {}) do
    if not spell.vocations or spell.vocations[vocation] then
      sendMessage(cid, string.format('"%s" - nível %d, %d de mana', spell.words, spell.level, spell.mana), "info")
    end
  end
end

registerEvent("say", function(cid, text)
  local fn = commands[text:lower()]
  if not fn then return false end
  fn(cid)
  return true
end)
