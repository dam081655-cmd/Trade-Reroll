#include "mod/MyMod.h"

#include <array>
#include <atomic>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <string>
#include <string_view>

#include <link.h>

#include <pl/Mod.hpp>
#include <pl/ModMenu.hpp>
#include <pl/memory/Hook.hpp>

namespace trade_reroll {

namespace {
std::atomic<bool> gModuleOn{true};
std::atomic<bool> gArmed{false};
bool gHooked = false;

bool registerAcakButton() {
    return pl::modmenu::ButtonBuilder("trade_reroll.acak", "Acak Trade")
                   .moduleId("trade_reroll")
                   .label("Acak Trade")
                   .svgIcon(R"(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 24 24" fill="none" stroke="#55FF55" stroke-width="2.5" stroke-linecap="round" stroke-linejoin="round"><path d="M4 11a8 8 0 0 1 14-5"/><path d="M18 2v4h-4"/><path d="M20 13a8 8 0 0 1-14 5"/><path d="M6 22v-4h4"/></svg>)")
                   .onEvent([](std::string_view, pl::modmenu::ButtonEvent event, float) {
                       if (event != pl::modmenu::ButtonEvent::Click) return;
                       // Berlaku untuk villager berikutnya yang dibuka
                       gArmed = true;
                       TradeRerollMod::instance().getSelf().getLogger().info("Acak siap");
                   })
                   .registerButton();
}

// Fungsi server yang menyiapkan tawaran villager (1.26.71.01)
using GetOffersFn = uint64_t (*)(void *, void *);
GetOffersFn gOrigGetOffers{};

uint64_t getOffersDetour(void *self, void *player) {
    auto *c = static_cast<uint8_t *>(self);
    void *&offers = *reinterpret_cast<void **>(c + 0x18);
    const int tier = *reinterpret_cast<int *>(c + 0x8);
    const bool neverTraded =
        *reinterpret_cast<void **>(c + 0x38) == *reinterpret_cast<void **>(c + 0x40);
    // Cuma villager yang belum pernah di-trade. Daftar lama sengaja ga dihapus (tes).
    if (gModuleOn && offers && tier == 0 && neverTraded && gArmed.exchange(false)) {
        offers = nullptr;
        TradeRerollMod::instance().getSelf().getLogger().info("Trade diacak");
    }
    return gOrigGetOffers(self, player);
}

uintptr_t minecraftBase() {
    uintptr_t base = 0;
    dl_iterate_phdr(
        [](dl_phdr_info *info, size_t, void *out) {
            if (!info->dlpi_name ||
                !std::string_view(info->dlpi_name).ends_with("libminecraftpe.so"))
                return 0;
            *static_cast<uintptr_t *>(out) = info->dlpi_addr;
            return 1;
        },
        &base);
    return base;
}

void installHook() {
    if (gHooked) return;
    const uintptr_t base = minecraftBase();
    if (!base) return;
    auto *target = reinterpret_cast<void *>(base + 0xba5243c);
    // Cek byte awal biar ga crash di versi lain
    const std::array<uint32_t, 6> expected{0xd113c3ff, 0xd53bd048, 0xaa0003f5, 0xaa0103e0, 0xf9000be8, 0xaa0103f3};
    if (std::memcmp(target, expected.data(), sizeof(expected)) != 0) return;
    gHooked = pl::memory::hook(target, reinterpret_cast<void *>(getOffersDetour),
                               reinterpret_cast<void **>(&gOrigGetOffers)) == 0;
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

    installHook();

    bool ok = pl::modmenu::ModuleBuilder("trade_reroll", "TradeReroll")
                  .description(gHooked ? "Hook reroll: OK" : "Hook reroll: GAGAL")
                  .defaultEnabled(true)
                  .onToggle([](std::string_view, bool enabled) { gModuleOn = enabled; })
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
