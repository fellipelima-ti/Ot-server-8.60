#include "item.h"

#include <algorithm>

namespace {
constexpr const char* kSlotNames[] = {"head", "body", "legs", "feet", "weapon", "shield"};
}

const char* slotName(Slot s) {
  int i = static_cast<int>(s);
  return i >= 0 && i < kEquipmentSlots ? kSlotNames[i] : "";
}

Slot slotFromName(const std::string& name) {
  for (int i = 0; i < kEquipmentSlots; ++i)
    if (name == kSlotNames[i]) return static_cast<Slot>(i);
  return Slot::None;
}

int Inventory::capacityFor(const ItemType* type) const {
  int cap = 0;
  for (const auto& s : backpack) {
    if (s.empty()) cap += type->stackable ? type->maxStack : 1;
    else if (type->stackable && s.type == type) cap += type->maxStack - s.count;
  }
  return cap;
}

int Inventory::add(const ItemType* type, int count) {
  if (!type || count <= 0) return 0;
  int left = count;
  if (type->stackable) {
    for (auto& s : backpack) {
      if (left == 0) break;
      if (!s.empty() && s.type == type && s.count < type->maxStack) {
        int n = std::min(left, type->maxStack - s.count);
        s.count += n;
        left -= n;
      }
    }
  }
  for (auto& s : backpack) {
    if (left == 0) break;
    if (s.empty()) {
      int n = type->stackable ? std::min(left, type->maxStack) : 1;
      s.type = type;
      s.count = n;
      left -= n;
    }
  }
  return count - left;
}

int Inventory::countOf(const ItemType* type) const {
  int n = 0;
  for (const auto& s : backpack)
    if (!s.empty() && s.type == type) n += s.count;
  return n;
}

bool Inventory::remove(const ItemType* type, int count) {
  if (count <= 0 || countOf(type) < count) return false;
  for (auto it = backpack.rbegin(); it != backpack.rend() && count > 0; ++it) {
    if (it->empty() || it->type != type) continue;
    int n = std::min(count, it->count);
    it->count -= n;
    count -= n;
    if (it->count == 0) it->clear();
  }
  return true;
}

int Inventory::freeSlots() const {
  int n = 0;
  for (const auto& s : backpack)
    if (s.empty()) ++n;
  return n;
}

int Inventory::totalAttack() const {
  int n = 0;
  for (const auto& s : equipment)
    if (!s.empty()) n += s.type->attack;
  return n;
}

int Inventory::totalDefense() const {
  int n = 0;
  for (const auto& s : equipment)
    if (!s.empty()) n += s.type->defense;
  return n;
}

int Inventory::totalMagic() const {
  int n = 0;
  for (const auto& s : equipment)
    if (!s.empty()) n += s.type->magic;
  return n;
}

int Inventory::weaponRange() const {
  const auto& w = equipment[static_cast<int>(Slot::Weapon)];
  return w.empty() ? 0 : w.type->range;
}
