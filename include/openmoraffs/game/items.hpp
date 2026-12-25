#pragma once

#include "openmoraffs/game/character.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace openmoraffs {

constexpr uint32_t class_bit(CharacterClass c) {
    return 1u << static_cast<uint8_t>(c);
}

constexpr uint32_t kAllClassesMask =
    class_bit(CharacterClass::Fighter) |
    class_bit(CharacterClass::Worshiper) |
    class_bit(CharacterClass::Monk) |
    class_bit(CharacterClass::Wizard) |
    class_bit(CharacterClass::Priest) |
    class_bit(CharacterClass::Sage) |
    class_bit(CharacterClass::Mage);

constexpr uint32_t kHeavyArmorClassesMask =
    class_bit(CharacterClass::Fighter) |
    class_bit(CharacterClass::Priest) |
    class_bit(CharacterClass::Mage);

constexpr uint32_t kLeatherArmorClassesMask =
    kAllClassesMask &
    ~(class_bit(CharacterClass::Worshiper) | class_bit(CharacterClass::Wizard));

struct WeaponDef {
    int id = 0;
    std::string name;
    int min_damage = 1;
    int max_damage = 2;
    int speed = 10; // Higher = faster
    int weight = 0;
    int value_jp = 0; // Value in jewel pieces
    int magic_bonus = 0;
    uint32_t allowed_classes_mask = kAllClassesMask;
};

struct ArmorDef {
    int id = 0;
    std::string name;
    int ac = 0; // Armor protection rating
    int weight = 0;
    int value_jp = 0; // Value in jewel pieces
    int magic_bonus = 0;
    uint32_t allowed_classes_mask = kAllClassesMask;
};

enum class ItemKind : uint8_t {
    Weapon = 0,
    Armor,
    Ring,
    AntiMagicRing,
    Scroll,
    Wand,
    Paper,
    Potion,
    Spellbook,
    Tool,
};

struct InventoryItem {
    uint32_t instance_id = 0;
    ItemKind kind = ItemKind::Tool;
    int def_id = 0;
    std::string name;
    int magic_bonus = 0;
    int charges = 0;
    int spell_id = -1;
    int value_jp = 0;
    int weight = 0;
};

struct Wallet {
    static constexpr int kCopperPerJewel = 200;
    static constexpr int kSilverPerJewel = 12;
    static constexpr int kJewelsPerGold = 2;

    int copper_stones = 0;
    int silver_stones = 0;
    int gold_stones = 0;
    int jewel_pieces = 0;
    int bank_jewels = 0;

    int exchange_copper_to_jewels();
    int exchange_silver_to_jewels();
    int exchange_gold_to_jewels();
    int exchange_all_to_jewels();

    bool deposit_jewels(int amount);
    bool withdraw_jewels(int amount);

    int total_value_jp() const;
};

class Inventory {
public:
    explicit Inventory(int max_slots = 20);

    int max_slots() const { return max_slots_; }
    void set_max_slots(int slots);

    bool add_item(InventoryItem item);
    bool remove_item(uint32_t instance_id);

    const InventoryItem* find_item(uint32_t instance_id) const;
    InventoryItem* find_item(uint32_t instance_id);
    const std::vector<InventoryItem>& items() const { return items_; }
    int slot_count() const { return static_cast<int>(items_.size()); }
    bool is_full() const { return slot_count() >= max_slots_; }

    static bool can_equip_weapon(CharacterClass char_class, int def_id);
    static bool can_equip_armor(CharacterClass char_class, int def_id);

    bool equip_weapon(CharacterClass char_class, uint32_t instance_id);
    bool equip_armor(CharacterClass char_class, uint32_t instance_id);
    void unequip_weapon() { equipped_weapon_instance_id_ = 0; }
    void unequip_armor() { equipped_armor_instance_id_ = 0; }

    uint32_t equipped_weapon_instance_id() const { return equipped_weapon_instance_id_; }
    uint32_t equipped_armor_instance_id() const { return equipped_armor_instance_id_; }
    const InventoryItem* equipped_weapon() const;
    const InventoryItem* equipped_armor() const;

    int total_weight() const;
    int ring_physical_bonus() const;
    int ring_magic_bonus() const;

private:
    int max_slots_ = 20;
    uint32_t next_instance_id_ = 1;
    uint32_t equipped_weapon_instance_id_ = 0;
    uint32_t equipped_armor_instance_id_ = 0;
    std::vector<InventoryItem> items_;
};

const char* item_kind_name(ItemKind kind);

// Authentic Moraff base weapon & armor tables
const std::vector<WeaponDef>& base_weapons();
const std::vector<ArmorDef>& base_armors();

const WeaponDef* find_weapon_def(int id);
const ArmorDef* find_armor_def(int id);

// Generate +1..+5 enchanted variants
WeaponDef make_enchanted_weapon(const WeaponDef& base, int magic_bonus);
WeaponDef make_enchanted_weapon(int base_weapon_id, int magic_bonus);
ArmorDef make_enchanted_armor(const ArmorDef& base, int magic_bonus);
ArmorDef make_enchanted_armor(int base_armor_id, int magic_bonus);

// Convenience factories for inventory items
InventoryItem make_weapon_item(int base_weapon_id, int magic_bonus = 0);
InventoryItem make_armor_item(int base_armor_id, int magic_bonus = 0);
InventoryItem make_ring_item(int magic_bonus, bool anti_magic = false);
InventoryItem make_scroll_item(int spell_id, const std::string& spell_name, int value_jp = 25);
InventoryItem make_wand_item(int spell_id, const std::string& spell_name, int charges = 5, int value_jp = 80);
InventoryItem make_pickaxe_item();

} // namespace openmoraffs
