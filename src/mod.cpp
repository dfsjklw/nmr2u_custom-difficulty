#include <windows.h>
#include <algorithm>
#include <cmath>
#include <map>
#include <vector>

#include "sdk/unchained.h"
#include "sdk/game.h"
#include "difficulty.h"

extern char* Unchained_Image;  // the game, or test stand-in

namespace custom_difficulty {

namespace off_local {
constexpr uint32_t kGlobalAttrVt = 0x8fcef48;  // UKAttributeSet_Global (build 27282489)
constexpr off::Slot kGlobalCurrent{kGlobalAttrVt, 0x2c8, 0x5b25700};
constexpr off::Slot kGlobalBase{kGlobalAttrVt, 0x2d8, 0x1191c90};
}  // namespace off_local

using AttrChangeFn = void (*)(void*, const void*, float*);

struct LiveSet {
    int objIndex = -1;
    TrackedSet state;
};

static const UnchainedApi* g_api = nullptr;
static void* g_self = nullptr;
static bool g_on = false;
static Settings g_settings;
static std::map<void*, LiveSet> g_sets;
static AttrChangeFn oCurrent = nullptr;
static AttrChangeFn oBase = nullptr;

static char* Base() {
    static char* b = reinterpret_cast<char*>(GetModuleHandleW(nullptr));
    return Unchained_Image ? Unchained_Image : b;
}

static void* Object(int i) {
    char** chunks = At<char**>(Base(), off::ObjectChunks);
    const int count = At<int>(Base(), off::ObjectCount);
    if (!chunks || i < 0 || i >= count) return nullptr;
    char* chunk = chunks[i >> 16];
    if (!chunk) return nullptr;
    char* item = chunk + 0x18ull * (i & 0xffff);
    return (At<int>(item, 8) & off::ObjectDead) ? nullptr : At<void*>(item, 0);
}

static bool IsLiveGlobalSet(void* o) {
    if (!o) return false;
    if (At<int>(o, off::ObjectFlags) & 0x10) return false;  // skip CDO
    return At<void*>(o, 0) == static_cast<void*>(Base() + off_local::kGlobalAttrVt);
}

static LiveSet& Track(void* set, bool& wasNew) {
    auto [it, inserted] = g_sets.try_emplace(set);
    wasNew = inserted;
    if (inserted) {
        it->second.objIndex = At<int>(set, off::ObjectIndex);
        it->second.state.Snapshot(static_cast<const char*>(set));
    }
    return it->second;
}

static float F(const char* key, float def) { return float(g_api->setting(g_self, key, double(def))); }

static void ReadSettings() {
    Settings s;
    s.lootOverride = g_api->setting(g_self, "LootOverride", 1) != 0;
    s.ammoSpawn = F("AmmoSpawn", 1.0f);
    s.weaponSpawn = F("WeaponSpawn", 1.0f);
    s.utilitySpawn = F("UtilitySpawn", 1.0f);
    s.supplySpawn = F("SupplySpawn", 1.0f);
    s.firearmMinAmmo = F("FirearmMinAmmo", 1.0f);
    s.firearmMaxAmmo = F("FirearmMaxAmmo", 1.0f);
    s.ammoBoxAmmo = F("AmmoBoxAmmo", 1.0f);

    s.zombieOverride = g_api->setting(g_self, "ZombieOverride", 0) != 0;
    s.zombieSpawnRate = F("ZombieSpawnRate", 1.0f);
    s.threatTimeScale = F("ThreatTimeScale", 1.0f);
    s.maxThreatBonus = F("MaxThreatBonus", 0.0f);

    s.primeChanceAdd = F("PrimeChanceAdd", 0.0f);
    s.runnerChanceAdd = F("RunnerChanceAdd", 0.0f);
    s.shamblerDistribution = F("ShamblerDistribution", 1.0f);
    s.runnerDistribution = F("RunnerDistribution", 1.0f);
    s.primeDistribution = F("PrimeDistribution", 1.0f);

    s.shamblerMaxCount = F("ShamblerMaxCount", 1.0f);
    s.runnerMaxCount = F("RunnerMaxCount", 1.0f);
    s.primeMaxCount = F("PrimeMaxCount", 1.0f);
    s.shamblerCooldown = F("ShamblerCooldown", 1.0f);
    s.runnerCooldown = F("RunnerCooldown", 1.0f);
    s.primeCooldown = F("PrimeCooldown", 1.0f);

    s.zombieSpeed = F("ZombieSpeed", 1.0f);
    g_settings = s;
}

static void ScanAndSync() {
    // Prune dead objects first
    for (auto it = g_sets.begin(); it != g_sets.end();) {
        if (Object(it->second.objIndex) != it->first)
            it = g_sets.erase(it);
        else
            ++it;
    }

    // Discover any live UKAttributeSet_Global instances (handles Beginner where no GE fires)
    const int count = At<int>(Base(), off::ObjectCount);
    for (int i = 0; i < count; ++i) {
        void* o = Object(i);
        if (!IsLiveGlobalSet(o)) continue;
        bool wasNew = false;
        LiveSet& live = Track(o, wasNew);
        if (g_on)
            live.state.ApplyAll(static_cast<char*>(o), g_settings);
        else
            live.state.RestoreAll(static_cast<char*>(o));
    }
}

static void HandleAttrChange(void* set, const void* attr, float* newValue, bool isBase) {
    if (!set || !newValue || !attr) return;
    if (At<int>(set, off::ObjectFlags) & 0x10) return;  // skip CDO
    void* prop = At<void*>(const_cast<void*>(attr), off::AttributeProperty);
    if (!prop) return;
    const int propOff = At<int>(prop, off::PropertyOffset);
    if (IndexFromOffset(propOff) < 0) return;

    bool wasNew = false;
    LiveSet& live = Track(set, wasNew);
    if (g_on) {
        // Call AFTER oCurrent so we aren't clamped to [0.01, 1.0] by vanilla PreAttributeChange.
        *newValue = live.state.Intercept(propOff, *newValue, isBase, g_settings);
        if (wasNew) live.state.ApplyAll(static_cast<char*>(set), g_settings, propOff);
    } else {
        live.state.RecordVanilla(propOff, *newValue, isBase);
    }
}

static void hkCurrent(void* set, const void* attr, float* newValue) {
    oCurrent(set, attr, newValue);
    HandleAttrChange(set, attr, newValue, false);
}

static void hkBase(void* set, const void* attr, float* newValue) {
    oBase(set, attr, newValue);
    HandleAttrChange(set, attr, newValue, true);
}

static bool Load(const UnchainedApi* api, void* self) {
    g_api = api;
    g_self = self;
    ReadSettings();

    const auto& cur = off_local::kGlobalCurrent;
    const auto& base = off_local::kGlobalBase;
    if (!api->hook(self, cur.vtable, cur.offset, cur.expected, (void*)hkCurrent, (void**)&oCurrent) ||
        !api->hook(self, base.vtable, base.offset, base.expected, (void*)hkBase, (void**)&oBase)) {
        api->log(self, "custom-difficulty: failed to hook UKAttributeSet_Global");
        return false;
    }

    api->log(self, "custom-difficulty: hooked UKAttributeSet_Global");
    return true;
}

static bool Event(int event, intptr_t) {
    switch (event) {
        case UC_ENABLE:
            g_on = true;
            ReadSettings();
            ScanAndSync();
            break;
        case UC_DISABLE:
            g_on = false;
            ScanAndSync();
            break;
        case UC_SETTINGS:
            ReadSettings();
            if (g_on) ScanAndSync();
            break;
        case UC_LEVEL:
            g_sets.clear();
            break;
        case UC_TICK:
            if (g_on) ScanAndSync();
            break;
        default:
            break;
    }
    return false;
}

}  // namespace custom_difficulty

#include "sdk/native.h"
UNCHAINED_NATIVE(custom_difficulty)
