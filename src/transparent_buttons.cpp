#include "transparent_buttons.h"

#include <mod/amlmod.h>
#include <plugin-sdk/game_sa/Events.h>
#include <plugin-sdk/game_sa/base/Timer.h>
#include <plugin-sdk/game_sa/other/Widgets.h>
#include <plugin-sdk/renderware/imgui/imgui_impl_renderware.h>
#include <mod/thirdparty/imgui/imgui.h>
#include <plugin-sdk/game_sa/engine/RsGlobal.h>

#include <algorithm>
#include <array>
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
    int aim = 100;
    int fire = 100;
    int melee = 100;
    int enterExitVehicle = 100;
    int vehicleCamera = 100;
    int vehicleMission = 100;
    int hydraulics = 100;
    int radar = 100;
    int movementAnalog = 100;
    int vehicleAccelerate = 100;
    int vehicleBrake = 100;
    int vehicleHandbrake = 100;
    int vehicleHorn = 100;
    int vehicleSteerLeft = 100;
    int vehicleSteerRight = 100;
    int vehicleShoot = 100;
    int clock = 100;
    int weaponHud = 100;
    int health = 100;
    int armour = 100;
};

Settings g_Settings;
bool g_OverlayOpen = false;
bool g_OverlayInitialized = false;
char g_ConfigPath[512] = {};
bool g_WidgetsReady = false;
bool g_EventsRegistered = false;
bool g_HudHooksRegistered = false;
bool g_HealthHookRegistered = false;
bool g_ArmourHookRegistered = false;
bool g_WeaponIconHookRegistered = false;
bool g_WeaponAmmoHookRegistered = false;
bool g_WidgetFadeHookRegistered = false;
bool g_MovementUpdateHookRegistered = false;

