#pragma once

#include <string>
#include <string_view>

#include <pl/Config.hpp>

namespace trade_reroll {

struct ModConfig {
    int version = 1;
    bool enabled = true;
    std::string message = "TradeReroll aktif";
};

nlohmann::json makeDefaultConfigJson();
nlohmann::json makeConfigSchemaJson();

} // namespace trade_reroll

template <> struct pl::config::Schema<trade_reroll::ModConfig> {
    static constexpr std::string_view title = "TradeReroll Config";
    static constexpr std::string_view description = {};

    static constexpr FieldSchema field(std::string_view name) {
        if (name == "version")
            return {.title = "Version", .readOnly = true};
        if (name == "enabled")
            return {.title = "Enabled", .description = "Turns trade_reroll behavior on or off."};
        if (name == "message")
            return {.title = "Message", .description = "Message written when the mod is enabled."};
        return {};
    }
};
