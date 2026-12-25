#include "openmoraffs/game/shops.hpp"

#include <algorithm>
#include <sstream>

namespace openmoraffs {

const char* ShopSystem::shop_name(ShopType type) {
    switch (type) {
        case ShopType::Store:    return "GENERAL STORE";
        case ShopType::Bank:     return "TOWN BANK";
        case ShopType::Inn:      return "THE INN";
        case ShopType::Temple:   return "TEMPLE OF HEALING";
        case ShopType::Armoury:  return "THE ARMOURY";
        case ShopType::Weaponry: return "THE WEAPONRY";
        default:                 return "SHOP";
    }
}

const char* ShopSystem::shop_pic_filename(ShopType type) {
    switch (type) {
        case ShopType::Store:    return "STORE.PIC";
        case ShopType::Bank:     return "BANK.PIC";
        case ShopType::Inn:      return "INN.PIC";
        case ShopType::Temple:   return "TEMPLE.PIC";
        case ShopType::Armoury:  return "ARMOURY.PIC";
        case ShopType::Weaponry: return "WEAPONRY.PIC";
        default:                 return "STORE.PIC";
    }
}

std::vector<ShopListing> ShopSystem::listings_for(ShopType type, int town_tier) {
    const int tier = std::clamp(town_tier, 1, 10);
    std::vector<ShopListing> items;

    switch (type) {
        case ShopType::Weaponry: {
            items.push_back({"CLUB",           4, 0, 1, 0, "SIMPLE WOODEN CLUB (2-5 DMG)"});
            items.push_back({"DAGGER",         8, 0, 2, 0, "FAST BLADE (2-6 DMG, HIGH SPEED)"});
            items.push_back({"MACE",          18, 0, 3, 0, "HEAVY IRON MACE (3-8 DMG)"});
            items.push_back({"SHORT SWORD",   30, 0, 4, 0, "BALANCED BLADE (4-10 DMG)"});
            items.push_back({"BROAD SWORD",   65, 0, 5, 0, "STURDY STEEL SWORD (5-13 DMG)"});
            items.push_back({"BATTLE AXE",   110, 0, 6, 0, "HEAVY CLEAVING AXE (7-16 DMG)"});
            if (tier >= 2) {
                items.push_back({"HALBERD",      180, 0, 7, 0, "LONG POLEARM (9-20 DMG)"});
                items.push_back({"SWORD +1",     260, 0, 5, 1, "ENCHANTED BROAD SWORD (+1)"});
            }
            if (tier >= 3) {
                items.push_back({"BATTLE AXE +2", 520, 0, 6, 2, "MAGICAL CLEAVING AXE (+2)"});
                items.push_back({"HALBERD +2",    740, 0, 7, 2, "ENCHANTED POLEARM (+2)"});
            }
            if (tier >= 4) {
                items.push_back({"RUNE SWORD +3", 1400, 0, 8, 3, "MASTERWORK RUNE BLADE (+3)"});
            }
            break;
        }
        case ShopType::Armoury: {
            items.push_back({"LEATHER ARMOR",   12, 1, 1, 0, "LIGHT PROTECTION (AC 2, LOW WEIGHT)"});
            items.push_back({"STUDDED LEATHER", 28, 1, 2, 0, "REINFORCED LEATHER (AC 4)"});
            items.push_back({"CHAIN MAIL",      60, 1, 3, 0, "INTERLOCKED RINGS (AC 6)"});
            items.push_back({"SCALE MAIL",     115, 1, 4, 0, "OVERLAPPING SCALES (AC 8)"});
            items.push_back({"PLATE MAIL",     220, 1, 5, 0, "HEAVY STEEL PLATE (AC 11)"});
            if (tier >= 2) {
                items.push_back({"FIELD PLATE",    400, 1, 6, 0, "MASTERWORK PLATE (AC 14)"});
                items.push_back({"CHAIN MAIL +1",  320, 1, 3, 1, "ENCHANTED CHAIN MAIL (+1)"});
            }
            if (tier >= 3) {
                items.push_back({"PLATE MAIL +2",  820, 1, 5, 2, "ENCHANTED PLATE MAIL (+2)"});
                items.push_back({"TITANIUM ARMOR", 1250, 1, 7, 0, "EXOTIC LIGHT PLATE (AC 17)"});
            }
            if (tier >= 4) {
                items.push_back({"TITANIUM +3",    2400, 1, 7, 3, "LEGENDARY TITANIUM PLATE (+3)"});
            }
            break;
        }
        case ShopType::Store: {
            // Moraff's World General Store sells core weapons, armor, supplies, and magic items.
            items.push_back({"TORCH",            2, 2, 10, 0, "LIGHTS DARK DUNGEON CORRIDORS"});
            items.push_back({"HEALING POTION",  15, 2, 11, 0, "RESTORES HEALTH IN THE DUNGEON"});
            items.push_back({"ANTIDOTE",        18, 2, 12, 0, "CURES POISON IMMEDIATELY"});
            items.push_back({"DAGGER",           9, 0,  2, 0, "RELIABLE SIDEARM"});
            items.push_back({"LEATHER ARMOR",   14, 1,  1, 0, "BASIC DUNGEON ARMOR"});
            items.push_back({"SHORT SWORD",     32, 0,  4, 0, "DEPENDABLE IRON BLADE"});
            items.push_back({"CHAIN MAIL",      65, 1,  3, 0, "SOLID RING ARMOR"});
            items.push_back({"LIGHT SCROLL",    20, 3, 20, 0, "SINGLE-USE MAGICAL LIGHT"});
            if (tier >= 2) {
                items.push_back({"SHIELD SCROLL",    45, 3, 21, 1, "TEMPORARY MAGICAL SHIELD"});
                items.push_back({"RING OF PROTECT", 190, 3, 22, 1, "ADDS +1 TO ARMOR CLASS"});
            }
            if (tier >= 3) {
                items.push_back({"WAND OF SPARKS",  340, 3, 23, 2, "CHARGED OFFENSIVE WAND"});
                items.push_back({"ANTI-MAGIC RING", 650, 3, 24, 2, "GUARDS AGAINST SPELLS"});
            }
            break;
        }
        case ShopType::Temple: {
            items.push_back({"HEAL WOUNDS",          5, 2, 0, 0, "RESTORES FULL HEALTH POINTS"});
            items.push_back({"CURE POISON/DISEASE", 12, 2, 1, 0, "REMOVES POISON, DISEASE, PARALYSIS"});
            items.push_back({"RESTORE LEVEL",       50, 2, 2, 0, "RESTORES A DRAINED LEVEL"});
            items.push_back({"TEMPLE BLESSING",     25, 2, 3, 0, "GRANTS SHIELD & BODY ARMOR BONUS"});
            break;
        }
        case ShopType::Inn: {
            items.push_back({"NIGHT'S LODGING",      3, 2, 0, 0, "FULL REST FOR HP AND SP"});
            break;
        }
        case ShopType::Bank: {
            // Bank provides exchange, deposit, and withdrawal services rather than goods.
            break;
        }
    }

    return items;
}

std::string ShopSystem::inn_rest(Character& player, int& jewel_pieces) {
    const int cost = std::max(1, 2 + player.level);
    if (jewel_pieces < cost) {
        return "THE INNKEEPER NEEDS " + std::to_string(cost) +
               " JP FOR A ROOM. YOU ONLY HAVE " + std::to_string(jewel_pieces) + " JP.";
    }

    jewel_pieces -= cost;
    player.hp = player.max_hp;
    player.sp = player.max_sp;
    return "YOU REST SOUNDLY AT THE INN FOR " + std::to_string(cost) +
           " JP. HP AND SP FULLY RESTORED!";
}

std::string ShopSystem::temple_service(
    Character& player,
    StatusEffects& status,
    int& jewel_pieces,
    int service_id) {
    switch (service_id) {
        case 0: { // Heal
            const int missing_hp = std::max(0, player.max_hp - player.hp);
            if (missing_hp == 0) {
                return "THE PRIEST SMILES: YOU ARE ALREADY AT FULL HEALTH.";
            }
            const int cost = std::max(3, missing_hp / 4 + 2);
            if (jewel_pieces < cost) {
                return "HEALING REQUIRES A DONATION OF " + std::to_string(cost) + " JP.";
            }
            jewel_pieces -= cost;
            player.hp = player.max_hp;
            return "THE TEMPLE HEALS YOUR WOUNDS FOR " + std::to_string(cost) + " JP.";
        }
        case 1: { // Cure Poison / Disease / Paralysis / Blindness
            const bool afflicted = status.poisoned || status.diseased
                                || status.paralyzed_turns > 0 || status.blind_turns > 0;
            if (!afflicted) {
                return "YOU HAVE NO POISON OR DISEASE TO CURE.";
            }
            const int cost = 12;
            if (jewel_pieces < cost) {
                return "PURIFICATION REQUIRES A DONATION OF " + std::to_string(cost) + " JP.";
            }
            jewel_pieces -= cost;
            status.poisoned = false;
            status.diseased = false;
            status.paralyzed_turns = 0;
            status.blind_turns = 0;
            return "THE TEMPLE PURIFIES YOUR BODY FOR " + std::to_string(cost) + " JP!";
        }
        case 2: { // Restore Drained Level
            if (status.drained_levels <= 0) {
                return "YOUR SPIRIT IS WHOLE; NO DRAINED LEVELS TO RESTORE.";
            }
            const int cost = 50;
            if (jewel_pieces < cost) {
                return "RESTORATION REQUIRES A DONATION OF " + std::to_string(cost) + " JP.";
            }
            jewel_pieces -= cost;
            status.drained_levels -= 1;
            player.level += 1;
            player.max_hp += 6;
            player.hp = std::min(player.max_hp, player.hp + 6);
            return "THE TEMPLE RESTORES YOUR LOST LEVEL FOR " + std::to_string(cost) + " JP!";
        }
        case 3: { // Blessing
            const int cost = 25;
            if (jewel_pieces < cost) {
                return "A TEMPLE BLESSING REQUIRES " + std::to_string(cost) + " JP.";
            }
            jewel_pieces -= cost;
            status.shield_bonus = std::max(status.shield_bonus, 3);
            status.body_armor_bonus = std::max(status.body_armor_bonus, 2);
            return "THE TEMPLE BLESSES YOU WITH DIVINE PROTECTION FOR " + std::to_string(cost) + " JP!";
        }
        default:
            return "UNKNOWN TEMPLE SERVICE.";
    }
}

std::string ShopSystem::bank_exchange_stones(
    int& copper,
    int& silver,
    int& gold,
    int& jewel_pieces) {
    constexpr int kCopperPerJp = 200;
    constexpr int kSilverPerJp = 12;
    constexpr int kJpPerGold = 2;

    int gained_jp = 0;

    if (copper >= kCopperPerJp) {
        const int from_copper = copper / kCopperPerJp;
        copper %= kCopperPerJp;
        gained_jp += from_copper;
    }
    if (silver >= kSilverPerJp) {
        const int from_silver = silver / kSilverPerJp;
        silver %= kSilverPerJp;
        gained_jp += from_silver;
    }
    if (gold > 0) {
        const int from_gold = gold * kJpPerGold;
        gold = 0;
        gained_jp += from_gold;
    }

    if (gained_jp <= 0) {
        return "NOT ENOUGH STONES TO EXCHANGE FOR A JEWEL PIECE (200 COPPER OR 12 SILVER = 1 JP).";
    }

    jewel_pieces += gained_jp;
    std::ostringstream oss;
    oss << "EXCHANGED STONES FOR " << gained_jp << " JEWEL PIECES. YOU NOW HOLD "
        << jewel_pieces << " JP.";
    return oss.str();
}

std::string ShopSystem::bank_deposit(int& jewel_pieces, int& bank_balance, int amount) {
    if (amount <= 0) {
        return "ENTER A POSITIVE AMOUNT TO DEPOSIT.";
    }
    if (amount > jewel_pieces) {
        return "YOU ONLY HAVE " + std::to_string(jewel_pieces) + " JP TO DEPOSIT.";
    }
    jewel_pieces -= amount;
    bank_balance += amount;
    return "DEPOSITED " + std::to_string(amount) + " JP. BANK BALANCE: " +
           std::to_string(bank_balance) + " JP.";
}

std::string ShopSystem::bank_withdraw(int& jewel_pieces, int& bank_balance, int amount) {
    if (amount <= 0) {
        return "ENTER A POSITIVE AMOUNT TO WITHDRAW.";
    }
    if (amount > bank_balance) {
        return "INSUFFICIENT BANK BALANCE (" + std::to_string(bank_balance) + " JP AVAILABLE).";
    }
    bank_balance -= amount;
    jewel_pieces += amount;
    return "WITHDREW " + std::to_string(amount) + " JP. BANK BALANCE: " +
           std::to_string(bank_balance) + " JP.";
}

} // namespace openmoraffs