using WidgetUpdateFn = void (*)(CWidget *);
using HudBarFn = void (*)(void *, int, float);
using HudWeaponFn = void (*)(void *, void *, CRect, float);
using HudAmmoFn = void (*)(void *, void *, CRect, float);
HudBarFn g_OriginalHealthBar = nullptr;
HudBarFn g_OriginalArmourBar = nullptr;
HudWeaponFn g_OriginalWeaponIcon = nullptr;
HudAmmoFn g_OriginalWeaponAmmo = nullptr;
WidgetUpdateFn g_OriginalWidgetFade = nullptr;
WidgetUpdateFn g_OriginalMovementUpdate = nullptr;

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
    std::string normalized = Trim(value);
    const size_t comment = normalized.find_first_of(";#");
    if (comment != std::string::npos)
        normalized = Trim(normalized.substr(0, comment));
    std::transform(normalized.begin(), normalized.end(), normalized.begin(),
                   [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
    if (normalized == "1" || normalized == "true" || normalized == "yes")
        return true;
    if (normalized == "0" || normalized == "false" || normalized == "no")
        return false;
    return fallback;
}

int ParsePercent(const std::string &value, int fallback) {
    char *end = nullptr;
    const long parsed = std::strtol(value.c_str(), &end, 10);
    if (end == value.c_str())
        return ClampPercent(fallback);
    while (*end == ' ' || *end == '\t')
        ++end;
    if (*end != '\0' && *end != ';' && *end != '#')
        return ClampPercent(fallback);
    if (parsed < 0) return 0;
    if (parsed > 100) return 100;
    return static_cast<int>(parsed);
}


void SaveSettings() {
    if (!g_ConfigPath[0]) return;
    char temporaryPath[sizeof(g_ConfigPath) + 8] = {};
    const int n = std::snprintf(temporaryPath, sizeof(temporaryPath), "%s.tmp", g_ConfigPath);
    if (n <= 0 || static_cast<size_t>(n) >= sizeof(temporaryPath)) return;
    std::ofstream out(temporaryPath, std::ios::out | std::ios::trunc);
    if (!out) return;
    out << "[General]\nEnabled=" << (g_Settings.enabled ? 1 : 0) << "\n\n[Buttons]\n"
        << "JumpSprint=" << g_Settings.jumpSprint << "\n"
        << "Aim=" << g_Settings.aim << "\n" << "Fire=" << g_Settings.fire << "\n" << "Melee=" << g_Settings.melee << "\n"
        << "EnterExitVehicle=" << g_Settings.enterExitVehicle << "\n"
        << "VehicleCamera=" << g_Settings.vehicleCamera << "\n"
        << "VehicleMission=" << g_Settings.vehicleMission << "\n" << "Hydraulics=" << g_Settings.hydraulics << "\n"
        << "Radar=" << g_Settings.radar << "\n" << "MovementAnalog=" << g_Settings.movementAnalog << "\n"
        << "VehicleAccelerate=" << g_Settings.vehicleAccelerate << "\n" << "VehicleBrake=" << g_Settings.vehicleBrake << "\n"
        << "VehicleHandbrake=" << g_Settings.vehicleHandbrake << "\n" << "VehicleHorn=" << g_Settings.vehicleHorn << "\n"
        << "VehicleSteerLeft=" << g_Settings.vehicleSteerLeft << "\n" << "VehicleSteerRight=" << g_Settings.vehicleSteerRight << "\n"
        << "VehicleShoot=" << g_Settings.vehicleShoot << "\n"
        << "Clock=" << g_Settings.clock << "\n" << "WeaponHUD=" << g_Settings.weaponHud << "\n"
        << "Health=" << g_Settings.health << "\n" << "Armour=" << g_Settings.armour << "\n";
    out.flush();
    if (!out.good()) { out.close(); std::remove(temporaryPath); return; }
    out.close();
    if (std::rename(temporaryPath, g_ConfigPath) != 0) std::remove(temporaryPath);
}

void DrawSetting(const char *label, int *value) {
    if (!value) return;
    const float columnWidth = ImGui::GetColumnWidth();
    const float labelWidth = std::clamp(columnWidth * 0.34f, 112.0f, 170.0f);
    const float sliderWidth = std::clamp(columnWidth * 0.36f, 100.0f, 170.0f);
    ImGui::PushID(label);
    ImGui::TextUnformatted(label);
    ImGui::SameLine(labelWidth);
    ImGui::SetNextItemWidth(sliderWidth);
    ImGui::SliderInt("##value", value, 0, 100, "%d%%");
    ImGui::SameLine();
    if (ImGui::SmallButton("-")) *value = ClampPercent(*value - 5);
    ImGui::SameLine();
    if (ImGui::SmallButton("+")) *value = ClampPercent(*value + 5);
    ImGui::PopID();
}

void DrawOverlay() {
    if (!CTimer::m_UserPause) {
        g_OverlayOpen = false;
        return;
    }

    const ImVec2 display = ImGui::GetIO().DisplaySize;
    const float scale = std::clamp(static_cast<float>(RsGlobal.maximumHeight) / 720.0f, 0.8f, 2.0f);
    if (!g_OverlayOpen) {
        ImGui::SetNextWindowPos(ImVec2(14.0f * scale, 14.0f * scale), ImGuiCond_Always);
        ImGui::SetNextWindowBgAlpha(0.78f);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(9.0f * scale, 5.0f * scale));
        if (ImGui::Begin("##TransparentButtonsTag", nullptr,
                         ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_AlwaysAutoResize |
                         ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoFocusOnAppearing)) {
            ImGui::TextColored(ImVec4(0.55f, 0.88f, 0.62f, 1.0f), "●");
            ImGui::SameLine();
            if (ImGui::SmallButton("TRANSPARENT BUTTONS")) g_OverlayOpen = true;
        }
        ImGui::End();
        ImGui::PopStyleVar();
        return;
    }

    ImGui::SetNextWindowPos(ImVec2(0.0f, 0.0f), ImGuiCond_Always);
    ImGui::SetNextWindowSize(display, ImGuiCond_Always);
    ImGui::SetNextWindowBgAlpha(0.96f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(16.0f * scale, 12.0f * scale));
    const ImGuiWindowFlags flags = ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize |
        ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoSavedSettings;
    if (ImGui::Begin("Transparent Buttons Editor", nullptr, flags)) {
        ImGui::Text("TRANSPARENT BUTTONS");
        ImGui::SameLine();
        ImGui::TextDisabled("LIVE PREVIEW  |  0-100%%");
        ImGui::Separator();

        ImGui::Columns(3, "##settings_columns", false);
        DrawSetting("Jump / Sprint", &g_Settings.jumpSprint);
        ImGui::NextColumn();
        DrawSetting("Aim", &g_Settings.aim);
        ImGui::NextColumn();
        DrawSetting("Fire", &g_Settings.fire);
        ImGui::NextColumn();
        DrawSetting("Melee", &g_Settings.melee);
        ImGui::NextColumn();
        DrawSetting("Enter / Exit Vehicle", &g_Settings.enterExitVehicle);
        ImGui::NextColumn();
        DrawSetting("Vehicle Camera", &g_Settings.vehicleCamera);
        ImGui::NextColumn();
        DrawSetting("Vehicle Mission", &g_Settings.vehicleMission);
        ImGui::NextColumn();
        DrawSetting("Radar HUD", &g_Settings.radar);
        ImGui::NextColumn();
        DrawSetting("Movement Analog", &g_Settings.movementAnalog);
        ImGui::NextColumn();
        DrawSetting("Vehicle Accelerate", &g_Settings.vehicleAccelerate);
        ImGui::NextColumn();
        DrawSetting("Vehicle Brake", &g_Settings.vehicleBrake);
        ImGui::NextColumn();
        DrawSetting("Vehicle Handbrake", &g_Settings.vehicleHandbrake);
        ImGui::NextColumn();
        DrawSetting("Vehicle Horn", &g_Settings.vehicleHorn);
        ImGui::NextColumn();
        DrawSetting("Vehicle Steer Left", &g_Settings.vehicleSteerLeft);
        ImGui::NextColumn();
        DrawSetting("Vehicle Steer Right", &g_Settings.vehicleSteerRight);
        ImGui::NextColumn();
        DrawSetting("Hydraulics", &g_Settings.hydraulics);
        ImGui::NextColumn();
        DrawSetting("Vehicle Shoot", &g_Settings.vehicleShoot);
        ImGui::NextColumn();
        DrawSetting("Clock", &g_Settings.clock);
        ImGui::NextColumn();
        DrawSetting("Weapon HUD", &g_Settings.weaponHud);
        ImGui::NextColumn();
        DrawSetting("Health", &g_Settings.health);
        ImGui::NextColumn();
        DrawSetting("Armour", &g_Settings.armour);
        ImGui::Columns(1);

        ImGui::Separator();
        if (ImGui::Button("SAVE INI", ImVec2(120.0f * scale, 36.0f * scale))) SaveSettings();
        ImGui::SameLine();
        if (ImGui::Button("RESET 100%", ImVec2(130.0f * scale, 36.0f * scale))) g_Settings = Settings{};
        ImGui::SameLine();
        if (ImGui::Button("CLOSE", ImVec2(100.0f * scale, 36.0f * scale))) g_OverlayOpen = false;
    }
    ImGui::End();
    ImGui::PopStyleVar(2);
}

