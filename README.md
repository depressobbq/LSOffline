<div align="center">

![Los Santos Offline](assets/banner.svg)

<br/>

[![C++20](https://img.shields.io/badge/C%2B%2B-20-00599C?style=for-the-badge&logo=cplusplus&logoColor=white)](Makefile)
[![Platform](https://img.shields.io/badge/Platform-Windows%20%7C%20Linux%20Proton-2ea44f?style=for-the-badge&logo=steam&logoColor=white)](#-installation)
[![Mode](https://img.shields.io/badge/Mode-Single--Player%20Offline-f59e0b?style=for-the-badge)](#-what-works)

**Build a criminal empire, collect cars, buy every business on the map, and live out the full Los Santos freemode sandbox — completely offline in GTA V Story Mode.**

[What Works](#-what-works) • [Eyefind Browser](#-eyefind-in-game-websites) • [Property Empire](#-unlimited-property-empire) • [Controls](#-controls) • [Installation](#-installation) • [TODO](#-todo)

</div>

---

## What Works

Everything below is implemented and playable in the current build (`v0.1.2`):

- **LSPD Police Lineup Character Creator** — First-time character creation (and re-editing anytime) inside the LSPD mugshot room with full-body & face cameras, mugshot slate prop, gender, heritage, skin tone, hair, eyes, facial hair, 6 starter outfits, randomize, and automatic save persistence.
- **Mission Passed & RP Progression Screen** — Authentic completion banner with Cash Earned, RP Earned, Completion Time, animated RP progress bar, Rank Up fanfares, and real GTA Online rank thresholds.
- **Unlimited Property Empire (47 Locations)** — Buy and own up to 47 properties simultaneously with no 1-per-business restriction: all 10 Nightclubs, 6 Bunkers, 12 MC Drug Houses, 4 CEO Offices, 2 Hangars, Arcade, Salvage Yard, Bail Office, Facility, Agency, Garment Factory, Freakshop, Apartments, Casino Penthouse, Walkable 10-Car Garage, Diamond Casino, and LS Car Meet.
- **Business Setups, Sells & Defenses** — Launch business setup missions, source or buy supplies, collect passive safe cash, run vehicle delivery sells, and defend operational businesses from LSPD busts and rival gang raids.
- **17 Playable Story & Side Activities** — Wildlife Hunting, Vespucci Triathlon, Rancho Tow Truck, Downtown Cab Co. Fares, Maude's Bail Bond Bounties, Hao's Street Race, Raton Canyon Off-Road Trial, Sonar Collections Submarine Waste, Dom's Base Jump, Armored Security Van Ambush, Pacific Ocean Sea Race, Blaine County Stunt Plane Trial, Wildlife Photography, Blaine County Rampage, Chiliad Drug Deal Shootout, Arms Trafficking Air Drop, and Freemode Gang Attacks — launchable from world map markers or `F6 → Story Activities`.
- **Heists Scaffolding (6 Heists)** — Setup fees, Prep checklists, playable Prep & Finale scaffolding, and completion tracking for **The Fleeca Job**, **The Vangelico Jewel Store Job**, **The Prison Break**, **The Pacific Standard Job**, **The Diamond Casino Heist**, and **The Cayo Perico Heist** (`F6 → Heists`).
- **Eyefind In-Game Web Browser** — Hooked into the iFruit Phone's Internet app with 6 websites (Legendary Motorsport, Southern S.A. Super Autos, Warstock, Maze Bank Foreclosures, Dynasty 8 Executive, Dynasty 8 Real Estate), live engine vehicle stats, manufacturer badges, 9 paint colors, and instant garage delivery.
- **SecuroServ CEO & Motorcycle Club** — Register freely as a CEO or MC President for Boss vehicles, abilities, contracts, and business terminal access.
- **3D iFruit Phone & Contacts** — Voiced Mechanic with an interactive Personal Garage vehicle picker, Lester wanted-level removal, Mors Mutual vehicle claims, Merryweather drops, and contact jobs from Gerald, Simeon, Martin Madrazo, Tony Prince, Agent 14, and LJT.
- **Editable Config Files & Sandbox Toggles** — Live-tunable global prices (separate vehicle & property multipliers), cash/RP payout rates, activity toggles/cooldowns, heist settings, and sandbox rules (`enable_cops`, raids, gang wars, DLC traffic, cutscenes, phone voices, Boss role checks) in `data/config/` and `LSO_Data/settings.ini`.

---

## Eyefind In-Game Websites

Open **Internet** on your iFruit Phone (or choose **Eyefind Web Browser** from the Interaction Menu):

| Website | What You Can Buy |
| :--- | :--- |
| `www.legendarymotorsport.net` | Supercars, Sports, Sports Classics & Open Wheel cars with live performance stats and 9 paint colors |
| `www.southernsanandreassuperautos.com` | Muscle, Sedans, Coupes, Compacts, SUVs, Off-Road, Vans & Motorcycles |
| `www.warstock-cache-and-carry.com` | Armored, weaponized, special & air vehicles (Kuruma, Nightshark, Insurgent, Oppressor, Deluxo, Toreador, Buzzard, Akula, Hydra, Raiju, Festival Bus, Khanjali & more) |
| `www.foreclosures.maze-bank.com` | All 10 Nightclubs, 6 Bunkers, 12 MC Drug Houses, 2 Hangars, Arcade, Salvage Yard, Bail Office & Facility |
| `www.dynasty8executiverealty.com` | All 4 CEO Offices, Hawick Agency, Darnell Bros Garment Factory & Freakshop / Acid Lab |
| `www.dynasty8realestate.com` | High-End Apartments, Diamond Casino Penthouse & Walkable 10-Car Garages |

---

## Unlimited Property Empire

Every location tracks its own ownership, setup status, supplies, stock, safe cash, and map blip independently:

| Category | Included Locations | Boss Role |
| :--- | :--- | :--- |
| **Nightclubs (10)** | Downtown Vinewood, West Vinewood, Del Perro, Strawberry, Mission Row, La Mesa, Vespucci Canals, Cypress Flats, LSIA, Elysian Island | CEO or MC President |
| **Gunrunning Bunkers (6)** | Chumash, Farmhouse, Route 68, Smoke Tree Road, Lago Zancudo, Paleto Forest | CEO or MC President |
| **MC Drug Houses (12)** | 3 Cocaine Lockups, 3 Meth Labs, 2 Weed Farms, 2 Counterfeit Cash Factories, 2 Document Forgery Offices | MC President |
| **CEO Offices & Ops (7)** | Maze Bank West, Maze Bank Tower, Arcadius, Lombank West, Hawick Agency, Darnell Bros Garment Factory, Freakshop & Acid Lab | SecuroServ CEO *(Freakshop: CEO/MC)* |
| **Hangars & Special Ops (6)** | LSIA Hangar A17, Fort Zancudo Hangar 3499, Eight-Bit Arcade, Strawberry Salvage Yard, Vinewood Bail Office, Route 68 Facility | CEO or MC President |
| **Homes, Garages & Hubs (6)** | Del Perro Heights Apt, Integrity Way Apt, Tinsel Towers Apt, Eclipse 10-Car Garage, Casino Penthouse, Diamond Casino & LS Car Meet | Open Access |

---

## Controls

| Action | Keyboard | Controller (Xbox / DualSense) |
| :--- | :--- | :--- |
| **Enter / Exit Los Santos Offline** | `F7` *(or `F7` / `F6` in Pause Menu)* | `LB + RB + View` *(or `Y` in Pause Menu)* |
| **Interaction Menu** | `F6` | Hold `View / Select` |
| **Eyefind Web Browser** | Phone → Internet *(or `F6` Menu)* | Phone → Internet *(or Hold View Menu)* |
| **Switch Website Tab** | `Q` / `E` or `Tab` | `LB` / `RB` or `LT` / `RT` |
| **Paint Color / Category Filter** | `Left` / `Right` | `D-Pad Left` / `Right` |
| **Buy / Confirm / Set GPS** | `Enter` | `A` / `Cross` |
| **Back / Close** | `Backspace` / `Esc` | `B` / `Circle` |

---

## Installation

1. Install **ScriptHookV** (`ScriptHookV.dll` and `dinput8.dll`) into your **GTA V Legacy** directory.
2. Drop **`LSO.asi`** (from [Releases](../../releases) or built from source) into your GTA V Legacy directory.
3. Launch GTA V Legacy in Story Mode with `-nobattleye`:
   - **Steam on Linux (Proton)**:
     ```bash
     WINEDLLOVERRIDES="dinput8=n,b" %command% -nobattleye
     ```
   - **Windows**: Add `-nobattleye` to your Steam launch options or shortcut.
4. Once loaded into Story Mode, press **`F7`** to switch into **Los Santos Offline** (or **`F6`** / Hold View for the Interaction Menu).

---

## Building from Source

```bash
git clone https://github.com/depressobbq/LSOffline.git
cd LSOffline
make clean all
```

Requires `x86_64-w64-mingw32-g++` to produce `build/LSO.asi`.

---

## TODO

Features planned or not yet fully implemented:

- [ ] **Full Multi-Stage Heist Cinematics & Minigames** — Expand the 6 scaffolded Heists with full planning-board UIs, vault drilling/fingerprint hacking minigames, custom multi-stage cutscenes, and Cayo Perico island map streaming & Kosatka interior.
- [ ] **Casino Table Games & Slots** — Hook interactive Blackjack, Roulette, Three Card Poker, and Slot Machines inside the Diamond Casino floor (Lucky Wheel & Podium Car are already working).
- [ ] **In-World Vehicle Mod Shops** — Custom Los Santos Customs, Benny's Original Motor Works, Auto Shop, and Avenger/MOC vehicle workshop menus for full visual & performance tuning.
- [ ] **Walk-In Clothing, Barber & Tattoo Shops** — Interactive in-store shopping for clothing, accessories, hairstyles, and tattoos outside of the Character Creator.
- [ ] **Classic Sports & Bar Minigames** — Hook playable Golf, Tennis, Darts, Arm Wrestling, Ammu-Nation Shooting Range, Yoga, and Arcade cabinets.
- [ ] **Offline Stock Market (LCN / BAWSAQ)** — Local simulated stock market tied to in-game business & heist activity.
- [ ] **Multi-Slot Character Switcher UI** — In-game menu screen to create and swap between multiple saved character slots.
- [ ] **Additional Property Interiors & Customizations** — Walkable Yacht, Kosatka Submarine, Penthouse lounge games, and purchasable interior style/tint upgrades per property.

---

## Disclaimer

Los Santos Offline is an independent single-player Story Mode mod for legitimate offline copies of GTA V Legacy (`-nobattleye`). It is not affiliated with Rockstar Games or Take-Two Interactive.
