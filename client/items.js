// Itens no cliente: ícones desenhados por código, mochila, equipamento e loot no chão.
"use strict";

const SLOT_ORDER = ["head", "body", "legs", "feet", "weapon", "shield"];
const SLOT_LABELS = { head: "Cabeça", body: "Corpo", legs: "Pernas", feet: "Pés", weapon: "Arma", shield: "Escudo" };

const itemState = { defs: {}, inventory: null, nearby: [], nearbySig: "" };
const iconCanvases = new Map();
const iconUrls = new Map();

function shade(hex, amount) {
  const n = parseInt(hex.slice(1), 16);
  const c = (v) => Math.max(0, Math.min(255, v + amount));
  return `rgb(${c(n >> 16)},${c((n >> 8) & 255)},${c(n & 255)})`;
}

function drawItemShape(g, icon, color) {
  const dark = shade(color, -60);
  const light = shade(color, 50);
  g.lineCap = "round";
  g.lineJoin = "round";
  const line = (w, c, pts) => {
    g.strokeStyle = c; g.lineWidth = w; g.beginPath();
    g.moveTo(pts[0], pts[1]);
    for (let i = 2; i < pts.length; i += 2) g.lineTo(pts[i], pts[i + 1]);
    g.stroke();
  };
  const circle = (x, y, r, c) => { g.fillStyle = c; g.beginPath(); g.arc(x, y, r, 0, Math.PI * 2); g.fill(); };
  const poly = (c, pts) => {
    g.fillStyle = c; g.beginPath(); g.moveTo(pts[0], pts[1]);
    for (let i = 2; i < pts.length; i += 2) g.lineTo(pts[i], pts[i + 1]);
    g.closePath(); g.fill();
  };
  switch (icon) {
    case "sword":
      line(4, color, [9, 23, 25, 7]); line(1, light, [10, 21, 24, 7]);
      line(3, "#7a5a2a", [6, 20, 12, 26]); line(3, "#5b3b1f", [5, 27, 8, 24]);
      break;
    case "dagger":
      line(4, color, [12, 20, 23, 9]); line(3, "#7a5a2a", [9, 18, 14, 23]); line(3, "#5b3b1f", [8, 24, 11, 21]);
      break;
    case "axe":
      line(3, "#8a6440", [8, 27, 22, 8]);
      poly(color, [18, 4, 28, 10, 24, 16, 17, 11]); poly(light, [19, 6, 26, 10, 24, 12]);
      break;
    case "club":
      line(3, "#6b4a2b", [8, 26, 18, 13]); circle(21, 10, 6, color); circle(19, 8, 2, light);
      break;
    case "bow":
      g.strokeStyle = color; g.lineWidth = 3; g.beginPath(); g.arc(9, 16, 12, -1.2, 1.2); g.stroke();
      line(1, "#e8e0d0", [13, 5, 13, 27]); line(2, "#c8ccd2", [6, 16, 26, 16]); poly("#c8ccd2", [27, 16, 23, 13, 23, 19]);
      break;
    case "staff":
      line(3, "#8a6440", [9, 28, 21, 8]); circle(22, 7, 5, color); circle(21, 6, 2, light);
      break;
    case "wand":
      line(3, "#3b2a1a", [8, 25, 20, 12]); circle(22, 10, 4, color);
      line(1, light, [22, 3, 22, 6]); line(1, light, [27, 10, 30, 10]); line(1, light, [26, 5, 28, 3]);
      break;
    case "shield":
      poly(dark, [6, 6, 26, 6, 25, 18, 16, 28, 7, 18]); poly(color, [8, 8, 24, 8, 23, 17, 16, 25, 9, 17]);
      line(2, light, [16, 9, 16, 23]);
      break;
    case "helmet":
      g.fillStyle = color; g.beginPath(); g.arc(16, 18, 10, Math.PI, 0); g.fill();
      g.fillRect(6, 18, 20, 4); g.fillStyle = dark; g.fillRect(14, 18, 4, 7); circle(13, 12, 2, light);
      break;
    case "hood":
      poly(color, [6, 26, 9, 10, 16, 5, 23, 10, 26, 26]); circle(16, 18, 6, "#1a1a1a");
      break;
    case "armor":
      poly(color, [8, 7, 13, 5, 19, 5, 24, 7, 27, 14, 23, 15, 23, 27, 9, 27, 9, 15, 5, 14]);
      line(1, dark, [16, 7, 16, 26]); line(1, light, [11, 12, 21, 12]);
      break;
    case "robe":
      poly(color, [10, 5, 22, 5, 25, 12, 28, 28, 4, 28, 7, 12]); line(2, light, [16, 6, 16, 27]);
      line(2, dark, [8, 14, 24, 14]);
      break;
    case "legs":
      poly(color, [9, 5, 23, 5, 24, 28, 18, 28, 16, 13, 14, 28, 8, 28]); line(1, dark, [9, 8, 23, 8]);
      break;
    case "boots":
      poly(color, [7, 6, 14, 6, 14, 20, 16, 22, 16, 26, 5, 26, 5, 20]);
      poly(dark, [18, 6, 25, 6, 25, 20, 28, 22, 28, 26, 17, 26]);
      break;
    case "potion":
      g.fillStyle = "#cfd8e0"; g.fillRect(13, 4, 6, 6);
      circle(16, 19, 9, "#cfd8e0"); circle(16, 19, 7, color); circle(13, 16, 2, "rgba(255,255,255,0.7)");
      g.fillStyle = "#6b4a2b"; g.fillRect(13, 2, 6, 3);
      break;
    case "coin":
      circle(13, 20, 7, dark); circle(13, 19, 6, color); circle(19, 14, 7, dark); circle(19, 13, 6, color);
      circle(17, 11, 2, light);
      break;
    case "meat":
      g.fillStyle = color; g.beginPath(); g.ellipse(14, 18, 9, 7, -0.5, 0, Math.PI * 2); g.fill();
      line(3, "#efe6d2", [20, 13, 27, 6]); circle(27, 5, 2.5, "#efe6d2");
      break;
    case "fur":
      poly(color, [5, 10, 12, 6, 20, 7, 27, 11, 25, 22, 18, 26, 9, 25, 4, 19]);
      line(1, dark, [9, 14, 14, 18]); line(1, dark, [17, 12, 22, 17]);
      break;
    case "tusk":
      g.strokeStyle = color; g.lineWidth = 5; g.beginPath(); g.arc(20, 22, 13, Math.PI, Math.PI * 1.6); g.stroke();
      break;
    case "silk":
      circle(16, 16, 9, color); line(1, "#b8b8c8", [9, 12, 23, 20]); line(1, "#b8b8c8", [9, 18, 23, 13]);
      line(1, "#b8b8c8", [24, 22, 28, 28]);
      break;
    case "bone":
      line(4, color, [9, 23, 23, 9]);
      for (const [x, y] of [[7, 21], [11, 25], [21, 7], [25, 11]]) circle(x, y, 3, color);
      break;
    case "tail":
      g.strokeStyle = color; g.lineWidth = 3; g.beginPath();
      g.moveTo(6, 24); g.bezierCurveTo(14, 4, 20, 30, 27, 8); g.stroke();
      break;
    case "core":
      circle(16, 16, 10, "#5f5a52"); circle(16, 16, 6, color); circle(14, 14, 2, "#fff3c0");
      break;
    case "gem":
      line(1, "#c8a050", [16, 3, 16, 10]);
      poly(color, [16, 10, 24, 16, 16, 28, 8, 16]); poly(light, [16, 12, 20, 16, 16, 18]);
      break;
    default:
      g.fillStyle = color; g.fillRect(8, 8, 16, 16);
  }
}

