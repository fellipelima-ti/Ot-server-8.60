#pragma once

#include <array>
#include <cstdint>
#include <set>
#include <string>

// Espaços de equipamento.
enum class Slot { Head = 0, Body, Legs, Feet, Weapon, Shield, Count, None };
constexpr int kEquipmentSlots = static_cast<int>(Slot::Count);

const char* slotName(Slot s);
Slot slotFromName(const std::string& name);

struct ItemType {
  std::string id;  // chave usada no banco e nos scripts
  std::string name;
  std::string icon;  // dica de desenho para o cliente
  std::string color;
  std::string description;
  Slot slot = Slot::None;
  bool stackable = false;
  bool twoHanded = false;
  int attack = 0, defense = 0, magic = 0, range = 0;
  int level = 0;               // nível mínimo para equipar
  std::set<int> vocations;     // vazio = todas
  int heal = 0, mana = 0;      // efeito ao usar
  int64_t value = 0;           // preço base (lojas)
  int maxStack = 100;          // limite por espaço (itens empilháveis)

  bool equippable() const { return slot != Slot::None; }
  bool usable() const { return heal > 0 || mana > 0; }
};

struct ItemStack {
  const ItemType* type = nullptr;
  int count = 0;
  bool empty() const { return !type || count <= 0; }
  void clear() { type = nullptr; count = 0; }
};

class Inventory {
 public:
  static constexpr int kBackpackSlots = 20;
  static constexpr int kMaxStack = 100;  // limite padrão de uma pilha

  std::array<ItemStack, kBackpackSlots> backpack;
  std::array<ItemStack, kEquipmentSlots> equipment;

  // Adiciona até `count` unidades; devolve quantas couberam.
  int add(const ItemType* type, int count);
  // Quantas unidades ainda cabem na mochila.
  int capacityFor(const ItemType* type) const;
  int countOf(const ItemType* type) const;
  // Remove exatamente `count` unidades (da mochila); falha sem alterar nada se não houver.
  bool remove(const ItemType* type, int count);
  int freeSlots() const;

  int totalAttack() const;
  int totalDefense() const;
  int totalMagic() const;
  int weaponRange() const;
};
