#include "mod/MyMod.h"

#include <filesystem>

#include <pl/Mod.hpp>
#include <pl/ModMenu.hpp>

namespace trade_reroll {

namespace {
bool registerAcakButton() {
    return pl::modmenu::ButtonBuilder("trade_reroll.acak", "Acak Trade")
                   .moduleId("trade_reroll")
                   .modId("trade_reroll")
                   .label("Acak Trade")
                   .svgIcon(R"(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 24 24" fill="none" stroke="#55FF55" stroke-width="2.5" stroke-linecap="round" stroke-linejoin="round"><path d="M4 11a8 8 0 0 1 14-5"/><path d="M18 2v4h-4"/><path d="M20 13a8 8 0 0 1-14 5"/><path d="M6 22v-4h4"/></svg>)")
                   .onEvent([](std::string_view, pl::modmenu::ButtonEvent event, float) {
                       if (event != pl::modmenu::ButtonEvent::Click) return;
                       // TODO: panggil fungsi reset trade (signature 1.26.71)
                       TradeRerollMod::instance().getSelf().getLogger().info("Acak Trade ditekan");
                   })
                   .registerButton();
}
} // namespace

TradeRerollMod &TradeRerollMod::instance() {
    static TradeRerollMod instance;
    return instance;
}

TradeRerollMod::TradeRerollMod() : mSelf(*ll::mod::NativeMod::current()) {}

bool TradeRerollMod::load() {
    auto &self = getSelf();
    self.getLogger().debug("Loading...");

    std::error_code ec;
    std::filesystem::create_directories(self.getDataDir(), ec);
    if (ec) {
        self.getLogger().error("Failed to create data directory {}: {}", self.getDataDir().string(),
                               ec.message());
        return false;
    }

    std::filesystem::create_directories(self.getConfigDir(), ec);
    if (ec) {
        self.getLogger().error("Failed to create config directory {}: {}",
                               self.getConfigDir().string(), ec.message());
        return false;
    }

    mConfigFile.emplace();
    if (!mConfigFile->load()) {
        self.getLogger().warn("Failed to load typed config");
        return false;
    }
    mConfig = mConfigFile->value();

    self.getLogger().info("Loaded {} from {}", self.getName(), self.getModDir().string());
    return true;
}

bool TradeRerollMod::enable() {
    auto &self = getSelf();
    self.getLogger().debug("Enabling...");
    if (!mConfig.enabled) {
        self.getLogger().info("trade_reroll is disabled by config");
        return true;
    }

    bool ok = pl::modmenu::ModuleBuilder("trade_reroll", "TradeReroll")
                  .description("Acak trade villager")
                  .modId("trade_reroll")
                  .defaultEnabled(true)
                  .onToggle([](std::string_view, bool enabled) {
                      if (enabled) registerAcakButton();
                      else pl::modmenu::unregisterButton("trade_reroll.acak");
                  })
                  .registerModule();

    ok = ok && registerAcakButton();

    if (!ok) self.getLogger().error("Gagal daftar menu TradeReroll");
    return ok;
}

bool TradeRerollMod::disable() {
    getSelf().getLogger().debug("Disabling...");
    pl::modmenu::unregisterButton("trade_reroll.acak");
    pl::modmenu::unregisterModule("trade_reroll");
    return true;
}

bool TradeRerollMod::unload() {
    getSelf().getLogger().debug("Unloading...");
    // Release load-time resources here.
    mConfigFile.reset();
    return true;
}

} // namespace trade_reroll
