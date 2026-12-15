<div align="center">

# Kingdom Enhanced

[![Release](https://img.shields.io/badge/Release-v0.7.5--alpha-gold.svg)](https://github.com/Zaykus/KingdomEnhanced/releases)
[![Platform](https://img.shields.io/badge/Platform-Windows%20x64%20(DirectX%2011%20%2F%2012)-blue.svg)](#)
[![Unity Engine](https://img.shields.io/badge/Unity-IL2CPP%2064--bit-lightgrey.svg)](#)
[![License](https://img.shields.io/badge/License-All%20Rights%20Reserved-red.svg)](#legal-disclaimer--eula-compliance)

> [!NOTE]
> This repository is the official **Releases, Issues, and Discussions** hub for **Kingdom Enhanced**. Starting with `v0.8+`, source code is maintained privately (**All Rights Reserved**; see [LICENSE](LICENSE) and [THIRD_PARTY_NOTICES.txt](THIRD_PARTY_NOTICES.txt)).

**Kingdom Enhanced** is a high-performance native C++ enhancement modification and quality-of-life suite for **Kingdom Two Crowns** (IL2CPP 64-bit, DirectX 11 & DirectX 12). 

Created by **Zaykus** as the official standalone continuation and complete native rewrite of the original Kingdom Enhanced project (also known as KTC-mod), engineered from the ground up to restore, stabilize, and dramatically expand the game's modding capabilities with zero external mod loader dependencies.

<br/>

<img width="750" alt="Kingdom Enhanced Banner" src="https://raw.githubusercontent.com/Zaykus/KingdomEnhanced/main/Menu.png" />

</div>

---

<div align="center">

## What's New in v0.7.5-alpha

</div>

`v0.7.5-alpha` is our biggest quality-of-life, menu design, and performance update yet — rebuilt around player feedback and compatible with **Kingdom Two Crowns v2.4.6 – v2.5.1 (including Pharaoh Lands DLC)**:

- **Brand-New 10-Tab Menu Redesign**:
  - Replaced the old cluttered `Cheats` / `Lab` / `Actions` layout with **10 clean, purpose-built tabs** and zero duplicate controls:
    1. **Player** — Survival & Cooldowns (God Mode, Infinite Stamina, No Tool/Mount Cooldowns, Charge Damage Boost, Auto-Feed Mount, Aura Duration), Movement & Scaling (Travel Speed, Game Speed, Player Scale, Auto-Gallop), Quick Teleport, and all 12 Divine Weapons with Artemis/Thor/Ra sliders.
    2. **Economy** — Quick Resources, Big Bag (`100`–`1000`), 1 Coin Everything, Buoyant Currency, Farm Output Boost, Auto-Pay Nearby Coin Shrines, Coin/Bag multipliers, and the full Royal Banker Vault (Deposit/Withdraw/Sweep + Auto-Bank Overflow + Auto-Sweep).
    3. **Army** — Invincible Army, Kill Enemies, Destroy Portals, Recruit Vagrants, Max Army, Drop Tools & Weapons, Squad Rally (L/R), Archery & Unit Buffs (Fire Arrows, Fire Rate, Elite Knights with 3 sliders, Berserker Rage, Ninja Speed), and Siege Weaponry (Ballista, Catapult + Fire Barrels + +5 Loader, Space Boulder).
    4. **Kingdom** — Time, Weather & Seasons, Kingdom & Technology (Castle Upgrade, Repair Walls, Indestructible Walls, Auto-Repair Damaged Walls, Complete Boat, Stone/Iron Tech), Builders & Forest (Instant Build, Hyper Builders, Clear Forest, Cut Selected Trees, Auto-Chop, Protect Vagrant & Merchant Camps), and Population & Wildlife (Larger Camps, Rapid Citizen Housing, Animal Spawn Boost, Recruit Cap, Camp Max Vagrants & Spawn Rate).
    5. **Spawner** — Spawn Citizens, Hermits, Animals, Mounts, and Greed at your chosen location.
    6. **Hard Mode** — Custom difficulty multipliers (Waves, Speed, Portals, Queen HP, Threat) & No Crown Stealing.
    7. **Monitor** — Live census, POI list, Encyclopedia Catalog, and Tactical Radar.
    8. **Music Hub** — Full in-game soundtrack jukebox, pitch/speed, repeat/shuffle, favorites, and track lock.
    9. **Settings** — 7 Languages, HUD & Overlay toggles, UI/Font scaling presets (`1080p`/`1440p`/`4K`), full Hotkeys customization, Quick Presets (`QoL Only`, `Sandbox`, `Hardcore`), and 2 Custom Save/Load Profile Slots.
    10. **Logs** — Live filterable runtime log viewer (`All`, `Action`, `Success`, `Error`, `Detail`).
- **New Quality-of-Life & Gameplay Features**:
  - **Blood Moon Countdown**: Live `Blood Moon: Xd` / `Blood Moon TONIGHT` indicator built right into the Top-Center HUD.
  - **Auto-Repair Damaged Walls**: Automatically heals damaged walls back to full health while keeping Greed damage realistic (with **Indestructible Walls** renamed for clarity).
  - **Auto-Feed Mount & Auto-Gallop**: Keep your mount permanently well-fed without grazing, and enable automatic sprinting while moving.
  - **Auto-Pay Nearby Coin Shrines**: Automatically pays nearby coin-based shrines as you ride past (strictly coins only — never auto-spends Gems).
  - **Expanded Remote Shop Hotkeys (`1`–`7`)**: Buy **Archer (`1`)**, **Worker (`2`)**, **Farmer (`3`)**, **Pike/Ninja/Javelin (`4`)**, **Fire Barrel (`5`)**, **Knight Banner (`6`)**, and **Iron Sword (`7`)** from anywhere on the island.
  - **Config Presets & Custom Save Slots**: Switch instantly between **QoL Only**, **Sandbox**, and **Hardcore**, or save/load up to **2 custom personal profiles**.
  - **Unit, Siege & World Controls**: **Elite Knights** (sliders for Squad Size, Coin Capacity, and Shield HP), **Catapult Fire Barrels & +5 Barrel Loader**, **Vagrant Camp Capacity & Spawn Rate** sliders, **Customizable Launch Boulder Hotkey** (rebind or disable `Space` in Settings), plus **Farm Output Boost**, **Animal Spawn Boost**, **Berserker Rage**, **Ninja Speed Boost**, **Rapid Citizen Housing**, and **Charge Damage Boost**.
- **Major Performance, Smoothness & Stability Overhaul**:
  - **Much Faster First Load**: Eliminated the first-load freeze when entering a world so the mod and HUD appear smoothly without stalling the game.
  - **Silky-Smooth Movement & Radar**: Fixed micro-stutter while riding/dismounting, smoothed out island transitions, and optimized map/radar updates for large late-game kingdoms.
  - **Stronger Camp Protection & Bug Fixes**: Hardened **Protect Vagrant Camps** and **Protect Merchant Camp** so camps stay safe even if nearby trees are cleared, and fixed **Buoyant Currency** so saved/overflow coins can always be picked back up cleanly.

<details>
<summary><b>Earlier v0.7.0 – v0.7.4 Highlights (for players upgrading from v0.6.x)</b></summary>

- **Full Pharaoh Lands DLC Support**: All 4 Pharaoh Divine Weapons (**Staff of Ra** with custom sliders, **Book of the Dead**, **Flail of Anubis**, **Scepter of Khonsu**), all 7 Pharaoh Mounts (**Camel**, **Crocodile**, **Black Cat**, **Scarab**, **Scorpion**, **Egypt Chariot**, **Skeleton Horse**), **Javelin Throwers**, **Demolisher Hermit**, **Javelin Statue**, **Lurkers**, **Drop Javelin / Papyrus Scroll / Scythe**, and sandstorm suppression.
- **Royal Music Hub**: Full native soundtrack jukebox with seekbar, speed/pitch (`0.50x`–`2.00x`), repeat/shuffle, lock track, favorites, Music-Only Mode, and media hotkeys.
- **Quick Teleport, Cut Selected Trees (`T`), Auto-Chop, 1 Coin Everything, Mount Ability No Cooldown & Always Show Cursor**.
- **DirectX 11/12 Hardening, Read-Only Update Notifier & Full 7-Language Localization** (EN, ZH, KO, ES, DE, FR, AR RTL).

</details>

---

<div align="center">

## Features

</div>

### 1. Player, Economy & Royal Banking
- **Survival & Mount QoL**: Invincible Mode, Infinite Stamina, No Tool/Mount Cooldowns, **Auto-Feed Mount**, **Auto-Gallop**, Charge Damage Boost, Travel/Game Speed multipliers, Player Scale, and Quick Teleport (Town Center, Farmland Cycle, Left/Right Wall).
- **Divine Artifacts & Relics**: Equip and customize all 12 legendary weapons (including Thor's Hammer, Artemis's Bow, Staff of Ra, Book of the Dead, Flail of Anubis, Scepter of Khonsu, and more).
- **Expanded Royal Purse & Economy**: Big Bag presets (`100`–`1000` coins), **1 Coin Everything**, **Buoyant Currency**, **Farm Output Boost**, **Auto-Pay Nearby Coin Shrines**, Coin Income & Bag Drop multipliers.
- **Royal Banker Vault Controls**: Deposit/Withdraw directly, **Smart Ground Coin Sweeper**, and **Auto-Bank Overflow**.

### 2. Army, Siege & Tactical Defense
- **Military & Squad Control**: Invincible Army, Kill Enemies, Destroy Portals, Recruit Vagrants, Max Army, and Left/Right **Knight Squad Rally**.
- **Drop Tools & Weapons**: Drop Bows, Hammers, Scythes, Pikes, Katanas, Javelins, Papyrus Scrolls, and Norse Round Shields anywhere on the island.
- **Unit Buffs & Archery**: Standalone Flaming Arrows, independent Ground Archer & Watchtower fire rates, **Elite Knights** (with Squad Size, Coin Capacity, and Shield HP sliders), **Berserker Rage**, and **Ninja Speed Boost**.
- **Siege Weaponry**: Ballista helpers, **Catapult Fire Barrels & +5 Loader**, and customizable **Launch Catapult Boulder** hotkey.

### 3. Kingdom, Builders & World Controls
- **Walls, Castle & Boat**: One-click Castle Upgrade, Instant Wall Repair, **Indestructible Walls**, **Auto-Repair Damaged Walls**, Stone/Iron Tech unlocks, and **Complete & Launch Boat**.
- **Builders & Forest**: Instant Build, Hyper Builders, **Cut Selected Trees (`T`)**, **Auto-Chop**, Smart Edge-Wall Forest Clearing, and hardened **Protect Vagrant Camps** & **Protect Merchant Camp** shields.
- **Time, Weather & Population**: Instant Season/Weather switches, Lock Summer, Clear Weather, Skip Phase/Day, Disable Blood Moon, **Larger Camps**, **Rapid Citizen Housing**, **Animal Spawn Boost**, and **Camp Capacity & Spawn Rate** sliders.

### 4. Spawner & Hard Mode
- **Full Spawner**: Spawn Citizens, Hermits, Animals, all 27+ Mounts across every DLC, and all Greed types at your chosen target location (Monarch, Castle, Left Wall, or Right Wall).
- **Custom Hard Mode**: Scale Greed wave size, speed, portal strength, Queen HP, threat level, and toggle No Crown Stealing.

### 5. Symmetrical Panoramic Minimap (M), Monitor HUD (F4) & Top Bar (F5)
- **Dead-Center Castle Minimap**: Real-time tracking of Monarch, Castle, Walls, Portals, Vagrant Camps, Merchant House, Hermits, Steeds, and Greed (`Ctrl+F` toggles Full Island Reveal; right-click any icon for Teleport/Actions).
- **Live Monitor HUD & Blood Moon Countdown**: Real-time citizen census, fortifications, economy, mount stamina (`N`), and a live **Blood Moon Countdown** on the Top-Center HUD (`F5`).
- **Profiles & Presets**: Instant **QoL Only**, **Sandbox**, and **Hardcore** presets plus **2 Custom Save/Load Profile Slots**, UI/Font scaling presets (`1080p`/`1440p`/`4K`), and full **7-language localization** (including RTL Arabic).

### 6. Royal Music Hub
- **In-Game Soundtrack Jukebox**: Browse and play any track from the active campaign/biome with live seekbar, Speed/Pitch (`0.50x`–`2.00x`), Repeat/Shuffle, **Lock Track**, persistent **Favorites**, **Music-Only Mode**, smooth crossfades, and custom media hotkeys.

---

<div align="center">

## Default Controls & Hotkeys

</div>

| Hotkey | Action |
|---|---|
| **F1** or **Insert** | Toggle Main Enhancement Menu |
| **F4** | Toggle Kingdom Monitor HUD |
| **F5** | Toggle Top-Center Status Bar HUD (configurable or sync with F4) |
| **M** | Toggle Symmetrical Panoramic Top Minimap |
| **N** | Toggle Mount Stamina Gauge |
| **Ctrl + F** | Toggle Minimap Full Island Reveal |
| **Spacebar** | Launch Catapult Boulder (customizable or disableable in Settings) |
| **C** | Drop Coins (Configurable burst amount) |
| **G** | Drop Gems (Configurable burst amount) |
| **T** | Cut Selected / Marked Trees (Configurable) |
| **F** | Trigger Equipped Divine Weapon Special Ability |
| **1 – 7** | Remote Shop Instant Buy (`1` Archer, `2` Worker, `3` Farmer, `4` Pike/Ninja/Javelin, `5` Fire Barrel, `6` Knight Banner, `7` Iron Sword) |

*All hotkeys (including Remote Shop, Launch Boulder, Auto-Chop Trees, and Music Play/Pause & Next Track) can be customized or disabled in-game via **Menu -> Settings -> Hotkeys** or directly in `KingdomEnhanced.ini`.*

---

<div align="center">

## Installation

</div>

1. Download the latest release archive (`KingdomEnhanced-v0.7.5-alpha.zip`).
2. Extract the archive contents (`version.dll` and `README.txt`).
3. Move `version.dll` directly into your Kingdom Two Crowns game folder (the directory containing `KingdomTwoCrowns.exe`):
   - *Example Steam path*: `C:\Program Files (x86)\Steam\steamapps\common\Kingdom Two Crowns\`
4. Launch the game normally and press **F1** to open the menu (`KingdomEnhanced.ini` is auto-generated on first launch).

### Uninstallation
Simply delete `version.dll` and `KingdomEnhanced.ini` from your game folder. The original game files remain completely untouched.

---

<div align="center">

## Configuration (`KingdomEnhanced.ini`)

</div>

The mod automatically generates and maintains `KingdomEnhanced.ini` in the game directory. Settings can be edited live via the **F1** in-game menu or manually with any text editor:

```ini
[General]
Language=English      ; English, Chinese, Korean, Spanish, German, French, Arabic

[Modules]
EnableMinimap=1       ; Panoramic top radar map
EnableStaminaBar=1    ; Mount stamina gauge
EnableHotkeys=1       ; Boulder/teleport hotkeys
UIScale=1.00          ; 0.75x - 2.50x display scale
BoldFont=0            ; 1 = Bolder text font
MonitorAlpha=0.55     ; Translucency of F4 HUD

[Cheats]
GodMode=0
InfiniteStamina=1
SpeedMultiplier=2.00
```

---

<div align="center">

## Frequently Asked Questions (FAQ)

</div>

#### Q: Does this mod work with the latest Steam / GOG release of Kingdom Two Crowns?
**A:** Yes. The mod is built against the 64-bit Unity IL2CPP runtime with native DirectX 11 and DirectX 12 renderers.

#### Q: Do I need BepInEx, MelonLoader, or Mono?
**A:** No. Kingdom Enhanced is completely standalone. It operates via a native proxy DLL without requiring any third-party mod loader or external runtime framework.

#### Q: Will this cause lag or game stutter?
**A:** No. All rendering is synchronized to the native swapchain present pipeline, and engine interactions run asynchronously on Unity's main thread to prevent frame drops, lag, or stutter.

#### Q: Can I use this on all DLCs?
**A:** Yes. Fully compatible with Medieval (Classic), Shogun, Dead Lands, Norse Lands, Call of Olympus, and Pharaoh Lands.

#### Q: The mod loads in `KingdomEnhanced.log` and hotkeys work, but the overlay/menu is not visible on screen. How do I fix it?
**A:** Overlay tools such as **RivaTuner Statistics Server (RTSS)** / **MSI Afterburner** can conflict with the DirectX overlay hook. Open **RivaTuner Statistics Server**, add `KingdomTwoCrowns.exe`, and set **Application Detection Level** to **None**.

#### Q: Why does Windows Defender / my antivirus sometimes warn about `version.dll`?
**A:** `version.dll` is an unsigned native C++ proxy DLL that hooks DirectX and Unity IL2CPP memory, so automated machine-learning scanners can occasionally false-flag new builds right after upload. Releases are compiled cleanly via GitHub Actions with no binary packers/protectors, and the built-in update checker is strictly read-only (no binary downloading or external extractors) so Windows Defender scans it cleanly.

---

<div align="center">

## Legal Disclaimer & EULA Compliance

</div>

> [!IMPORTANT]
> **Please read this disclaimer carefully before using this software.**

1. **Non-Commercial & Fan-Made**: This modification is an independent, non-commercial fan project developed strictly for educational, research, and single-player entertainment purposes.
2. **Intellectual Property**: **Kingdom Two Crowns**, its assets, artwork, audio, trademarks, and associated intellectual property are the exclusive property of **Raw Fury**, **Fury Studios**, and **Coatsink**. The creators of this modification claim no ownership over any original game assets or trademarks.
3. **No Redistribution of Proprietary Assets**: This software does NOT contain, package, or distribute any copyrighted game binaries, proprietary art, sound, or game code. It operates solely as a dynamic runtime memory interop module (`version.dll`) linking user-owned game files on the user's local machine.
4. **Offline & Single-Player Intended**: This modification is designed exclusively for offline and single-player gameplay. It is not intended to bypass software copy protection, DRM, or gain unfair advantage in competitive network environments.
5. **Fair Use & Reverse Engineering**: Code analysis and runtime hooks are implemented in compliance with jurisdictional fair-use provisions for software interoperability and user customization.
6. **No Warranty**: This software is provided *"as-is"*, without warranty of any kind, express or implied. Users assume all responsibility for the use of this software.

---

<div align="center">

## Credits & Acknowledgments

</div>

- **Zaykus** — Lead Developer  
  Architecture, Native C++ Suite, Accessibility systems, DirectX 12 Hook & UI everything lol
- **Abevol** — Framework & Engine Research  
  Engine analysis and IL2CPP reverse engineering groundwork + open source mod ([https://github.com/abevol](https://github.com/abevol))
- **Community Testers and special thanks to Zeternal-1**  
  Accessibility validation, testing, profiling, and community feedback
- **Dear ImGui** (Omar Cornut) — Immediate mode graphical user interface library
- **MinHook** (Tsuda Kageyu) — The Minimalistic x86/x64 API Hooking Library
