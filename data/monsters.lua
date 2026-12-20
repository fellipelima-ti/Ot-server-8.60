-- Criaturas originais de Aurelith.
-- shape: dica visual para o cliente (blob, beast, humanoid, skeleton, spider, golem, rabbit).
monsters = {
  { name = "Coelho", color = "#e8e0d0", shape = "rabbit", health = 15, minDamage = 0, maxDamage = 0,
    experience = 2, moveDelay = 400, aggressive = false },
  { name = "Rato do Brejo", color = "#7a6a4f", shape = "blob", health = 25, minDamage = 1, maxDamage = 4,
    experience = 8, moveDelay = 450, attackDelay = 1500, sight = 4 },
  { name = "Lobo Cinzento", color = "#8a8f98", shape = "beast", health = 60, minDamage = 3, maxDamage = 9,
    experience = 22, moveDelay = 300, attackDelay = 1400, sight = 6 },
  { name = "Javali Selvagem", color = "#6b4226", shape = "beast", health = 90, minDamage = 4, maxDamage = 12,
    experience = 35, moveDelay = 380, attackDelay = 1600, sight = 5 },
  { name = "Aranha Sombria", color = "#2c2c3a", shape = "spider", health = 110, minDamage = 6, maxDamage = 15,
    experience = 55, moveDelay = 330, attackDelay = 1300, sight = 6 },
  { name = "Goblin Saqueador", color = "#5d8a3a", shape = "humanoid", health = 150, minDamage = 8, maxDamage = 20,
    experience = 80, moveDelay = 340, attackDelay = 1400, sight = 7 },
  { name = "Esqueleto Antigo", color = "#d9d4c7", shape = "skeleton", health = 220, minDamage = 12, maxDamage = 28,
    experience = 140, moveDelay = 420, attackDelay = 1500, sight = 7 },
  { name = "Golem de Pedra", color = "#7f7a70", shape = "golem", health = 1500, minDamage = 30, maxDamage = 70,
    experience = 1500, moveDelay = 600, attackDelay = 2000, sight = 6 },
}

-- Áreas de nascimento: o servidor escolhe pisos livres dentro do raio.
-- respawn em segundos.
spawns = {
  { monster = "Coelho", x = 40, y = 76, radius = 7, count = 4, respawn = 20 },
  { monster = "Coelho", x = 88, y = 44, radius = 7, count = 4, respawn = 20 },
  { monster = "Coelho", x = 64, y = 88, radius = 6, count = 3, respawn = 20 },
  { monster = "Rato do Brejo", x = 34, y = 92, radius = 6, count = 6, respawn = 30 },
  { monster = "Rato do Brejo", x = 30, y = 33, radius = 5, count = 4, respawn = 30 },
  { monster = "Lobo Cinzento", x = 22, y = 55, radius = 9, count = 7, respawn = 45 },
  { monster = "Javali Selvagem", x = 60, y = 104, radius = 9, count = 6, respawn = 45 },
  { monster = "Aranha Sombria", x = 45, y = 20, radius = 8, count = 6, respawn = 60 },
  { monster = "Goblin Saqueador", x = 102, y = 76, radius = 7, count = 7, respawn = 60 },
  { monster = "Esqueleto Antigo", x = 100, y = 24, radius = 8, count = 7, respawn = 90 },
  { monster = "Golem de Pedra", x = 104, y = 18, radius = 3, count = 1, respawn = 600 },
}
