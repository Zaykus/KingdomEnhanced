<div align="center">

<img width="100%" alt="Kingdom Enhanced — Native C++20 Expansion for Kingdom Two Crowns" src="docs/assets/banner.jpg" />

<br/>

# Kingdom Enhanced

[![Release](https://img.shields.io/badge/Release-v0.8.7-gold.svg)](https://github.com/Zaykus/KingdomEnhanced/releases/tag/v0.8.7)
[![Game](https://img.shields.io/badge/KTC-v2.5.5%20Verified-10B981.svg)](#frequently-asked-questions-faq)
[![Platform](https://img.shields.io/badge/Platform-Windows%20x64%20(DX11%20%7C%20DX12)-blue.svg)](#installation)
[![Languages](https://img.shields.io/badge/Languages-7%20(incl.%20Arabic%20RTL)-purple.svg)](#features)
[![License](https://img.shields.io/badge/License-All%20Rights%20Reserved-red.svg)](#legal-disclaimer--eula-compliance)

> [!NOTE]
> This repository is the official **Releases, Issues, and Discussions** hub for **Kingdom Enhanced**. Starting with `v0.8+`, source code is maintained privately (**All Rights Reserved**; see [LICENSE](LICENSE) and [THIRD_PARTY_NOTICES.txt](THIRD_PARTY_NOTICES.txt)).

**Kingdom Enhanced** is a standalone native C++20 expansion, tactical HUD, and sandbox suite for **Kingdom Two Crowns** (`v2.5.5`, 64-bit IL2CPP, DirectX 11 & DirectX 12) — zero mod loaders required, just drop `version.dll` into your game folder and press **`F1`**.

[What Does It Do?](#what-does-kingdom-enhanced-do) •
[Features](#features) •
[Preview Gallery](#in-game-preview-gallery) •
[Installation](#installation) •
[Latest Release Notes](#latest-release-notes-v087) •
[FAQ](#frequently-asked-questions-faq)

</div>

---

## What Does Kingdom Enhanced Do?

**Kingdom Enhanced** is a standalone native C++20 expansion for **Kingdom Two Crowns** (`v2.5.5`, 64-bit IL2CPP, DirectX 11 & DirectX 12). It requires **no mod loaders** — drop `version.dll` into the game folder and press **`F1`**.

It expands normal campaigns and optional sandbox play with:

- **HUD, Map & Monitoring:** Top status bar, bottom-waterline pixel-art Island Map with filters/markers/teleport actions, tactical Monitor strip and radar, live census, quest tracker and mount stamina gauge.
- **Conquest & Progression:** 5-branch Royal Conquest Journal with 15 spendable skill nodes, Challenge Presets (`Standard`, `Ironman`, `Speedrun`, `Peaceful`), Portal Spoils, Retaliation scaling, Post-Wave Summary and Dawn Kingdom Ledger.
- **Royal Possession (`P`):** Step off the Monarch and play directly as Archers, Knights, Builders, Farmers, Pikemen, Ninjas, Berserkers, Javelin Throwers, Shield Peasants, Dogs and Boars across all 6 DLCs.
- **Army, Economy & Kingdom Controls:** Fire Arrows, Archer & Tower Accuracy slider, Elite Knights, siege engine tuning, Big Bag and vault automation, instant build, forest/camp management, weather and season controls.
- **Visuals, Audio & Accessibility:** Bleeding Eye Blood Moon, Tsukuyomi Retaliation Moon, Diegetic Pixel-Art HUD, Cinematic Photo Mode, **Royal Music Hub** jukebox, optional **Royal Narrator** subtitles/voice, full 7-language support (English, Chinese, Korean, Spanish, German, French, Arabic RTL).
- **Sandbox & Cheats (opt-in):** Player, Economy, Army, Kingdom, Spawner and Hard Mode tabs, unit spawning, map right-click POI actions, quick teleport and configurable cheat hotkeys.
- **Vanilla Engine Fix Pack:** Optional `v2.5.5` fixes for late-game stutter, memory leaks, log spam, PlayFab polling and lighting performance.
- **All 6 DLC Biomes:** Medieval (Classic), Shogun, Dead Lands, Norse Lands, Call of Olympus and Pharaoh Lands.

### Story Mode vs. Sandbox Mode

| Mode | What's Available | Best For |
| :--- | :--- | :--- |
| **Enhanced Story Mode** *(Default)* | Conquest Quests, 5 Skill Branches, Portal Spoils, Retaliation Scaling, Challenge Presets, Base Royal Possession (`P`), Waterline Map (read-only), Monitor, Music Hub, Pre-Dusk Recall Bell (`B`), Photo Mode (`F9`), Custom Moons & Engine Fixes | Full vanilla-faithful playthroughs with deeper progression and zero accidental cheating |
| **Sandbox & Cheats Mode** *(Opt-In in Settings)* | Everything above **plus** Player, Economy, Army, Kingdom, Spawner, Hard Mode, Possession Hero Mode (`Shield` / `Rapid` / `Speed` / `[X]` Summon Monarch), cheat hotkeys, and map right-click / double-click teleport & destroy actions | Testing builds, creative kingdoms, custom challenges, and classic trainer play |

> Switching back from **Sandbox Mode** to **Story Mode** automatically preserves your Sandbox sliders, cheats, and Hero Mode settings in `KingdomEnhanced_Sandbox.ini` and restores them whenever you re-enable Sandbox. Existing `v0.7.5-alpha` configs migrate automatically.

---

## In-Game Preview Gallery

<div align="center">

<table>
  <tr>
    <td colspan="2" align="center">
      <img src="docs/assets/preview_map_icons_comparison.png" alt="Island Map 11x11 Pixel-Art Overhaul — All 14 Symbols" width="100%" /><br/>
      <b>11×11 Multi-Color Shaded Pixel-Art Island Map (All 14 Symbols)</b><br/>
      <sub>Jeweled Monarch Crown, Horned Greed Wave mask, masonry walls with HP warning dots &amp; crisp landmarks</sub>
    </td>
  </tr>
  <tr>
    <td width="50%" align="center">
      <img src="docs/assets/preview_v080_tsukuyomi_hud.jpg" alt="Tsukuyomi Retaliation Moon &amp; Bottom Waterline HUD" width="100%" /><br/>
      <b>Tsukuyomi Retaliation Moon &amp; Waterline HUD</b><br/>
      <sub>Real moving moon with native water reflection, bottom pixel map &amp; open sky</sub>
    </td>
    <td width="50%" align="center">
      <img src="docs/assets/preview_v080_bleeding_eye.jpg" alt="Bleeding Eye Blood Moon &amp; Diegetic Crimson-Gold HUD" width="100%" /><br/>
      <b>Bleeding Eye Blood Moon &amp; Diegetic HUD Theme</b><br/>
      <sub>Live Monarch gaze tracking, Blood Moon Astrolabe dial &amp; crimson-gold trim</sub>
    </td>
  </tr>
  <tr>
    <td width="50%" align="center">
      <img src="docs/assets/preview_m3_skills.jpg" alt="5 Playstyle Skill Branches — 15 Spendable SP Nodes" width="100%" /><br/>
      <b>5 Playstyle Skill Branches (15 SP Nodes + Respec)</b><br/>
      <sub>Nature, Archery, Fortification, Economy &amp; Vanguard + <code>[R]</code> Commander's Rally</sub>
    </td>
    <td width="50%" align="center">
      <img src="docs/assets/preview_v080_possession.png" alt="Royal Possession — Refined Pixel Crest, Foot Halo &amp; Slim Bar" width="100%" /><br/>
      <b>Royal Possession ("Play As Any Unit")</b><br/>
      <sub>Possessed Knight <code>[F]</code> dash-charge, pixel overhead crest, foot halo &amp; active-only Quick-Bar</sub>
    </td>
  </tr>
  <tr>
    <td width="50%" align="center">
      <img src="docs/assets/preview_m5_narrator.jpg" alt="Royal Chronicler / Narrator Subtitles" width="100%" /><br/>
      <b>Optional Royal Narrator / Chronicler</b><br/>
      <sub>0ms event commentary cards + optional off-thread Windows SAPI5 voice</sub>
    </td>
    <td width="50%" align="center">
      <img src="docs/assets/preview_menu_v080_player.jpg" alt="Overhauled 11-Tab Royal Menu (Sandbox Mode)" width="100%" /><br/>
      <b>Overhauled 11-Tab Menu (Sandbox Mode)</b><br/>
      <sub>Tracked gold sliders, clickable numeric inputs, Reset buttons &amp; selective tooltips</sub>
    </td>
  </tr>
  <tr>
    <td colspan="2" align="center">
      <img src="docs/assets/preview_menu_v080_settings.jpg" alt="Story Mode Settings, Tooltips &amp; Design &amp; Visuals" width="75%" /><br/>
      <b>Story Mode Settings &amp; Design &amp; Visuals</b><br/>
      <sub>Default 5-tab Story Mode, opt-in Sandbox unlock, 7 languages &amp; custom Moon selectors</sub>
    </td>
  </tr>
</table>

</div>

---

## Features

### Core Story Mode Features *(Always Available)*
1. **Conquest** — Overview, Retaliation Wave Intensity & Per-Island Scaling, Portal Spoils & Threat Preview, Post-Wave Summary, 5-Branch Quest Journal, 5-Island Campaign Tracker, 15 Spendable Skill Nodes (`[R]` Rally + Respec), Challenge Presets & optional Royal Narrator.
2. **Monitor** — Live 2-row Top-Left census strip, Island POIs list, Encyclopedia Catalog, and Tactical Radar (teleports locked in Story Mode).
3. **Map** — Dedicated map settings hub: map module toggle, Nearby 260m default, Reveal All (`Ctrl+F`), Hide Obtained Hermits & Lit Statues, Hide Lit Tech Shrines, Rounded Capsule style, Map Position, Map Markers, and Default Map Category Filter.
4. **Music Hub** — Full campaign/biome soundtrack jukebox, live seekbar, speed/pitch (`0.50x`–`2.00x`), Repeat/Shuffle, Lock Track, persistent Favorites, Music-Only Mode & media hotkeys.
5. **Settings** — Story/Sandbox Mode switch, 7 Languages (EN, ZH, KO, ES, DE, FR, AR RTL), **Design & Visuals** (Custom Moons, Diegetic HUD Theme, Stamina Style), Module Toggles (`Show Detailed Tooltips`), UI/Font 4K scaling presets, full Hotkey rebinding, Keybind Conflict Highlighter, Presets & 2 Custom Profile Slots, Discord Rich Presence, and Diagnostic Export.
6. **Logs** — Live filterable runtime activity log (`All`, `Action`, `Success`, `Error`, `Detail`).

### Sandbox & Cheats Mode Features *(Unlocked via `Settings → Unlock Sandbox & Cheats Mode`)*
7. **Player** — God Mode, Infinite Stamina, No Tool/Mount Cooldowns, Auto-Feed Mount, Auto-Gallop, Speed & Animation Scaling, Charge Damage Boost, Quick Teleport, all 12 Divine Weapons, and **Royal Possession Hero Mode** (Shield / Rapid / Speed / `[X]` Summon Monarch).
8. **Economy** — Quick Coins/Gems, Big Bag (`100`–`1000`, smooth at 300+ coins after #53), 1 Coin Everything, Buoyant Currency, Farm Output Boost, Auto-Pay Coin Shrines, Global Ground Coin Sweep & Royal Banker Vault controls.
9. **Army** — Invincible Army, Kill Enemies, Destroy Portals, Recruit Vagrants, Max Army, Drop Tools & Weapons, Squad Rally (L/R), Fire Arrows, **Archer & Tower Accuracy (0–100%)**, Elite Knights, Berserker Rage, Ninja Speed & Ballista/Catapult reload controls (`0.10x`–`2.00x`).
10. **Kingdom** — Weather/Seasons, Lock Summer, Persistent Clear Weather, Day Time Scale, Instant Build, Cancel Construction & Refund, Unmark Trees & Refund, Mark Any Interior Tree, Camp Protection, Camp-aware Cut All Trees, Larger Camps, Rapid Citizen Housing & 3 Hidden Vanilla Rules.
11. **Spawner** — Citizens, Hermits, Animals, 27+ Regional Mount Variants (with cross-DLC persistence), and Greed at your chosen target location.
12. **Hard Mode** — Custom wave size, enemy speed, portal spawn rate, Greed Queen HP, Director Threat multipliers & No Crown Stealing.

---

## Default Controls & Hotkeys

### Core Hotkeys *(Story Mode & Sandbox)*
| Hotkey | Action |
| :--- | :--- |
| **`F1`** or **`Insert`** | Toggle Main Menu (`Ctrl+K` Quick-Search) |
| **`P`** | Toggle Royal Possession (`Q`/`E` Unit · `Tab` / `1`–`7` Role · `F` Special · `R` Rally) |
| **`J`** | Accept / Claim Conquest Quests at Royal Banker or Keep |
| **`B`** | Ring Pre-Dusk Recall Bell |
| **`M`** / **`N`** | Toggle Bottom-Waterline Map / Mount Stamina Gauge |
| **`F4`** / **`F5`** | Toggle Monitor Strip / Top-Center Status Bar HUD |
| **`F9`** / **`F10`** | Cinematic Photo Mode / Freeze Frame |

### Sandbox-Only Hotkeys *(Requires Sandbox Mode)*
| Hotkey | Action |
| :--- | :--- |
| **`C`** / **`Z`** | Drop Coins / Drop Gems |
| **`T`** | Cut Selected / Marked Trees |
| **`Spacebar`** | Launch Catapult Boulder (rebindable / disableable) |
| **`1` – `7`** | Remote Shop Instant Buy (Archer, Worker, Farmer, Pike/Ninja/Javelin, Fire Barrel, Knight Banner, Iron Sword) |
| **`X`** | Summon Parked Monarch to Possessed Unit |

*All hotkeys can be customized or disabled via **Settings → Hotkeys** or directly in `KingdomEnhanced.ini`.*

---

## Installation

1. Download **`KingdomEnhanced-v0.8.7.zip`** from **[Releases](https://github.com/Zaykus/KingdomEnhanced/releases/tag/v0.8.7)**.
2. Extract **`version.dll`** into your **Kingdom Two Crowns** game folder (next to `KingdomTwoCrowns.exe`):
   - *Example Steam path:* `C:\Program Files (x86)\Steam\steamapps\common\Kingdom Two Crowns\`
3. Launch the game and press **`F1`** to open the menu.
4. *(Upgrading from an older release?)* Simply replace **`version.dll`** — your settings and Sandbox preferences migrate automatically.

> Verify file integrity against the attached **`SHA256SUMS.txt`**. Only one `version.dll` proxy mod can be in the game folder at a time.

### Uninstallation
Delete `version.dll` (and optionally `KingdomEnhanced*.ini` and `KingdomEnhanced.log`) from your game folder. Original game files and vanilla saves remain completely untouched.

---

## Configuration (`KingdomEnhanced.ini`)

Settings are generated and maintained automatically in your game folder (and saved Sandbox overrides live separately in `KingdomEnhanced_Sandbox.ini`):

```ini
[General]
Language=English      ; English, Chinese, Korean, Spanish, German, French, Arabic
UnlockSandboxMode=0   ; 0 = Enhanced Story Mode (default), 1 = Sandbox & Cheats Mode

[Design]
BloodMoonStyle=1      ; 1 = Bleeding Eye Moon, 0 = Normal (Vanilla)
RetaliationMoonStyle=1; 1 = Tsukuyomi Moon, 0 = Normal (Vanilla)

[Modules]
EnableMinimap=1       ; Bottom-waterline pixel-art map
EnableStaminaBar=1    ; Mount stamina gauge
ShowDetailedTooltips=1
UIScale=1.00          ; 0.75x - 2.50x display scale

[Possession]
ShowOverheadMarker=1
ShowGoldOutline=1
```

---

## Latest Release Notes (v0.8.7)

`v0.8.7` is a hotfix for a random combat crash: Catapults no longer crash the game when their scanner acquires a target (a GameObject/Component getter mismatch in the Catapult cave-target filter). It also includes everything from `v0.8.6` and `v0.8.5`: the Spawn Hermit crash fix, reliable new-campaign quest and skill resets, instant **Outermost Walls Only** refresh, contained possession quick-bar clicks, independent Dawn Ledger tracking, the restyled oak/sea-glass **Dock Portal** icon, and distinct **Kingdom Monitor** census icons for Berserkers, Ninjas, Javelin Throwers, and Vagrants. Fresh installs still open in **Enhanced Story Mode**; cheats, spawners, Hard Mode, and map teleports stay safely locked until you opt in under **`Settings`**.

### Key Highlights
- **Catapult random crash fixed (hotfix, 42cavendish report)** - Catapults no longer crash while scanning or firing at enemies: the cave-target filter now uses `GameObject.get_transform` on the scanned GameObject instead of the Component getter. Two related latent Instantiate getter mix-ups in the Special Weapon equip paths were also fixed.
- **Spawn Hermit crash fixed (v0.8.6, 30550 report)** - All eight Spawner → Hermit buttons now spawn their hermit under `World.gameLayer` without faulting after instantiation; verified live across Stable/Horse, Baker, Ballista, Horn, Fire, Warrior/Knight, Persephone, and Demolisher.
- **New campaign progress reset fixed (v0.8.5)** - Starting a brand-new campaign (including after fully restarting the game or quitting on Day 1) no longer loads the previous campaign's quest states, Skill Points, or unlocked skills for the same save slot/biome/challenge.
- **Outermost Walls Only refreshes immediately** - Toggling the Map option now updates wall symbols on the next frame instead of waiting for a background scan.
- **Possession Quick-Bar clicks contained** - Clicking a role chip no longer also sends that click through to the game.
- **Dawn Ledger baselines fixed** - Hiding the Kingdom Card no longer produces stale multi-day income summaries when the card is re-enabled.
- **Dock Portal map icon restyled** - Warm oak frame with a subtle sea-glass core replaces the bright cyan frame, matching the rest of the medieval pixel-art map icons.
- **Distinct Monitor census icons (30550 request)** - Berserker (crossed axes), Ninja (shuriken), Javelin Thrower (javelin), and Vagrant (pointed hood) no longer share the Builder/Archer/citizen icons.
- **Dedicated MAP tab (12-tab menu)** — All map controls in one place: Enable Interactive Map, Nearby 260m default, Minimap Reveal All (`Ctrl+F`), Hide Obtained Hermits & Lit Statues, **Hide Lit Tech Shrines**, Rounded Capsule style, Map Position, Map Markers, and Default Map Category Filter. Quick-Search entries now jump straight to the Map tab.
- **Hide Lit Tech Shrines (Map)** — Mason Shrines (Stone age) and Era Tech Shrines (Iron/tech age) can be hidden from the top Island Map once their technology is unlocked and the shrine is lit, independently from the Hermit/Statue filter.
- **Archer & Tower Accuracy slider (`Army` tab)** — 0% = vanilla arrow spread/water-drop chance, 100% = pinpoint accuracy for both ground archers and archer towers, with no permanent changes to enemy arrow assets.
- **Cut All Trees respects camp protection** — Now honors **Protect Vagrant Camps** and **Protect Merchant Camp** checkboxes; uncheck either to include those camp trees instead of always protecting them.
- **Issue #54 fixes** — Map clicks while the F1 menu is open (including teleport), duplicate Boat/Wharf icon, Elite Knight coin throwback, camp spawn interval/cap after sailing, distinct Cliff vs Dock portal icon, and Big Bag visual cap (120 rendered coins with layered purse pile).
- **`v0.8.2` Hardening & Hotfix #53** — Big Bag stays smooth with 300–1,000 coins (no physics FPS drops), full 7-language Encyclopedia/map/mount/DLC coverage with Arabic RTL, weather and season fixes, and D3D12 resize/readback hardening.
- **Conquest Mode, 5-Branch Quest Tree & 15 Skill Nodes** — Balanced Coin/Gem Portal Spoils, scalable Retaliation waves (`0.0x`–`2.0x`), Portal Threat Previews, Post-Wave Summary banners, 15 tiered quests with `[J]` Banker interaction & speech bubbles, Challenge Presets (`Standard`, `Ironman`, `Speedrun`, `Peaceful`), and **`[R]` Commander's Rally** with full SP Respec.
- **Royal Possession (`P`)** — Step off the Monarch and directly play as Archers, Knights (`[F]` Dash-Charge), Builders (`[F]` Auto-Build), Farmers (`[F]` Auto-Farm), Pikemen, Ninjas, Berserkers, Javelin Throwers, Shield Peasants, Dogs, and Boars across all 6 DLCs (including Dead Lands).
- **Custom Moons (`Settings → Design & Visuals`)** — Animated **Bleeding Eye Blood Moon** (live Monarch gaze tracking, dripping blood & `4.8s` shatter reveal) and spinning **Tsukuyomi Retaliation Moon**, both toggleable back to **Normal (Vanilla)**.
- **Bottom-Waterline 11×11 Pixel-Art Map & Diegetic HUD** — Shaded pixel icons over the bottom water reflection, live hover telemetry (Wall HP %, camp counts, coin/gem costs), Waterline Event Ripples, optional **Diegetic Pixel-Art HUD Theme** with Day/Night Astrolabe dial, Global HUD Opacity & Idle Auto-Fade, and Dawn Kingdom Ledger.
- **Menu UX Overhaul & Quick-Search (`Ctrl+K`)** — Live search across `80+` controls, `★ Favorites` pinning, clickable numeric slider inputs, selective 1-line hover tooltips (`Show Detailed Tooltips`), Keybind Conflict Highlighter, and One-Click Sanitized Diagnostic Export.
- **Pre-Dusk Recall Bell (`B` / Auto Dusk) & Comfort Extras** — Pulls workers, farmers, archers, pikemen, knights, and squads inside walls; plus Drop-Free Vault Streaming, Smart Auto-Mount Recovery, Per-Mood Ambient Weather, **Royal Narrator** (OFF by default), **Skip Tutorial Ghost** (OFF by default), **Cinematic Photo Mode** (`F9`/`F10`), and optional **Discord Rich Presence**.
- **Vanilla Engine Fix Pack (`v2.5.5`)** — Optional 18-hook suite eliminating late-game stutters, throttling background PlayFab polling, silencing combat log spam, plugging memory leaks, optimizing 100+ light rendering, and exposing 3 hidden vanilla rules.

<details>
<summary><b>Earlier v0.7.0 – v0.7.5-alpha Highlights (for players upgrading from v0.6.x)</b></summary>

- **Full Pharaoh Lands DLC Support**: All 4 Pharaoh Divine Weapons (**Staff of Ra**, **Book of the Dead**, **Flail of Anubis**, **Scepter of Khonsu**), 7 Pharaoh Mounts (**Camel**, **Crocodile**, **Black Cat**, **Scarab**, **Scorpion**, **Egypt Chariot**, **Skeleton Horse**), **Javelin Throwers**, **Demolisher Hermit**, **Javelin Statue**, **Lurkers**, and sandstorm suppression.
- **Royal Music Hub**: Full native soundtrack jukebox with seekbar, speed/pitch (`0.50x`–`2.00x`), repeat/shuffle, lock track, favorites, Music-Only Mode, and media hotkeys.
- **10-Tab Menu Redesign, Blood Moon Countdown, Auto-Repair Walls, Auto-Feed Mount, Auto-Gallop, Auto-Pay Coin Shrines & Remote Shop (`1`–`7`)**.
- **DirectX 11/12 Hardening, Read-Only Update Notifier & Full 7-Language Localization** (EN, ZH, KO, ES, DE, FR, AR RTL).

</details>

---

## Frequently Asked Questions (FAQ)

#### Q: Where are the Player / Economy / Army / Kingdom / Spawner / Hard Mode tabs?
**A:** Fresh installs launch in **Enhanced Story Mode** to preserve balanced progression. Open **`Settings`** and toggle **Unlock Sandbox & Cheats Mode** to reveal all 12 tabs, cheat hotkeys, and map teleports/destroys. Turning it back off cleanly saves your Sandbox config for later.

#### Q: Where did the map settings move in v0.8.3?
**A:** All map controls now live in the dedicated **MAP** tab, including **Hide Lit Tech Shrines (Map)** for hiding unlocked Mason/Era tech shrines independently from the existing Hermit/Statue filter.

#### Q: How do I make archers and tower archers 100% accurate?
**A:** In Sandbox Mode open **Army → Archer & Tower Accuracy** and set it to **100%**. `0%` keeps vanilla arrow spread/water-drop randomness; `100%` removes both for ground archers and archer towers.

#### Q: Why does Cut All Trees leave trees near camps?
**A:** It honors the **Protect Vagrant Camps** and **Protect Merchant Camp** checkboxes. Uncheck either one to include that camp's trees when using Cut All Trees.

#### Q: Does Big Bag still cause FPS drops with many coins?
**A:** No. Since the refreshed `v0.8.2` package (issue #53), Big Bag coins are parked safely inside the purse without simulating hundreds of physics bodies, so 300–1,000 coin purses stay smooth even on lower-end hardware such as Steam Deck.

#### Q: Why are retaliation waves no longer stuck at 30 Greedlings?
**A:** Per-Island Retaliation Scaling was keeping early-island retaliation waves below the vanilla 5/8/10/13/15 portal thresholds. In `v0.8.4` it is **OFF by default** so vanilla campaign-wide escalation applies and Flyers, Crown Stealers, and Breeders appear normally. You can still opt in from the **Conquest** tab if you want island-scoped scaling.

#### Q: Why does the Dog lag behind at high speed?
**A:** Fixed in `v0.8.4`: the Dog now inherits your effective player speed multiplier (speed boosts and mount speed bonuses), matching its v0.7.5 behaviour.

#### Q: Does this mod work with the latest Steam / GOG release of Kingdom Two Crowns?
**A:** Yes — verified live on **Kingdom Two Crowns `v2.5.5`** (64-bit Unity IL2CPP) across both DirectX 11 and DirectX 12.

#### Q: Do I need BepInEx, MelonLoader, or Mono?
**A:** No. Kingdom Enhanced is 100% standalone via a native `version.dll` proxy — zero external mod loaders required.

#### Q: Can I use this on all DLCs?
**A:** Yes. Fully compatible with Medieval (Classic), Shogun, Dead Lands, Norse Lands, Call of Olympus, and Pharaoh Lands.

#### Q: The mod loads in `KingdomEnhanced.log` and hotkeys work, but the overlay is not visible. How do I fix it?
**A:** Overlay tools such as **RivaTuner Statistics Server (RTSS)** / **MSI Afterburner** can conflict with the DirectX hook. Add `KingdomTwoCrowns.exe` in RTSS and set **Application Detection Level** to **None**.

#### Q: Why does Windows Defender / my antivirus sometimes warn about `version.dll`?
**A:** `version.dll` is an unsigned native C++ proxy DLL, so heuristic scanners can occasionally false-flag new builds. Every official release is scanned with Windows Defender (`0` threats) and ships with **`SHA256SUMS.txt`** so you can verify integrity before adding an exclusion.

---

## Legal Disclaimer & EULA Compliance

> [!IMPORTANT]
> **Please read this disclaimer carefully before using this software.**

1. **Non-Commercial & Fan-Made**: This modification is an independent, non-commercial fan project developed strictly for educational, research, and single-player entertainment purposes.
2. **Intellectual Property**: **Kingdom Two Crowns**, its assets, artwork, audio, trademarks, and associated intellectual property are the exclusive property of **Raw Fury**, **Fury Studios**, and **Coatsink**. The creators of this modification claim no ownership over any original game assets or trademarks.
3. **No Redistribution of Proprietary Assets**: This software does NOT contain, package, or distribute any copyrighted game binaries, proprietary art, sound, or game code. It operates solely as a dynamic runtime memory interop module (`version.dll`) linking user-owned game files on the user's local machine.
4. **Offline & Single-Player Intended**: This modification is designed exclusively for offline and single-player gameplay. It is not intended to bypass software copy protection, DRM, or gain unfair advantage in competitive network environments.
5. **Fair Use & Reverse Engineering**: Code analysis and runtime hooks are implemented in compliance with jurisdictional fair-use provisions for software interoperability and user customization.
6. **No Warranty**: This software is provided *"as-is"*, without warranty of any kind, express or implied. Users assume all responsibility for the use of this software.

---

## Credits & Acknowledgments

- **Zaykus** — Lead Developer & Maintainer (Native C++20 Suite, DX11/DX12 Overlay, UI, Optimizations & `v0.8.0`–`v0.8.4` Releases)
- **@Zeternal-1 & Community Testers** — Extensive multi-build testing across campaigns & DLCs, detailed bug reports, tooltip/UX suggestions, and gameplay/design feedback
- **Dear ImGui** (Omar Cornut) — Immediate mode graphical user interface library
- **MinHook** (Tsuda Kageyu) — Minimalistic x86/x64 API Hooking Library
- **Kiero** — Universal DirectX hooking helper
