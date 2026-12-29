#include "transparent_buttons.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include <mod/amlmod.h>
#include <plugin-sdk/game_sa/Events.h>
#include <plugin-sdk/game_sa/other/Widgets.h>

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
};

Settings g_settings;
bool g_initialized = false;

int ClampPercent(int value) {
    return std::max(0, std::min(100, value));
}

void Trim(char *text) {
    if (!text)
        return;
    size_t len = std::strlen(text);
    while (len && (text[len - 1] == '\n' || text[len - 1] == '\r' || text[len - 1] == ' ' || text[len - 1] == '\t'))
        text[--len] = '\0';
    char *start = text;
    while (*start == ' ' || *start == '\t')
        ++start;
    if (start != text)
        std::memmove(text, start, std::strlen(start) + 1);
}

void WriteDefaultConfig(const char *path) {
    FILE *file = std::fopen(path, "w");
    if (!file)
        return;
    std::fputs(
        "; TransparentButtons - GTA SA Android 2.10 ARM64\n"
        "; 0 = invisible, 100 = fully opaque\n"
        "[General]\n"
        "Enabled=1\n"
        "\n"
        "[Buttons]\n"
        "JumpSprint=100\n"
        "WeaponSelection=100\n"
        "Aim=100\n"
        "Fire=100\n"
        "Melee=100\n"
        "EnterExitVehicle=100\n"
        "Map=100\n"
        "Radar=100\n",
        file);
    std::fclose(file);
}

void LoadConfig() {
    const char *configDir = (aml && aml->GetConfigPath()) ? aml->GetConfigPath() : nullptr;
    if (!configDir || !*configDir)
        return;

    const size_t dirLen = std::strlen(configDir);
    char path[512];
    std::snprintf(path, sizeof(path), "%s%s", configDir,
                  (configDir[dirLen - 1] == '/' || configDir[dirLen - 1] == '\\')
                      ? "TransparentButtons.ini"
                      : "/TransparentButtons.ini");

    FILE *file = std::fopen(path, "r");
    if (!file) {
        WriteDefaultConfig(path);
        file = std::fopen(path, "r");
    }
    if (!file)
        return;

    char line[256];
    char section[64] = "";
    while (std::fgets(line, sizeof(line), file)) {
        Trim(line);
        if (!line[0] || line[0] == ';' || line[0] == '#')
            continue;
        const size_t len = std::strlen(line);
        if (line[0] == '[' && len > 2 && line[len - 1] == ']') {
            line[len - 1] = '\0';
            std::snprintf(section, sizeof(section), "%s", line + 1);
            continue;
        }

        char *equals = std::strchr(line, '=');
        if (!equals)
            continue;
        *equals++ = '\0';
        Trim(line);
        Trim(equals);
        const int value = std::atoi(equals);

        if (std::strcmp(section, "General") == 0 && std::strcmp(line, "Enabled") == 0)
            g_settings.enabled = value != 0;
        else if (std::strcmp(section, "Buttons") == 0) {
            if (std::strcmp(line, "JumpSprint") == 0) g_settings.jumpSprint = ClampPercent(value);
            else if (std::strcmp(line, "WeaponSelection") == 0) g_settings.weaponSelection = ClampPercent(value);
            else if (std::strcmp(line, "Aim") == 0) g_settings.aim = ClampPercent(value);
            else if (std::strcmp(line, "Fire") == 0) g_settings.fire = ClampPercent(value);
            else if (std::strcmp(line, "Melee") == 0) g_settings.melee = ClampPercent(value);
            else if (std::strcmp(line, "EnterExitVehicle") == 0) g_settings.enterExitVehicle = ClampPercent(value);
            else if (std::strcmp(line, "Map") == 0) g_settings.map = ClampPercent(value);
            else if (std::strcmp(line, "Radar") == 0) g_settings.radar = ClampPercent(value);
        }
    }
    std::fclose(file);
}

int AlphaFromPercent(int percent) {
    return (ClampPercent(percent) * 255 + 50) / 100;
}

void SetWidgetAlpha(int widgetId, int percent) {
    CWidget **widgets = CTouchInterface::m_pWidgets();
    if (!widgets)
        return;

    CWidget *widget = widgets[widgetId];
    if (!widget)
        return;

    // Never touch disabled/contextual widgets. GTA owns their visibility and lifecycle.
    // This prevents swimming, reload, targeting-mode and vehicle controls from being
    // modified while they are not part of the current HUD context.
    if (!widget->GetEnabled())
        return;

    // Change only visual alpha; do not modify enabled state, texture, geometry or hitbox.
    widget->m_Color.a = static_cast<unsigned char>(AlphaFromPercent(percent));
}

void ApplyWidgetOpacity() {
    if (!g_initialized || !g_settings.enabled)
        return;

    // Only the normal on-foot sprint/jump control belongs to this setting.
    // Swim, dive and minigame controls are deliberately left to the game.
    SetWidgetAlpha(CTouchInterface::WIDGET_BUTTON_SPRINT, g_settings.jumpSprint);

    SetWidgetAlpha(CTouchInterface::WIDGET_SWAP_WEAPONS, g_settings.weaponSelection);

    // Keep the active targeting control only. Do not recolor alternate shoot-look
    // widgets, which are used by other input contexts on some HUD layouts.
    SetWidgetAlpha(CTouchInterface::WIDGET_ENTER_TARGETING, g_settings.aim);
    SetWidgetAlpha(CTouchInterface::WIDGET_EXIT_TARGETING, g_settings.aim);

    // Vanilla Android uses one context-sensitive attack widget for fire/melee.
    SetWidgetAlpha(CTouchInterface::WIDGET_ATTACK, std::min(g_settings.fire, g_settings.melee));

    // The game enables this only when the player can enter/exit a vehicle.
    SetWidgetAlpha(CTouchInterface::WIDGET_ENTER_CAR, g_settings.enterExitVehicle);
    SetWidgetAlpha(CTouchInterface::WIDGET_MAP, g_settings.map);
    SetWidgetAlpha(CTouchInterface::WIDGET_RADAR, g_settings.radar);
}

void OnWidgetsUpdated() {
    ApplyWidgetOpacity();
}
} // namespace

namespace TransparentButtons {
void Init() {
    if (g_initialized)
        return;
    LoadConfig();
    g_initialized = true;

    Events::updateWidgetsEvent += OnWidgetsUpdated;
    OnWidgetsUpdated();
}
} // namespace TransparentButtons
