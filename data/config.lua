-- Configuração do servidor Aurelith Online.
-- Caminhos relativos à pasta de onde o servidor é executado (raiz do projeto).

serverName = "Aurelith Online"
port = 7171
clientDir = "client"
database = "aurelith.db"
mapFile = "data/world.txt"

experienceRate = 1.0        -- multiplicador de experiência
saveIntervalMinutes = 5     -- salvamento automático dos jogadores

-- Vocações (a ordem define o id gravado no banco: não reordene depois de criar personagens).
vocations = {
  {
    name = "Guardião", color = "#c0392b",
    baseHealth = 180, healthPerLevel = 18, baseMana = 20, manaPerLevel = 5,
    healthRegen = 4, manaRegen = 1,
    minDamage = 4, maxDamage = 9, attackRange = 1, attackDelay = 1000,
  },
  {
    name = "Arcanista", color = "#2e86de",
    baseHealth = 110, healthPerLevel = 8, baseMana = 80, manaPerLevel = 20,
    healthRegen = 1, manaRegen = 5,
    minDamage = 1, maxDamage = 4, attackRange = 1, attackDelay = 1200,
  },
  {
    name = "Patrulheiro", color = "#27ae60",
    baseHealth = 140, healthPerLevel = 12, baseMana = 40, manaPerLevel = 10,
    healthRegen = 2, manaRegen = 2,
    minDamage = 3, maxDamage = 7, attackRange = 4, attackDelay = 1100,
  },
  {
    name = "Místico", color = "#8e44ad",
    baseHealth = 120, healthPerLevel = 10, baseMana = 70, manaPerLevel = 17,
    healthRegen = 2, manaRegen = 4,
    minDamage = 1, maxDamage = 5, attackRange = 1, attackDelay = 1200,
  },
}
