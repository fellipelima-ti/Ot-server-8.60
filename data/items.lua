-- Catálogo de itens de Aurelith.
-- id: chave gravada no banco (não renomeie depois de usar).
-- slot: head, body, legs, feet, weapon, shield (vazio = não equipável).
-- icon: desenho no cliente (sword, axe, dagger, club, bow, staff, wand, shield, helmet, hood,
--       armor, robe, legs, boots, potion, coin, fur, tusk, silk, bone, ear, core, meat, gem).
-- vocations: lista de vocações que podem equipar (omitido = todas).
-- maxStack: limite de uma pilha na mochila (padrão 100).

items = {
  -- Moeda
  { id = "moeda_ouro", name = "Moeda de ouro", icon = "coin", color = "#f1c232", stackable = true,
    maxStack = 10000, value = 1 },

  -- Armas corpo a corpo
  { id = "adaga", name = "Adaga", icon = "dagger", color = "#c8ccd2", slot = "weapon", attack = 3, value = 15 },
  { id = "espada_curta", name = "Espada curta", icon = "sword", color = "#c8ccd2", slot = "weapon", attack = 6,
    vocations = { "Guardião" }, value = 40 },
  { id = "machado_lenhador", name = "Machado de lenhador", icon = "axe", color = "#b0b4ba", slot = "weapon",
    attack = 10, level = 6, vocations = { "Guardião" }, value = 120 },
  { id = "maca_ferro", name = "Maça de ferro", icon = "club", color = "#8f949b", slot = "weapon",
    attack = 14, level = 12, vocations = { "Guardião" }, value = 300 },
  { id = "espada_aco", name = "Espada de aço", icon = "sword", color = "#e6ebf2", slot = "weapon",
    attack = 20, level = 20, vocations = { "Guardião" }, value = 900 },

  -- Arcos (duas mãos, ataque à distância)
  { id = "arco_curto", name = "Arco curto", icon = "bow", color = "#a0703c", slot = "weapon", twoHanded = true,
    attack = 5, range = 4, vocations = { "Patrulheiro" }, value = 40 },
  { id = "arco_composto", name = "Arco composto", icon = "bow", color = "#6b4a2b", slot = "weapon",
    twoHanded = true, attack = 11, range = 5, level = 10, vocations = { "Patrulheiro" }, value = 350 },
  { id = "arco_sombrio", name = "Arco sombrio", icon = "bow", color = "#3d3550", slot = "weapon",
    twoHanded = true, attack = 18, range = 5, level = 20, vocations = { "Patrulheiro" }, value = 1000 },

  -- Cajados e varinhas (bônus mágico)
  { id = "cajado_aprendiz", name = "Cajado de aprendiz", icon = "staff", color = "#8a6440", slot = "weapon",
    attack = 2, magic = 3, vocations = { "Arcanista", "Místico" }, value = 40 },
  { id = "varinha_brasa", name = "Varinha de brasa", icon = "wand", color = "#e06030", slot = "weapon",
    attack = 3, magic = 8, level = 8, vocations = { "Arcanista" }, value = 300 },
  { id = "cetro_luar", name = "Cetro do luar", icon = "wand", color = "#a8c8ff", slot = "weapon",
    attack = 3, magic = 8, level = 8, vocations = { "Místico" }, value = 300 },
  { id = "cajado_runico", name = "Cajado rúnico", icon = "staff", color = "#5a7fd0", slot = "weapon",
    attack = 5, magic = 15, level = 18, vocations = { "Arcanista", "Místico" }, value = 1000 },

  -- Escudos
  { id = "escudo_madeira", name = "Escudo de madeira", icon = "shield", color = "#8a6440", slot = "shield",
    defense = 2, value = 25 },
  { id = "escudo_ferro", name = "Escudo de ferro", icon = "shield", color = "#9aa0a8", slot = "shield",
    defense = 5, level = 8, vocations = { "Guardião" }, value = 200 },
  { id = "escudo_runas", name = "Escudo de runas", icon = "shield", color = "#4f6fb0", slot = "shield",
    defense = 3, magic = 4, level = 10, vocations = { "Arcanista", "Místico" }, value = 400 },

  -- Cabeça
  { id = "capuz_tecido", name = "Capuz de tecido", icon = "hood", color = "#7a6a8f", slot = "head",
    defense = 1, value = 10 },
  { id = "gorro_couro", name = "Gorro de couro", icon = "helmet", color = "#8a6440", slot = "head",
    defense = 1, value = 15 },
  { id = "elmo_ferro", name = "Elmo de ferro", icon = "helmet", color = "#9aa0a8", slot = "head",
    defense = 3, level = 8, vocations = { "Guardião", "Patrulheiro" }, value = 180 },
  { id = "coroa_ossos", name = "Coroa de ossos", icon = "helmet", color = "#e0dacb", slot = "head",
    defense = 2, magic = 3, level = 15, value = 600 },

  -- Corpo
  { id = "tunica_linho", name = "Túnica de linho", icon = "robe", color = "#c9bfa5", slot = "body",
    defense = 1, value = 10 },
  { id = "armadura_couro", name = "Armadura de couro", icon = "armor", color = "#8a6440", slot = "body",
    defense = 3, value = 50 },
  { id = "cota_malha", name = "Cota de malha", icon = "armor", color = "#9aa0a8", slot = "body",
    defense = 6, level = 8, vocations = { "Guardião", "Patrulheiro" }, value = 250 },
  { id = "manto_arcano", name = "Manto arcano", icon = "robe", color = "#3a5fb0", slot = "body",
    defense = 2, magic = 4, level = 5, vocations = { "Arcanista", "Místico" }, value = 220 },
  { id = "couraca_pedra", name = "Couraça de pedra", icon = "armor", color = "#7f7a70", slot = "body",
    defense = 11, level = 20, vocations = { "Guardião" }, value = 1500 },

  -- Pernas e pés
  { id = "calca_couro", name = "Calça de couro", icon = "legs", color = "#8a6440", slot = "legs",
    defense = 1, value = 15 },
  { id = "perneiras_ferro", name = "Perneiras de ferro", icon = "legs", color = "#9aa0a8", slot = "legs",
    defense = 3, level = 10, vocations = { "Guardião", "Patrulheiro" }, value = 200 },
  { id = "botas_couro", name = "Botas de couro", icon = "boots", color = "#6b4a2b", slot = "feet",
    defense = 1, value = 15 },
  { id = "botas_viajante", name = "Botas de viajante", icon = "boots", color = "#3f6d31", slot = "feet",
    defense = 2, level = 10, value = 250 },

  -- Consumíveis
  { id = "pocao_vida", name = "Poção de vida", icon = "potion", color = "#d33c3c", stackable = true,
    heal = 60, value = 20 },
  { id = "pocao_mana", name = "Poção de mana", icon = "potion", color = "#3c6fd3", stackable = true,
    mana = 60, value = 20 },
  { id = "pocao_vida_forte", name = "Poção de vida forte", icon = "potion", color = "#8e1c1c", stackable = true,
    heal = 180, level = 15, value = 70 },
  { id = "pocao_mana_forte", name = "Poção de mana forte", icon = "potion", color = "#1c3c8e", stackable = true,
    mana = 160, level = 15, value = 70 },
  { id = "carne_assada", name = "Carne assada", icon = "meat", color = "#a0522d", stackable = true,
    heal = 15, value = 3 },

  -- Materiais (para vender a NPCs no futuro)
  { id = "rabo_rato", name = "Rabo de rato", icon = "tail", color = "#9c8a76", stackable = true, value = 2 },
  { id = "pele_lobo", name = "Pele de lobo", icon = "fur", color = "#8a8f98", stackable = true, value = 8 },
  { id = "presa_javali", name = "Presa de javali", icon = "tusk", color = "#efe6d2", stackable = true, value = 10 },
  { id = "seda_aranha", name = "Seda de aranha", icon = "silk", color = "#e8e8f0", stackable = true, value = 15 },
  { id = "amuleto_goblin", name = "Amuleto goblin", icon = "gem", color = "#5d8a3a", stackable = true, value = 25 },
  { id = "osso_antigo", name = "Osso antigo", icon = "bone", color = "#e0dacb", stackable = true, value = 20 },
  { id = "nucleo_pedra", name = "Núcleo de pedra", icon = "core", color = "#ffb347", stackable = true, value = 300 },
}