void LoadSettings() {
    if (!aml)
        return;

    const char *configDir = aml->GetConfigPath();
    if (!configDir || !*configDir)
        return;

    const int pathLength = std::snprintf(g_ConfigPath, sizeof(g_ConfigPath),
                                         "%s/TransparentButtons.ini", configDir);
    if (pathLength <= 0 || static_cast<size_t>(pathLength) >= sizeof(g_ConfigPath))
        return;

    std::ifstream input(g_ConfigPath);
    if (!input.is_open() && aml->FileExists(g_ConfigPath))
        return; // Existing but unreadable: never overwrite it with defaults.

    std::string contents;
    bool hasGeneral = false, hasButtons = false, hasEnabled = false;
    bool hasJumpSprint = false, hasAim = false;
    bool hasFire = false, hasMelee = false, hasEnterExitVehicle = false, hasVehicleCamera = false;
    bool hasVehicleMission = false, hasHydraulics = false;
    bool hasRadar = false, hasMovementAnalog = false;
    bool hasVehicleAccelerate = false, hasVehicleBrake = false;
    bool hasVehicleHandbrake = false, hasVehicleHorn = false;
    bool hasVehicleSteerLeft = false, hasVehicleSteerRight = false;
    bool hasVehicleShoot = false;
    bool hasClock = false, hasWeaponHud = false, hasHealth = false, hasArmour = false;
    std::string section, line;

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
            if (key == "JumpSprint") { g_Settings.jumpSprint = ParsePercent(value, g_Settings.jumpSprint); hasJumpSprint = true; }
            else if (key == "Aim") { g_Settings.aim = ParsePercent(value, g_Settings.aim); hasAim = true; }
            else if (key == "Fire") { g_Settings.fire = ParsePercent(value, g_Settings.fire); hasFire = true; }
            else if (key == "Melee") { g_Settings.melee = ParsePercent(value, g_Settings.melee); hasMelee = true; }
            else if (key == "EnterExitVehicle") { g_Settings.enterExitVehicle = ParsePercent(value, g_Settings.enterExitVehicle); hasEnterExitVehicle = true; }
            else if (key == "VehicleCamera") { g_Settings.vehicleCamera = ParsePercent(value, g_Settings.vehicleCamera); hasVehicleCamera = true; }
            else if (key == "VehicleMission") { g_Settings.vehicleMission = ParsePercent(value, g_Settings.vehicleMission); hasVehicleMission = true; }
            else if (key == "Hydraulics") { g_Settings.hydraulics = ParsePercent(value, g_Settings.hydraulics); hasHydraulics = true; }
            else if (key == "Radar") { g_Settings.radar = ParsePercent(value, g_Settings.radar); hasRadar = true; }
            else if (key == "MovementAnalog") { g_Settings.movementAnalog = ParsePercent(value, g_Settings.movementAnalog); hasMovementAnalog = true; }
            else if (key == "VehicleAccelerate") { g_Settings.vehicleAccelerate = ParsePercent(value, g_Settings.vehicleAccelerate); hasVehicleAccelerate = true; }
            else if (key == "VehicleBrake") { g_Settings.vehicleBrake = ParsePercent(value, g_Settings.vehicleBrake); hasVehicleBrake = true; }
            else if (key == "VehicleHandbrake") { g_Settings.vehicleHandbrake = ParsePercent(value, g_Settings.vehicleHandbrake); hasVehicleHandbrake = true; }
            else if (key == "VehicleHorn") { g_Settings.vehicleHorn = ParsePercent(value, g_Settings.vehicleHorn); hasVehicleHorn = true; }
            else if (key == "VehicleSteerLeft") { g_Settings.vehicleSteerLeft = ParsePercent(value, g_Settings.vehicleSteerLeft); hasVehicleSteerLeft = true; }
            else if (key == "VehicleSteerRight") { g_Settings.vehicleSteerRight = ParsePercent(value, g_Settings.vehicleSteerRight); hasVehicleSteerRight = true; }
            else if (key == "VehicleShoot") { g_Settings.vehicleShoot = ParsePercent(value, g_Settings.vehicleShoot); hasVehicleShoot = true; }
            else if (key == "Clock") { g_Settings.clock = ParsePercent(value, g_Settings.clock); hasClock = true; }
            else if (key == "WeaponHUD") { g_Settings.weaponHud = ParsePercent(value, g_Settings.weaponHud); hasWeaponHud = true; }
            else if (key == "Health") { g_Settings.health = ParsePercent(value, g_Settings.health); hasHealth = true; }
            else if (key == "Armour") { g_Settings.armour = ParsePercent(value, g_Settings.armour); hasArmour = true; }
        }
    }
    if (input.is_open() && input.bad())
        return;
    input.close();

    const bool missingButtons =
        !hasButtons || !hasJumpSprint || !hasAim || !hasFire ||
        !hasMelee || !hasEnterExitVehicle || !hasVehicleCamera || !hasVehicleMission || !hasHydraulics || !hasRadar || !hasMovementAnalog ||
        !hasVehicleAccelerate || !hasVehicleBrake || !hasVehicleHandbrake || !hasVehicleHorn ||
        !hasVehicleSteerLeft || !hasVehicleSteerRight || !hasVehicleShoot ||
        !hasClock || !hasWeaponHud || !hasHealth || !hasArmour;
    if (hasGeneral && hasEnabled && !missingButtons)
        return;

    if (!contents.empty() && contents.back() != '\n')
        contents += "\n";
    if (!hasGeneral || !hasEnabled) {
        contents += "\n[General]\n";
        if (!hasEnabled) contents += "Enabled=1\n";
    }
    if (missingButtons) {
        contents += "\n[Buttons]\n";
        if (!hasJumpSprint) contents += "JumpSprint=100\n";
        if (!hasAim) contents += "Aim=100\n";
        if (!hasFire) contents += "Fire=100\n";
        if (!hasMelee) contents += "Melee=100\n";
        if (!hasEnterExitVehicle) contents += "EnterExitVehicle=100\n";
        if (!hasVehicleCamera) contents += "VehicleCamera=100\n";
        if (!hasVehicleMission) contents += "VehicleMission=100\n";
        if (!hasHydraulics) contents += "Hydraulics=100\n";
        if (!hasRadar) contents += "Radar=100\n";
        if (!hasMovementAnalog) contents += "MovementAnalog=100\n";
        if (!hasVehicleAccelerate) contents += "VehicleAccelerate=100\n";
        if (!hasVehicleBrake) contents += "VehicleBrake=100\n";
        if (!hasVehicleHandbrake) contents += "VehicleHandbrake=100\n";
        if (!hasVehicleHorn) contents += "VehicleHorn=100\n";
        if (!hasVehicleSteerLeft) contents += "VehicleSteerLeft=100\n";
        if (!hasVehicleSteerRight) contents += "VehicleSteerRight=100\n";
        if (!hasVehicleShoot) contents += "VehicleShoot=100\n";
        if (!hasClock) contents += "Clock=100\n";
        if (!hasWeaponHud) contents += "WeaponHUD=100\n";
        if (!hasHealth) contents += "Health=100\n";
        if (!hasArmour) contents += "Armour=100\n";
    }

    char temporaryPath[sizeof(g_ConfigPath) + 8] = {};
    const int temporaryLength = std::snprintf(temporaryPath, sizeof(temporaryPath),
                                              "%s.tmp", g_ConfigPath);
    if (temporaryLength <= 0 || static_cast<size_t>(temporaryLength) >= sizeof(temporaryPath))
        return;

    {
        std::ofstream output(temporaryPath, std::ios::out | std::ios::trunc);
        if (!output)
            return;
        output.write(contents.data(), static_cast<std::streamsize>(contents.size()));
        output.flush();
        if (!output.good()) {
            output.close();
            std::remove(temporaryPath);
            return;
        }
    }

    if (std::rename(temporaryPath, g_ConfigPath) != 0)
        std::remove(temporaryPath);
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

    // Treat the configured opacity as a ceiling, not a forced value.
    // GTA may temporarily fade controls during movement/jump transitions;
    // replacing alpha every frame would cancel that native fade and cause
    // a brief flash when the widget remains enabled.
    const uint8_t maxAlpha = AlphaFromPercent(percent);
    if (widget->m_Color.a > maxAlpha)
        widget->m_Color.a = maxAlpha;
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

