# Aurelith Online

MMORPG 2D original no estilo dos servidores clássicos: mundo em tiles visto de cima,
movimento quadrado a quadrado, vocações, magias faladas no chat, monstros com respawn,
itens, equipamento, loot, NPCs com conversa e lojas, e sistema de níveis. Todo o conteúdo (mapa, criaturas, vocações, magias e gráficos) é próprio.

- **Servidor:** C++20 com Boost.Asio/Beast (HTTP + WebSocket na mesma porta), Lua 5.4 para
  scripts e SQLite para contas e personagens.
- **Cliente:** HTML5 + Canvas no navegador, servido pelo próprio servidor. Os gráficos são
  desenhados por código, sem sprites externos.

## Como rodar

Dependências (Ubuntu/Debian):

```bash
sudo apt-get install -y build-essential cmake pkg-config liblua5.4-dev libboost-dev libssl-dev libsqlite3-dev
```

Compilar:

```bash
cmake -S server -B build && cmake --build build -j
```

Rodar a partir da raiz do projeto:

```bash
./build/aurelith
```

Abra <http://localhost:7171>, crie uma conta e um personagem e entre no jogo.
Ctrl+C encerra o servidor e salva todos os jogadores.

## Estrutura

```
server/src/      código do servidor
  game.*         ciclo do jogo (100 ms), movimento, combate, IA, spawns, experiência, loot
  item.*         tipos de item, mochila e equipamento
  network.*      HTTP (arquivos do cliente) e WebSocket (protocolo JSON do jogo)
  scripting.*    ponte com Lua: API do jogo e eventos
  database.*     SQLite: contas e personagens
  map.*          leitura do mapa em texto
  crypto.*       senhas com PBKDF2-SHA256 e sal
data/
  config.lua     porta, taxa de experiência, vocações
  items.lua      catálogo de itens (armas, armaduras, poções, materiais)
  npcs.lua       NPCs: posição, falas, palavras-chave e lojas
  monsters.lua   tipos de monstro, tabelas de loot e áreas de spawn
  world.txt      mapa 128x128 (gerado por tools/genmap.py)
  lib/core.lua   despachante de eventos (registerEvent)
  lib/npc.lua    sistema de conversa dos NPCs
  scripts/       eventos, magias e comandos (todo .lua aqui é carregado)
client/          index.html, style.css, game.js, items.js (ícones e painéis de itens), shop.js (lojas)
tools/genmap.py  gerador do mapa
```

## Jogando

| Ação | Tecla |
|------|-------|
| Andar | Setas ou WASD |
| Atacar | Clique no monstro (clique de novo ou Esc cancela) |
| Falar / magias | Enter, digite e Enter |
| Usar ou equipar item | Clique no item da mochila |
| Desequipar | Clique no item equipado |
| Largar item | Botão direito no item da mochila |
| Pegar loot | Clique na bolsa ao lado, no painel "No chão" ou Espaço |
| Falar com NPC | Clique no NPC (nome azul) ou diga `oi` perto dele |
| Fechar loja | Esc ou × |

Comandos: `!ajuda`, `!online`, `!pos`, `!templo`, `!magias`.

### Vocações

| Vocação | Estilo |
|---------|--------|
| Guardião | Muita vida, corpo a corpo forte; magia `golpe brutal` |
| Arcanista | Muita mana; `seta arcana` e `tempestade` (área, nível 8) |
| Patrulheiro | Ataque à distância (4 quadrados); `flecha dupla` |
| Místico | Suporte; `seta arcana` e `bencao` (cura forte) |

Todas as vocações têm `luz curativa`.

### Mundo

A cidade de Aurelith fica no centro, com o templo onde os jogadores nascem e renascem.
Ao redor: coelhos e ratos perto da cidade, lobos na floresta oeste, javalis na floresta sul,
aranhas na floresta norte, o acampamento goblin a leste e esqueletos nas montanhas do nordeste,
onde vive o Golem de Pedra.

### NPCs e lojas

A cidade tem 7 NPCs. Diga `oi` perto de um deles (ou clique nele), pergunte por palavras-chave,
diga `loja` para abrir a janela de compra e venda e `tchau` para encerrar. A conversa acaba
sozinha se você se afastar mais de 4 quadrados ou ficar 1 minuto em silêncio.

| NPC | Onde | O que faz |
|-----|------|-----------|
| Nerya | Templo | Sacerdotisa: `cura` recupera a vida até o nível 20 |
| Bram | Praça | Mercador: compra materiais de monstros, vende o básico |
| Aldo | Forja (oeste) | Ferreiro: armas e armaduras de Guardião e Patrulheiro |
| Ilsa | Casa a noroeste | Alquimista: poções, cajados, varinhas e mantos |
| Tobias | Casa a leste | Arqueiro: arcos; compra peles de lobo |
| Marta | Taverna (sudeste) | Carne assada e `rumores` |
| Orin | Portão sul | Guarda: dicas sobre cada região (`monstros`) |

