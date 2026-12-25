#pragma once

#include "openmoraffs/assets/text_loader.hpp"
#include "openmoraffs/game/character.hpp"
#include "openmoraffs/game/items.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace openmoraffs {

enum class SpellCategory : uint8_t {
    Preparation = 0,
    Battle,
    Permanent,
};

enum class SpellEffectTag : uint8_t {
    Heal = 0,
    Damage,
    Shield,
    Invisibility,
    Feather,
    Light,
    BodyArmor,
    EnchantWeapon,
    EnchantArmor,
    EnchantRing,
    AntiMagicRing,
    ExtraHP,
    Youth,
    WriteScroll,
    EnchantWand,
    CureStatus,
    Teleport,
    Detect,
    Paralyze,
    TurnUndead,
};

struct SpellDef {
    int id = 0;
    std::string name;
    std::string description;
    SpellCategory category = SpellCategory::Preparation;
    SpellEffectTag effect = SpellEffectTag::Heal;
    int level = 1; // 1..15
    int sp_cost = 1;
    int permanent_sp_cost = 0;
    int power = 0;
    int duration_turns = 0;
    uint32_t allowed_classes_mask = kAllClassesMask;
};

struct ActiveSpellEffect {
    int spell_id = 0;
    std::string name;
    SpellEffectTag effect = SpellEffectTag::Shield;
    int remaining_turns = 0; // < 0 denotes a permanent effect
    int magnitude = 0;
};

struct SpellCastResult {
    bool success = false;
    int sp_spent = 0;
    int permanent_sp_spent = 0;
    int hp_healed = 0;
    int damage_dealt = 0;
    int bonus_granted = 0;
    bool target_paralyzed = false;
    bool undead_turned = false;
    bool status_cured = false;
    bool teleported = false;
    std::string message;
};

class SpellSystem {
public:
    void load_from_entries(const std::vector<SpellEntry>& entries);

    const std::vector<SpellDef>& spells() const { return spells_; }
    const SpellDef* find_spell(int id) const;
    const SpellDef* find_spell_by_name(const std::string& name) const;
    std::vector<const SpellDef*> spells_by_category(SpellCategory category) const;
    std::vector<const SpellDef*> castable_spells(const Character& caster) const;

    bool can_cast(const Character& caster, const SpellDef& spell) const;

    SpellCastResult cast_prep_spell(
        Character& caster,
        const SpellDef& spell,
        std::vector<ActiveSpellEffect>& active_effects) const;

    SpellCastResult cast_battle_spell(
        Character& caster,
        const SpellDef& spell,
        int target_magic_resist = 0,
        uint32_t rng_seed = 19910501) const;

    SpellCastResult cast_permanent_spell(
        Character& caster,
        const SpellDef& spell,
        InventoryItem* target_item = nullptr,
        std::vector<ActiveSpellEffect>* active_effects = nullptr) const;

    static void tick_turn(std::vector<ActiveSpellEffect>& active_effects);

private:
    std::vector<SpellDef> spells_;
};

const char* spell_category_name(SpellCategory category);
const char* spell_effect_tag_name(SpellEffectTag tag);

} // namespace openmoraffs
