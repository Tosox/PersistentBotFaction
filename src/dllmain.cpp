#include "CoHModSDK.hpp"

#include <unordered_map>

namespace {
    enum PlayerSetupCategory {
        SlotReset = 0,
        SlotClose = 1,
        SlotConfig = 2,
    };

    constexpr const char* kApplyPlayerSetupChangePattern =
        "8B 41 08 8B 51 0C 8B C8 23 CA 83 F9 FF 74 ?? 8B 0D ?? ?? ?? ?? 56 57 "
        "8B 7C 24 24 57 8B 7C 24 24 8B B1 08 1C 00 00";

    using ApplyPlayerSetupChangeFn = int(__thiscall*)(void*, int, int, int, int, int, int, void*);

    ApplyPlayerSetupChangeFn oFnApplyPlayerSetupChange = nullptr;
    std::unordered_map<int, int> cachedFactionBySlot;

    void HandleFactionCache(int playerSlot, int setupCategory, int& selectionValue, void* slotAuxData) {
        if (playerSlot < 0) {
            return;
        }

        if ((setupCategory == PlayerSetupCategory::SlotReset) ||
            (setupCategory == PlayerSetupCategory::SlotClose)) {
            cachedFactionBySlot.erase(playerSlot);
            return;
        }

        if (setupCategory != PlayerSetupCategory::SlotConfig) {
            return;
        }

        if (slotAuxData == nullptr) {
            // Direct faction selection and swap reconfiguration both reach here.
            // In both cases the game passes the correct faction for the slot, so
            // cache it unconditionally.
            cachedFactionBySlot[playerSlot] = selectionValue;
            return;
        }

        // Difficulty / option change – the game rebuilds slot config from defaults,
        // resetting the faction to the team default.  Restore the previously
        // selected faction from our cache.
        const auto cachedFaction = cachedFactionBySlot.find(playerSlot);
        if (cachedFaction != cachedFactionBySlot.end()) {
            selectionValue = cachedFaction->second;
        }
    }

    int __fastcall HookedApplyPlayerSetupChange(void* _this, void* edx, int playerSlot, int setupCategory, int rawTeamValue,
        int normalizedTeamValue, int selectionValue, int optionValue, void* slotAuxData) {
        HandleFactionCache(playerSlot, setupCategory, selectionValue, slotAuxData);

        return oFnApplyPlayerSetupChange(_this, playerSlot, setupCategory, rawTeamValue,
            normalizedTeamValue, selectionValue, optionValue, slotAuxData);
    }

    bool SetupHook() {
        const auto tApplyPlayerSetupChangeResult = ModSDK::Memory::FindPattern("RelicCOH.exe", kApplyPlayerSetupChangePattern);
        if (!tApplyPlayerSetupChangeResult.has_value()) {
            ModSDK::Dialogs::ShowError("Failed to find ApplyPlayerSetupChange");
            return false;
        }

		const auto tApplyPlayerSetupChange = reinterpret_cast<void*>(tApplyPlayerSetupChangeResult.value());
        if (!ModSDK::Hooks::CreateHook(
                tApplyPlayerSetupChange,
                reinterpret_cast<void*>(&HookedApplyPlayerSetupChange),
                reinterpret_cast<void**>(&oFnApplyPlayerSetupChange))) {
            ModSDK::Dialogs::ShowError("Failed to create ApplyPlayerSetupChange hook");
            return false;
        }

        if (!ModSDK::Hooks::EnableHook(tApplyPlayerSetupChange)) {
            ModSDK::Dialogs::ShowError("Failed to enable ApplyPlayerSetupChange hook");
            return false;
        }

        return true;
    }

    bool OnInitialize() {
        return true;
    }

    bool OnModsLoaded() {
        return SetupHook();
    }

    void OnShutdown() {
        cachedFactionBySlot.clear();
    }

    const CoHModSDKModuleV1 kModule = {
        .abiVersion = COHMODSDK_ABI_VERSION,
        .size = sizeof(CoHModSDKModuleV1),
        .modId = "de.tosox.persistentbotfaction",
        .name = "Persistent Bot Faction",
        .version = "1.1.0",
        .author = "Tosox",
        .OnInitialize = &OnInitialize,
        .OnModsLoaded = &OnModsLoaded,
        .OnShutdown = &OnShutdown
    };
}

BOOL APIENTRY DllMain(HMODULE hModule, DWORD reason, LPVOID reserved) {
    DisableThreadLibraryCalls(hModule);
    return TRUE;
}

COHMODSDK_EXPORT_MODULE(kModule);