As moedas de ouro empilham até 10.000. O servidor confere cada compra e venda: moedas,
espaço na mochila, se a loja está aberta e a distância até o NPC. A loja fecha se você se afastar.

### Itens e loot

São 41 itens: armas para cada vocação (espadas, machado e maça para o Guardião, arcos de
duas mãos para o Patrulheiro, cajados e varinhas com bônus mágico para Arcanista e Místico),
escudos, elmos, armaduras, calças, botas, poções de vida e mana, comida e materiais de monstro.

- O personagem nasce com o equipamento da vocação, poções e 20 moedas de ouro.
- Equipamento: cabeça, corpo, pernas, pés, arma e escudo. A mochila tem 20 espaços e os
  itens empilháveis juntam até 100.
- O ataque da arma soma ao dano, a defesa reduz o dano recebido dos monstros e o bônus de
  magia aumenta o dano e a cura das magias. Arcos dão o alcance do ataque.
- Itens podem exigir nível mínimo e vocação. Arma de duas mãos não combina com escudo.
- Ao morrer, o monstro deixa o loot no chão, reservado por 15 segundos para quem matou.
  Itens no chão somem depois de 2 minutos.
- Ao morrer, o jogador não perde itens (por enquanto).

Ao morrer, o jogador perde 10% da experiência e volta ao templo.
A experiência total para o nível N é `100 × (N−1)²`.

## Personalizando

- **Mapa:** edite `data/world.txt` à mão ou mude `tools/genmap.py` e rode
  `python3 tools/genmap.py`. A legenda dos pisos está no topo do gerador e em `server/src/map.h`.
  O mapa precisa de exatamente um piso de templo `S`.
- **Itens:** `data/items.lua` (não renomeie o `id` de um item que já está com jogadores).
- **Monstros, loot e spawns:** `data/monsters.lua`. Cada entrada de `loot` tem `item`,
  `chance` (em %) e `min`/`max`.
- **Itens iniciais:** `startItems` de cada vocação em `data/config.lua`.
- **NPCs:** `data/npcs.lua`. Cada NPC tem posição, `radius` (quanto anda), falas
  (`greeting`, `farewell`, `shopText`, `unknown`), `keywords` (palavra → resposta) e `shop`
  (`item`, `buy` = preço que o jogador paga, `sell` = preço que o NPC paga). Para falas
  especiais, use `onSay(npc, cid, mensagem)` e responda com `npcReply(npc, texto, cid)`.
  Nas falas, `|JOGADOR|` vira o nome de quem conversa.
- **Vocações:** `data/config.lua` (não mude a ordem depois de criar personagens).
- **Scripts:** crie um arquivo em `data/scripts/` e use `registerEvent`:

```lua
registerEvent("say", function(cid, text)
  if text == "!oi" then
    sendMessage(cid, "Olá, " .. getName(cid) .. "!")
    return true -- consome a mensagem
  end
end)
```

Eventos: `login`, `logout`, `say`, `move`, `kill`, `death`, `levelup`, `useitem`
(devolva `true` para substituir o uso padrão do item).

API Lua: `sendMessage`, `broadcast`, `getName`, `isPlayer`, `getPosition`, `teleport`,
`getTemplePosition`, `getLevel`, `getVocation`, `getHealth`, `getMana`, `addHealth`, `addMana`,
`getTarget`, `doDamage`, `sendEffect`, `getDistance`, `getCreaturesInRange`, `getOnlinePlayers`,
`getTime`, `addItem`, `removeItem`, `getItemCount`, `getItemName`, `getMagicBonus`,
`isNpc`, `npcSay`, `openShop`, `closeShop`,
além de `checkCooldown` (em `lib/core.lua`).

## Protocolo

O cliente conecta em `ws://host:7171/ws` e troca mensagens JSON com o campo `t`:

- Cliente → servidor: `register`, `login`, `create_char`, `enter`, `move` (`dir`: n/e/s/w),
  `say`, `target` (`id`, 0 cancela), `use` (`slot`), `unequip` (`slot`: head, body, legs, feet,
  weapon, shield), `drop` (`slot`), `pickup` (`x`, `y`, `index`; -1 pega tudo), `talk` (`id`
  do NPC), `buy` e `sell` (`npc`, `item`, `count`), `close_shop`, `logout`, `logout_account`.
- Servidor → cliente: `error`, `chars`, `map`, `items` (catálogo), `enter`, `inventory`,
  `state` (a cada 100 ms: você, criaturas visíveis, efeitos, itens no chão e o loot ao seu
  alcance), `msg` (`kind` "npc" para falas de NPC), `shop`, `shop_close`.

O servidor decide tudo: movimento, alcance, dano e recarga das magias são validados nele.

## Próximos passos

Cidades completas originais (depot, casas, mais regiões), quests, guilds, party, PvP opcional,
contas de administrador e mapas com vários andares.
