// Cliente web do Aurelith Online.
"use strict";

const TILE = 32;
const VIEW_W = 15;
const VIEW_H = 11;

const $ = (id) => document.getElementById(id);
const canvas = $("canvas");
const ctx = canvas.getContext("2d");

const state = {
  ws: null,
  screen: "login",
  map: null, // { w, h, tiles }
  myId: 0,
  moveDelay: 220,
  you: null,
  creatures: new Map(), // id -> creature com dados de interpolação
  effects: [],
  bubbles: new Map(), // id -> { text, until }
  keys: new Set(),
  lastMoveSent: 0,
  camera: { x: 0, y: 0 },
  ground: [],
};

// ---------------------------------------------------------------------------
// Conexão
// ---------------------------------------------------------------------------

function connect() {
  return new Promise((resolve, reject) => {
    if (state.ws && state.ws.readyState === WebSocket.OPEN) return resolve();
    const proto = location.protocol === "https:" ? "wss" : "ws";
    const ws = new WebSocket(`${proto}://${location.host}/ws`);
    state.ws = ws;
    ws.onopen = () => resolve();
    ws.onerror = () => reject(new Error("Não foi possível conectar ao servidor."));
    ws.onmessage = (ev) => handleMessage(JSON.parse(ev.data));
    ws.onclose = () => {
      state.ws = null;
      if (state.screen !== "login") {
        showScreen("login");
        $("login-error").textContent = "Conexão com o servidor perdida.";
      }
    };
  });
}

function send(msg) {
  if (state.ws && state.ws.readyState === WebSocket.OPEN) state.ws.send(JSON.stringify(msg));
}

function showScreen(name) {
  state.screen = name;
  for (const s of ["login", "chars", "game"]) $(`screen-${s}`).classList.toggle("hidden", s !== name);
}

function handleMessage(m) {
  switch (m.t) {
    case "error":
      (state.screen === "login" ? $("login-error") : $("chars-error")).textContent = m.msg;
      if (state.screen === "game") addChat(m.msg, "warning");
      break;
    case "chars":
      renderCharacters(m);
      showScreen("chars");
      break;
    case "logged_out":
      showScreen("login");
      break;
    case "map":
      state.map = { w: m.w, h: m.h, tiles: m.tiles };
      break;
    case "enter":
      state.myId = m.id;
      state.moveDelay = m.moveDelay;
      state.creatures.clear();
      state.effects = [];
      $("stat-name").textContent = m.name;
      $("stat-voc").textContent = m.vocation;
      $("chat-log").innerHTML = "";
      itemState.nearbySig = "";
      closeShopWindow();
      showScreen("game");
      canvas.focus();
      break;
    case "state":
      applyState(m);
      break;
    case "msg":
      onChatMessage(m);
      break;
    case "items":
      itemState.defs = m.list;
      iconCanvases.clear();
      iconUrls.clear();
      break;
    case "inventory":
      renderInventory(m);
      renderShop();
      break;
    case "shop":
      openShopWindow(m);
      break;
    case "shop_close":
      closeShopWindow();
      break;
  }
}

// ---------------------------------------------------------------------------
// Telas de conta e personagens
// ---------------------------------------------------------------------------

async function accountAction(type) {
  $("login-error").textContent = "";
  const account = $("login-account").value.trim();
  const password = $("login-password").value;
  if (!account || !password) {
    $("login-error").textContent = "Preencha conta e senha.";
    return;
  }
  try {
    await connect();
    send({ t: type, account, password });
  } catch (e) {
    $("login-error").textContent = e.message;
  }
}

