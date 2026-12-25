#include "openmoraffs/game/spells.hpp"

#include <algorithm>
#include <cctype>
#include <initializer_list>
#include <random>

namespace openmoraffs {

namespace {

constexpr uint32_t kDivineClassesMask =
    class_bit(CharacterClass::Worshiper) |
    class_bit(CharacterClass::Monk) |
    class_bit(CharacterClass::Priest) |
    class_bit(CharacterClass::Sage) |
    class_bit(CharacterClass::Mage);

constexpr uint32_t kArcaneClassesMask =
    class_bit(CharacterClass::Wizard) |
    class_bit(CharacterClass::Sage) |
    class_bit(CharacterClass::Mage);

constexpr uint32_t kAllCasterClassesMask =
    kAllClassesMask & ~class_bit(CharacterClass::Fighter);

constexpr uint32_t kPermanentCasterClassesMask =
    class_bit(CharacterClass::Wizard) |
    class_bit(CharacterClass::Priest) |
    class_bit(CharacterClass::Sage) |
    class_bit(CharacterClass::Mage);

std::string to_lower(const std::string& s) {
    std::string out;
    out.reserve(s.size());
    for (unsigned char ch : s) {
        out.push_back(static_cast<char>(std::tolower(ch)));
    }
    return out;
}

bool contains_any(const std::string& haystack, std::initializer_list<const char*> needles) {
    for (const char* needle : needles) {
        if (haystack.find(needle) != std::string::npos) {
            return true;
        }
    }
    return false;
}

void classify_spell(
    const std::string& name_lower,
    const std::string& desc_lower,
    SpellCategory& category,
    SpellEffectTag& effect) {
    const std::string combined = name_lower + " " + desc_lower;

    // 1. Check explicit Permanent spells first (enchantments, youth, extra HP, body armor, scroll/wand crafting)
    if (contains_any(name_lower, {"enchant weapon", "magic weapon", "bless weapon"}) ||
        (contains_any(combined, {"enchant", "permanent"}) && contains_any(combined, {"weapon", "sword", "axe"}))) {
        category = SpellCategory::Permanent;
        effect = SpellEffectTag::EnchantWeapon;
        return;
    }
    if (contains_any(name_lower, {"enchant armor", "enchant armour", "magic armor", "magic armour"}) ||
        (contains_any(combined, {"enchant", "permanent"}) && contains_any(combined, {"armor", "armour"}))) {
        if (contains_any(combined, {"body armor", "body armour", "skin", "natural armor"})) {
            category = SpellCategory::Permanent;
            effect = SpellEffectTag::BodyArmor;
            return;
        }
        category = SpellCategory::Permanent;
        effect = SpellEffectTag::EnchantArmor;
        return;
    }
    if (contains_any(combined, {"anti-magic ring", "antimagic ring", "anti magic ring", "magic resistance ring"})) {
        category = SpellCategory::Permanent;
        effect = SpellEffectTag::AntiMagicRing;
        return;
    }
    if (contains_any(name_lower, {"enchant ring", "magic ring", "make ring"}) ||
        (contains_any(combined, {"enchant", "permanent"}) && contains_any(combined, {"ring"}))) {
        category = SpellCategory::Permanent;
        effect = SpellEffectTag::EnchantRing;
        return;
    }
    if (contains_any(combined, {"enchant wand", "charge wand", "recharge wand", "make wand", "wand"})) {
        category = SpellCategory::Permanent;
        effect = SpellEffectTag::EnchantWand;
        return;
    }
    if (contains_any(combined, {"write scroll", "inscribe", "make scroll", "scribe scroll", "create scroll"})) {
        category = SpellCategory::Permanent;
        effect = SpellEffectTag::WriteScroll;
        return;
    }
    if (contains_any(combined, {"youth", "rejuvenat", "younger", "reverse age", "reduce age"})) {
        category = SpellCategory::Permanent;
        effect = SpellEffectTag::Youth;
        return;
    }
    if (contains_any(combined, {"extra hp", "extra hit", "extra health", "more hit point", "increase hit point", "increase max hp", "vitality"})) {
        category = SpellCategory::Permanent;
        effect = SpellEffectTag::ExtraHP;
        return;
    }
    if (contains_any(combined, {"body armor", "body armour", "stone skin", "iron skin", "tough skin"})) {
        category = SpellCategory::Permanent;
        effect = SpellEffectTag::BodyArmor;
        return;
    }

    const bool is_permanent = contains_any(combined, {"permanent", "permanently", "forever", "lasting"});

    // 2. Check specific Preparation / utility effects (may also be Permanent if marked permanent)
    if (contains_any(combined, {"invisib", "vanish", "unseen"})) {
        category = is_permanent ? SpellCategory::Permanent : SpellCategory::Preparation;
        effect = SpellEffectTag::Invisibility;
        return;
    }
    if (contains_any(combined, {"feather", "levitat", "float", "flying", "fly ", "fall"})) {
        category = is_permanent ? SpellCategory::Permanent : SpellCategory::Preparation;
        effect = SpellEffectTag::Feather;
        return;
    }
    if (contains_any(name_lower, {"light", "glow", "torch", "lantern", "illuminat", "beacon", "vision", "night sight"}) ||
        (contains_any(combined, {"light up", "brighten", "darkness", "see in the dark"}) &&
         !contains_any(name_lower, {"lightning", "cure light"}))) {
        category = is_permanent ? SpellCategory::Permanent : SpellCategory::Preparation;
        effect = SpellEffectTag::Light;
        return;
    }
    if (contains_any(combined, {"cure poison", "cure disease", "antidote", "neutralize", "purify", "cleanse", "remove curse", "cure blind", "cure paraly"})) {
        category = SpellCategory::Preparation;
        effect = SpellEffectTag::CureStatus;
        return;
    }
    if (contains_any(name_lower, {"heal", "cure", "mend", "restore", "regenerat", "life", "revive", "resurrect"}) ||
        contains_any(desc_lower, {"restore health", "restores health", "restore hit", "restores hit", "heal your", "heals your", "regain hit"})) {
        category = SpellCategory::Preparation;
        effect = SpellEffectTag::Heal;
        return;
    }
    if (contains_any(combined, {"teleport", "portal", "recall", "warp", "blink", "dimension", "phase", "pass wall", "tunnel", "dig ", "escape"})) {
        category = SpellCategory::Preparation;
        effect = SpellEffectTag::Teleport;
        return;
    }
    if (contains_any(combined, {"detect", "locate", "sense ", "find ", "clairvoy", "scry", "identify", "reveal", "secret door", "trap", "map"})) {
        category = SpellCategory::Preparation;
        effect = SpellEffectTag::Detect;
        return;
    }

    // 3. Battle spells (Turn Undead, Paralyze, Damage)
    if (contains_any(combined, {"undead", "turn ", "banish", "exorcis", "holy word", "dispel evil"})) {
        category = SpellCategory::Battle;
        effect = SpellEffectTag::TurnUndead;
        return;
    }
    if (contains_any(combined, {"paralyz", "hold ", "freeze", "stun", "sleep", "petrif", "web", "slow", "confus", "blind", "fear", "charm", "immobili"})) {
        category = SpellCategory::Battle;
        effect = SpellEffectTag::Paralyze;
        return;
    }
    if (contains_any(name_lower, {"shield", "protect", "ward", "barrier", "deflect", "resist", "aura", "bless", "haste", "armor", "armour"}) ||
        contains_any(desc_lower, {"protects you", "protect you", "increases your armor", "absorbs damage", "reduces damage"})) {
        category = is_permanent ? SpellCategory::Permanent : SpellCategory::Preparation;
        effect = SpellEffectTag::Shield;
        return;
    }
    if (contains_any(combined, {
            "bolt", "blast", "fire", "flame", "ice", "frost", "cold", "lightning", "shock",
            "acid", "missile", "strike", "burn", "smite", "wrath", "doom", "death", "kill",
            "disintegrat", "meteor", "nova", "storm", "inferno", "quake", "arrow", "lance",
            "beam", "ray", "drain", "harm", "wound", "slay", "explod", "attack", "damage",
            "monster", "enemy", "foe"})) {
        category = SpellCategory::Battle;
        effect = SpellEffectTag::Damage;
        return;
    }

    // 4. Fallback classification
    if (is_permanent) {
        category = SpellCategory::Permanent;
        effect = SpellEffectTag::BodyArmor;
    } else {
        category = SpellCategory::Preparation;
        effect = SpellEffectTag::Shield;
    }
}

int estimate_spell_level(
    const std::string& name_lower,
    const std::string& desc_lower,
    SpellCategory category,
    SpellEffectTag effect,
    size_t index,
    size_t total_entries) {
    // Check explicit tier modifiers in name
    int level = 1;
    if (total_entries > 1) {
        level = 1 + static_cast<int>((index * 14) / (total_entries - 1));
    }

    if (contains_any(name_lower, {"minor", "lesser", "light ", "spark", "weak", "basic", "cantrip", " i"})) {
        level = std::min(level, 3);
    } else if (contains_any(name_lower, {"moderate", "medium", " ii"})) {
        level = std::clamp(level, 3, 6);
    } else if (contains_any(name_lower, {"serious", "major", "greater", "heavy", " iii"})) {
        level = std::clamp(level, 6, 10);
    } else if (contains_any(name_lower, {"critical", "super", "grand", "master", " iv"})) {
        level = std::clamp(level, 9, 13);
    } else if (contains_any(name_lower, {"ultra", "mega", "supreme", "ultimate", "death", "disintegrat", "resurrect", "youth", " v"})) {
        level = std::clamp(level, 12, 15);
    }

    // Adjust baseline by category/effect
    if (category == SpellCategory::Permanent) {
        level = std::max(level, 5);
        if (effect == SpellEffectTag::Youth || effect == SpellEffectTag::AntiMagicRing) {
            level = std::max(level, 10);
        }
    } else if (effect == SpellEffectTag::Light || effect == SpellEffectTag::Detect) {
        level = std::min(level, 6);
    } else if (contains_any(desc_lower, {"most powerful", "deadliest", "ultimate"})) {
        level = std::max(level, 13);
    }

    return std::clamp(level, 1, 15);
}

uint32_t determine_allowed_classes(SpellCategory category, SpellEffectTag effect, int level) {
    if (category == SpellCategory::Permanent) {
        if (effect == SpellEffectTag::Youth || effect == SpellEffectTag::ExtraHP || effect == SpellEffectTag::BodyArmor) {
            return kPermanentCasterClassesMask | class_bit(CharacterClass::Worshiper);
        }
        return kPermanentCasterClassesMask;
    }

    switch (effect) {
        case SpellEffectTag::Heal:
        case SpellEffectTag::CureStatus:
        case SpellEffectTag::TurnUndead:
            return level <= 2 ? (kDivineClassesMask | class_bit(CharacterClass::Fighter)) : kDivineClassesMask;

        case SpellEffectTag::Light:
        case SpellEffectTag::Feather:
        case SpellEffectTag::Detect:
            return level <= 2 ? kAllClassesMask : kAllCasterClassesMask;

        case SpellEffectTag::Shield:
        case SpellEffectTag::Invisibility:
        case SpellEffectTag::Teleport:
            return kAllCasterClassesMask;

        case SpellEffectTag::Damage:
        case SpellEffectTag::Paralyze:
            return level <= 4
                       ? (kArcaneClassesMask | class_bit(CharacterClass::Priest) | class_bit(CharacterClass::Worshiper))
                       : (kArcaneClassesMask | class_bit(CharacterClass::Priest));

        default:
            return kAllCasterClassesMask;
    }
}

void upsert_active_effect(std::vector<ActiveSpellEffect>& active_effects, const ActiveSpellEffect& incoming) {
    for (auto& existing : active_effects) {
        if (existing.spell_id == incoming.spell_id) {
            existing.magnitude = std::max(existing.magnitude, incoming.magnitude);
            if (incoming.remaining_turns < 0 || existing.remaining_turns < 0) {
                existing.remaining_turns = -1;
            } else {
                existing.remaining_turns = std::max(existing.remaining_turns, incoming.remaining_turns);
            }
            return;
        }
    }
    active_effects.push_back(incoming);
}

} // namespace

const char* spell_category_name(SpellCategory category) {
    switch (category) {
        case SpellCategory::Preparation: return "Preparation";
        case SpellCategory::Battle:      return "Battle";
        case SpellCategory::Permanent:   return "Permanent";
        default:                         return "Unknown";
    }
}

const char* spell_effect_tag_name(SpellEffectTag tag) {
    switch (tag) {
        case SpellEffectTag::Heal:          return "Heal";
        case SpellEffectTag::Damage:        return "Damage";
        case SpellEffectTag::Shield:        return "Shield";
        case SpellEffectTag::Invisibility:  return "Invisibility";
        case SpellEffectTag::Feather:       return "Feather";
        case SpellEffectTag::Light:         return "Light";
        case SpellEffectTag::BodyArmor:     return "BodyArmor";
        case SpellEffectTag::EnchantWeapon: return "EnchantWeapon";
        case SpellEffectTag::EnchantArmor:  return "EnchantArmor";
        case SpellEffectTag::EnchantRing:   return "EnchantRing";
        case SpellEffectTag::AntiMagicRing: return "AntiMagicRing";
        case SpellEffectTag::ExtraHP:       return "ExtraHP";
        case SpellEffectTag::Youth:         return "Youth";
        case SpellEffectTag::WriteScroll:   return "WriteScroll";
        case SpellEffectTag::EnchantWand:   return "EnchantWand";
        case SpellEffectTag::CureStatus:    return "CureStatus";
        case SpellEffectTag::Teleport:      return "Teleport";
        case SpellEffectTag::Detect:        return "Detect";
        case SpellEffectTag::Paralyze:      return "Paralyze";
        case SpellEffectTag::TurnUndead:    return "TurnUndead";
        default:                            return "Unknown";
    }
}

void SpellSystem::load_from_entries(const std::vector<SpellEntry>& entries) {
    spells_.clear();
    spells_.reserve(entries.size());

    for (size_t i = 0; i < entries.size(); ++i) {
        const auto& entry = entries[i];
        const std::string name_lower = to_lower(entry.name);
        const std::string desc_lower = to_lower(entry.description);

        SpellDef def;
        def.id = static_cast<int>(i) + 1;
        def.name = entry.name;
        def.description = entry.description;

        classify_spell(name_lower, desc_lower, def.category, def.effect);
        def.level = estimate_spell_level(name_lower, desc_lower, def.category, def.effect, i, entries.size());
        def.allowed_classes_mask = determine_allowed_classes(def.category, def.effect, def.level);

        switch (def.category) {
            case SpellCategory::Preparation:
                def.sp_cost = std::max(1, def.level * 2);
                def.permanent_sp_cost = 0;
                def.power = (def.effect == SpellEffectTag::Heal) ? (8 + def.level * 6) : (2 + def.level * 2);
                def.duration_turns = (def.effect == SpellEffectTag::Heal ||
                                      def.effect == SpellEffectTag::CureStatus ||
                                      def.effect == SpellEffectTag::Teleport)
                                         ? 0
                                         : (10 + def.level * 5);
                break;

            case SpellCategory::Battle:
                def.sp_cost = std::max(2, def.level * 2 + 1);
                def.permanent_sp_cost = 0;
                def.power = 6 + def.level * 7;
                def.duration_turns = (def.effect == SpellEffectTag::Paralyze) ? (2 + def.level / 3) : 0;
                break;

            case SpellCategory::Permanent:
                def.sp_cost = std::max(4, def.level * 3);
                def.permanent_sp_cost = std::max(1, 1 + def.level / 4);
                def.power = (def.effect == SpellEffectTag::ExtraHP) ? (5 + def.level * 2) : std::max(1, def.level / 3);
                def.duration_turns = -1;
                break;
        }

        spells_.push_back(std::move(def));
    }
}

const SpellDef* SpellSystem::find_spell(int id) const {
    for (const auto& s : spells_) {
        if (s.id == id) {
            return &s;
        }
    }
    return nullptr;
}

const SpellDef* SpellSystem::find_spell_by_name(const std::string& name) const {
    const std::string target = to_lower(name);
    for (const auto& s : spells_) {
        if (to_lower(s.name) == target) {
            return &s;
        }
    }
    return nullptr;
}

std::vector<const SpellDef*> SpellSystem::spells_by_category(SpellCategory category) const {
    std::vector<const SpellDef*> out;
    for (const auto& s : spells_) {
        if (s.category == category) {
            out.push_back(&s);
        }
    }
    return out;
}

std::vector<const SpellDef*> SpellSystem::castable_spells(const Character& caster) const {
    std::vector<const SpellDef*> out;
    for (const auto& s : spells_) {
        if (can_cast(caster, s)) {
            out.push_back(&s);
        }
    }
    return out;
}

bool SpellSystem::can_cast(const Character& caster, const SpellDef& spell) const {
    if (caster.hp <= 0) {
        return false;
    }
    if ((spell.allowed_classes_mask & class_bit(caster.char_class)) == 0) {
        return false;
    }
    if (caster.level + 1 < spell.level) {
        return false;
    }
    if (caster.sp < spell.sp_cost) {
        return false;
    }
    if (spell.category == SpellCategory::Permanent) {
        if (spell.permanent_sp_cost <= 0 || caster.max_sp <= spell.permanent_sp_cost) {
            return false;
        }
    }
    return true;
}

SpellCastResult SpellSystem::cast_prep_spell(
    Character& caster,
    const SpellDef& spell,
    std::vector<ActiveSpellEffect>& active_effects) const {
    SpellCastResult res;
    if (spell.category != SpellCategory::Preparation) {
        res.message = spell.name + " is not a preparation spell.";
        return res;
    }
    if (!can_cast(caster, spell)) {
        res.message = "Cannot cast " + spell.name + ".";
        return res;
    }

    caster.sp -= spell.sp_cost;
    res.success = true;
    res.sp_spent = spell.sp_cost;

    switch (spell.effect) {
        case SpellEffectTag::Heal: {
            const int heal_amount = std::max(1, spell.power + caster.stats.wiz / 4);
            const int before = caster.hp;
            caster.hp = std::min(caster.max_hp, caster.hp + heal_amount);
            res.hp_healed = caster.hp - before;
            res.message = "Cast " + spell.name + " (+" + std::to_string(res.hp_healed) + " HP).";
            break;
        }
        case SpellEffectTag::CureStatus:
            res.status_cured = true;
            res.message = "Cast " + spell.name + " (status cured).";
            break;

        case SpellEffectTag::Teleport:
            res.teleported = true;
            res.message = "Cast " + spell.name + ".";
            break;

        default: {
            ActiveSpellEffect effect;
            effect.spell_id = spell.id;
            effect.name = spell.name;
            effect.effect = spell.effect;
            effect.remaining_turns = std::max(1, spell.duration_turns);
            effect.magnitude = std::max(1, spell.power + caster.stats.intel / 6);
            upsert_active_effect(active_effects, effect);
            res.bonus_granted = effect.magnitude;
            res.message = "Cast " + spell.name + " (" + std::to_string(effect.remaining_turns) + " turns).";
            break;
        }
    }

    return res;
}

SpellCastResult SpellSystem::cast_battle_spell(
    Character& caster,
    const SpellDef& spell,
    int target_magic_resist,
    uint32_t rng_seed) const {
    SpellCastResult res;
    if (spell.category != SpellCategory::Battle) {
        res.message = spell.name + " is not a battle spell.";
        return res;
    }
    if (!can_cast(caster, spell)) {
        res.message = "Cannot cast " + spell.name + ".";
        return res;
    }

    caster.sp -= spell.sp_cost;
    res.success = true;
    res.sp_spent = spell.sp_cost;

    std::mt19937 rng(rng_seed);
    const int resist = std::clamp(target_magic_resist, 0, 90);
    const int caster_stat = (caster.stats.intel + caster.stats.wiz) / 2;

    if (spell.effect == SpellEffectTag::Paralyze) {
        std::uniform_int_distribution<int> roll(1, 100);
        const int chance = std::clamp(45 + spell.level * 3 + caster_stat / 2 - resist, 5, 95);
        res.target_paralyzed = (roll(rng) <= chance);
        res.message = res.target_paralyzed
                          ? (spell.name + " paralyzes the target!")
                          : (spell.name + " was resisted.");
        return res;
    }

    if (spell.effect == SpellEffectTag::TurnUndead) {
        std::uniform_int_distribution<int> roll(1, 100);
        const int chance = std::clamp(50 + spell.level * 4 + caster.stats.wiz / 2 - resist, 5, 95);
        res.undead_turned = (roll(rng) <= chance);
        if (res.undead_turned) {
            res.damage_dealt = std::max(1, spell.power + caster.stats.wiz / 3);
            res.message = spell.name + " turns the undead (" + std::to_string(res.damage_dealt) + " dmg)!";
        } else {
            res.message = spell.name + " failed to turn the target.";
        }
        return res;
    }

    // Standard offensive Damage spell
    const int base_min = std::max(1, spell.power / 2);
    const int base_max = std::max(base_min, spell.power + caster_stat / 3);
    std::uniform_int_distribution<int> dmg_dist(base_min, base_max);
    const int raw_damage = dmg_dist(rng);
    const int mitigated = std::max(1, (raw_damage * (100 - resist)) / 100);

    res.damage_dealt = mitigated;
    res.message = spell.name + " deals " + std::to_string(res.damage_dealt) + " damage!";
    return res;
}

SpellCastResult SpellSystem::cast_permanent_spell(
    Character& caster,
    const SpellDef& spell,
    InventoryItem* target_item,
    std::vector<ActiveSpellEffect>* active_effects) const {
    SpellCastResult res;
    if (spell.category != SpellCategory::Permanent) {
        res.message = spell.name + " is not a permanent spell.";
        return res;
    }
    if (!can_cast(caster, spell)) {
        res.message = "Cannot cast " + spell.name + ".";
        return res;
    }

    // Validate item target before deducting SP/max_sp
    auto requires_kind = [&](ItemKind expected) -> bool {
        return target_item != nullptr && target_item->kind == expected;
    };

    if (spell.effect == SpellEffectTag::EnchantWeapon && !requires_kind(ItemKind::Weapon)) {
        res.message = spell.name + " requires a weapon target.";
        return res;
    }
    if (spell.effect == SpellEffectTag::EnchantArmor && !requires_kind(ItemKind::Armor)) {
        res.message = spell.name + " requires an armor target.";
        return res;
    }
    if (spell.effect == SpellEffectTag::EnchantRing && !requires_kind(ItemKind::Ring)) {
        res.message = spell.name + " requires a ring target.";
        return res;
    }
    if (spell.effect == SpellEffectTag::AntiMagicRing && !requires_kind(ItemKind::AntiMagicRing)) {
        res.message = spell.name + " requires an anti-magic ring target.";
        return res;
    }
    if (spell.effect == SpellEffectTag::EnchantWand && !requires_kind(ItemKind::Wand)) {
        res.message = spell.name + " requires a wand target.";
        return res;
    }

    caster.sp -= spell.sp_cost;
    caster.max_sp -= spell.permanent_sp_cost;
    if (caster.sp > caster.max_sp) {
        caster.sp = caster.max_sp;
    }

    res.success = true;
    res.sp_spent = spell.sp_cost;
    res.permanent_sp_spent = spell.permanent_sp_cost;

    switch (spell.effect) {
        case SpellEffectTag::ExtraHP:
            caster.max_hp += spell.power;
            caster.hp += spell.power;
            res.bonus_granted = spell.power;
            res.hp_healed = spell.power;
            res.message = spell.name + " permanently grants +" + std::to_string(spell.power) + " max HP.";
            break;

        case SpellEffectTag::Youth:
            res.bonus_granted = std::max(1, spell.power);
            res.message = spell.name + " restores youth (-" + std::to_string(res.bonus_granted) + " years).";
            break;

        case SpellEffectTag::WriteScroll:
            res.bonus_granted = 1;
            res.message = spell.name + " inscribes a magical scroll.";
            break;

        case SpellEffectTag::EnchantWeapon:
        case SpellEffectTag::EnchantArmor:
        case SpellEffectTag::EnchantRing:
        case SpellEffectTag::AntiMagicRing: {
            const int prev_bonus = target_item->magic_bonus;
            target_item->magic_bonus = std::min(5, target_item->magic_bonus + 1);
            res.bonus_granted = target_item->magic_bonus - prev_bonus;
            if (spell.effect == SpellEffectTag::EnchantWeapon) {
                const WeaponDef upgraded = make_enchanted_weapon(target_item->def_id, target_item->magic_bonus);
                target_item->name = upgraded.name;
                target_item->value_jp = upgraded.value_jp;
            } else if (spell.effect == SpellEffectTag::EnchantArmor) {
                const ArmorDef upgraded = make_enchanted_armor(target_item->def_id, target_item->magic_bonus);
                target_item->name = upgraded.name;
                target_item->value_jp = upgraded.value_jp;
                target_item->weight = upgraded.weight;
            } else {
                const bool anti = (spell.effect == SpellEffectTag::AntiMagicRing);
                const InventoryItem upgraded = make_ring_item(target_item->magic_bonus, anti);
                target_item->name = upgraded.name;
                target_item->value_jp = upgraded.value_jp;
            }
            res.message = spell.name + " enchants " + target_item->name + ".";
            break;
        }

        case SpellEffectTag::EnchantWand: {
            const int added_charges = std::max(1, spell.power);
            target_item->charges += added_charges;
            res.bonus_granted = added_charges;
            res.message = spell.name + " adds " + std::to_string(added_charges) + " charges to " + target_item->name + ".";
            break;
        }

        default: {
            res.bonus_granted = std::max(1, spell.power);
            if (active_effects != nullptr) {
                ActiveSpellEffect effect;
                effect.spell_id = spell.id;
                effect.name = spell.name;
                effect.effect = spell.effect;
                effect.remaining_turns = -1; // Permanent
                effect.magnitude = res.bonus_granted;
                upsert_active_effect(*active_effects, effect);
            }
            res.message = spell.name + " permanently imbues your body.";
            break;
        }
    }

    return res;
}

void SpellSystem::tick_turn(std::vector<ActiveSpellEffect>& active_effects) {
    for (auto& eff : active_effects) {
        if (eff.remaining_turns > 0) {
            --eff.remaining_turns;
        }
    }
    active_effects.erase(
        std::remove_if(active_effects.begin(), active_effects.end(), [](const ActiveSpellEffect& eff) {
            return eff.remaining_turns == 0;
        }),
        active_effects.end());
}

} // namespace openmoraffs
