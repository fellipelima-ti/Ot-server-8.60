// Janela de loja dos NPCs.
"use strict";

const shopState = { open: null, tab: "buy" };

function shopCount(id) {
  const inv = itemState.inventory;
  if (!inv) return 0;
  return inv.backpack.filter((s) => s && s.id === id).reduce((n, s) => n + s.count, 0);
}

function openShopWindow(m) {
  shopState.open = m;
  if (!m.items.some((e) => e.buy > 0)) shopState.tab = "sell";
  else if (!m.items.some((e) => e.sell > 0)) shopState.tab = "buy";
  $("shop").classList.remove("hidden");
  renderShop();
}

function closeShopWindow() {
  shopState.open = null;
  $("shop").classList.add("hidden");
  hideTooltip();
}

function renderShop() {
  const shop = shopState.open;
  if (!shop) return;
  hideTooltip();
  $("shop-title").textContent = `Loja de ${shop.name}`;
  $("shop-gold").textContent = shopCount(shop.currency);
  const canBuy = shop.items.some((e) => e.buy > 0);
  const canSell = shop.items.some((e) => e.sell > 0);
  $("shop-tab-buy").classList.toggle("active", shopState.tab === "buy");
  $("shop-tab-sell").classList.toggle("active", shopState.tab === "sell");
  $("shop-tab-buy").disabled = !canBuy;
  $("shop-tab-sell").disabled = !canSell;

  const list = $("shop-list");
  list.innerHTML = "";
  const buying = shopState.tab === "buy";
  const entries = shop.items.filter((e) => (buying ? e.buy > 0 : e.sell > 0));
  if (!entries.length) list.textContent = "Nada aqui.";
  for (const e of entries) {
    const def = itemState.defs[e.id] || { name: e.id };
    const owned = shopCount(e.id);
    const price = buying ? e.buy : e.sell;
    const row = document.createElement("div");
    row.className = "shop-row" + (!buying && owned === 0 ? " dim" : "");

    const cell = makeCell({ id: e.id, count: 1 });
    const name = document.createElement("div");
    name.className = "shop-name";
    name.innerHTML = "";
    const strong = document.createElement("strong");
    strong.textContent = def.name;
    const sub = document.createElement("small");
    const coins = `${price} moeda${price === 1 ? "" : "s"}`;
    sub.textContent = buying ? coins : `${coins} · você tem ${owned}`;
    name.append(strong, document.createElement("br"), sub);

    const qty = document.createElement("input");
    qty.type = "number";
    qty.min = 1;
    qty.max = buying ? 100 : Math.max(1, owned);
    qty.value = 1;
    qty.className = "shop-qty";

    const btn = document.createElement("button");
    btn.textContent = buying ? "Comprar" : "Vender";
    btn.onclick = () => {
      const count = Math.max(1, Math.min(Number(qty.value) || 1, buying ? 100 : 10000));
      send({ t: buying ? "buy" : "sell", npc: shop.npc, item: e.id, count });
    };
    row.append(cell, name, qty, btn);
    if (!buying && owned > 1) {
      const all = document.createElement("button");
      all.className = "secondary";
      all.textContent = "Todos";
      all.onclick = () => send({ t: "sell", npc: shop.npc, item: e.id, count: owned });
      row.appendChild(all);
    }
    list.appendChild(row);
  }
}

$("shop-tab-buy").onclick = () => { shopState.tab = "buy"; renderShop(); };
$("shop-tab-sell").onclick = () => { shopState.tab = "sell"; renderShop(); };
$("shop-close").onclick = () => { send({ t: "close_shop" }); closeShopWindow(); };