function renderCharacters(m) {
  $("chars-error").textContent = "";
  $("chars-account").textContent = m.account ? `(${m.account})` : "";
  const list = $("char-list");
  list.innerHTML = "";
  if (!m.list.length) {
    const li = document.createElement("li");
    li.textContent = "Nenhum personagem ainda. Crie um abaixo!";
    li.style.cursor = "default";
    list.appendChild(li);
  }
  for (const c of m.list) {
    const li = document.createElement("li");
    const name = document.createElement("strong");
    name.textContent = c.name;
    const info = document.createElement("span");
    info.className = "muted";
    info.textContent = `${c.vocation} · nível ${c.level}`;
    li.append(name, info);
    li.onclick = () => send({ t: "enter", name: c.name });
    list.appendChild(li);
  }
  const opts = $("voc-options");
  opts.innerHTML = "";
  m.vocations.forEach((v, i) => {
    const label = document.createElement("label");
    label.style.setProperty("--c", v.color);
    const input = document.createElement("input");
    input.type = "radio";
    input.name = "voc";
    input.value = i;
    if (i === 0) input.checked = true;
    label.append(input, document.createTextNode(v.name));
    opts.appendChild(label);
  });
}

$("btn-login").onclick = () => accountAction("login");
$("btn-register").onclick = () => accountAction("register");
$("login-password").addEventListener("keydown", (e) => e.key === "Enter" && accountAction("login"));
$("btn-create").onclick = () => {
  const voc = document.querySelector('input[name="voc"]:checked');
  send({ t: "create_char", name: $("new-name").value.trim(), vocation: voc ? Number(voc.value) : -1 });
  $("new-name").value = "";
};
$("btn-account-logout").onclick = () => send({ t: "logout_account" });
$("btn-logout").onclick = () => send({ t: "logout" });

// ---------------------------------------------------------------------------
// Estado do jogo
// ---------------------------------------------------------------------------

function applyState(m) {
  const now = performance.now();
  state.you = m.you;
  const seen = new Set();
  for (const c of m.creatures) {
    seen.add(c.id);
    const old = state.creatures.get(c.id);
    if (!old) {
      state.creatures.set(c.id, { ...c, rx: c.x, ry: c.y, fromX: c.x, fromY: c.y, moveStart: 0 });
      continue;
    }
    if (old.x !== c.x || old.y !== c.y) {
      const far = Math.abs(old.x - c.x) > 1 || Math.abs(old.y - c.y) > 1;
      old.fromX = far ? c.x : old.rx;
      old.fromY = far ? c.y : old.ry;
      old.moveStart = now;
    }
    Object.assign(old, c);
  }
  for (const id of [...state.creatures.keys()]) if (!seen.has(id)) state.creatures.delete(id);

  for (const e of m.effects) state.effects.push({ ...e, start: now });
  state.ground = m.ground;
  renderNearby(m.nearby);
  updateSidePanel();
}

function updateSidePanel() {
  const y = state.you;
  if (!y) return;
  const pct = (a, b) => `${b > 0 ? Math.max(0, Math.min(100, (a / b) * 100)) : 0}%`;
  $("bar-hp").style.width = pct(y.hp, y.maxHp);
  $("txt-hp").textContent = `Vida ${y.hp}/${y.maxHp}`;
  $("bar-mana").style.width = pct(y.mana, y.maxMana);
  $("txt-mana").textContent = `Mana ${y.mana}/${y.maxMana}`;
  $("bar-exp").style.width = pct(y.exp - y.expLevel, y.expNext - y.expLevel);
  $("txt-exp").textContent = `Exp ${y.exp}/${y.expNext}`;
  $("stat-level").textContent = y.level;
  $("stat-pos").textContent = `${y.x}, ${y.y}`;
  const t = y.target && state.creatures.get(y.target);
  $("stat-target").textContent = t ? `${t.name} (${t.hp}%)` : "nenhum";
}

function addChat(text, kind) {
  const log = $("chat-log");
  const line = document.createElement("div");
  line.className = kind;
  line.textContent = text;
  log.appendChild(line);
  while (log.childNodes.length > 200) log.removeChild(log.firstChild);
  log.scrollTop = log.scrollHeight;
}

function onChatMessage(m) {
  if (m.kind === "say" || m.kind === "npc") {
    addChat(`${m.from}: ${m.text}`, m.kind);
    state.bubbles.set(m.fromId, { text: m.text, until: performance.now() + 5000, npc: m.kind === "npc" });
  } else {
    addChat(m.text, m.kind);
  }
}

// ---------------------------------------------------------------------------
// Entrada
// ---------------------------------------------------------------------------