void HookHealthBar(void *self, int player, float y) {
    if (!g_OriginalHealthBar || !self)
        return;
    CWidget *widget = static_cast<CWidget *>(self);
    const uint8_t oldAlpha = widget->m_Color.a;
    widget->m_Color.a = AlphaFromPercent(g_Settings.health);
    g_OriginalHealthBar(self, player, y);
    widget->m_Color.a = oldAlpha;
}

void HookArmourBar(void *self, int player, float y) {
    if (!g_OriginalArmourBar || !self)
        return;
    CWidget *widget = static_cast<CWidget *>(self);
    const uint8_t oldAlpha = widget->m_Color.a;
    widget->m_Color.a = AlphaFromPercent(g_Settings.armour);
    g_OriginalArmourBar(self, player, y);
    widget->m_Color.a = oldAlpha;
}

void HookWeaponIcon(void *self, void *ped, CRect rect, float alpha) {
    if (g_OriginalWeaponIcon)
        g_OriginalWeaponIcon(self, ped, rect,
            static_cast<float>(AlphaFromPercent(g_Settings.weaponHud)));
}

void HookWeaponAmmo(void *self, void *ped, CRect rect, float alpha) {
    if (g_OriginalWeaponAmmo)
        g_OriginalWeaponAmmo(self, ped, rect,
            static_cast<float>(AlphaFromPercent(g_Settings.weaponHud)));
}

