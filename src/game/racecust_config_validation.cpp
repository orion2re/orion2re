#include "pch.h"

#include <limits>

#include "config/config_runtime.h"
#include "config/generated/config_enums.h"
#include "game/racecust.h"
#include "game/raceopt.h"

namespace RACECUST {
    namespace {
        struct s_assignment_fields {
            config::t_variable_id trait;
            config::t_variable_id value;
        };

        struct s_variant_row {
            const char* kind;
            int race;
            int difficulty;
            int variant;
            config::t_variable_id count;
            std::vector<s_assignment_fields> assignments;
        };

        config::t_variable_id Find_Field_(const char* path) {
            config::t_variable_id field = config::CONFIG_NO_VARIABLE;
            config::Find_Variable(path, strlen(path), &field);
            return field;
        }

        std::vector<s_variant_row> Find_Variant_Rows_() {
            std::vector<s_variant_row> rows;
            const auto add_rows = [&](const char* kind, size_t capacity) {
                for (int race = 0; race < STOCK_RACE_COUNT; ++race) {
                    for (int difficulty = 0; difficulty < AI_RACE_VARIANT_DIFFICULTY_COUNT; ++difficulty) {
                        for (int variant = 1; variant <= AI_RACE_VARIANT_COUNT; ++variant) {
                            char prefix[80];
                            char path[sizeof(prefix) + sizeof(".traits..trait") + std::numeric_limits<size_t>::digits10];
                            snprintf(prefix, sizeof(prefix), "ai.race_variants.%s.%d.%d.%d",
                                kind, race, difficulty, variant);
                            snprintf(path, sizeof(path), "%s.count", prefix);
                            s_variant_row row = {kind, race, difficulty, variant,
                                Find_Field_(path), {}};
                            for (size_t slot = 0; slot < capacity; ++slot) {
                                snprintf(path, sizeof(path), "%s.traits.%zu.trait", prefix, slot);
                                const auto trait = Find_Field_(path);
                                snprintf(path, sizeof(path), "%s.traits.%zu.value", prefix, slot);
                                row.assignments.push_back({trait, Find_Field_(path)});
                            }
                            rows.push_back(std::move(row));
                        }
                    }
                }
            };
            add_rows("customization", std::size(s_racecust_race_customize{}.items));
            add_rows("evolution", std::size(s_racecust_race_evolution{}.items));
            return rows;
        }

        const char* Enum_Name_(const char* enum_id, int64_t value) {
            const auto* symbol = config::Find_Generated_Enum_Value(
                config::Find_Generated_Enum(enum_id), value);
            return symbol != nullptr ? symbol->name : "unknown";
        }

        bool Validate_Variants_(const config::s_config_state* state,
            config::s_state_validation_error* error) {
            static const auto rows = Find_Variant_Rows_();
            for (const s_variant_row& row : rows) {
                if (row.count >= state->values.size()) return false;
                const int64_t count = state->values.Read(row.count).integer_value;
                if (count < 0 || count > static_cast<int64_t>(row.assignments.size())) {
                    return false;
                }
                for (int64_t slot = 0; slot < count; ++slot) {
                    const s_assignment_fields& fields = row.assignments[slot];
                    if (fields.trait >= state->values.size() ||
                        fields.value >= state->values.size()) return false;
                    const int64_t trait = state->values.Read(fields.trait).integer_value;
                    const int64_t value = state->values.Read(fields.value).integer_value;
                    if (trait < TRAIT_CURRENT_GOVERNMENT || trait >= TRAIT_COUNT) return false;

                    // Primary traits are choice indices here, not the resolved bonuses.
                    const int min_value = trait == TRAIT_RICH_HOME_WORLD ? -1 : 0;
                    int max_value = 1;
                    if (trait == TRAIT_CURRENT_GOVERNMENT) {
                        max_value = GOVERNMENT_COUNT - 1;
                    } else if (trait < TRAIT_LOW_G_WORLD) {
                        max_value = raceopt::PRIMARY_CHOICE_COUNT;
                    }
                    if (value >= min_value && value <= max_value) continue;

                    if (error != nullptr) {
                        char message[256];
                        snprintf(message, sizeof(message),
                            "invalid AI race %s for %s %s variant %d: "
                            "trait '%s' (%d) has value %d; expected %d..%d",
                            row.kind, Enum_Name_("stock_race_index", row.race),
                            Enum_Name_("ai_race_variant_difficulty", row.difficulty),
                            row.variant, Enum_Name_("ai_race_trait", trait),
                            static_cast<int>(trait), static_cast<int>(value),
                            min_value, max_value);
                        error->message = message;
                        error->fields[0] = fields.value;
                        error->fields[1] = fields.trait;
                        error->fields[2] = row.count;
                    }
                    return false;
                }
            }
            return true;
        }

        const bool race_variant_validator_registered = [] {
            config::Register_State_Validator(Validate_Variants_);
            return true;
        }();
    } // namespace
} // namespace RACECUST