const KEY_DIRS = {
  ArrowUp: "n", w: "n", W: "n",
  ArrowDown: "s", s: "s", S: "s",
  ArrowLeft: "w", a: "w", A: "w",
  ArrowRight: "e", d: "e", D: "e",
};

document.addEventListener("keydown", (e) => {
  if (state.screen !== "game") return;
  const chat = $("chat-input");
  if (document.activeElement === chat) {
    if (e.key === "Enter") {
      const text = chat.value.trim();
      if (text) send({ t: "say", text });
      chat.value = "";
      chat.blur();
    } else if (e.key === "Escape") {
      chat.blur();
    }
    return;
  }
  if (e.key === "Enter") {
    chat.focus();
    e.preventDefault();
    return;
  }
  if (e.key === "Escape") {
    if (shopState.open) {
      send({ t: "close_shop" });
      closeShopWindow();
    } else {
      send({ t: "target", id: 0 });
    }
    return;
  }
  if (e.key === " ") {
    pickupAll();
    e.preventDefault();
    return;
  }
  if (KEY_DIRS[e.key]) {
    state.keys.add(KEY_DIRS[e.key]);
    e.preventDefault();
  }
});

document.addEventListener("keyup", (e) => {
  if (KEY_DIRS[e.key]) state.keys.delete(KEY_DIRS[e.key]);
});
window.addEventListener("blur", () => state.keys.clear());

canvas.addEventListener("mousedown", (e) => {
  if (!state.you) return;
  const rect = canvas.getBoundingClientRect();
  const px = ((e.clientX - rect.left) / rect.width) * canvas.width;
  const py = ((e.clientY - rect.top) / rect.height) * canvas.height;
  const tx = Math.floor(px / TILE + state.camera.x - (VIEW_W - 1) / 2);
  const ty = Math.floor(py / TILE + state.camera.y - (VIEW_H - 1) / 2);
  for (const c of state.creatures.values()) {
    if (c.npc && Math.round(c.rx) === tx && Math.round(c.ry) === ty) {
      send({ t: "talk", id: c.id });
      return;
    }
    if (!c.player && !c.npc && Math.round(c.rx) === tx && Math.round(c.ry) === ty) {
      send({ t: "target", id: c.id === state.you.target ? 0 : c.id });
      return;
    }
  }
  for (const g of state.ground) {
    if (g.x === tx && g.y === ty) {
      send({ t: "pickup", x: tx, y: ty, index: -1 });
      return;
    }
  }
});

function handleMovement(now) {
  if (!state.keys.size || now - state.lastMoveSent < state.moveDelay) return;
  const dir = [...state.keys].pop();
  send({ t: "move", dir });
  state.lastMoveSent = now;
}

// ---------------------------------------------------------------------------
// Renderização (gráficos procedurais, sem assets externos)
// ---------------------------------------------------------------------------

function hash(x, y) {
  let h = (x * 374761393 + y * 668265263) | 0;
  h = (h ^ (h >>> 13)) * 1274126177;
  return ((h ^ (h >>> 16)) >>> 0) / 4294967295;
}

const tileCache = new Map();

function makeTile(key, draw) {
  if (tileCache.has(key)) return tileCache.get(key);
  const c = document.createElement("canvas");
  c.width = c.height = TILE;
  draw(c.getContext("2d"));
  tileCache.set(key, c);
  return c;
}

function speckle(g, base, colors, n, seed) {
  g.fillStyle = base;
  g.fillRect(0, 0, TILE, TILE);
  for (let i = 0; i < n; i++) {
    const r = hash(seed * 31 + i, i * 17 + seed);
    const r2 = hash(i * 7 + seed, seed * 13 + i);
    g.fillStyle = colors[i % colors.length];
    g.fillRect(Math.floor(r * TILE), Math.floor(r2 * TILE), 2, 2);
  }
}

function drawGrass(g, v) { speckle(g, "#4a7c3a", ["#5a9046", "#3f6d31", "#679e4f"], 26, v); }

