-- Eventos gerais do mundo.

registerEvent("login", function(cid)
  sendMessage(cid, "Bem-vindo a " .. serverName .. ", " .. getName(cid) .. "!", "event")
  sendMessage(cid, "Digite !ajuda para ver os comandos e magias.", "info")
end)

registerEvent("levelup", function(cid, level)
  if level % 10 == 0 then
    broadcast(getName(cid) .. " alcançou o nível " .. level .. "!")
  end
end)

registerEvent("kill", function(cid, monster)
  if monster == "Golem de Pedra" then
    broadcast(getName(cid) .. " derrotou o Golem de Pedra nas montanhas do nordeste!")
  end
end)
