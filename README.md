# Los Santos Offline (LSO)

A native C++20 `ScriptHookV` Story Mode mod + standalone local backend (`lso_backend`) that turns a legitimate offline copy of **GTA V Legacy (`-nobattleye`)** into a persistent, zero-ROS, zero-Shark-Card **Los Santos Offline** experience—architected for solo play today and future Host-Authoritative P2P co-op.

## Key Features
- **Conflict-Free Controls**:
  - **`F6`** (Keyboard) or **Hold View/Select** (Controller): Open/Close the **Los Santos Offline** Interaction Menu (leaves Story Mode's `M` menu and `F9` untouched).
  - **`F7`** (Keyboard) or **LB + RB + View/Select** (Controller) — or **`F7` / `F6` / `Y`** from the Start/Pause Menu: Instant sky-cam Enter / Exit **Los Santos Offline**.
- **In-Game Eyefind.info Web Browser (`appinternet`)**:
  - Hooked directly into the **3D iFruit Phone's Internet icon** (or Interaction Menu → *Eyefind Web Browser*) with zero Shark Cards, zero Rockstar Store links, and zero ROS dependencies.
  - Uses authentic in-game `ShopUI_Title_*` artwork banners, `CommonMenu` sprites, `MPCarHUD` manufacturer badges, and live engine handling stats across **Legendary Motorsport**, **Southern S.A. Super Autos**, **Warstock Cache & Carry**, **Maze Bank Foreclosures**, **Dynasty 8 Executive**, and **Dynasty 8 Real Estate**.
  - Switch sites with **`LB`/`RB` (or `LT`/`RT`)** on controller or **`Q`/`E` / `Tab`** on keyboard.
- **Unlimited Multi-Ownership Empire (47 Properties)**:
  - Own **all 10 Nightclubs, all 6 Bunkers, all 12 MC Drug Houses (Cocaine, Meth, Weed, Counterfeit Cash, Document Forgery), all 4 CEO Offices, 2 Hangars, Arcade, Salvage Yard, Bail Office, Doomsday Facility, Hawick Agency, Garment Factory, Freakshop & Acid Lab, Diamond Casino Penthouse, Apartments, and 10-Car Garages** simultaneously—no 1-per-business-type trade-in limit.
- **SecuroServ CEO & Motorcycle Club President Registration**:
  - Register freely via Interaction Menu → **Register as a Boss** (`SecuroServ CEO` or `Motorcycle Club President`), with authentic CEO/MC menus, abilities, vehicles, HUD badges, and business terminal role checks.
- **3D iFruit Phone Contacts + Real Rockstar Voice Audio**:
  - Mounts GTAO speech banks via `SET_AUDIO_FLAG("LoadMPData", TRUE)` for Lester, Mechanic (with interactive Personal Garage vehicle picker), Mors Mutual, Merryweather, Gerald, Simeon, Martin Madrazo, Agent 14, Tony Prince, and LJT.
- **Standalone Two-Way Local Backend (`lso_backend`)**:
  - Localhost-only UDP telemetry (`127.0.0.1:47510`) + authoritative local RPC (`127.0.0.1:47511`) serving `data/tunables.ini`, verifying Eyefind purchases, and tracking live script/ROS-stub activity.

## Build (Linux → Windows `.asi` + Native Linux Backend)
Requires `x86_64-w64-mingw32-g++` and `g++`:
```bash
make clean all
```
Produces:
- `build/LSO.asi` (copy into your GTA V Legacy folder)
- `build/lso_backend` (optional live inspector & local tunable/RPC server)

## Install (GTA V Legacy — Offline Story Mode)
1. Install [ScriptHookV](http://www.dev-c.com/gtav/scripthookv/) (`ScriptHookV.dll` + `dinput8.dll`) and copy `build/LSO.asi` into your GTA V Legacy directory.
2. **Linux / Steam Proton Launch Options**:
   ```bash
   WINEDLLOVERRIDES="dinput8=n,b" %command% -nobattleye
   ```
   *(Windows: launch GTA V Legacy with `-nobattleye` in Story Mode.)*
3. *(Optional)* Start the local backend in a terminal from the repo root:
   ```bash
   ./build/lso_backend
   ```
4. Load into Story Mode and press **`F7`** (or **`F6`** for the menu) to enter **Los Santos Offline**.

## Disclaimer
Strictly for legitimate offline GTA V Story Mode (`-nobattleye`) using standard ScriptHookV natives. Does not bypass DRM, BattlEye, or Rockstar Online Services.