const TILE_DRAW = {
  ".": (g, v) => drawGrass(g, v),
  ",": (g, v) => speckle(g, "#c2a86e", ["#d4bc84", "#a8905a"], 20, v + 50),
  "_": (g) => {
    g.fillStyle = "#8a6440";
    g.fillRect(0, 0, TILE, TILE);
    g.fillStyle = "#73522f";
    for (let y = 0; y < TILE; y += 8) g.fillRect(0, y, TILE, 1);
    g.fillRect(10, 0, 1, 8); g.fillRect(24, 8, 1, 8); g.fillRect(6, 16, 1, 8); g.fillRect(20, 24, 1, 8);
  },
  "+": (g, v) => {
    g.fillStyle = "#8f877a";
    g.fillRect(0, 0, TILE, TILE);
    g.fillStyle = "#a39b8c";
    for (let y = 0; y < 4; y++) for (let x = 0; x < 4; x++) {
      const o = (y % 2) * 4;
      g.fillRect(x * 8 + o + 1, y * 8 + 1, 6, 6);
    }
    g.fillStyle = "#7c7568";
    g.fillRect(Math.floor(hash(v, 3) * 28), Math.floor(hash(3, v) * 28), 3, 3);
  },
  "D": (g) => {
    TILE_DRAW["_"](g);
    g.fillStyle = "#4a3320";
    g.fillRect(2, 2, TILE - 4, TILE - 4);
    g.fillStyle = "#6b4a2b";
    g.fillRect(5, 5, TILE - 10, TILE - 10);
    g.fillStyle = "#e0b862";
    g.fillRect(TILE - 11, TILE / 2, 3, 3);
  },
  "S": (g) => {
    g.fillStyle = "#d8d0b8";
    g.fillRect(0, 0, TILE, TILE);
    g.strokeStyle = "#e0b862";
    g.lineWidth = 2;
    g.beginPath();
    g.arc(TILE / 2, TILE / 2, 9, 0, Math.PI * 2);
    g.moveTo(TILE / 2, 6); g.lineTo(TILE / 2, TILE - 6);
    g.moveTo(6, TILE / 2); g.lineTo(TILE - 6, TILE / 2);
    g.stroke();
  },
  "=": (g) => {
    g.fillStyle = "#2f5d8a";
    g.fillRect(0, 0, TILE, TILE);
    g.fillStyle = "#9b7448";
    g.fillRect(0, 3, TILE, TILE - 6);
    g.fillStyle = "#7d5a35";
    for (let x = 0; x < TILE; x += 6) g.fillRect(x, 3, 1, TILE - 6);
  },
  "#": (g) => {
    g.fillStyle = "#5e5e62";
    g.fillRect(0, 0, TILE, TILE);
    g.fillStyle = "#77777c";
    for (let y = 0; y < 4; y++) for (let x = -1; x < 3; x++) {
      const o = (y % 2) * 8;
      g.fillRect(x * 16 + o + 1, y * 8 + 1, 14, 6);
    }
  },
  "T": (g, v) => {
    drawGrass(g, v);
    g.fillStyle = "#5b3b1f";
    g.fillRect(13, 18, 6, 12);
    g.fillStyle = "#24502a";
    g.beginPath(); g.arc(16, 13, 12, 0, Math.PI * 2); g.fill();
    g.fillStyle = "#2f6a35";
    g.beginPath(); g.arc(12, 10, 6, 0, Math.PI * 2); g.fill();
    g.beginPath(); g.arc(20, 14, 5, 0, Math.PI * 2); g.fill();
  },
  "R": (g, v) => {
    drawGrass(g, v);
    g.fillStyle = "#6f6b66";
    g.beginPath(); g.ellipse(16, 19, 12, 9, 0, 0, Math.PI * 2); g.fill();
    g.fillStyle = "#8c8882";
    g.beginPath(); g.ellipse(13, 16, 6, 4, 0, 0, Math.PI * 2); g.fill();
  },
  "^": (g, v) => {
    speckle(g, "#5a5048", ["#4a423b", "#6b6158"], 16, v + 90);
    g.fillStyle = "#6f655b";
    g.beginPath(); g.moveTo(2, 30); g.lineTo(16, 3); g.lineTo(30, 30); g.closePath(); g.fill();
    g.fillStyle = "#e8e4dc";
    g.beginPath(); g.moveTo(11, 13); g.lineTo(16, 3); g.lineTo(21, 13); g.closePath(); g.fill();
  },
};

