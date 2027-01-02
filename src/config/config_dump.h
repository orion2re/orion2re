#pragma once

#include <functional>
#include <string>
#include <string_view>

#include "config/config_runtime.h"

namespace game { struct s_game; }

namespace config {
    struct s_effective_config;

    const char* Config_Value_Type_Name(e_value_type type);
    std::string Format_Config_Value(const s_type_descriptor* type, const s_typed_value& value);
    std::string Build_Config_Dump(const s_effective_config& effective,
        const std::function<bool(std::string_view)>& filter = {});
    bool Save_Active_Config_Dump(const game::s_game& owner, std::string* message);
} // namespace config
