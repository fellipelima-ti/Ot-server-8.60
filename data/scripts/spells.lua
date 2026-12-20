-- Magias: o jogador fala as palavras no chat.
-- vocations = nil significa que todas as vocações podem usar.

local spells = {
  {
    words = "luz curativa", mana = 20, level = 1, cooldown = 1000,
    cast = function(cid)
      addHealth(cid, 20 + getLevel(cid) * 2 + getMagicBonus(cid))
      return true
    end,
  },
  {
    words = "seta arcana", mana = 15, level = 1, cooldown = 1000,
    vocations = { ["Arcanista"] = true, ["Místico"] = true },
    cast = function(cid)
      local target = getTarget(cid)
      if not target or getDistance(cid, target) > 5 then
        return false, "Você precisa de um alvo a até 5 passos."
      end
      local lvl = getLevel(cid)
      return doDamage(cid, target, math.random(12, 25) + lvl * 2 + getMagicBonus(cid) * 2, "magic")
    end,
  },
  {
    words = "golpe brutal", mana = 20, level = 3, cooldown = 2000,
    vocations = { ["Guardião"] = true },
    cast = function(cid)
      local target = getTarget(cid)
      if not target or getDistance(cid, target) > 1 then
        return false, "Você precisa estar ao lado do alvo."
      end
      return doDamage(cid, target, math.random(15, 30) + getLevel(cid) * 3, "hit")
    end,
  },
  {
    words = "flecha dupla", mana = 20, level = 3, cooldown = 2000,
    vocations = { ["Patrulheiro"] = true },
    cast = function(cid)
      local target = getTarget(cid)
      if not target or getDistance(cid, target) > 5 then
        return false, "Você precisa de um alvo a até 5 passos."
      end
      local lvl = getLevel(cid)
      doDamage(cid, target, math.random(8, 16) + lvl * 2, "arrow")
      if getName(target) then
        doDamage(cid, target, math.random(8, 16) + lvl * 2, "arrow")
      end
      return true
    end,
  },
  {
    words = "tempestade", mana = 60, level = 8, cooldown = 3000,
    vocations = { ["Arcanista"] = true },
    cast = function(cid)
      local x, y = getPosition(cid)
      local hit = 0
      for _, other in ipairs(getCreaturesInRange(x, y, 2)) do
        if not isPlayer(other) then
          doDamage(cid, other, math.random(20, 40) + getLevel(cid) * 2 + getMagicBonus(cid) * 2, "magic")
          hit = hit + 1
        end
      end
      for dx = -2, 2 do
        for dy = -2, 2 do sendEffect(x + dx, y + dy, "spark") end
      end
      return true
    end,
  },
  {
    words = "bencao", mana = 40, level = 5, cooldown = 2000,
    vocations = { ["Místico"] = true },
    cast = function(cid)
      addHealth(cid, 60 + getLevel(cid) * 5 + getMagicBonus(cid) * 3)
      return true
    end,
  },
}

local byWords = {}
for _, spell in ipairs(spells) do byWords[spell.words] = spell end
SpellList = spells

registerEvent("say", function(cid, text)
  local spell = byWords[text:lower()]
  if not spell then return false end

  local vocation = getVocation(cid)
  if spell.vocations and not spell.vocations[vocation] then
    sendMessage(cid, "Sua vocação não pode usar essa magia.", "warning")
    return true
  end
  if getLevel(cid) < spell.level then
    sendMessage(cid, "Você precisa do nível " .. spell.level .. " para usar essa magia.", "warning")
    return true
  end
  local mana = getMana(cid)
  if mana < spell.mana then
    sendMessage(cid, "Mana insuficiente.", "warning")
    return true
  end
  local ok, wait = checkCooldown(cid, "spell", spell.cooldown)
  if not ok then
    sendMessage(cid, "Você está exausto. Aguarde " .. wait .. "s.", "warning")
    return true
  end

  local success, err = spell.cast(cid)
  if success then
    addMana(cid, -spell.mana)
    local x, y = getPosition(cid)
    sendEffect(x, y, "cast", spell.words)
  elseif err then
    sendMessage(cid, err, "warning")
  end
  return true
end)