function waterTile(frame) {
  return makeTile(`~${frame}`, (g) => {
    g.fillStyle = "#2f5d8a";
    g.fillRect(0, 0, TILE, TILE);
    g.fillStyle = "#4677a8";
    for (let i = 0; i < 4; i++) {
      const x = (i * 9 + frame * 2) % TILE;
      g.fillRect(x, 6 + i * 7, 7, 1);
    }
  });
}

function tileImage(ch, x, y, time) {
  if (ch === "~") return waterTile(Math.floor(time / 400 + hash(x, y) * 4) % 4);
  const variant = Math.floor(hash(x, y) * 4);
  const draw = TILE_DRAW[ch] || TILE_DRAW["."];
  return makeTile(`${ch}${variant}`, (g) => draw(g, variant));
}

function tileAt(x, y) {
  const m = state.map;
  if (!m || x < 0 || y < 0 || x >= m.w || y >= m.h) return "~";
  return m.tiles[y * m.w + x];
}

function drawCreature(c, sx, sy, isTarget, time) {
  const cx = sx + TILE / 2;
  const cy = sy + TILE / 2;
  ctx.fillStyle = "rgba(0,0,0,0.3)";
  ctx.beginPath(); ctx.ellipse(cx, sy + TILE - 4, 10, 4, 0, 0, Math.PI * 2); ctx.fill();

  const bob = c.moveStart && time - c.moveStart < c.speed ? Math.sin(((time - c.moveStart) / c.speed) * Math.PI) * 2 : 0;
  const y = cy - bob;
  ctx.fillStyle = c.color;
  switch (c.shape) {
    case "human": {
      ctx.fillRect(cx - 6, y - 4, 12, 13);
      ctx.fillStyle = "#f1c9a0";
      ctx.beginPath(); ctx.arc(cx, y - 9, 6, 0, Math.PI * 2); ctx.fill();
      ctx.fillStyle = "#222";
      const eye = { n: [0, -3], s: [0, 1], w: [-3, -1], e: [3, -1] }[c.dir] || [0, 1];
      if (c.dir !== "n") {
        ctx.fillRect(cx + eye[0] - 3, y - 10 + eye[1], 2, 2);
        ctx.fillRect(cx + eye[0] + 1, y - 10 + eye[1], 2, 2);
      }
      break;
    }
    case "rabbit":
      ctx.beginPath(); ctx.ellipse(cx, y + 3, 8, 6, 0, 0, Math.PI * 2); ctx.fill();
      ctx.fillRect(cx - 4, y - 9, 3, 9); ctx.fillRect(cx + 1, y - 9, 3, 9);
      break;
    case "beast":
      ctx.beginPath(); ctx.ellipse(cx, y + 2, 12, 7, 0, 0, Math.PI * 2); ctx.fill();
      ctx.beginPath(); ctx.arc(cx + (c.dir === "w" ? -10 : 10), y - 3, 6, 0, Math.PI * 2); ctx.fill();
      ctx.fillStyle = "#ff4d4d";
      ctx.fillRect(cx + (c.dir === "w" ? -12 : 10), y - 5, 2, 2);
      break;
    case "spider":
      ctx.strokeStyle = c.color; ctx.lineWidth = 2;
      for (let i = 0; i < 4; i++) {
        ctx.beginPath();
        ctx.moveTo(cx - 13, y - 6 + i * 4); ctx.lineTo(cx + 13, y + 6 - i * 4);
        ctx.stroke();
      }
      ctx.beginPath(); ctx.arc(cx, y, 8, 0, Math.PI * 2); ctx.fill();
      ctx.fillStyle = "#ff3b3b";
      ctx.fillRect(cx - 3, y - 3, 2, 2); ctx.fillRect(cx + 1, y - 3, 2, 2);
      break;
    case "humanoid":
      ctx.fillRect(cx - 6, y - 3, 12, 12);
      ctx.beginPath(); ctx.arc(cx, y - 8, 7, 0, Math.PI * 2); ctx.fill();
      ctx.fillStyle = "#ffdd57";
      ctx.fillRect(cx - 3, y - 10, 2, 2); ctx.fillRect(cx + 2, y - 10, 2, 2);
      ctx.fillStyle = "#6b4a2b";
      ctx.fillRect(cx + 7, y - 8, 3, 16);
      break;
    case "skeleton":
      ctx.fillRect(cx - 1, y - 3, 2, 12);
      for (let i = 0; i < 3; i++) ctx.fillRect(cx - 5, y - 1 + i * 3, 10, 1);
      ctx.beginPath(); ctx.arc(cx, y - 8, 6, 0, Math.PI * 2); ctx.fill();
      ctx.fillStyle = "#222";
      ctx.fillRect(cx - 3, y - 9, 2, 2); ctx.fillRect(cx + 1, y - 9, 2, 2);
      break;
    case "golem":
      ctx.fillRect(cx - 12, y - 8, 24, 20);
      ctx.fillStyle = "#5f5a52";
      ctx.fillRect(cx - 12, y + 2, 24, 3);
      ctx.fillStyle = "#ffb347";
      ctx.fillRect(cx - 6, y - 4, 4, 3); ctx.fillRect(cx + 2, y - 4, 4, 3);
      break;
    default:
      ctx.beginPath(); ctx.ellipse(cx, y + 2, 10, 8, 0, 0, Math.PI * 2); ctx.fill();
      ctx.fillStyle = "#111";
      ctx.fillRect(cx - 4, y - 1, 2, 2); ctx.fillRect(cx + 2, y - 1, 2, 2);
  }

  if (isTarget) {
    ctx.strokeStyle = "#ff3b3b";
    ctx.lineWidth = 2;
    ctx.strokeRect(sx + 1, sy + 1, TILE - 2, TILE - 2);
  }

  // Nome e barra de vida
  ctx.font = "bold 10px sans-serif";
  ctx.textAlign = "center";
  const label = c.name;
  const ny = sy - 10;
  ctx.fillStyle = "#000";
  ctx.fillText(label, cx + 1, ny + 1);
  ctx.fillStyle = c.id === state.myId ? "#7ee081" : c.player ? "#f0f0f0" : c.npc ? "#8fd3ff" : "#ffb3b3";
  ctx.fillText(label, cx, ny);
  if (c.npc) return;  // NPCs não têm barra de vida
  ctx.fillStyle = "#000";
  ctx.fillRect(cx - 13, sy - 7, 26, 4);
  ctx.fillStyle = c.hp > 60 ? "#3ccf4e" : c.hp > 25 ? "#e8c23a" : "#e04646";
  ctx.fillRect(cx - 12, sy - 6, Math.round((24 * c.hp) / 100), 2);
}