int PercentForWidgetId(int id) {
    switch (id) {
        case CTouchInterface::WIDGET_BUTTON_SPRINT: return g_Settings.jumpSprint;
        case CTouchInterface::WIDGET_ENTER_TARGETING:
        case CTouchInterface::WIDGET_EXIT_TARGETING: return g_Settings.aim;
        case CTouchInterface::WIDGET_ATTACK: return std::min(g_Settings.fire, g_Settings.melee);
        case CTouchInterface::WIDGET_SHOOT_LOOK:
        case CTouchInterface::WIDGET_VC_SHOOT:
        case CTouchInterface::WIDGET_VC_SHOOT_ALT:
        case CTouchInterface::WIDGET_CAR_SHOOT:
        case CTouchInterface::WIDGET_VEHICLE_SHOOT_LEFT:
        case CTouchInterface::WIDGET_VEHICLE_SHOOT_RIGHT: return g_Settings.fire;
        case CTouchInterface::WIDGET_ENTER_CAR: return g_Settings.enterExitVehicle;
        case CTouchInterface::WIDGET_CAM_TOGGLE: return g_Settings.vehicleCamera;
        case CTouchInterface::WIDGET_MISSION_START:
        case CTouchInterface::WIDGET_MISSION_START_VIGILANTE: return g_Settings.vehicleMission;
        case CTouchInterface::WIDGET_HYDRAULICS:
        case CTouchInterface::WIDGET_AUTO_HYDRAULICS: return g_Settings.hydraulics;
        case CTouchInterface::WIDGET_RADAR: return g_Settings.radar;
        case CTouchInterface::WIDGET_PED_MOVE: return g_Settings.movementAnalog;
        case CTouchInterface::WIDGET_ACCELERATE: return g_Settings.vehicleAccelerate;
        case CTouchInterface::WIDGET_BRAKE: return g_Settings.vehicleBrake;
        case CTouchInterface::WIDGET_HANDBRAKE: return g_Settings.vehicleHandbrake;
        case CTouchInterface::WIDGET_HORN: return g_Settings.vehicleHorn;
        case CTouchInterface::WIDGET_VEHICLE_STEER_LEFT: return g_Settings.vehicleSteerLeft;
        case CTouchInterface::WIDGET_VEHICLE_STEER_RIGHT: return g_Settings.vehicleSteerRight;
        case 160: return g_Settings.clock;
        default: return -1;
    }
}

