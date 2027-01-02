#include "config/config_dump.h"

#include <algorithm>
#include <SDL3/SDL.h>

#include "config/config_loader.h"
#include "config/text_encoding.h"
#include "game/file_io.h"
#include "game/user_paths.h"

namespace config {
    namespace {
        void Append_Flag(std::string& text, const char* flag) {
            if (!text.empty()) text += ',';
            text += flag;
        }

        std::string Format_Integer(const s_type_descriptor* type, int64_t value) {
            if (type != nullptr && (type->scalar_kind == CONFIG_SCALAR_ENUM ||
                    type->scalar_kind == CONFIG_SCALAR_MASK)) {
                for (size_t index = 0; index < type->value_count; ++index) {
                    if (type->values[index].value == value) return type->values[index].name;
                }
                if (type->scalar_kind == CONFIG_SCALAR_MASK) {
                    std::string text;
                    uint64_t remaining = static_cast<uint64_t>(value);
                    for (size_t index = 0; index < type->flag_count; ++index) {
                        const auto& flag = type->flags[index];
                        const auto bits = static_cast<uint64_t>(flag.value);
                        if (bits != 0 && (remaining & bits) == bits) {
                            Append_Flag(text, flag.name);
                            remaining &= ~bits;
                        }
                    }
                    if (!text.empty() && remaining == 0) return text;
                }
            }
            return std::to_string(value);
        }

        std::string Format_Bitmap(const s_type_descriptor* type, const s_config_bitmap& bitmap) {
            if (type != nullptr && type->bitmap_bit_count != 0 &&
                bitmap.size() == (type->bitmap_bit_count + 7) / 8) {
                for (size_t index = 0; index < type->bitmap_value_count; ++index) {
                    const auto& symbol = type->bitmap_values[index];
                    if (std::equal(bitmap.begin(), bitmap.end(), symbol.value)) return symbol.name;
                }
                std::string text;
                s_config_bitmap remaining = bitmap;
                for (size_t index = 0; index < type->bitmap_flag_count; ++index) {
                    const auto& flag = type->bitmap_flags[index];
                    bool has_bits = false;
                    bool matches = true;
                    for (size_t byte = 0; byte < bitmap.size(); ++byte) {
                        has_bits = has_bits || flag.value[byte] != 0;
                        if ((remaining[byte] & flag.value[byte]) != flag.value[byte]) {
                            matches = false;
                            break;
                        }
                    }
                    if (matches && has_bits) {
                        Append_Flag(text, flag.name);
                        for (size_t byte = 0; byte < bitmap.size(); ++byte) {
                            remaining[byte] &= static_cast<uint8_t>(~flag.value[byte]);
                        }
                    }
                }
                if (!text.empty() && std::all_of(remaining.begin(), remaining.end(),
                        [](uint8_t byte) { return byte == 0; })) return text;
            }
            constexpr char hex[] = "0123456789ABCDEF";
            std::string text = "0x";
            for (uint8_t byte : bitmap) {
                text += hex[byte >> 4];
                text += hex[byte & 15];
            }
            return text;
        }

        std::string Quote(std::string_view value) {
            std::string text = "\"";
            for (char c : value) {
                switch (c) {
                case '\\': text += "\\\\"; break;
                case '"': text += "\\\""; break;
                case '\n': text += "\\n"; break;
                case '\r': text += "\\r"; break;
                case '\t': text += "\\t"; break;
                default: text += c; break;
                }
            }
            text += '"';
            return text;
        }

        std::string Format_Source(const s_value_provenance& source, bool aggregate,
            bool matches_default) {
            if (!source.has_override) {
                return matches_default ? "built-in default (no CFG override recorded)"
                                       : "no CFG source recorded";
            }
            std::string text = aggregate ? "last CFG write to aggregate: " : "";
            if (!source.location.source.empty()) {
                text += Quote(source.location.source) + ':' + std::to_string(source.location.line) +
                    ':' + std::to_string(source.location.column);
                if (!source.package_id.empty()) text += " (" + source.package_id + ')';
            } else {
                text += source.package_id.empty() ? "CFG override" : source.package_id;
            }
            return text;
        }
    } // namespace

    const char* Config_Value_Type_Name(e_value_type type) {
        switch (type) {
        case CONFIG_VALUE_BOOL: return "bool";
        case CONFIG_VALUE_INT8: return "int8";
        case CONFIG_VALUE_UINT8: return "uint8";
        case CONFIG_VALUE_INT16: return "int16";
        case CONFIG_VALUE_UINT16: return "uint16";
        case CONFIG_VALUE_INT32: return "int32";
        case CONFIG_VALUE_UINT32: return "uint32";
        case CONFIG_VALUE_STRING: return "string";
        case CONFIG_VALUE_BITMAP: return "bitmap";
        case CONFIG_VALUE_RATIO: return "ratio";
        case CONFIG_VALUE_AGGREGATE: return "aggregate";
        }
        return "unknown";
    }