function itemIcon(id) {
  if (iconCanvases.has(id)) return iconCanvases.get(id);
  const def = itemState.defs[id] || { icon: "misc", color: "#888888" };
  const c = document.createElement("canvas");
  c.width = c.height = 32;
  drawItemShape(c.getContext("2d"), def.icon, def.color);
  iconCanvases.set(id, c);
  return c;
}

function itemIconUrl(id) {
  if (!iconUrls.has(id)) iconUrls.set(id, itemIcon(id).toDataURL());
  return iconUrls.get(id);
}

// --- Dicas (tooltip) -------------------------------------------------------

function itemTooltip(id, count, extra) {
  const d = itemState.defs[id];
  if (!d) return "";
  const esc = (s) => String(s).replace(/[&<>"]/g, (ch) => ({ "&": "&amp;", "<": "&lt;", ">": "&gt;", '"': "&quot;" })[ch]);
  const lines = [`<strong>${esc(d.name)}${count > 1 ? ` (${count})` : ""}</strong>`];
  const stats = [];
  if (d.attack) stats.push(`Ataque ${d.attack}`);
  if (d.range) stats.push(`Alcance ${d.range}`);
  if (d.defense) stats.push(`Defesa ${d.defense}`);
  if (d.magic) stats.push(`Magia +${d.magic}`);
  if (d.heal) stats.push(`Cura ${d.heal}`);
  if (d.mana) stats.push(`Mana +${d.mana}`);
  if (stats.length) lines.push(stats.join(" · "));
  if (d.slot) lines.push(`${SLOT_LABELS[d.slot]}${d.twoHanded ? " (duas mãos)" : ""}`);
  const you = state.you;
  if (d.level) lines.push(`<span class="${you && you.level < d.level ? "bad" : ""}">Nível ${d.level}</span>`);
  if (d.vocations.length) {
    const ok = d.vocations.includes($("stat-voc").textContent);
    lines.push(`<span class="${ok ? "" : "bad"}">${esc(d.vocations.join(", "))}</span>`);
  }
  if (d.description) lines.push(`<em>${esc(d.description)}</em>`);
  if (d.value) lines.push(`<span class="muted">Valor: ${d.value * (count || 1)} moedas</span>`);
  if (extra) lines.push(`<span class="muted">${esc(extra)}</span>`);
  return lines.join("<br>");
}

const tooltip = $("tooltip");
function attachTooltip(el, html) {
  el.addEventListener("mouseenter", () => { tooltip.innerHTML = html; tooltip.classList.remove("hidden"); });
  el.addEventListener("mousemove", (e) => {
    tooltip.style.left = `${Math.min(e.clientX + 14, window.innerWidth - 250)}px`;
    tooltip.style.top = `${e.clientY + 14}px`;
  });
  el.addEventListener("mouseleave", () => tooltip.classList.add("hidden"));
}
function hideTooltip() { tooltip.classList.add("hidden"); }

// --- Painéis ----------------------------------------------------------------

function makeCell(stack, opts = {}) {
  const cell = document.createElement("div");
  cell.className = "cell" + (opts.locked ? " locked" : "");
  if (stack) {
    const img = document.createElement("img");
    img.src = itemIconUrl(stack.id);
    img.alt = "";
    cell.appendChild(img);
    if (stack.count > 1) {
      const n = document.createElement("span");
      n.className = "count";
      n.textContent = stack.count;
      cell.appendChild(n);
    }
    attachTooltip(cell, itemTooltip(stack.id, stack.count, opts.hint));
  } else if (opts.label) {
    const l = document.createElement("span");
    l.className = "label";
    l.textContent = opts.label;
    cell.appendChild(l);
  }
  return cell;
}

function renderInventory(inv) {
  itemState.inventory = inv;
  hideTooltip();
  $("stat-atk").textContent = inv.attack;
  $("stat-def").textContent = inv.defense;
  $("stat-mag").textContent = inv.magic;

  const eq = $("equipment");
  eq.innerHTML = "";
  for (const slot of SLOT_ORDER) {
    const stack = inv.equipment[slot];
    const cell = makeCell(stack, { label: SLOT_LABELS[slot], hint: "Clique para desequipar" });
    if (stack) cell.onclick = () => send({ t: "unequip", slot });
    eq.appendChild(cell);
  }

  const bp = $("backpack");
  bp.innerHTML = "";
  inv.backpack.forEach((stack, i) => {
    const d = stack && itemState.defs[stack.id];
    const hint = d ? (d.slot ? "Clique para equipar" : d.heal || d.mana ? "Clique para usar" : "") : "";
    const cell = makeCell(stack, { hint });
    if (stack) {
      cell.onclick = () => send({ t: "use", slot: i });
      cell.oncontextmenu = (e) => { e.preventDefault(); send({ t: "drop", slot: i }); };
    }
    bp.appendChild(cell);
  });
}

function renderNearby(nearby) {
  const sig = JSON.stringify(nearby);
  if (sig === itemState.nearbySig) return;
  itemState.nearbySig = sig;
  itemState.nearby = nearby;
  hideTooltip();
  const panel = $("ground-panel");
  const box = $("ground");
  panel.classList.toggle("hidden", nearby.length === 0);
  box.innerHTML = "";
  for (const pile of nearby) {
    const row = document.createElement("div");
    row.className = "pile";
    pile.items.forEach((stack, index) => {
      const cell = makeCell(stack, { locked: pile.locked, hint: pile.locked ? "Reservado para quem matou" : "Clique para pegar" });
      if (!pile.locked) cell.onclick = () => send({ t: "pickup", x: pile.x, y: pile.y, index });
      row.appendChild(cell);
    });
    if (!pile.locked && pile.items.length > 1) {
      const btn = document.createElement("button");
      btn.textContent = "Pegar tudo";
      btn.onclick = () => send({ t: "pickup", x: pile.x, y: pile.y, index: -1 });
      row.appendChild(btn);
    }
    box.appendChild(row);
  }
}

function pickupAll() {
  for (const pile of itemState.nearby) if (!pile.locked) send({ t: "pickup", x: pile.x, y: pile.y, index: -1 });
}

function drawGroundItems(toScreen) {
  for (const g of state.ground || []) {
    const [sx, sy] = toScreen(g.x, g.y);
    if (g.n > 1) {
      ctx.fillStyle = "#6b4a2b";
      ctx.beginPath(); ctx.ellipse(sx + 20, sy + 22, 9, 7, 0, 0, Math.PI * 2); ctx.fill();
      ctx.fillStyle = "#8a6440";
      ctx.fillRect(sx + 17, sy + 13, 6, 4);
    }
    ctx.drawImage(itemIcon(g.id), sx + 4, sy + 4, 24, 24);
  }
}