void LimitWidgetAlpha(CWidget *widget) {
    if (!widget || !g_Settings.enabled)
        return;

    CWidget **widgets = CTouchInterface::m_pWidgets();
    if (!widgets)
        return;

    for (int id = 0; id < CTouchInterface::NUM_WIDGETS; ++id) {
        if (widgets[id] != widget)
            continue;
        const int percent = PercentForWidgetId(id);
        if (percent >= 0) {
            const uint8_t maxAlpha = AlphaFromPercent(percent);
            if (widget->m_Color.a > maxAlpha)
                widget->m_Color.a = maxAlpha;
        }
        return;
    }
}

void HookWidgetFade(CWidget *widget) {
    if (g_OriginalWidgetFade)
        g_OriginalWidgetFade(widget);
    LimitWidgetAlpha(widget);
}

void HookMovementUpdate(CWidget *widget) {
    if (g_OriginalMovementUpdate)
        g_OriginalMovementUpdate(widget);
    if (!widget || !g_Settings.enabled)
        return;
    const uint8_t maxAlpha = AlphaFromPercent(g_Settings.movementAnalog);
    if (widget->m_Color.a > maxAlpha)
        widget->m_Color.a = maxAlpha;
}

void RegisterFadeHooks() {
    if (!aml)
        return;
    const uintptr_t game = aml->GetLib("libGTASA.so");
    const uintptr_t length = aml->GetLibLength("libGTASA.so");
    if (!game || length < sizeof(uint32_t))
        return;

    const uintptr_t fadeOffset = 0x3731D0;
    const uintptr_t movementOffset = 0x381F08;
    if (!g_WidgetFadeHookRegistered &&
        fadeOffset <= length - sizeof(uint32_t) &&
        (fadeOffset & 3u) == 0 && aml->HasAddrExecFlag(game + fadeOffset)) {
        void *original = nullptr;
        if (aml->Hook(reinterpret_cast<void *>(game + fadeOffset),
                      reinterpret_cast<void *>(HookWidgetFade), &original) && original) {
            g_OriginalWidgetFade = reinterpret_cast<WidgetUpdateFn>(original);
            g_WidgetFadeHookRegistered = true;
        }
    }

    if (!g_MovementUpdateHookRegistered &&
        movementOffset <= length - sizeof(uint32_t) &&
        (movementOffset & 3u) == 0 && aml->HasAddrExecFlag(game + movementOffset)) {
        void *original = nullptr;
        if (aml->Hook(reinterpret_cast<void *>(game + movementOffset),
                      reinterpret_cast<void *>(HookMovementUpdate), &original) && original) {
            g_OriginalMovementUpdate = reinterpret_cast<WidgetUpdateFn>(original);
            g_MovementUpdateHookRegistered = true;
        }
    }
}