const EFFECT_COLORS = {
  hit: "#ff5c5c", magic: "#6bb7ff", arrow: "#ffd36b", heal: "#7ee081", levelup: "#ffd700",
  cast: "#c9a7ff", death: "#aaaaaa", teleport: "#9fe8ff", poff: "#bbbbbb", spark: "#6bb7ff",
  block: "#d0d0d0", mana: "#6b9bff",
};

function drawEffect(e, sx, sy, age) {
  const cx = sx + TILE / 2;
  const cy = sy + TILE / 2;
  const color = EFFECT_COLORS[e.kind] || "#ffffff";
  const t = age / 900;
  ctx.globalAlpha = Math.max(0, 1 - t);
  if (e.kind === "teleport" || e.kind === "poff" || e.kind === "death" || e.kind === "spark") {
    ctx.strokeStyle = color;
    ctx.lineWidth = 2;
    ctx.beginPath();
    ctx.arc(cx, cy, 4 + t * 14, 0, Math.PI * 2);
    ctx.stroke();
  } else if (e.kind === "block") {
    ctx.strokeStyle = color;
    ctx.lineWidth = 2;
    ctx.beginPath();
    ctx.moveTo(cx - 7, cy - 8); ctx.lineTo(cx + 7, cy - 8); ctx.lineTo(cx + 6, cy + 2); ctx.lineTo(cx, cy + 8);
    ctx.lineTo(cx - 6, cy + 2); ctx.closePath();
    ctx.stroke();
  } else if (e.kind === "magic") {
    ctx.fillStyle = color;
    for (let i = 0; i < 6; i++) {
      const a = i * (Math.PI / 3) + t * 4;
      ctx.fillRect(cx + Math.cos(a) * t * 14 - 2, cy + Math.sin(a) * t * 14 - 2, 4, 4);
    }
  }
  if (e.text) {
    ctx.font = "bold 12px sans-serif";
    ctx.textAlign = "center";
    const y = cy - 8 - t * 22;
    ctx.fillStyle = "#000";
    ctx.fillText(e.text, cx + 1, y + 1);
    ctx.fillStyle = color;
    ctx.fillText(e.text, cx, y);
  }
  ctx.globalAlpha = 1;
}

