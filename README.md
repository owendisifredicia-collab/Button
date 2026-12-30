# Transparent Buttons (GTA SA Android)

AML plugin for GTA San Andreas Android 2.10 ARM64. It changes the alpha of selected native touch widgets without replacing textures or changing hitboxes.

## Build
GitHub Actions builds the ARM64 shared library. Download the `TransparentButtons-ARM64` artifact and copy `libTransparentButtons.so` to the AML mods directory.

The workflow obtains the public AML Android plugin template/Plugin-SDK at build time. No SDK headers or third-party runtime libraries are bundled in this repository.

## Configuration
On first load the plugin creates `TransparentButtons.ini` in AML's config directory.

Values are percentages: 0 = invisible, 100 = fully opaque.

```ini
[General]
Enabled=1

[Buttons]
JumpSprint=100
WeaponSelection=100
Aim=100
Fire=100
Melee=100
EnterExitVehicle=100
Map=100
Radar=100
MovementAnalog=100
VehicleAccelerate=100
VehicleBrake=100
VehicleHandbrake=100
VehicleHorn=100
VehicleSteerLeft=100
VehicleSteerRight=100
VehicleCamera=100
VehicleShoot=100
Clock=100
WeaponHUD=100
Health=100
Armour=100
```

**Engine limitation:** GTA SA Android uses one context-sensitive on-foot Attack widget for both weapon fire and melee. Consequently `Fire` and `Melee` are aliases for the same visual widget; they cannot be independently displayed at different alpha values without replacing or redesigning the game's control logic. The plugin uses the lower configured value so either setting can make the shared button more transparent.

Map Button and Radar HUD are separate native widgets. Jump/sprint applies to the sprint, swim/dive and basketball-jump widget IDs exposed by the Android touch interface. Vehicle controls have individual alpha values. `Clock`, `WeaponHUD`, `Health` and `Armour` independently control the HUD clock, weapon icon/ammo, health bar and armour bar. These HUD controls use the ARM64 v2.10 mobile HUD function hooks.

## Compatibility / status
Target: GTA SA Android v2.10 ARM64 (AML). The source targets the public AML Plugin-SDK layout. Runtime verification on a device is still required; Android game builds may differ in widget behavior.

## In-game overlay editor

A compact **TRANSPARENT BUTTONS** launcher is drawn in the top-left corner, styled like a mod status indicator. Tap it to open the editor overlay. All 21 opacity settings have live sliders and 5% decrement/increment buttons. Use **SAVE INI** to persist changes, **RESET 100%** to restore defaults, or **CLOSE** to hide the editor. The overlay uses the AML Plugin-SDK ImGui RenderWare backend and consumes touches only inside its own UI rectangles; touches elsewhere continue to reach the game.