void RegisterHudHooks() {
    if (!aml || g_HudHooksRegistered)
        return;

    const uintptr_t game = aml->GetLib("libGTASA.so");
    if (!game)
        return;

    // Validate fixed v2.10 offsets against the mapped game library.
    // Failed hooks can be retried on a later widget-init event; successful
    // hooks are retained and are never patched twice.
    const uintptr_t gameLength = aml->GetLibLength("libGTASA.so");
    const uintptr_t offsets[] = {0x37D770, 0x37D93C, 0x37DC3C, 0x37DE18};
    for (uintptr_t offset : offsets) {
        if (gameLength < sizeof(uint32_t) ||
            offset > gameLength - sizeof(uint32_t) ||
            (offset & 0x3u) != 0 ||
            !aml->HasAddrExecFlag(game + offset))
            return;
    }

    if (!g_HealthHookRegistered) {
        void *original = nullptr;
        g_HealthHookRegistered =
            aml->Hook(reinterpret_cast<void *>(game + offsets[0]),
                      reinterpret_cast<void *>(HookHealthBar), &original) && original;
        if (g_HealthHookRegistered)
            g_OriginalHealthBar = reinterpret_cast<HudBarFn>(original);
    }

    if (!g_ArmourHookRegistered) {
        void *original = nullptr;
        g_ArmourHookRegistered =
            aml->Hook(reinterpret_cast<void *>(game + offsets[1]),
                      reinterpret_cast<void *>(HookArmourBar), &original) && original;
        if (g_ArmourHookRegistered)
            g_OriginalArmourBar = reinterpret_cast<HudBarFn>(original);
    }

    if (!g_WeaponIconHookRegistered) {
        void *original = nullptr;
        g_WeaponIconHookRegistered =
            aml->Hook(reinterpret_cast<void *>(game + offsets[2]),
                      reinterpret_cast<void *>(HookWeaponIcon), &original) && original;
        if (g_WeaponIconHookRegistered)
            g_OriginalWeaponIcon = reinterpret_cast<HudWeaponFn>(original);
    }

    if (!g_WeaponAmmoHookRegistered) {
        void *original = nullptr;
        g_WeaponAmmoHookRegistered =
            aml->Hook(reinterpret_cast<void *>(game + offsets[3]),
                      reinterpret_cast<void *>(HookWeaponAmmo), &original) && original;
        if (g_WeaponAmmoHookRegistered)
            g_OriginalWeaponAmmo = reinterpret_cast<HudAmmoFn>(original);
    }

    g_HudHooksRegistered = g_HealthHookRegistered && g_ArmourHookRegistered &&
                           g_WeaponIconHookRegistered && g_WeaponAmmoHookRegistered;
}

