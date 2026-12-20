# Aurelith Online

MMORPG 2D original no estilo dos servidores clássicos: mundo em tiles visto de cima,
movimento quadrado a quadrado, vocações, magias faladas no chat, monstros com respawn e
sistema de níveis. Todo o conteúdo (mapa, criaturas, vocações, magias e gráficos) é próprio.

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
  game.*         ciclo do jogo (100 ms), movimento, combate, IA, spawns, experiência
  network.*      HTTP (arquivos do cliente) e WebSocket (protocolo JSON do jogo)
  scripting.*    ponte com Lua: API do jogo e eventos
  database.*     SQLite: contas e personagens
  map.*          leitura do mapa em texto
  crypto.*       senhas com PBKDF2-SHA256 e sal
data/
  config.lua     porta, taxa de experiência, vocações
  monsters.lua   tipos de monstro e áreas de spawn
  world.txt      mapa 128x128 (gerado por tools/genmap.py)
  lib/core.lua   despachante de eventos (registerEvent)
  scripts/       eventos, magias e comandos (todo .lua aqui é carregado)
client/          index.html, style.css, game.js
tools/genmap.py  gerador do mapa
```

## Jogando

| Ação | Tecla |
|------|-------|
| Andar | Setas ou WASD |
| Atacar | Clique no monstro (clique de novo ou Esc cancela) |
| Falar / magias | Enter, digite e Enter |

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

Ao morrer, o jogador perde 10% da experiência e volta ao templo.
A experiência total para o nível N é `100 × (N−1)²`.

## Personalizando

- **Mapa:** edite `data/world.txt` à mão ou mude `tools/genmap.py` e rode
  `python3 tools/genmap.py`. A legenda dos pisos está no topo do gerador e em `server/src/map.h`.
  O mapa precisa de exatamente um piso de templo `S`.
- **Monstros e spawns:** `data/monsters.lua`.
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

Eventos: `login`, `logout`, `say`, `move`, `kill`, `death`, `levelup`.

API Lua: `sendMessage`, `broadcast`, `getName`, `isPlayer`, `getPosition`, `teleport`,
`getTemplePosition`, `getLevel`, `getVocation`, `getHealth`, `getMana`, `addHealth`, `addMana`,
`getTarget`, `doDamage`, `sendEffect`, `getDistance`, `getCreaturesInRange`, `getOnlinePlayers`,
`getTime`, além de `checkCooldown` (em `lib/core.lua`).

## Protocolo

O cliente conecta em `ws://host:7171/ws` e troca mensagens JSON com o campo `t`:

- Cliente → servidor: `register`, `login`, `create_char`, `enter`, `move` (`dir`: n/e/s/w),
  `say`, `target` (`id`, 0 cancela), `logout`, `logout_account`.
- Servidor → cliente: `error`, `chars`, `map`, `enter`, `state` (a cada 100 ms: você,
  criaturas visíveis e efeitos), `msg`.

O servidor decide tudo: movimento, alcance, dano e recarga das magias são validados nele.

## Próximos passos

Itens e inventário, loot, NPCs com loja e diálogo, quests, casas, guilds, party, PvP opcional,
contas de administrador e mapas com vários andares.