    std::string Format_Config_Value(const s_type_descriptor* type, const s_typed_value& value) {
        switch (value.type) {
        case CONFIG_VALUE_BOOL:
            return value.bool_value ? "true" : "false";
        case CONFIG_VALUE_STRING: {
            std::string decoded;
            Decode_Cp850_To_Utf8(value.string_value.data(), value.string_value.size(), &decoded);
            return Quote(decoded);
        }
        case CONFIG_VALUE_BITMAP:
            return Format_Bitmap(type, value.bitmap_value);
        case CONFIG_VALUE_RATIO:
            return std::to_string(value.ratio_numerator) + '/' + std::to_string(value.ratio_denominator);
        case CONFIG_VALUE_AGGREGATE:
            return value.aggregate_values.size() == 0 ? "[]" : "<aggregate>";
        default:
            return Format_Integer(type, value.integer_value);
        }
    }

    std::string Build_Config_Dump(const s_effective_config& effective,
        const std::function<bool(std::string_view)>& filter) {
        const s_config_state* defaults = Get_Default_State();
        std::string dump;
        for (t_variable_id id = 0; id < effective.state.values.size(); ++id) {
            const s_typed_value& variable = effective.state.values.Read(id);
            const bool aggregate = variable.type == CONFIG_VALUE_AGGREGATE;
            const bool has_leaves = aggregate && variable.aggregate_values.size() != 0;
            const auto* group = Get_Config_Group(Get_Variable_Group(id));
            const uint32_t count = has_leaves ? static_cast<uint32_t>(variable.aggregate_values.size()) : 1;
            for (uint32_t leaf = 0; leaf < count; ++leaf) {
                std::string canonical;
                if (!(has_leaves ? Get_Variable_Leaf_Name(id, leaf, &canonical)
                                 : Get_Variable_Name(id, &canonical))) continue;
                const std::string semantic = Get_Semantic_Config_Path(canonical);
                const s_typed_value& value = has_leaves ? variable.aggregate_values.Read(leaf) : variable;
                if (filter) {
                    std::string search = canonical;
                    if (semantic != canonical) search += ' ' + semantic;
                    if (group != nullptr) search += std::string(" ") + group->id;
                    search += std::string(" ") + Config_Value_Type_Name(value.type);
                    if (!filter(search)) continue;
                }

                dump += semantic + " = " + Format_Config_Value(Get_Variable_Leaf_Type(id, leaf), value);
                dump += " # ";
                if (semantic != canonical) dump += canonical + "; ";

                s_typed_value default_value;
                const bool has_default = has_leaves ? Read_State_Leaf_Value(defaults, id, leaf, &default_value)
                                                    : Read_State_Value(defaults, id, &default_value);
                dump += Format_Source(effective.provenance.Read(id), aggregate,
                    has_default && Config_Values_Equal(value, default_value));
                dump += '\n';
            }
        }
        return dump;
    }

    bool Save_Active_Config_Dump(const game::s_game& owner, std::string* message) {
        const s_active_config* active = Get_Active_Config(owner);
        if (active == nullptr) {
            *message = "No active configuration to dump.";
            return false;
        }
        const std::string directory = user_paths::Logs_Directory();
        const std::string path = directory + "/effective-config.txt";
        FILE* output = nullptr;
        if (!directory.empty() && file_io::Plain_Output(file_io::Path(directory), true) &&
            SDL_CreateDirectory(directory.c_str()) && file_io::Plain_Output(file_io::Path(path), false)) {
            output = file_io::Open(path.c_str(), "wb");
        }
        if (output == nullptr) {
            SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "Config dump output unavailable: '%s'", path.c_str());
            *message = "Could not open logs/effective-config.txt for writing.";
            return false;
        }
        const std::string dump = Build_Config_Dump(active->baseline.effective);
        const bool written = std::fwrite(dump.data(), 1, dump.size(), output) == dump.size();
        if (std::fclose(output) != 0 || !written) {
            SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "Could not write config dump '%s'", path.c_str());
            *message = "Could not write logs/effective-config.txt.";
            return false;
        }
        SDL_Log("Config dump saved to '%s'", path.c_str());
        *message = "Config dump saved to logs/effective-config.txt.";
        return true;
    }
} // namespace config
