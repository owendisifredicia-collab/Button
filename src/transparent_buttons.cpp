#include "transparent_buttons.h"

#include <mod/amlmod.h>
#include <plugin-sdk/game_sa/Events.h>
#include <plugin-sdk/game_sa/other/Widgets.h>

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <string>

namespace TransparentButtons {
namespace {
struct Settings {
    bool enabled = true;
    int jumpSprint = 100;
    int weaponSelection = 100;
    int aim = 100;
    int fire = 100;
    int melee = 100;
    int enterExitVehicle = 100;
    int map = 100;
    int radar = 100;
    int movementAnalog = 100;
    int vehicleAccelerate = 100;
    int vehicleBrake = 100;
    int vehicleHandbrake = 100;
    int vehicleHorn = 100;
    int vehicleSteerLeft = 100;
    int vehicleSteerRight = 100;
    int vehicleCamera = 100;
    int vehicleShoot = 100;
    int clock = 100;
    int weaponHud = 100;
    int health = 100;
    int armour = 100;
};

Settings g_Settings;
char g_ConfigPath[512] = {};
bool g_WidgetsReady = false;
bool g_EventsRegistered = false;
bool g_HudHooksRegistered = false;
bool g_InPlayerInfoDraw = false;
bool g_ClockColorApplied = false;

using HudDrawFn = void (*)(void *);
using HudBarFn = void (*)(void *, int, float);
using HudWeaponFn = void (*)(void *, void *, CRect, float);
using HudAmmoFn = void (*)(void *, void *, CRect, float);
using FontSetColorFn = void (*)(CRGBA);
using FontSetDropColorFn = void (*)(CRGBA);
HudDrawFn g_OriginalPlayerInfoDraw = nullptr;
HudBarFn g_OriginalHealthBar = nullptr;
HudBarFn g_OriginalArmourBar = nullptr;
HudWeaponFn g_OriginalWeaponIcon = nullptr;
HudAmmoFn g_OriginalWeaponAmmo = nullptr;
FontSetColorFn g_OriginalFontSetColor = nullptr;
FontSetDropColorFn g_OriginalFontSetDropColor = nullptr;

int ClampPercent(int value) {
    return std::max(0, std::min(100, value));
}

uint8_t AlphaFromPercent(int percent) {
    return static_cast<uint8_t>((ClampPercent(percent) * 255 + 50) / 100);
}

std::string Trim(const std::string &value) {
    const size_t first = value.find_first_not_of(" \t\r\n");
    if (first == std::string::npos)
        return {};
    const size_t last = value.find_last_not_of(" \t\r\n");
    return value.substr(first, last - first + 1);
}

bool ParseBool(const std::string &value, bool fallback) {
    if (value == "1" || value == "true" || value == "TRUE" || value == "yes" || value == "YES")
        return true;
    if (value == "0" || value == "false" || value == "FALSE" || value == "no" || value == "NO")
        return false;
    return fallback;
}

void LoadSettings() {
    if (!aml)
        return;

    const char *configDir = aml->GetConfigPath();
    if (!configDir || !*configDir)
        return;

    std::snprintf(g_ConfigPath, sizeof(g_ConfigPath), "%s/TransparentButtons.ini", configDir);

    std::ifstream input(g_ConfigPath);
    std::string contents;
    bool hasGeneral = false;
    bool hasButtons = false;
    bool hasEnabled = false;
    bool hasJumpSprint = false;
    bool hasWeaponSelection = false;
    bool hasAim = false;
    bool hasFire = false;
    bool hasMelee = false;
    bool hasEnterExitVehicle = false;
    bool hasMap = false;
    bool hasRadar = false;
    bool hasMovementAnalog = false;
    bool hasVehicleAccelerate = false;
    bool hasVehicleBrake = false;
    bool hasVehicleHandbrake = false;
    bool hasVehicleHorn = false;
    bool hasVehicleSteerLeft = false;
    bool hasVehicleSteerRight = false;
    bool hasVehicleCamera = false;
    bool hasVehicleShoot = false;
    bool hasClock = false;
    bool hasWeaponHud = false;
    bool hasHealth = false;
    bool hasArmour = false;
    std::string section;

    std::string line;
    while (std::getline(input, line)) {
        contents += line + "\n";
        const std::string trimmed = Trim(line);
        if (trimmed.empty() || trimmed[0] == ';' || trimmed[0] == '#')
            continue;
        if (trimmed.front() == '[' && trimmed.back() == ']') {
            section = Trim(trimmed.substr(1, trimmed.size() - 2));
            if (section == "General") hasGeneral = true;
            if (section == "Buttons") hasButtons = true;
            continue;
        }

        const size_t equal = trimmed.find('=');
        if (equal == std::string::npos)
            continue;
        const std::string key = Trim(trimmed.substr(0, equal));
        const std::string value = Trim(trimmed.substr(equal + 1));
        if (section == "General" && key == "Enabled") {
            g_Settings.enabled = ParseBool(value, true);
            hasEnabled = true;
        } else if (section == "Buttons") {
            const int parsed = std::atoi(value.c_str());
            if (key == "JumpSprint") { g_Settings.jumpSprint = ClampPercent(parsed); hasJumpSprint = true; }
            else if (key == "WeaponSelection") { g_Settings.weaponSelection = ClampPercent(parsed); hasWeaponSelection = true; }
            else if (key == "Aim") { g_Settings.aim = ClampPercent(parsed); hasAim = true; }
            else if (key == "Fire") { g_Settings.fire = ClampPercent(parsed); hasFire = true; }
            else if (key == "Melee") { g_Settings.melee = ClampPercent(parsed); hasMelee = true; }
            else if (key == "EnterExitVehicle") { g_Settings.enterExitVehicle = ClampPercent(parsed); hasEnterExitVehicle = true; }
            else if (key == "Map") { g_Settings.map = ClampPercent(parsed); hasMap = true; }
            else if (key == "Radar") { g_Settings.radar = ClampPercent(parsed); hasRadar = true; }
            else if (key == "MovementAnalog") { g_Settings.movementAnalog = ClampPercent(parsed); hasMovementAnalog = true; }
            else if (key == "VehicleAccelerate") { g_Settings.vehicleAccelerate = ClampPercent(parsed); hasVehicleAccelerate = true; }
            else if (key == "VehicleBrake") { g_Settings.vehicleBrake = ClampPercent(parsed); hasVehicleBrake = true; }
            else if (key == "VehicleHandbrake") { g_Settings.vehicleHandbrake = ClampPercent(parsed); hasVehicleHandbrake = true; }
            else if (key == "VehicleHorn") { g_Settings.vehicleHorn = ClampPercent(parsed); hasVehicleHorn = true; }
            else if (key == "VehicleSteerLeft") { g_Settings.vehicleSteerLeft = ClampPercent(parsed); hasVehicleSteerLeft = true; }
            else if (key == "VehicleSteerRight") { g_Settings.vehicleSteerRight = ClampPercent(parsed); hasVehicleSteerRight = true; }
            else if (key == "VehicleCamera") { g_Settings.vehicleCamera = ClampPercent(parsed); hasVehicleCamera = true; }
            else if (key == "VehicleShoot") { g_Settings.vehicleShoot = ClampPercent(parsed); hasVehicleShoot = true; }
            else if (key == "Clock") { g_Settings.clock = ClampPercent(parsed); hasClock = true; }
            else if (key == "WeaponHUD") { g_Settings.weaponHud = ClampPercent(parsed); hasWeaponHud = true; }
            else if (key == "Health") { g_Settings.health = ClampPercent(parsed); hasHealth = true; }
            else if (key == "Armour") { g_Settings.armour = ClampPercent(parsed); hasArmour = true; }
        }
    }
    input.close();

    std::string additions;
    if (!hasGeneral) additions += "[General]\n";
    if (!hasEnabled) additions += "Enabled=1\n";
    if (!hasButtons) additions += "\n[Buttons]\n";
    if (!hasJumpSprint) additions += "JumpSprint=100\n";
    if (!hasWeaponSelection) additions += "WeaponSelection=100\n";
    if (!hasAim) additions += "Aim=100\n";
    if (!hasFire) additions += "Fire=100\n";
    if (!hasMelee) additions += "Melee=100\n";
    if (!hasEnterExitVehicle) additions += "EnterExitVehicle=100\n";
    if (!hasMap) additions += "Map=100\n";
    if (!hasRadar) additions += "Radar=100\n";
    if (!hasMovementAnalog) additions += "MovementAnalog=100\n";
    if (!hasVehicleAccelerate) additions += "VehicleAccelerate=100\n";
    if (!hasVehicleBrake) additions += "VehicleBrake=100\n";
    if (!hasVehicleHandbrake) additions += "VehicleHandbrake=100\n";
    if (!hasVehicleHorn) additions += "VehicleHorn=100\n";
    if (!hasVehicleSteerLeft) additions += "VehicleSteerLeft=100\n";
    if (!hasVehicleSteerRight) additions += "VehicleSteerRight=100\n";
    if (!hasVehicleCamera) additions += "VehicleCamera=100\n";
    if (!hasVehicleShoot) additions += "VehicleShoot=100\n";
    if (!hasClock) additions += "Clock=100\n";
    if (!hasWeaponHud) additions += "WeaponHUD=100\n";
    if (!hasHealth) additions += "Health=100\n";
    if (!hasArmour) additions += "Armour=100\n";

    if (!additions.empty()) {
        if (!contents.empty() && contents.back() != '\n')
            contents += "\n";
        if (!hasGeneral || !hasEnabled) {
            contents += "\n[General]\n";
            if (!hasEnabled) contents += "Enabled=1\n";
        }
        if (!hasButtons || !hasJumpSprint || !hasWeaponSelection || !hasAim || !hasFire ||
            !hasMelee || !hasEnterExitVehicle || !hasMap || !hasRadar || !hasMovementAnalog ||
            !hasVehicleAccelerate || !hasVehicleBrake || !hasVehicleHandbrake || !hasVehicleHorn ||
            !hasVehicleSteerLeft || !hasVehicleSteerRight || !hasVehicleCamera || !hasVehicleShoot ||
            !hasClock || !hasWeaponHud || !hasHealth || !hasArmour) {
            contents += "\n[Buttons]\n";
            if (!hasJumpSprint) contents += "JumpSprint=100\n";
            if (!hasWeaponSelection) contents += "WeaponSelection=100\n";
            if (!hasAim) contents += "Aim=100\n";
            if (!hasFire) contents += "Fire=100\n";
            if (!hasMelee) contents += "Melee=100\n";
            if (!hasEnterExitVehicle) contents += "EnterExitVehicle=100\n";
            if (!hasMap) contents += "Map=100\n";
            if (!hasRadar) contents += "Radar=100\n";
            if (!hasMovementAnalog) contents += "MovementAnalog=100\n";
            if (!hasVehicleAccelerate) contents += "VehicleAccelerate=100\n";
            if (!hasVehicleBrake) contents += "VehicleBrake=100\n";
            if (!hasVehicleHandbrake) contents += "VehicleHandbrake=100\n";
            if (!hasVehicleHorn) contents += "VehicleHorn=100\n";
            if (!hasVehicleSteerLeft) contents += "VehicleSteerLeft=100\n";
            if (!hasVehicleSteerRight) contents += "VehicleSteerRight=100\n";
            if (!hasVehicleCamera) contents += "VehicleCamera=100\n";
            if (!hasVehicleShoot) contents += "VehicleShoot=100\n";
            if (!hasClock) contents += "Clock=100\n";
            if (!hasWeaponHud) contents += "WeaponHUD=100\n";
            if (!hasHealth) contents += "Health=100\n";
            if (!hasArmour) contents += "Armour=100\n";
        }
        std::ofstream output(g_ConfigPath, std::ios::out | std::ios::trunc);
        if (output)
            output << contents;
    }
}
} // namespace

void ApplyWidgetAlpha(int widgetId, int percent) {
    if (widgetId < 0 || widgetId >= CTouchInterface::NUM_WIDGETS)
        return;

    CWidget *widget = CTouchInterface::m_pWidgets()[widgetId];
    if (!widget)
        return;

    // Preserve the game's contextual visibility. GTA toggles these flags
    // when switching between on-foot, vehicle, pause/menu and special states.
    // Never force alpha onto a widget that the game currently has disabled.
    if (!widget->m_bEnabled || !widget->m_bCachedEnabled)
        return;

    widget->m_Color.a = AlphaFromPercent(percent);
}

void ApplyMovementAnalogAlpha() {
    CWidget *widget = CTouchInterface::m_pWidgets()[CTouchInterface::WIDGET_PED_MOVE];
    if (!widget || !widget->m_bEnabled || !widget->m_bCachedEnabled)
        return;

    // WIDGET_PED_MOVE is a touch region, not a normal button. GTA itself
    // drives its alpha: 255 while touched, then fades it to zero on release.
    // Treat the INI value as a maximum opacity so the native fade remains
    // intact instead of forcing the joystick visible every frame.
    const uint8_t maxAlpha = AlphaFromPercent(g_Settings.movementAnalog);
    if (widget->m_Color.a > maxAlpha)
        widget->m_Color.a = maxAlpha;
}

void HookPlayerInfoDraw(void *self) {
    g_InPlayerInfoDraw = true;
    g_ClockColorApplied = false;
    g_OriginalPlayerInfoDraw(self);
    g_InPlayerInfoDraw = false;
}

void HookFontSetDropColor(CRGBA color) {
    if (g_InPlayerInfoDraw && !g_ClockColorApplied)
        color.a = AlphaFromPercent(g_Settings.clock);
    g_OriginalFontSetDropColor(color);
}

void HookFontSetColor(CRGBA color) {
    // The first font colour set inside CWidgetPlayerInfo::Draw is the clock.
    // Later colour changes belong to money, wanted stars and other HUD text.
    if (g_InPlayerInfoDraw && !g_ClockColorApplied) {
        color.a = AlphaFromPercent(g_Settings.clock);
        g_ClockColorApplied = true;
    }
    g_OriginalFontSetColor(color);
}

void HookHealthBar(void *self, int player, float y) {
    CWidget *widget = static_cast<CWidget *>(self);
    const uint8_t oldAlpha = widget->m_Color.a;
    widget->m_Color.a = AlphaFromPercent(g_Settings.health);
    g_OriginalHealthBar(self, player, y);
    widget->m_Color.a = oldAlpha;
}

void HookArmourBar(void *self, int player, float y) {
    CWidget *widget = static_cast<CWidget *>(self);
    const uint8_t oldAlpha = widget->m_Color.a;
    widget->m_Color.a = AlphaFromPercent(g_Settings.armour);
    g_OriginalArmourBar(self, player, y);
    widget->m_Color.a = oldAlpha;
}

void HookWeaponIcon(void *self, void *ped, CRect rect, float alpha) {
    g_OriginalWeaponIcon(self, ped, rect,
                         static_cast<float>(AlphaFromPercent(g_Settings.weaponHud)));
}

void HookWeaponAmmo(void *self, void *ped, CRect rect, float alpha) {
    g_OriginalWeaponAmmo(self, ped, rect,
                         static_cast<float>(AlphaFromPercent(g_Settings.weaponHud)));
}

void RegisterHudHooks() {
    if (g_HudHooksRegistered || !aml)
        return;

    const uintptr_t game = aml->GetLib("libGTASA.so");
    if (!game)
        return;

    // Offsets are from the ARM64 v2.10 mobile reverse-engineering map.
    const bool drawHook = aml->Hook(reinterpret_cast<void *>(game + 0x37CEFC),
                                   reinterpret_cast<void *>(HookPlayerInfoDraw),
                                   reinterpret_cast<void **>(&g_OriginalPlayerInfoDraw));
    const bool healthHook = aml->Hook(reinterpret_cast<void *>(game + 0x37D770),
                                     reinterpret_cast<void *>(HookHealthBar),
                                     reinterpret_cast<void **>(&g_OriginalHealthBar));
    const bool armourHook = aml->Hook(reinterpret_cast<void *>(game + 0x37D93C),
                                     reinterpret_cast<void *>(HookArmourBar),
                                     reinterpret_cast<void **>(&g_OriginalArmourBar));
    const bool weaponHook = aml->Hook(reinterpret_cast<void *>(game + 0x37DC3C),
                                     reinterpret_cast<void *>(HookWeaponIcon),
                                     reinterpret_cast<void **>(&g_OriginalWeaponIcon));
    const bool ammoHook = aml->Hook(reinterpret_cast<void *>(game + 0x37DE18),
                                    reinterpret_cast<void *>(HookWeaponAmmo),
                                    reinterpret_cast<void **>(&g_OriginalWeaponAmmo));

    const uintptr_t setColor = aml->GetSym(game, "_ZN5CFont8SetColorE5CRGBA");
    const bool clockHook = setColor &&
        aml->Hook(reinterpret_cast<void *>(setColor),
                  reinterpret_cast<void *>(HookFontSetColor),
                  reinterpret_cast<void **>(&g_OriginalFontSetColor));
    const uintptr_t setDropColor = aml->GetSym(game, "_ZN5CFont12SetDropColorE5CRGBA");
    const bool clockShadowHook = setDropColor &&
        aml->Hook(reinterpret_cast<void *>(setDropColor),
                  reinterpret_cast<void *>(HookFontSetDropColor),
                  reinterpret_cast<void **>(&g_OriginalFontSetDropColor));

    // Do not mark complete unless every required HUD hook was installed.
    g_HudHooksRegistered = drawHook && healthHook && armourHook &&
                           weaponHook && ammoHook && clockHook && clockShadowHook;
}

void OnWidgetsInitialized() {
    g_WidgetsReady = true;
    RegisterHudHooks();
}

void OnWidgetsUpdated() {
    // updateWidgetsEvent can run during early game startup before the
    // touch-interface objects have been constructed.
    if (!g_WidgetsReady || !g_Settings.enabled)
        return;

    ApplyWidgetAlpha(CTouchInterface::WIDGET_BUTTON_SPRINT, g_Settings.jumpSprint);
    ApplyWidgetAlpha(CTouchInterface::WIDGET_SWAP_WEAPONS, g_Settings.weaponSelection);
    ApplyWidgetAlpha(CTouchInterface::WIDGET_ENTER_TARGETING, g_Settings.aim);
    ApplyWidgetAlpha(CTouchInterface::WIDGET_EXIT_TARGETING, g_Settings.aim);

    // The normal attack button and the manual-aim shoot button are
    // different widgets on mobile. Keep the fire and melee settings
    // applied to their respective visible controls.
    ApplyWidgetAlpha(CTouchInterface::WIDGET_ATTACK, std::min(g_Settings.fire, g_Settings.melee));
    ApplyWidgetAlpha(CTouchInterface::WIDGET_SHOOT_LOOK, g_Settings.fire);
    ApplyWidgetAlpha(CTouchInterface::WIDGET_VC_SHOOT, g_Settings.fire);
    ApplyWidgetAlpha(CTouchInterface::WIDGET_VC_SHOOT_ALT, g_Settings.fire);
    ApplyWidgetAlpha(CTouchInterface::WIDGET_CAR_SHOOT, g_Settings.fire);

    ApplyWidgetAlpha(CTouchInterface::WIDGET_ENTER_CAR, g_Settings.enterExitVehicle);
    ApplyWidgetAlpha(CTouchInterface::WIDGET_MAP, g_Settings.map);
    ApplyWidgetAlpha(CTouchInterface::WIDGET_RADAR, g_Settings.radar);

    // On-foot movement analog: preserve GTA's touch/release fade and only
    // limit its peak opacity. WIDGET_THUMB_CIRCLE is a global touch marker,
    // not the movement nub; changing it makes camera touches show an analog.
    ApplyMovementAnalogAlpha();

    // Vehicle controls.
    ApplyWidgetAlpha(CTouchInterface::WIDGET_ACCELERATE, g_Settings.vehicleAccelerate);
    ApplyWidgetAlpha(CTouchInterface::WIDGET_BRAKE, g_Settings.vehicleBrake);
    ApplyWidgetAlpha(CTouchInterface::WIDGET_HANDBRAKE, g_Settings.vehicleHandbrake);
    ApplyWidgetAlpha(CTouchInterface::WIDGET_HORN, g_Settings.vehicleHorn);
    ApplyWidgetAlpha(CTouchInterface::WIDGET_VEHICLE_STEER_LEFT, g_Settings.vehicleSteerLeft);
    ApplyWidgetAlpha(CTouchInterface::WIDGET_VEHICLE_STEER_RIGHT, g_Settings.vehicleSteerRight);
    ApplyWidgetAlpha(CTouchInterface::WIDGET_CAM_TOGGLE, g_Settings.vehicleCamera);
    ApplyWidgetAlpha(CTouchInterface::WIDGET_CAR_SHOOT, g_Settings.vehicleShoot);
    ApplyWidgetAlpha(CTouchInterface::WIDGET_VEHICLE_SHOOT_LEFT, g_Settings.vehicleShoot);
    ApplyWidgetAlpha(CTouchInterface::WIDGET_VEHICLE_SHOOT_RIGHT, g_Settings.vehicleShoot);
}

void Init() {
    if (g_EventsRegistered)
        return;

    LoadSettings();
    // Wait for the game's widget construction before touching m_pWidgets.
    Events::initWidgetsEvent += OnWidgetsInitialized;
    Events::updateWidgetsEvent += OnWidgetsUpdated;
    g_EventsRegistered = true;
}
} // namespace TransparentButtons
