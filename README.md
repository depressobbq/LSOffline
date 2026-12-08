<div align="center">

![Los Santos Offline](assets/banner.svg)

<br/>

[![C++20](https://img.shields.io/badge/C%2B%2B-20-00599C?style=for-the-badge&logo=cplusplus&logoColor=white)](Makefile)
[![Platform](https://img.shields.io/badge/Platform-Windows%20%7C%20Linux%20Proton-2ea44f?style=for-the-badge&logo=steam&logoColor=white)](#-installation)
[![Mode](https://img.shields.io/badge/Mode-Strictly%20Offline%20Solo-f59e0b?style=for-the-badge)](#-overview)
[![Zero ROS](https://img.shields.io/badge/ROS%20%2F%20Shark%20Cards-None-dc2626?style=for-the-badge)](#-overview)

**A native C++20 `ScriptHookV` single-player expansion that brings persistent character progression, an unlimited multi-owned property empire, authentic in-game websites, Boss organizations, and voiced 3D iFruit contacts to offline GTA V Story Mode.**

[Features](#-features) • [Controls](#-controls) • [Property Empire](#-unlimited-property-empire) • [Installation](#-installation) • [Building from Source](#-building-from-source)

</div>

---

## Overview

**Los Santos Offline (LSO)** is a strictly offline, single-player Story Mode mod for **GTA V Legacy (`-nobattleye`)**. It unlocks the freemode sandbox loop—custom freemode characters, DLC vehicles, MLO business interiors, mocap intro cutscenes, voiced iFruit phone contacts, and in-game Eyefind websites—entirely locally on your own machine with **zero online services, zero store links, and zero microtransactions**.

---

## Features

| Pillar | What's Included |
| :--- | :--- |
| **Eyefind.info In-Game Browser** | Hooked directly into the **3D iFruit Phone Internet app** (`appinternet`). Uses authentic in-game `ShopUI_Title_*` banners, `CommonMenu` UI sprites, `MPCarHUD` brand emblems, and live engine handling stats across **6 websites**—with all Shark Card / Store links removed. |
| **Unlimited Multi-Ownership** | Removes the 1-per-business-type restriction. Own **all 47 properties** simultaneously—all 10 Nightclubs, all 6 Bunkers, all 12 MC Drug Houses, all 4 CEO Offices, Hangars, Arcade, Salvage Yard, Bail Office, Facility, Agency, Garment Factory, Freakshop, and Apartments. |
| **Boss Organizations (CEO & MC)** | Choose your own role via Interaction Menu → **Register as a Boss**: run a **SecuroServ CEO** organization (VIP/CEO Work, CEO Buzzard, Armored Kuruma, Bull Shark Testosterone, Ghost Org) or a **Motorcycle Club** (instant bike spawn, MC Contracts, MC Drug Houses). |
| **Voiced 3D iFruit Contacts** | Authentic contacts injected into the native 3D iFruit Phone with `CHAR_*` portraits and real in-game voice audio (`LoadMPData`): **Mechanic** (with interactive Personal Garage vehicle picker), **Lester**, **Mors Mutual**, **Merryweather**, **Tony Prince**, **Agent 14**, **LJT**, **Gerald**, **Simeon**, and **Martin Madrazo**. |
| **Living World & Interiors** | Streams DLC MLO interiors, mocap intro/opening cutscenes, async DLC street traffic, Diamond Casino podium & Lucky Wheel, Nightclub velvet-rope crowds, custom hospital respawns, and ambient freemode events. |
| **Local Companion Backend (`lso_backend`)** | Optional standalone localhost utility (`127.0.0.1:47510` / `47511`) for inspecting active offline drivers, editing local gameplay tunables (`data/tunables.ini`) live, and reviewing your Eyefind purchase ledger. |

---

## Eyefind Websites

Open the **Internet** icon on your 3D iFruit Phone (or Interaction Menu → **Eyefind Web Browser**):

| Website | Inventory |
| :--- | :--- |
| `www.legendarymotorsport.net` | Super, Sports, Sports Classics & Open Wheel DLC vehicles (dynamically scanned from installed DLCs) with 9 paint colors & live stats |
| `www.southernsanandreassuperautos.com` | Muscle, Sedans, Coupes, Compacts, SUVs, Off-Road, Vans & Motorcycles |
| `www.warstock-cache-and-carry.com` | Armored, special, weaponized & aircraft fleet (Kuruma, Nightshark, Insurgent, Oppressor, Deluxo, Toreador, Buzzard, Akula, Hydra, Raiju, Festival Bus, Khanjali, etc.) |
| `www.foreclosures.maze-bank.com` | All 10 Nightclubs, 6 Bunkers, 12 MC Drug Houses, 2 Hangars, Arcade, Salvage Yard, Bail Office & Doomsday Facility |
| `www.dynasty8executiverealty.com` | All 4 CEO Offices, Hawick Agency, Darnell Bros Garment Factory & Freakshop / Acid Lab |
| `www.dynasty8realestate.com` | High-End Apartments, Diamond Casino Penthouse & Walkable 10-Car Garages |

---

## Unlimited Property Empire

Every property tracks its own ownership, setup mission completion, supplies, stock, passive safe income, map blip, and exterior door corona independently:

| Category | Locations Included | Required Boss Role |
| :--- | :--- | :--- |
| **Nightclubs (10)** | Downtown Vinewood, West Vinewood, Del Perro, Strawberry, Mission Row, La Mesa, Vespucci Canals, Cypress Flats, LSIA, Elysian Island | CEO or MC President |
| **Gunrunning Bunkers (6)** | Chumash, Farmhouse, Route 68, Smoke Tree Road, Lago Zancudo, Paleto Forest | CEO or MC President |
| **MC Drug Houses (12)** | 3 Cocaine Lockups, 3 Meth Labs, 2 Weed Farms, 2 Counterfeit Cash Factories, 2 Document Forgery Offices | MC President |
| **CEO Offices & Ops (7)** | Maze Bank West, Maze Bank Tower, Arcadius, Lombank West, Hawick Agency, Darnell Bros Garment Factory, Freakshop & Acid Lab | SecuroServ CEO *(Freakshop: CEO/MC)* |
| **Hangars & Special Ops (6)** | LSIA Hangar A17, Fort Zancudo Hangar 3499, Eight-Bit Arcade, Strawberry Salvage Yard, Vinewood Bail Office, Route 68 Facility | CEO or MC President |
| **Homes, Garages & Hubs (6)** | Del Perro Heights Apt, Integrity Way Apt, Tinsel Towers Apt, Eclipse 10-Car Garage, Casino Penthouse, Diamond Casino & LS Car Meet | Open Access |

---

## Controls

Conflict-free bindings that leave Story Mode's `M` menu and `F9` completely untouched:

| Action | Keyboard | Controller (Xbox / DualSense) |
| :--- | :--- | :--- |
| **Enter / Exit Los Santos Offline** | `F7` *(or `F7` / `F6` in Pause Menu)* | `LB + RB + View` *(or `Y` in Pause Menu)* |
| **Interaction Menu** | `F6` | Hold `View / Select` (0.45s) |
| **Open Eyefind Web Browser** | Phone → Internet *(or `F6` Menu)* | Phone → Internet *(or Hold View Menu)* |
| **Eyefind Switch Website Tab** | `Q` / `E` or `Tab` | `LB` / `RB` or `LT` / `RT` |
| **Eyefind Paint / Category Filter** | `Left` / `Right` | `D-Pad Left` / `Right` |
| **Buy / Select / Set GPS** | `Enter` | `A` / `Cross` |
| **Close / Back** | `Backspace` / `Esc` | `B` / `Circle` |

---

## Installation

1. Install **ScriptHookV** (`ScriptHookV.dll` and `dinput8.dll`) into your **GTA V Legacy** installation directory.
2. Copy **`LSO.asi`** (from [Releases](../../releases) or `build/LSO.asi`) into the same GTA V Legacy directory.
3. Launch GTA V Legacy in offline Story Mode with BattlEye disabled:
   - **Linux / Steam Proton** launch options:
     ```bash
     WINEDLLOVERRIDES="dinput8=n,b" %command% -nobattleye
     ```
   - **Windows** Steam / shortcut launch options:
     ```text
     -nobattleye
     ```
4. Load into Story Mode and press **`F7`** (or **`F6`** for the menu) to enter **Los Santos Offline**.
5. *(Optional, Linux)* Run `./build/lso_backend` from the repository root to view live local script activity, check your web purchase ledger (`web`), or tune local prices/payouts live (`set WEB_PRICE_MULTIPLIER 0.5`).

> All progress is stored locally in `<GTA V Directory>/LSO_Data/profile.lso`.

---

## Building from Source

### Requirements (Linux Cross-Compile)
- `x86_64-w64-mingw32-g++` (MinGW-w64 C++20 compiler for `LSO.asi`)
- `g++` (native C++20 compiler for optional `lso_backend`)

```bash
git clone https://github.com/depressobbq/LSOffline.git
cd LSOffline
make clean all
```

Outputs:
- `build/LSO.asi` — ScriptHookV Story Mode plugin
- `build/lso_backend` — Optional local telemetry & tunable companion

---

## Disclaimer

Los Santos Offline is an independent, strictly offline single-player Story Mode mod built exclusively on standard ScriptHookV natives for legitimate copies of GTA V Legacy (`-nobattleye`). It is not affiliated with Rockstar Games or Take-Two Interactive and does not connect to online services, bypass anti-cheat, or alter DRM.
