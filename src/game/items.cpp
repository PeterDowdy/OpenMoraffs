#include "openmoraffs/game/items.hpp"

#include <algorithm>
#include <utility>

namespace openmoraffs {

namespace {

constexpr uint32_t kNonMonkClassesMask =
    kAllClassesMask & ~class_bit(CharacterClass::Monk);

constexpr uint32_t kMaceClassesMask =
    class_bit(CharacterClass::Fighter) |
    class_bit(CharacterClass::Worshiper) |
    class_bit(CharacterClass::Priest) |
    class_bit(CharacterClass::Sage) |
    class_bit(CharacterClass::Mage);

constexpr uint32_t kSwordClassesMask =
    class_bit(CharacterClass::Fighter) |
    class_bit(CharacterClass::Priest) |
    class_bit(CharacterClass::Sage) |
    class_bit(CharacterClass::Mage);

constexpr uint32_t kHeavyWeaponClassesMask =
    class_bit(CharacterClass::Fighter) |
    class_bit(CharacterClass::Mage);

int enchanted_value(int base_value_jp, int magic_bonus) {
    if (magic_bonus <= 0) {
        return base_value_jp;
    }
    const int base = std::max(10, base_value_jp);
    return base * (magic_bonus + 1) + magic_bonus * magic_bonus * 50;
}

} // namespace

const char* item_kind_name(ItemKind kind) {
    switch (kind) {
        case ItemKind::Weapon:        return "Weapon";
        case ItemKind::Armor:         return "Armor";
        case ItemKind::Ring:          return "Ring";
        case ItemKind::AntiMagicRing: return "Anti-Magic Ring";
        case ItemKind::Scroll:        return "Scroll";
        case ItemKind::Wand:          return "Wand";
        case ItemKind::Paper:         return "Paper";
        case ItemKind::Potion:        return "Potion";
        case ItemKind::Spellbook:     return "Spellbook";
        case ItemKind::Tool:          return "Tool";
        default:                      return "Unknown";
    }
}

const std::vector<WeaponDef>& base_weapons() {
    static const std::vector<WeaponDef> kWeapons = {
        // id, name, min_dmg, max_dmg, speed, weight, value_jp, magic_bonus, allowed_classes_mask
        {0,  "Fist",             1,  3, 14,  0,   0, 0, kAllClassesMask},
        {1,  "Stick",            1,  4, 12,  2,   1, 0, kNonMonkClassesMask},
        {2,  "Club",             2,  6, 11,  4,   4, 0, kNonMonkClassesMask},
        {3,  "Mace",             3,  9, 10,  7,  15, 0, kMaceClassesMask},
        {4,  "Knife",            2,  5, 15,  1,   5, 0, kNonMonkClassesMask},
        {5,  "Dagger",           3,  7, 14,  2,  12, 0, kNonMonkClassesMask},
        {6,  "Short Sword",      4, 10, 12,  5,  25, 0, kSwordClassesMask},
        {7,  "Broad Sword",      6, 14, 10,  8,  60, 0, kHeavyArmorClassesMask},
        {8,  "Battle Axe",       8, 18,  8, 12, 110, 0, kHeavyWeaponClassesMask},
        {9,  "Morning Star",     7, 16,  9, 10,  95, 0, kHeavyArmorClassesMask},
        {10, "Two-Handed Sword", 10, 24, 6, 15, 220, 0, kHeavyWeaponClassesMask},
        {11, "Halberd",          12, 28, 5, 18, 350, 0, kHeavyWeaponClassesMask},
    };
    return kWeapons;
}

const std::vector<ArmorDef>& base_armors() {
    static const std::vector<ArmorDef> kArmors = {
        // id, name, ac, weight, value_jp, magic_bonus, allowed_classes_mask
        {0, "Skin",        0,  0,   0, 0, kAllClassesMask},
        {1, "Leather",     3,  6,  15, 0, kLeatherArmorClassesMask},
        {2, "Chain",       6, 12,  50, 0, kSwordClassesMask},
        {3, "Scale",       9, 16, 120, 0, kHeavyArmorClassesMask},
        {4, "Plate",      13, 22, 260, 0, kHeavyArmorClassesMask},
        {5, "Field Plate",17, 26, 520, 0, kHeavyArmorClassesMask},
        {6, "Titanium",   22, 20, 1200, 0, kHeavyArmorClassesMask},
    };
    return kArmors;
}

const WeaponDef* find_weapon_def(int id) {
    const auto& weapons = base_weapons();
    for (const auto& w : weapons) {
        if (w.id == id) {
            return &w;
        }
    }
    return nullptr;
}

const ArmorDef* find_armor_def(int id) {
    const auto& armors = base_armors();
    for (const auto& a : armors) {
        if (a.id == id) {
            return &a;
        }
    }
    return nullptr;
}

WeaponDef make_enchanted_weapon(const WeaponDef& base, int magic_bonus) {
    const int bonus = std::clamp(magic_bonus, 0, 5);
    WeaponDef result = base;
    if (bonus == 0) {
        return result;
    }
    result.magic_bonus = bonus;
    result.name = base.name + " +" + std::to_string(bonus);
    result.min_damage = base.min_damage + bonus;
    result.max_damage = base.max_damage + bonus * 2;
    result.speed = base.speed + bonus / 2;
    result.value_jp = enchanted_value(base.value_jp, bonus);
    return result;
}

WeaponDef make_enchanted_weapon(int base_weapon_id, int magic_bonus) {
    const WeaponDef* base = find_weapon_def(base_weapon_id);
    if (!base) {
        base = &base_weapons().front();
    }
    return make_enchanted_weapon(*base, magic_bonus);
}

ArmorDef make_enchanted_armor(const ArmorDef& base, int magic_bonus) {
    const int bonus = std::clamp(magic_bonus, 0, 5);
    ArmorDef result = base;
    if (bonus == 0) {
        return result;
    }
    result.magic_bonus = bonus;
    result.name = base.name + " +" + std::to_string(bonus);
    result.ac = base.ac + bonus * 2;
    result.weight = std::max(0, base.weight - bonus);
    result.value_jp = enchanted_value(base.value_jp, bonus);
    return result;
}

ArmorDef make_enchanted_armor(int base_armor_id, int magic_bonus) {
    const ArmorDef* base = find_armor_def(base_armor_id);
    if (!base) {
        base = &base_armors().front();
    }
    return make_enchanted_armor(*base, magic_bonus);
}

InventoryItem make_weapon_item(int base_weapon_id, int magic_bonus) {
    const WeaponDef def = make_enchanted_weapon(base_weapon_id, magic_bonus);
    InventoryItem item;
    item.kind = ItemKind::Weapon;
    item.def_id = def.id;
    item.name = def.name;
    item.magic_bonus = def.magic_bonus;
    item.value_jp = def.value_jp;
    item.weight = def.weight;
    return item;
}

InventoryItem make_armor_item(int base_armor_id, int magic_bonus) {
    const ArmorDef def = make_enchanted_armor(base_armor_id, magic_bonus);
    InventoryItem item;
    item.kind = ItemKind::Armor;
    item.def_id = def.id;
    item.name = def.name;
    item.magic_bonus = def.magic_bonus;
    item.value_jp = def.value_jp;
    item.weight = def.weight;
    return item;
}

InventoryItem make_ring_item(int magic_bonus, bool anti_magic) {
    const int bonus = std::clamp(magic_bonus, 1, 5);
    InventoryItem item;
    item.kind = anti_magic ? ItemKind::AntiMagicRing : ItemKind::Ring;
    item.def_id = bonus;
    item.name = std::string(anti_magic ? "Anti-Magic Ring +" : "Ring of Protection +") + std::to_string(bonus);
    item.magic_bonus = bonus;
    item.value_jp = bonus * bonus * 120;
    item.weight = 1;
    return item;
}

InventoryItem make_scroll_item(int spell_id, const std::string& spell_name, int value_jp) {
    InventoryItem item;
    item.kind = ItemKind::Scroll;
    item.def_id = spell_id;
    item.spell_id = spell_id;
    item.name = "Scroll of " + spell_name;
    item.charges = 1;
    item.value_jp = std::max(1, value_jp);
    item.weight = 1;
    return item;
}

InventoryItem make_wand_item(int spell_id, const std::string& spell_name, int charges, int value_jp) {
    InventoryItem item;
    item.kind = ItemKind::Wand;
    item.def_id = spell_id;
    item.spell_id = spell_id;
    item.name = "Wand of " + spell_name;
    item.charges = std::max(1, charges);
    item.value_jp = std::max(1, value_jp);
    item.weight = 2;
    return item;
}

InventoryItem make_pickaxe_item() {
    InventoryItem item;
    item.kind = ItemKind::Tool;
    item.def_id = 1;
    item.name = "Pickaxe";
    item.charges = 20;
    item.value_jp = 40;
    item.weight = 6;
    return item;
}

int Wallet::exchange_copper_to_jewels() {
    if (copper_stones < kCopperPerJewel) {
        return 0;
    }
    const int gained = copper_stones / kCopperPerJewel;
    copper_stones %= kCopperPerJewel;
    jewel_pieces += gained;
    return gained;
}

int Wallet::exchange_silver_to_jewels() {
    if (silver_stones < kSilverPerJewel) {
        return 0;
    }
    const int gained = silver_stones / kSilverPerJewel;
    silver_stones %= kSilverPerJewel;
    jewel_pieces += gained;
    return gained;
}

int Wallet::exchange_gold_to_jewels() {
    if (gold_stones <= 0) {
        return 0;
    }
    const int gained = gold_stones * kJewelsPerGold;
    gold_stones = 0;
    jewel_pieces += gained;
    return gained;
}

int Wallet::exchange_all_to_jewels() {
    int gained = 0;
    gained += exchange_copper_to_jewels();
    gained += exchange_silver_to_jewels();
    gained += exchange_gold_to_jewels();
    return gained;
}

bool Wallet::deposit_jewels(int amount) {
    if (amount <= 0 || amount > jewel_pieces) {
        return false;
    }
    jewel_pieces -= amount;
    bank_jewels += amount;
    return true;
}

bool Wallet::withdraw_jewels(int amount) {
    if (amount <= 0 || amount > bank_jewels) {
        return false;
    }
    bank_jewels -= amount;
    jewel_pieces += amount;
    return true;
}

int Wallet::total_value_jp() const {
    const int from_copper = copper_stones > 0 ? (copper_stones / kCopperPerJewel) : 0;
    const int from_silver = silver_stones > 0 ? (silver_stones / kSilverPerJewel) : 0;
    const int from_gold = gold_stones > 0 ? (gold_stones * kJewelsPerGold) : 0;
    return jewel_pieces + bank_jewels + from_copper + from_silver + from_gold;
}

Inventory::Inventory(int max_slots) : max_slots_(std::max(1, max_slots)) {}

void Inventory::set_max_slots(int slots) {
    max_slots_ = std::max(1, slots);
}

bool Inventory::add_item(InventoryItem item) {
    if (is_full()) {
        return false;
    }
    if (item.instance_id == 0) {
        item.instance_id = next_instance_id_++;
    } else if (item.instance_id >= next_instance_id_) {
        next_instance_id_ = item.instance_id + 1;
    }
    items_.push_back(std::move(item));
    return true;
}

bool Inventory::remove_item(uint32_t instance_id) {
    const auto it = std::find_if(items_.begin(), items_.end(), [instance_id](const InventoryItem& item) {
        return item.instance_id == instance_id;
    });
    if (it == items_.end()) {
        return false;
    }
    if (equipped_weapon_instance_id_ == instance_id) {
        equipped_weapon_instance_id_ = 0;
    }
    if (equipped_armor_instance_id_ == instance_id) {
        equipped_armor_instance_id_ = 0;
    }
    items_.erase(it);
    return true;
}

const InventoryItem* Inventory::find_item(uint32_t instance_id) const {
    for (const auto& item : items_) {
        if (item.instance_id == instance_id) {
            return &item;
        }
    }
    return nullptr;
}

InventoryItem* Inventory::find_item(uint32_t instance_id) {
    for (auto& item : items_) {
        if (item.instance_id == instance_id) {
            return &item;
        }
    }
    return nullptr;
}

bool Inventory::can_equip_weapon(CharacterClass char_class, int def_id) {
    const WeaponDef* def = find_weapon_def(def_id);
    if (!def) {
        return false;
    }
    return (def->allowed_classes_mask & class_bit(char_class)) != 0;
}

bool Inventory::can_equip_armor(CharacterClass char_class, int def_id) {
    const ArmorDef* def = find_armor_def(def_id);
    if (!def) {
        return false;
    }
    return (def->allowed_classes_mask & class_bit(char_class)) != 0;
}

bool Inventory::equip_weapon(CharacterClass char_class, uint32_t instance_id) {
    const InventoryItem* item = find_item(instance_id);
    if (!item || item->kind != ItemKind::Weapon) {
        return false;
    }
    if (!can_equip_weapon(char_class, item->def_id)) {
        return false;
    }
    equipped_weapon_instance_id_ = instance_id;
    return true;
}

bool Inventory::equip_armor(CharacterClass char_class, uint32_t instance_id) {
    const InventoryItem* item = find_item(instance_id);
    if (!item || item->kind != ItemKind::Armor) {
        return false;
    }
    if (!can_equip_armor(char_class, item->def_id)) {
        return false;
    }
    equipped_armor_instance_id_ = instance_id;
    return true;
}

const InventoryItem* Inventory::equipped_weapon() const {
    return equipped_weapon_instance_id_ != 0 ? find_item(equipped_weapon_instance_id_) : nullptr;
}

const InventoryItem* Inventory::equipped_armor() const {
    return equipped_armor_instance_id_ != 0 ? find_item(equipped_armor_instance_id_) : nullptr;
}

int Inventory::total_weight() const {
    int total = 0;
    for (const auto& item : items_) {
        total += std::max(0, item.weight);
    }
    return total;
}

int Inventory::ring_physical_bonus() const {
    int bonus = 0;
    for (const auto& item : items_) {
        if (item.kind == ItemKind::Ring) {
            bonus += std::max(0, item.magic_bonus);
        }
    }
    return bonus;
}

int Inventory::ring_magic_bonus() const {
    int bonus = 0;
    for (const auto& item : items_) {
        if (item.kind == ItemKind::AntiMagicRing) {
            bonus += std::max(0, item.magic_bonus);
        }
    }
    return bonus;
}

} // namespace openmoraffs
