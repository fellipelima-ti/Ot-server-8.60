-- Configuração do servidor Aurelith Online.
-- Caminhos relativos à pasta de onde o servidor é executado (raiz do projeto).

serverName = "Aurelith Online"
port = 7171
clientDir = "client"
database = "aurelith.db"
mapFile = "data/world.txt"

experienceRate = 1.0        -- multiplicador de experiência
saveIntervalMinutes = 5     -- salvamento automático dos jogadores
currencyItem = "moeda_ouro" -- item usado como dinheiro nas lojas

-- Vocações (startItems: itens com que o personagem nasce; os equipáveis já vêm vestidos).
-- A ordem define o id gravado no banco: não reordene depois de criar personagens.
vocations = {
  {
    name = "Guardião", color = "#c0392b",
    baseHealth = 180, healthPerLevel = 18, baseMana = 20, manaPerLevel = 5,
    healthRegen = 4, manaRegen = 1,
    minDamage = 4, maxDamage = 9, attackRange = 1, attackDelay = 1000,
    startItems = { {"espada_curta", 1}, {"escudo_madeira", 1}, {"tunica_linho", 1}, {"pocao_vida", 3}, {"moeda_ouro", 20} },
  },
  {
    name = "Arcanista", color = "#2e86de",
    baseHealth = 110, healthPerLevel = 8, baseMana = 80, manaPerLevel = 20,
    healthRegen = 1, manaRegen = 5,
    minDamage = 1, maxDamage = 4, attackRange = 1, attackDelay = 1200,
    startItems = { {"cajado_aprendiz", 1}, {"tunica_linho", 1}, {"pocao_mana", 3}, {"moeda_ouro", 20} },
  },
  {
    name = "Patrulheiro", color = "#27ae60",
    baseHealth = 140, healthPerLevel = 12, baseMana = 40, manaPerLevel = 10,
    healthRegen = 2, manaRegen = 2,
    minDamage = 3, maxDamage = 7, attackRange = 1, attackDelay = 1100,
    startItems = { {"arco_curto", 1}, {"tunica_linho", 1}, {"pocao_vida", 3}, {"moeda_ouro", 20} },
  },
  {
    name = "Místico", color = "#8e44ad",
    baseHealth = 120, healthPerLevel = 10, baseMana = 70, manaPerLevel = 17,
    healthRegen = 2, manaRegen = 4,
    minDamage = 1, maxDamage = 5, attackRange = 1, attackDelay = 1200,
    startItems = { {"cajado_aprendiz", 1}, {"tunica_linho", 1}, {"pocao_mana", 2}, {"pocao_vida", 1}, {"moeda_ouro", 20} },
  },
}
