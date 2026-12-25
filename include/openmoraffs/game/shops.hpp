#pragma once

#include "openmoraffs/game/character.hpp"
#include "openmoraffs/game/combat.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace openmoraffs {

enum class ShopType : uint8_t {
    Store = 0,
    Bank,
    Inn,
    Temple,
    Armoury,
    Weaponry,
};

struct ShopListing {
    std::string name;
    int price_jp = 0;
    int item_kind = 0; // 0 = Weapon, 1 = Armor, 2 = Supply, 3 = Magic/Scroll/Ring
    int def_id = 0;
    int magic_bonus = 0;
    std::string description;
};

class ShopSystem {
public:
    static const char* shop_name(ShopType type);
    static const char* shop_pic_filename(ShopType type);

    // Returns authentic buyable items for the given shop type and town tier (1..5+).
    static std::vector<ShopListing> listings_for(ShopType type, int town_tier = 1);

    // Rests at the Inn: restores full HP & SP if player can pay the lodging fee in JP.
    static std::string inn_rest(Character& player, int& jewel_pieces);

    // Temple services:
    //   0 = Heal wounds
    //   1 = Cure Poison & Disease (and paralysis/blindness)
    //   2 = Restore Drained Level
    //   3 = Blessing (temporary shield & body armor bonus)
    static std::string temple_service(
        Character& player,
        StatusEffects& status,
        int& jewel_pieces,
        int service_id);

    // Exchanges Copper (200:1 JP), Silver (12:1 JP), and Gold (1:2 JP) into Jewel Pieces.
    static std::string bank_exchange_stones(
        int& copper,
        int& silver,
        int& gold,
        int& jewel_pieces);

    // Deposits Jewel Pieces into the player's bank balance.
    static std::string bank_deposit(int& jewel_pieces, int& bank_balance, int amount);

    // Withdraws Jewel Pieces from the player's bank balance.
    static std::string bank_withdraw(int& jewel_pieces, int& bank_balance, int amount);
};

} // namespace openmoraffs
