-- NPCs de Aurelith.
--
-- Campos lidos pelo servidor: name (único), x, y, color, shape, radius (quanto anda em volta
-- de casa; 0 = parado), shop.
--   shop: { item = "id", buy = preço que o jogador paga, sell = preço que o NPC paga }
--         (omita buy se o NPC não vende o item, omita sell se ele não compra).
-- Campos lidos pela conversa (data/lib/npc.lua): greeting, farewell, shopText, unknown,
--   keywords (palavra -> resposta) e onSay(npc, cid, mensagem) para falas especiais
--   (dentro de onSay, responda com npcReply(npc, texto, cid); devolva true se respondeu).
-- Em qualquer fala, |JOGADOR| é trocado pelo nome de quem está conversando.

npcs = {
  {
    name = "Aldo", x = 54, y = 71, radius = 2, color = "#7a4a2a",
    greeting = "Bem-vindo à forja, |JOGADOR|! Diga 'loja' para ver armas e armaduras.",
    farewell = "Que sua lâmina não perca o fio, |JOGADOR|.",
    shopText = "Aço bom, preço justo. Dê uma olhada.",
    keywords = {
      ["nome"] = "Sou Aldo, o ferreiro de Aurelith.",
      ["trabalho"] = "Forjo armas e armaduras para guardiões e patrulheiros. E compro o equipamento que você achar.",
      ["golem"] = "O Golem de Pedra? Dizem que a couraça dele é a melhor proteção que existe. Traga uma e eu pago bem.",
    },
    shop = {
      { item = "espada_curta", buy = 50, sell = 15 },
      { item = "machado_lenhador", buy = 150, sell = 45 },
      { item = "maca_ferro", buy = 380, sell = 110 },
      { item = "espada_aco", sell = 330 },
      { item = "adaga", sell = 6 },
      { item = "escudo_madeira", buy = 30, sell = 8 },
      { item = "escudo_ferro", buy = 250, sell = 70 },
      { item = "gorro_couro", buy = 20, sell = 5 },
      { item = "elmo_ferro", buy = 220, sell = 60 },
      { item = "coroa_ossos", sell = 200 },
      { item = "armadura_couro", buy = 60, sell = 15 },
      { item = "cota_malha", buy = 320, sell = 90 },
      { item = "couraca_pedra", sell = 500 },
      { item = "calca_couro", buy = 20, sell = 5 },
      { item = "perneiras_ferro", buy = 260, sell = 70 },
      { item = "botas_couro", buy = 20, sell = 5 },
      { item = "botas_viajante", sell = 80 },
    },
  },
  {
    name = "Tobias", x = 77, y = 55, radius = 0, color = "#3f6d31",
    greeting = "Ei, |JOGADOR|. Procurando um bom arco? Diga 'loja'.",
    farewell = "Mire bem, |JOGADOR|.",
    keywords = {
      ["nome"] = "Tobias, arqueiro aposentado. Hoje só faço arcos.",
      ["trabalho"] = "Vendo arcos para patrulheiros e compro peles de lobo para as cordas.",
      ["lobos"] = "Os lobos cinzentos vivem na floresta a oeste da cidade. Cuidado: andam em bando.",
    },
    shop = {
      { item = "arco_curto", buy = 50, sell = 15 },
      { item = "arco_composto", buy = 420, sell = 120 },
      { item = "arco_sombrio", sell = 350 },
      { item = "pele_lobo", sell = 8 },
    },
  },
  {
    name = "Ilsa", x = 53, y = 56, radius = 2, color = "#6a3d9a",
    greeting = "Ah, |JOGADOR|. Poções, cajados, artefatos... diga 'loja'.",
    farewell = "Que a magia o acompanhe, |JOGADOR|.",
    shopText = "Cuidado com os frascos.",
    keywords = {
      ["nome"] = "Ilsa, alquimista e estudiosa das artes arcanas.",
      ["trabalho"] = "Preparo poções e vendo instrumentos para arcanistas e místicos. Compro seda de aranha e ossos antigos para os meus estudos.",
      ["magia"] = "O bônus de magia do seu equipamento fortalece todas as suas magias, inclusive as de cura.",
      ["aranhas"] = "As aranhas sombrias tecem na floresta ao norte. A seda delas é ótima para tônicos.",
    },
    shop = {
      { item = "pocao_vida", buy = 25 },
      { item = "pocao_mana", buy = 25 },
      { item = "pocao_vida_forte", buy = 85 },
      { item = "pocao_mana_forte", buy = 85 },
      { item = "cajado_aprendiz", buy = 50, sell = 15 },
      { item = "varinha_brasa", buy = 380, sell = 110 },
      { item = "cetro_luar", buy = 380, sell = 110 },
      { item = "cajado_runico", sell = 350 },
      { item = "capuz_tecido", buy = 15, sell = 3 },
      { item = "manto_arcano", buy = 280, sell = 70 },
      { item = "escudo_runas", buy = 480, sell = 130 },
      { item = "seda_aranha", sell = 12 },
      { item = "osso_antigo", sell = 15 },
      { item = "nucleo_pedra", sell = 250 },
    },
  },
  {
    name = "Bram", x = 58, y = 64, radius = 1, color = "#b8860b",
    greeting = "Olá, |JOGADOR|! Compro de tudo que os monstros deixam. Diga 'loja'.",
    farewell = "Volte com a mochila cheia, |JOGADOR|!",
    keywords = {
      ["nome"] = "Bram, mercador. Se tem valor, eu compro.",
      ["trabalho"] = "Compro materiais de monstros e vendo o básico para quem está começando.",
      ["dica"] = "Venda os materiais dos monstros para mim e junte moedas para comprar equipamento com o Aldo, a Ilsa ou o Tobias.",
    },
    shop = {
      { item = "carne_assada", buy = 5, sell = 1 },
      { item = "pocao_vida", buy = 25 },
      { item = "tunica_linho", buy = 12 },
      { item = "adaga", buy = 20 },
      { item = "botas_couro", buy = 22 },
      { item = "rabo_rato", sell = 2 },
      { item = "pele_lobo", sell = 7 },
      { item = "presa_javali", sell = 9 },
      { item = "seda_aranha", sell = 12 },
      { item = "amuleto_goblin", sell = 22 },
      { item = "osso_antigo", sell = 16 },
      { item = "nucleo_pedra", sell = 240 },
    },
  },
  {
    name = "Marta", x = 73, y = 71, radius = 2, color = "#a0522d",
    greeting = "Entre, |JOGADOR|, a carne acabou de sair do fogo! Diga 'loja' ou pergunte por 'rumores'.",
    farewell = "Volte sempre, |JOGADOR|.",
    keywords = {
      ["nome"] = "Marta, dona desta taverna.",
      ["trabalho"] = "Cozinho para os aventureiros. Carne assada recupera um pouco de vida.",
      ["rumores"] = "Dizem que os goblins do leste guardam armas boas. E que nas montanhas do nordeste há um golem que ninguém consegue derrubar.",
      ["golem"] = "O Golem de Pedra vive no alto das montanhas do nordeste. Vá preparado, e não vá sozinho.",
    },
    shop = {
      { item = "carne_assada", buy = 4 },
    },
  },
  {
    name = "Nerya", x = 64, y = 54, radius = 1, color = "#e8e0c8",
    greeting = "A luz do templo o recebe, |JOGADOR|. Se estiver ferido, peça 'cura'.",
    farewell = "Vá em paz, |JOGADOR|.",
    keywords = {
      ["nome"] = "Sou Nerya, sacerdotisa deste templo.",
      ["templo"] = "Todo aventureiro que cai em batalha desperta aqui, sob a proteção do templo.",
      ["morte"] = "Quem morre volta ao templo, mas perde parte da experiência. Seja prudente.",
    },
    onSay = function(npc, cid, msg)
      if msg ~= "cura" and msg ~= "curar" then return false end
      local hp, max = getHealth(cid)
      if getLevel(cid) > 20 then
        npcReply(npc, "Você já é forte o bastante, |JOGADOR|. Use suas poções e magias.", cid)
      elseif hp >= max then
        npcReply(npc, "Você não está ferido, |JOGADOR|.", cid)
      else
        addHealth(cid, max - hp)
        npcReply(npc, "Que a luz feche suas feridas.", cid)
      end
      return true
    end,
  },
  {
    name = "Orin", x = 62, y = 76, radius = 0, color = "#5e5e62",
    greeting = "Alto lá, |JOGADOR|. Precisa de informações sobre os arredores? Pergunte sobre 'monstros'.",
    farewell = "Fique atento lá fora, |JOGADOR|.",
    keywords = {
      ["nome"] = "Orin, guarda do portão sul.",
      ["monstros"] = "Pergunte por: coelhos, ratos, lobos, javalis, aranhas, goblins, esqueletos ou golem.",
      ["coelhos"] = "Inofensivos. Há muitos logo depois dos portões. Bons para começar.",
      ["ratos"] = "Ratos do brejo vivem no lago a sudoeste e no lago a noroeste.",
      ["lobos"] = "Floresta a oeste da cidade. Siga a estrada oeste.",
      ["javalis"] = "Floresta ao sul, descendo por este portão.",
      ["aranhas"] = "Floresta ao norte. Venenosas e fortes, venha a partir do nível 8.",
      ["goblins"] = "Acampamento a leste, depois da estrada leste. Bom ouro, mas batem forte.",
      ["esqueletos"] = "Nas montanhas do nordeste. Só vá depois do nível 15.",
      ["golem"] = "O Golem de Pedra fica no topo das montanhas do nordeste. É coisa para um grupo experiente.",
      ["cidade"] = "O templo fica ao norte. Ferreiro e alquimista a oeste, taverna a sudeste, o mercador na praça e o arqueiro a leste.",
    },
  },
}