void OnWidgetsInitialized() {
    g_WidgetsReady = true;
    RegisterHudHooks();
    RegisterFadeHooks();
}

void OnWidgetsUpdated() {
    // updateWidgetsEvent can run during early game startup before the
    // touch-interface objects have been constructed.
    if (!g_WidgetsReady || !g_Settings.enabled)
        return;

    ApplyWidgetAlpha(CTouchInterface::WIDGET_BUTTON_SPRINT, g_Settings.jumpSprint);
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

    // Keep all four contextual vehicle controls independent: enter/exit, camera, mission, and hydraulics.
    ApplyWidgetAlpha(CTouchInterface::WIDGET_ENTER_CAR, g_Settings.enterExitVehicle);
    ApplyWidgetAlpha(CTouchInterface::WIDGET_CAM_TOGGLE, g_Settings.vehicleCamera);
    ApplyWidgetAlpha(CTouchInterface::WIDGET_MISSION_START, g_Settings.vehicleMission);
    ApplyWidgetAlpha(CTouchInterface::WIDGET_MISSION_START_VIGILANTE, g_Settings.vehicleMission);
    ApplyWidgetAlpha(CTouchInterface::WIDGET_HYDRAULICS, g_Settings.hydraulics);
    ApplyWidgetAlpha(CTouchInterface::WIDGET_AUTO_HYDRAULICS, g_Settings.hydraulics);
    ApplyWidgetAlpha(CTouchInterface::WIDGET_RADAR, g_Settings.radar);

    // PlayerInfo is widget 160. Its native draw path uses m_Color.a
    // for the clock; health/armour and weapon HUD are independently
    // overridden by their dedicated render-method detours.
    ApplyWidgetAlpha(160, g_Settings.clock);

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
    // In-vehicle camera toggle (vehicle/camera icon in the user's screenshot).
    ApplyWidgetAlpha(CTouchInterface::WIDGET_CAR_SHOOT, g_Settings.vehicleShoot);
    ApplyWidgetAlpha(CTouchInterface::WIDGET_VEHICLE_SHOOT_LEFT, g_Settings.vehicleShoot);
    ApplyWidgetAlpha(CTouchInterface::WIDGET_VEHICLE_SHOOT_RIGHT, g_Settings.vehicleShoot);
}

void Init() {
    if (g_EventsRegistered)
        return;

    LoadSettings();
    if (!g_OverlayInitialized) g_OverlayInitialized = ImGui_ImplRenderWare_Init(DrawOverlay);
    // Wait for the game's widget construction before touching m_pWidgets.
    Events::initWidgetsEvent += OnWidgetsInitialized;
    Events::updateWidgetsEvent += OnWidgetsUpdated;
    g_EventsRegistered = true;
}
} // namespace TransparentButtons
