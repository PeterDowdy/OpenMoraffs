#include "openmoraffs/game/persistence.hpp"

#include <algorithm>
#include <cctype>
#include <charconv>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <system_error>
#include <unordered_map>

namespace openmoraffs {

namespace {

std::string trim(const std::string& s) {
    size_t start = 0;
    while (start < s.size() && std::isspace(static_cast<unsigned char>(s[start]))) {
        ++start;
    }
    size_t end = s.size();
    while (end > start && std::isspace(static_cast<unsigned char>(s[end - 1]))) {
        --end;
    }
    return s.substr(start, end - start);
}

std::string escape_value(const std::string& s) {
    std::string out;
    out.reserve(s.size());
    for (char c : s) {
        switch (c) {
            case '\\': out += "\\\\"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            default:   out.push_back(c); break;
        }
    }
    return out;
}

std::string unescape_value(const std::string& s) {
    std::string out;
    out.reserve(s.size());
    for (size_t i = 0; i < s.size(); ++i) {
        if (s[i] == '\\' && i + 1 < s.size()) {
            const char next = s[++i];
            switch (next) {
                case 'n':  out.push_back('\n'); break;
                case 'r':  out.push_back('\r'); break;
                case '\\': out.push_back('\\'); break;
                default:   out.push_back(next); break;
            }
        } else {
            out.push_back(s[i]);
        }
    }
    return out;
}

using KvMap = std::unordered_map<std::string, std::string>;

bool parse_kv_file(const std::filesystem::path& path, KvMap& out) {
    std::ifstream in(path);
    if (!in.is_open()) {
        return false;
    }
    std::string line;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        const std::string trimmed = trim(line);
        if (trimmed.empty() || trimmed[0] == '#' || trimmed[0] == ';') {
            continue;
        }
        const size_t eq = trimmed.find('=');
        if (eq == std::string::npos) {
            continue;
        }
        const std::string key = trim(trimmed.substr(0, eq));
        const std::string val = unescape_value(trim(trimmed.substr(eq + 1)));
        if (!key.empty()) {
            out[key] = val;
        }
    }
    return true;
}

int get_int(const KvMap& kv, const std::string& key, int fallback) {
    const auto it = kv.find(key);
    if (it == kv.end() || it->second.empty()) {
        return fallback;
    }
    int value = fallback;
    const auto* first = it->second.data();
    const auto* last = first + it->second.size();
    const auto [ptr, ec] = std::from_chars(first, last, value);
    if (ec != std::errc{} || ptr != last) {
        return fallback;
    }
    return value;
}

float get_float(const KvMap& kv, const std::string& key, float fallback) {
    const auto it = kv.find(key);
    if (it == kv.end() || it->second.empty()) {
        return fallback;
    }
    try {
        size_t pos = 0;
        const float v = std::stof(it->second, &pos);
        return (pos == it->second.size()) ? v : fallback;
    } catch (...) {
        return fallback;
    }
}

bool get_bool(const KvMap& kv, const std::string& key, bool fallback) {
    const auto it = kv.find(key);
    if (it == kv.end()) {
        return fallback;
    }
    std::string v = it->second;
    std::transform(v.begin(), v.end(), v.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    if (v == "1" || v == "true" || v == "yes" || v == "on") {
        return true;
    }
    if (v == "0" || v == "false" || v == "no" || v == "off") {
        return false;
    }
    return fallback;
}

std::string get_string(const KvMap& kv, const std::string& key, const std::string& fallback = {}) {
    const auto it = kv.find(key);
    return (it != kv.end()) ? it->second : fallback;
}

std::string encode_hex(const std::vector<uint8_t>& bytes) {
    static constexpr char kHex[] = "0123456789abcdef";
    std::string out;
    out.reserve(bytes.size() * 2);
    for (uint8_t b : bytes) {
        out.push_back(kHex[(b >> 4) & 0x0F]);
        out.push_back(kHex[b & 0x0F]);
    }
    return out;
}

int hex_nibble(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return 10 + (c - 'a');
    if (c >= 'A' && c <= 'F') return 10 + (c - 'A');
    return -1;
}

std::vector<uint8_t> decode_hex(const std::string& hex) {
    std::vector<uint8_t> out;
    if (hex.size() < 2) {
        return out;
    }
    out.reserve(hex.size() / 2);
    for (size_t i = 0; i + 1 < hex.size(); i += 2) {
        const int hi = hex_nibble(hex[i]);
        const int lo = hex_nibble(hex[i + 1]);
        if (hi < 0 || lo < 0) {
            return {};
        }
        out.push_back(static_cast<uint8_t>((hi << 4) | lo));
    }
    return out;
}

std::string encode_int_list(const std::vector<int>& values) {
    std::ostringstream oss;
    for (size_t i = 0; i < values.size(); ++i) {
        if (i > 0) oss << ',';
        oss << values[i];
    }
    return oss.str();
}

std::vector<int> decode_int_list(const std::string& s) {
    std::vector<int> out;
    if (s.empty()) {
        return out;
    }
    size_t start = 0;
    while (start < s.size()) {
        size_t comma = s.find(',', start);
        if (comma == std::string::npos) {
            comma = s.size();
        }
        const std::string token = trim(s.substr(start, comma - start));
        if (!token.empty()) {
            int v = 0;
            const auto [ptr, ec] = std::from_chars(token.data(), token.data() + token.size(), v);
            if (ec == std::errc{} && ptr == token.data() + token.size()) {
                out.push_back(v);
            }
        }
        start = comma + 1;
    }
    return out;
}

std::string encode_dug_cells(const std::vector<std::tuple<int, int, int>>& cells) {
    std::ostringstream oss;
    for (size_t i = 0; i < cells.size(); ++i) {
        if (i > 0) oss << ';';
        oss << std::get<0>(cells[i]) << ','
            << std::get<1>(cells[i]) << ','
            << std::get<2>(cells[i]);
    }
    return oss.str();
}

std::vector<std::tuple<int, int, int>> decode_dug_cells(const std::string& s) {
    std::vector<std::tuple<int, int, int>> out;
    if (s.empty()) {
        return out;
    }
    size_t start = 0;
    while (start < s.size()) {
        size_t semi = s.find(';', start);
        if (semi == std::string::npos) {
            semi = s.size();
        }
        const std::string token = trim(s.substr(start, semi - start));
        const auto coords = decode_int_list(token);
        if (coords.size() == 3) {
            out.emplace_back(coords[0], coords[1], coords[2]);
        }
        start = semi + 1;
    }
    return out;
}

bool ensure_parent_dir(const std::filesystem::path& path) {
    const auto parent = path.parent_path();
    if (parent.empty()) {
        return true;
    }
    std::error_code ec;
    std::filesystem::create_directories(parent, ec);
    return !ec;
}

constexpr size_t kMoraffWorldDosSaveSize = 2344;
constexpr size_t kDosOffsetName      = 0x0000;
constexpr size_t kDosMaxNameLen      = 31;
constexpr size_t kDosOffsetHpA       = 0x07AC;
constexpr size_t kDosOffsetMaxHpA    = 0x07AE;
constexpr size_t kDosOffsetHpB       = 0x0806;
constexpr size_t kDosOffsetMaxHpB    = 0x0808;
constexpr size_t kDosOffsetJewels    = 0x080A;
constexpr size_t kDosOffsetStats     = 0x0812; // 6 x uint16_t LE: STR, INT, WIZ, CON, DEX, LUCK

uint16_t read_le16(const std::vector<uint8_t>& buf, size_t offset) {
    return static_cast<uint16_t>(buf[offset]) |
           static_cast<uint16_t>(static_cast<uint16_t>(buf[offset + 1]) << 8);
}

uint16_t clamp_u16(int v) {
    return static_cast<uint16_t>(std::clamp(v, 0, 65535));
}

void write_le16(std::vector<uint8_t>& buf, size_t offset, uint16_t val) {
    buf[offset]     = static_cast<uint8_t>(val & 0xFFu);
    buf[offset + 1] = static_cast<uint8_t>((val >> 8) & 0xFFu);
}

std::string read_cstr_name(const std::vector<uint8_t>& buf, size_t offset, size_t max_len) {
    std::string raw;
    const size_t limit = std::min(buf.size(), offset + max_len);
    for (size_t i = offset; i < limit; ++i) {
        const uint8_t c = buf[i];
        if (c == 0) {
            break;
        }
        if (c >= 0x20 && c <= 0x7E) {
            raw.push_back(static_cast<char>(c));
        } else {
            return {};
        }
    }
    return trim(raw);
}

bool is_name_char(uint8_t c) {
    return std::isalnum(c) || c == ' ' || c == '-' || c == '_' || c == '\'';
}

std::string extract_dos_name(const std::vector<uint8_t>& buf, size_t& end_offset) {
    // Attempt 1: Pascal-style length-prefixed string at offset 0.
    if (buf.size() >= 2 && buf[0] >= 2 && buf[0] <= 24 && static_cast<size_t>(buf[0]) + 1 <= buf.size()) {
        const size_t len = buf[0];
        bool ok = true;
        int alpha_count = 0;
        for (size_t i = 0; i < len; ++i) {
            if (!is_name_char(buf[1 + i])) {
                ok = false;
                break;
            }
            if (std::isalpha(buf[1 + i])) {
                ++alpha_count;
            }
        }
        if (ok && alpha_count >= 2) {
            std::string name(reinterpret_cast<const char*>(buf.data() + 1), len);
            name = trim(name);
            if (name.size() >= 2) {
                end_offset = 1 + len;
                return name;
            }
        }
    }

    // Attempt 2: Scan first 64 bytes for a contiguous printable ASCII name.
    const size_t scan_limit = std::min<size_t>(buf.size(), 64);
    for (size_t i = 0; i < scan_limit; ++i) {
        if (!std::isalpha(buf[i])) {
            continue;
        }
        size_t j = i;
        int alpha_count = 0;
        while (j < scan_limit && (j - i) < 24 && is_name_char(buf[j])) {
            if (std::isalpha(buf[j])) {
                ++alpha_count;
            }
            ++j;
        }
        if (alpha_count >= 2 && (j - i) >= 2) {
            // Check terminator or padding after name (NUL, space, or non-alpha).
            if (j == scan_limit || buf[j] == 0 || !is_name_char(buf[j])) {
                std::string name(reinterpret_cast<const char*>(buf.data() + i), j - i);
                name = trim(name);
                if (name.size() >= 2) {
                    end_offset = j;
                    return name;
                }
            }
        }
        i = j;
    }

    return {};
}

} // namespace

bool save_game(const std::filesystem::path& path, const SaveGameData& data) {
    if (!ensure_parent_dir(path)) {
        return false;
    }
    std::ofstream out(path, std::ios::trunc);
    if (!out.is_open()) {
        return false;
    }

    out << "# OpenMoraffs Save Game\n";
    out << "version=" << data.version << '\n';
    out << "game_id_name=" << escape_value(data.game_id_name) << '\n';

    out << "char.name=" << escape_value(data.character.name) << '\n';
    out << "char.race=" << static_cast<int>(data.character.race) << '\n';
    out << "char.class=" << static_cast<int>(data.character.char_class) << '\n';
    out << "char.str=" << data.character.stats.str << '\n';
    out << "char.intel=" << data.character.stats.intel << '\n';
    out << "char.wiz=" << data.character.stats.wiz << '\n';
    out << "char.con=" << data.character.stats.con << '\n';
    out << "char.dex=" << data.character.stats.dex << '\n';
    out << "char.luck=" << data.character.stats.luck << '\n';
    out << "char.level=" << data.character.level << '\n';
    out << "char.exp=" << data.character.exp << '\n';
    out << "char.hp=" << data.character.hp << '\n';
    out << "char.max_hp=" << data.character.max_hp << '\n';
    out << "char.sp=" << data.character.sp << '\n';
    out << "char.max_sp=" << data.character.max_sp << '\n';
    out << "char.jewel_pieces=" << data.character.jewel_pieces << '\n';

    out << "dungeon_level=" << data.dungeon_level << '\n';
    out << "px=" << data.px << '\n';
    out << "py=" << data.py << '\n';

    out << "in_wilderness=" << (data.in_wilderness ? 1 : 0) << '\n';
    out << "wx=" << data.wx << '\n';
    out << "wy=" << data.wy << '\n';

    out << "turns=" << data.turns << '\n';
    out << "age_days=" << data.age_days << '\n';

    out << "copper_stones=" << data.copper_stones << '\n';
    out << "silver_stones=" << data.silver_stones << '\n';
    out << "gold_stones=" << data.gold_stones << '\n';
    out << "bank_jewels=" << data.bank_jewels << '\n';

    out << "equipped_weapon_id=" << data.equipped_weapon_id << '\n';
    out << "equipped_armor_id=" << data.equipped_armor_id << '\n';
    out << "inventory_ids=" << encode_int_list(data.inventory_ids) << '\n';

    out << "explored_bits=" << encode_hex(data.explored_bits) << '\n';
    out << "dug_cells=" << encode_dug_cells(data.dug_cells) << '\n';

    out.flush();
    return out.good();
}

std::optional<SaveGameData> load_game(const std::filesystem::path& path) {
    KvMap kv;
    if (!parse_kv_file(path, kv)) {
        return std::nullopt;
    }
    if (kv.find("version") == kv.end()) {
        return std::nullopt;
    }

    SaveGameData data;
    data.version = get_int(kv, "version", 1);
    if (data.version <= 0) {
        return std::nullopt;
    }
    data.game_id_name = get_string(kv, "game_id_name");

    data.character.name = get_string(kv, "char.name", "HERO");
    const int race_val = get_int(kv, "char.race", static_cast<int>(Race::Ogre));
    if (race_val >= 0 && race_val < static_cast<int>(Race::Count)) {
        data.character.race = static_cast<Race>(race_val);
    }
    const int class_val = get_int(kv, "char.class", static_cast<int>(CharacterClass::Fighter));
    if (class_val >= 0 && class_val < static_cast<int>(CharacterClass::Count)) {
        data.character.char_class = static_cast<CharacterClass>(class_val);
    }

    data.character.stats.str   = get_int(kv, "char.str", 20);
    data.character.stats.intel = get_int(kv, "char.intel", 20);
    data.character.stats.wiz   = get_int(kv, "char.wiz", 20);
    data.character.stats.con   = get_int(kv, "char.con", 20);
    data.character.stats.dex   = get_int(kv, "char.dex", 20);
    data.character.stats.luck  = get_int(kv, "char.luck", 20);

    data.character.level        = get_int(kv, "char.level", 0);
    data.character.exp          = get_int(kv, "char.exp", 0);
    data.character.hp           = get_int(kv, "char.hp", 40);
    data.character.max_hp       = get_int(kv, "char.max_hp", 40);
    data.character.sp           = get_int(kv, "char.sp", 6);
    data.character.max_sp       = get_int(kv, "char.max_sp", 6);
    data.character.jewel_pieces = get_int(kv, "char.jewel_pieces", 0);

    data.dungeon_level = get_int(kv, "dungeon_level", 1);
    data.px = get_int(kv, "px", 0);
    data.py = get_int(kv, "py", 0);

    data.in_wilderness = get_bool(kv, "in_wilderness", false);
    data.wx = get_int(kv, "wx", 0);
    data.wy = get_int(kv, "wy", 0);

    data.turns = get_int(kv, "turns", 0);
    data.age_days = get_int(kv, "age_days", 0);

    data.copper_stones = get_int(kv, "copper_stones", 0);
    data.silver_stones = get_int(kv, "silver_stones", 0);
    data.gold_stones   = get_int(kv, "gold_stones", 0);
    data.bank_jewels   = get_int(kv, "bank_jewels", 0);

    data.equipped_weapon_id = get_int(kv, "equipped_weapon_id", -1);
    data.equipped_armor_id  = get_int(kv, "equipped_armor_id", -1);
    data.inventory_ids      = decode_int_list(get_string(kv, "inventory_ids"));

    data.explored_bits = decode_hex(get_string(kv, "explored_bits"));
    data.dug_cells     = decode_dug_cells(get_string(kv, "dug_cells"));

    return data;
}

bool save_config(const std::filesystem::path& path, const EngineConfig& cfg) {
    if (!ensure_parent_dir(path)) {
        return false;
    }
    std::ofstream out(path, std::ios::trunc);
    if (!out.is_open()) {
        return false;
    }

    out << "# OpenMoraffs Configuration\n";
    out << "window_scale=" << std::max(1, cfg.window_scale) << '\n';
    out << "fullscreen=" << (cfg.fullscreen ? 1 : 0) << '\n';
    out << "preserve_aspect=" << (cfg.preserve_aspect ? 1 : 0) << '\n';
    out << "sound_enabled=" << (cfg.sound_enabled ? 1 : 0) << '\n';
    out << "sound_volume=" << std::fixed << std::setprecision(3)
        << std::clamp(cfg.sound_volume, 0.0f, 1.0f) << '\n';
    out << "brick_speed=" << std::clamp(cfg.brick_speed, 1, 5) << '\n';
    out << "video_mode=" << std::clamp(cfg.video_mode, 0, 2) << '\n';
    out << "textured_walls=" << (cfg.textured_walls ? 1 : 0) << '\n';
    out << "last_game_dir=" << escape_value(cfg.last_game_dir) << '\n';

    out.flush();
    return out.good();
}

EngineConfig load_config(const std::filesystem::path& path) {
    EngineConfig cfg;
    KvMap kv;
    if (!parse_kv_file(path, kv)) {
        return cfg;
    }

    cfg.window_scale    = std::max(1, get_int(kv, "window_scale", cfg.window_scale));
    cfg.fullscreen      = get_bool(kv, "fullscreen", cfg.fullscreen);
    cfg.preserve_aspect = get_bool(kv, "preserve_aspect", cfg.preserve_aspect);
    cfg.sound_enabled   = get_bool(kv, "sound_enabled", cfg.sound_enabled);
    cfg.sound_volume    = std::clamp(get_float(kv, "sound_volume", cfg.sound_volume), 0.0f, 1.0f);
    cfg.brick_speed     = std::clamp(get_int(kv, "brick_speed", cfg.brick_speed), 1, 5);
    cfg.video_mode      = std::clamp(get_int(kv, "video_mode", cfg.video_mode), 0, 2);
    cfg.textured_walls  = get_bool(kv, "textured_walls", cfg.textured_walls);
    cfg.last_game_dir   = get_string(kv, "last_game_dir", cfg.last_game_dir);

    return cfg;
}

std::vector<SaveSlotInfo> list_save_slots(const std::filesystem::path& save_dir) {
    std::vector<SaveSlotInfo> slots;
    std::error_code ec;
    if (!std::filesystem::exists(save_dir, ec) || !std::filesystem::is_directory(save_dir, ec)) {
        return slots;
    }

    for (const auto& entry : std::filesystem::directory_iterator(save_dir, ec)) {
        if (ec) {
            break;
        }
        if (!entry.is_regular_file(ec)) {
            continue;
        }
        const auto ext = entry.path().extension().string();
        std::string lower_ext = ext;
        std::transform(lower_ext.begin(), lower_ext.end(), lower_ext.begin(), [](unsigned char c) {
            return static_cast<char>(std::tolower(c));
        });
        if (lower_ext != ".sav" && lower_ext != ".omsav" && lower_ext != ".save") {
            continue;
        }

        const auto loaded = load_game(entry.path());
        if (!loaded) {
            continue;
        }

        SaveSlotInfo info;
        info.path = entry.path();
        info.slot_name = entry.path().stem().string();
        info.character_name = loaded->character.name;
        info.game_id_name = loaded->game_id_name;
        info.level = loaded->character.level;
        info.dungeon_level = loaded->dungeon_level;
        info.turns = loaded->turns;
        slots.push_back(std::move(info));
    }

    std::sort(slots.begin(), slots.end(), [](const SaveSlotInfo& a, const SaveSlotInfo& b) {
        return a.slot_name < b.slot_name;
    });
    return slots;
}

std::optional<SaveGameData> import_dos_save(const std::filesystem::path& path) {
    std::error_code ec;
    if (!std::filesystem::exists(path, ec) || !std::filesystem::is_regular_file(path, ec)) {
        return std::nullopt;
    }

    const auto file_size = std::filesystem::file_size(path, ec);
    constexpr uintmax_t kMinDosSaveSize = 32;
    constexpr uintmax_t kMaxDosSaveSize = 1024 * 1024;
    if (ec || file_size < kMinDosSaveSize || file_size > kMaxDosSaveSize) {
        return std::nullopt;
    }

    std::ifstream in(path, std::ios::binary);
    if (!in.is_open()) {
        return std::nullopt;
    }

    std::vector<uint8_t> buf(static_cast<size_t>(file_size));
    in.read(reinterpret_cast<char*>(buf.data()), static_cast<std::streamsize>(buf.size()));
    if (!in) {
        return std::nullopt;
    }

    // Reject OpenMoraffs key=value text saves.
    if (buf.size() >= 12 &&
        std::string(reinterpret_cast<const char*>(buf.data()), 12) == "# OpenMoraff") {
        return std::nullopt;
    }

    // Exact 2,344-byte Moraff's World DOS save (morafwor/0) layout.
    if (buf.size() == kMoraffWorldDosSaveSize) {
        const std::string exact_name = read_cstr_name(buf, kDosOffsetName, 64);
        if (exact_name.empty()) {
            return std::nullopt;
        }

        SaveGameData data;
        data.version = 1;
        data.game_id_name = "DOS_IMPORT";
        data.character.name = exact_name;
        data.character.race = Race::Human;
        data.character.char_class = CharacterClass::Fighter;

        const uint16_t hp_a     = read_le16(buf, kDosOffsetHpA);
        const uint16_t max_hp_a = read_le16(buf, kDosOffsetMaxHpA);
        const uint16_t hp_b     = read_le16(buf, kDosOffsetHpB);
        const uint16_t max_hp_b = read_le16(buf, kDosOffsetMaxHpB);

        if (max_hp_a > 0) {
            data.character.hp     = static_cast<int>(hp_a);
            data.character.max_hp = static_cast<int>(max_hp_a);
        } else if (max_hp_b > 0) {
            data.character.hp     = static_cast<int>(hp_b);
            data.character.max_hp = static_cast<int>(max_hp_b);
        }

        data.character.jewel_pieces = static_cast<int>(read_le16(buf, kDosOffsetJewels));

        data.character.stats.str   = static_cast<int>(read_le16(buf, kDosOffsetStats + 0));
        data.character.stats.intel = static_cast<int>(read_le16(buf, kDosOffsetStats + 2));
        data.character.stats.wiz   = static_cast<int>(read_le16(buf, kDosOffsetStats + 4));
        data.character.stats.con   = static_cast<int>(read_le16(buf, kDosOffsetStats + 6));
        data.character.stats.dex   = static_cast<int>(read_le16(buf, kDosOffsetStats + 8));
        data.character.stats.luck  = static_cast<int>(read_le16(buf, kDosOffsetStats + 10));

        if (data.character.max_hp < 1) {
            data.character.max_hp = std::max(15, data.character.stats.con * 2);
            data.character.hp = data.character.max_hp;
        }
        if (data.character.max_sp < 1) {
            data.character.max_sp = std::max(1, (data.character.stats.intel + data.character.stats.wiz) / 8);
            data.character.sp = data.character.max_sp;
        }
        return data;
    }

    size_t name_end = 0;
    const std::string char_name = extract_dos_name(buf, name_end);
    if (char_name.empty()) {
        return std::nullopt;
    }

    SaveGameData data;
    data.version = 1;
    data.game_id_name = "DOS_IMPORT";
    data.character.name = char_name;
    data.character.race = Race::Human;
    data.character.char_class = CharacterClass::Fighter;
    data.character.stats = race_average_stats(data.character.race);

    // Search after the name for a plausible 6-stat block of 16-bit little-endian integers (6..50).
    bool found_stats = false;
    const size_t stat_search_end = std::min(buf.size(), name_end + 128);
    if (stat_search_end >= name_end + 12) {
        for (size_t off = name_end; off + 12 <= stat_search_end; ++off) {
            bool all_valid = true;
            int vals[6]{};
            for (int k = 0; k < 6; ++k) {
                const uint16_t v = read_le16(buf, off + static_cast<size_t>(k) * 2);
                if (v < 6 || v > 50) {
                    all_valid = false;
                    break;
                }
                vals[k] = static_cast<int>(v);
            }
            if (all_valid) {
                data.character.stats.str   = vals[0];
                data.character.stats.intel = vals[1];
                data.character.stats.wiz   = vals[2];
                data.character.stats.con   = vals[3];
                data.character.stats.dex   = vals[4];
                data.character.stats.luck  = vals[5];
                found_stats = true;

                // Try extracting HP/MaxHP and SP/MaxSP immediately following the 6 stats if plausible.
                if (off + 20 <= buf.size()) {
                    const uint16_t hp = read_le16(buf, off + 12);
                    const uint16_t max_hp = read_le16(buf, off + 14);
                    const uint16_t sp = read_le16(buf, off + 16);
                    const uint16_t max_sp = read_le16(buf, off + 18);
                    if (max_hp >= 10 && max_hp <= 9999 && hp <= max_hp) {
                        data.character.hp = std::max<int>(1, hp);
                        data.character.max_hp = static_cast<int>(max_hp);
                    }
                    if (max_sp >= 1 && max_sp <= 9999 && sp <= max_sp) {
                        data.character.sp = static_cast<int>(sp);
                        data.character.max_sp = static_cast<int>(max_sp);
                    }
                }
                break;
            }
        }
    }

    // Fallback: look for 6 consecutive single-byte stats in [6, 40].
    if (!found_stats && stat_search_end >= name_end + 6) {
        for (size_t off = name_end; off + 6 <= stat_search_end; ++off) {
            bool all_valid = true;
            for (size_t k = 0; k < 6; ++k) {
                if (buf[off + k] < 6 || buf[off + k] > 40) {
                    all_valid = false;
                    break;
                }
            }
            if (all_valid) {
                data.character.stats.str   = buf[off + 0];
                data.character.stats.intel = buf[off + 1];
                data.character.stats.wiz   = buf[off + 2];
                data.character.stats.con   = buf[off + 3];
                data.character.stats.dex   = buf[off + 4];
                data.character.stats.luck  = buf[off + 5];
                found_stats = true;
                break;
            }
        }
    }

    // Ensure HP/SP are sensible even if not present in the raw save.
    if (data.character.max_hp < 15) {
        data.character.max_hp = std::max(15, data.character.stats.con * 2);
        data.character.hp = data.character.max_hp;
    }
    if (data.character.max_sp < 1) {
        data.character.max_sp = std::max(1, (data.character.stats.intel + data.character.stats.wiz) / 8);
        data.character.sp = data.character.max_sp;
    }

    return data;
}

bool export_dos_save(const std::filesystem::path& path, const SaveGameData& data) {
    if (!ensure_parent_dir(path)) {
        return false;
    }

    std::vector<uint8_t> buf(kMoraffWorldDosSaveSize, 0);

    // 0x0000: null-terminated character name.
    const size_t name_len = std::min(data.character.name.size(), kDosMaxNameLen);
    for (size_t i = 0; i < name_len; ++i) {
        buf[kDosOffsetName + i] = static_cast<uint8_t>(data.character.name[i]);
    }
    buf[kDosOffsetName + name_len] = 0;

    // 0x07AC / 0x07AE: current HP and max HP.
    const uint16_t hp     = clamp_u16(data.character.hp);
    const uint16_t max_hp = clamp_u16(data.character.max_hp);
    write_le16(buf, kDosOffsetHpA, hp);
    write_le16(buf, kDosOffsetMaxHpA, max_hp);

    // 0x0806 / 0x0808 / 0x080A: HP, max HP, and jewel_pieces/gold.
    write_le16(buf, kDosOffsetHpB, hp);
    write_le16(buf, kDosOffsetMaxHpB, max_hp);
    write_le16(buf, kDosOffsetJewels, clamp_u16(data.character.jewel_pieces));

    // 0x0812..0x081D: 6 x uint16_t LE stats in order STR, INT, WIZ, CON, DEX, LUCK.
    write_le16(buf, kDosOffsetStats + 0,  clamp_u16(data.character.stats.str));
    write_le16(buf, kDosOffsetStats + 2,  clamp_u16(data.character.stats.intel));
    write_le16(buf, kDosOffsetStats + 4,  clamp_u16(data.character.stats.wiz));
    write_le16(buf, kDosOffsetStats + 6,  clamp_u16(data.character.stats.con));
    write_le16(buf, kDosOffsetStats + 8,  clamp_u16(data.character.stats.dex));
    write_le16(buf, kDosOffsetStats + 10, clamp_u16(data.character.stats.luck));

    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    if (!out.is_open()) {
        return false;
    }
    out.write(reinterpret_cast<const char*>(buf.data()), static_cast<std::streamsize>(buf.size()));
    out.flush();
    return out.good();
}

} // namespace openmoraffs