function render(time) {
  requestAnimationFrame(render);
  if (state.screen !== "game" || !state.map || !state.you) return;
  handleMovement(time);

  // Interpolação de movimento
  for (const c of state.creatures.values()) {
    const p = c.moveStart ? Math.min(1, (time - c.moveStart) / (c.speed || 200)) : 1;
    c.rx = c.fromX + (c.x - c.fromX) * p;
    c.ry = c.fromY + (c.y - c.fromY) * p;
  }
  const me = state.creatures.get(state.myId);
  state.camera.x = me ? me.rx : state.you.x;
  state.camera.y = me ? me.ry : state.you.y;

  const ox = state.camera.x - (VIEW_W - 1) / 2;
  const oy = state.camera.y - (VIEW_H - 1) / 2;
  const toScreen = (x, y) => [Math.round((x - ox) * TILE), Math.round((y - oy) * TILE)];

  ctx.fillStyle = "#000";
  ctx.fillRect(0, 0, canvas.width, canvas.height);
  for (let y = Math.floor(oy) - 1; y <= Math.ceil(oy) + VIEW_H; y++) {
    for (let x = Math.floor(ox) - 1; x <= Math.ceil(ox) + VIEW_W; x++) {
      const [sx, sy] = toScreen(x, y);
      ctx.drawImage(tileImage(tileAt(x, y), x, y, time), sx, sy);
    }
  }

  drawGroundItems(toScreen);

  const sorted = [...state.creatures.values()].sort((a, b) => a.ry - b.ry);
  for (const c of sorted) {
    const [sx, sy] = toScreen(c.rx, c.ry);
    drawCreature(c, sx, sy, c.id === state.you.target, time);
  }

  // Balões de fala
  ctx.font = "bold 11px sans-serif";
  ctx.textAlign = "center";
  for (const [id, b] of state.bubbles) {
    const c = state.creatures.get(id);
    if (!c || time > b.until) {
      if (time > b.until) state.bubbles.delete(id);
      continue;
    }
    const [sx, sy] = toScreen(c.rx, c.ry);
    // Quebra falas longas em linhas de até 34 caracteres (no máximo 3 linhas).
    const words = b.text.split(" ");
    const lines = [];
    let line = "";
    for (const w of words) {
      if ((line + " " + w).trim().length > 34 && line) { lines.push(line); line = w; }
      else line = (line + " " + w).trim();
    }
    if (line) lines.push(line);
    if (lines.length > 3) { lines.length = 3; lines[2] += "…"; }
    lines.forEach((l, i) => {
      const ly = sy - 22 - (lines.length - 1 - i) * 12;
      ctx.fillStyle = "#000";
      ctx.fillText(l, sx + TILE / 2 + 1, ly + 1);
      ctx.fillStyle = b.npc ? "#8fd3ff" : "#f5d76e";
      ctx.fillText(l, sx + TILE / 2, ly);
    });
  }

  state.effects = state.effects.filter((e) => time - e.start < 900);
  for (const e of state.effects) {
    const [sx, sy] = toScreen(e.x, e.y);
    drawEffect(e, sx, sy, time - e.start);
  }
}

requestAnimationFrame(render);
