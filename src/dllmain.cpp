#include "CoHModSDK.hpp"

#include <unordered_map>

#pragma comment(lib, "CoHModSDK.lib")

constexpr const char* kApplyPlayerSetupChangePattern =
    "8B 41 08 8B 51 0C 8B C8 23 CA 83 F9 FF 74 ?? 8B 0D ?? ?? ?? ?? 56 57 "
    "8B 7C 24 24 57 8B 7C 24 24 8B B1 08 1C 00 00";

enum PlayerSetupCategory {
    SlotReset = 0,
    SlotClose = 1,
    SlotConfig = 2,
};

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

void SetupHook() {
    const auto applyPlayerSetupChange = reinterpret_cast<void*>(ModSDK::Memory::FindPattern(nullptr, kApplyPlayerSetupChangePattern));
    if (!applyPlayerSetupChange) {
        MessageBoxA(nullptr, "Failed to find the player setup change function", "Persistent Bot Faction", MB_ICONERROR);
        return;
    }

    if (!ModSDK::Hooks::CreateHook(
        applyPlayerSetupChange,
        reinterpret_cast<void*>(&HookedApplyPlayerSetupChange),
        reinterpret_cast<void**>(&oFnApplyPlayerSetupChange))) {
        MessageBoxA(nullptr, "Failed to create the player setup change hook", "Persistent Bot Faction", MB_ICONERROR);
        return;
    }

    if (!ModSDK::Hooks::EnableHook(applyPlayerSetupChange)) {
        MessageBoxA(nullptr, "Failed to enable the player setup change hook", "Persistent Bot Faction", MB_ICONERROR);
    }
}


BOOL APIENTRY DllMain(HMODULE hModule, DWORD reason, LPVOID reserved) {
    DisableThreadLibraryCalls(hModule);
    return TRUE;
}

extern "C" {
    __declspec(dllexport) void OnSDKLoad() {
        // Unused
    }

    __declspec(dllexport) void OnGameStart() {
        SetupHook();
    }

    __declspec(dllexport) void OnGameShutdown() {
        cachedFactionBySlot.clear();
    }

    __declspec(dllexport) const char* GetModName() {
        return "Persistent Bot Faction";
    }

    __declspec(dllexport) const char* GetModVersion() {
        return "1.0.0";
    }

    __declspec(dllexport) const char* GetModAuthor() {
        return "Tosox";
    }
}
