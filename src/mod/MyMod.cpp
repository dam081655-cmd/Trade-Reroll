#include "mod/MyMod.h"

#include <algorithm>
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
std::atomic<bool> gTradeSeen{false};
bool gHookTrade = false;
bool gHookTrade2 = false;

void hideAcakButton() { pl::modmenu::unregisterButton("trade_reroll.acak"); }

bool registerAcakButton() {
    return pl::modmenu::ButtonBuilder("trade_reroll.acak", "Acak Trade")
                   .moduleId("trade_reroll")
                   .label("Acak Trade")
                   .svgIcon(R"(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 24 24" fill="none" stroke="#55FF55" stroke-width="2.5" stroke-linecap="round" stroke-linejoin="round"><path d="M4 11a8 8 0 0 1 14-5"/><path d="M18 2v4h-4"/><path d="M20 13a8 8 0 0 1-14 5"/><path d="M6 22v-4h4"/></svg>)")
                   .onEvent([](std::string_view, pl::modmenu::ButtonEvent event, float) {
                       if (event != pl::modmenu::ButtonEvent::Click) return;
                       // TES: fungsi reroll belum ada, klik cuma nyembunyiin tombol
                       TradeRerollMod::instance().getSelf().getLogger().info("Acak Trade ditekan");
                       hideAcakButton();
                   })
                   .registerButton();
}
// Hasil fungsi lewat register x8, destructor bikin ABI-nya sama.
struct ScreenPtr {
    void *a;
    void *b;
    ~ScreenPtr() {}
};
using CreateScreenFn = ScreenPtr (*)(void *, void *, void *);
CreateScreenFn gOrigTrade{};
CreateScreenFn gOrigTrade2{};

void onTradeScreen() {
    TradeRerollMod::instance().getSelf().getLogger().info("Layar trade dibuka");
    gTradeSeen = true;
    if (gModuleOn) {
        hideAcakButton();
        registerAcakButton();
    }
}

ScreenPtr tradeDetour(void *self, void *a1, void *a2) {
    onTradeScreen();
    return gOrigTrade(self, a1, a2);
}

ScreenPtr trade2Detour(void *self, void *a1, void *a2) {
    onTradeScreen();
    return gOrigTrade2(self, a1, a2);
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

// Alamat khusus Minecraft 1.26.71.01. Byte awal dicek biar ga crash di versi lain.
bool hookScreen(uintptr_t offset, const std::array<uint32_t, 6> &expected, CreateScreenFn detour,
                CreateScreenFn &orig) {
    const uintptr_t base = minecraftBase();
    if (!base) return false;
    auto *target = reinterpret_cast<void *>(base + offset);
    if (std::memcmp(target, expected.data(), sizeof(expected)) != 0) return false;
    return pl::memory::hook(target, reinterpret_cast<void *>(detour),
                            reinterpret_cast<void **>(&orig)) == 0;
}

void installHooks() {
    static bool done = false;
    if (done) return;
    done = true;
    auto &log = TradeRerollMod::instance().getSelf().getLogger();
    gHookTrade = hookScreen(0x92cdcb0, {0xd10383ff, 0xa9087bfd, 0xa9096ffc, 0xa90a67fa, 0xa90b5ff8, 0xa90c57f6}, tradeDetour, gOrigTrade);
    gHookTrade2 = hookScreen(0x92ce100, {0xd10203ff, 0xa9047bfd, 0xf9002bf7, 0xa90657f6, 0xa9074ff4, 0x910103fd}, trade2Detour, gOrigTrade2);
    log.info("Hook layar trade lama={} baru={}", gHookTrade, gHookTrade2);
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

    installHooks();
    const std::string status = std::string("Hook lama=") + (gHookTrade ? "OK" : "GAGAL") +
                               " baru=" + (gHookTrade2 ? "OK" : "GAGAL");

    bool ok = pl::modmenu::ModuleBuilder("trade_reroll", "TradeReroll")
                  .description(status)
                  .defaultEnabled(true)
                  .onToggle([](std::string_view, bool enabled) {
                      gModuleOn = enabled;
                      hideAcakButton();
                      // TES: nyalain ulang modul setelah buka trade buat munculin tombol
                      if (enabled && gTradeSeen) registerAcakButton();
                  })
                  .registerModule();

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
