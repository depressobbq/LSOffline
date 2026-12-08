# Los Santos Offline — Core Design Rules

## Rule #1: Real In-Game Assets & Native UI First
Everything in Los Santos Offline MUST prioritize real GTA V in-game assets, Scaleforms, native UI elements, and physical world interactions over custom drawn menus:
- **Phone & Contacts**: Inject real contacts (with Rockstar `CHAR_*` portraits) into the native 3D **iFruit Phone (`cellphone_ifruit` Scaleform + `appcontacts`)** instead of replacing the phone with a custom menu.
- **Mode Entry / Exit**: Hook the native **Start / Pause Menu (`Online` tab / Pause Menu frontend)** instead of conflicting function hotkeys like `F9`.
- **Properties & Businesses**: Use real Online MLO interiors, physical world markers/doors, and interior desk terminals.
- **Interaction Menu**: Keep strictly for things GTA Online itself puts in the Interaction Menu (Hold Select/View or `M`), with dev/sandbox tools strictly quarantined behind `allow_dev_cheats=1` in `session_config.ini`.
- **Multiplayer Architecture**: Decentralized Host-Authoritative P2P with Portable Player Profiles (`profile.lso`) and optional Realm-Locked Host mode, using mod-agnostic `JOAAT` hashes with graceful fallback.

## Rule #2: Authentic In-Universe UI (No Dev/Meta Jargon)
Every player-facing string—menus, titles, subtitles, banners, notifications, license plates, and help prompts—MUST read cleanly and authentically in-universe as **Los Santos Offline**:
- **"Los Santos Offline"** / **"OFFLINE"** is the authentic mode name (used for the Pause Menu `OFFLINE` tab and mode entry/exit).
- **NEVER** display technical/meta/debug tags (`LEGIT MODE`, `DEV SANDBOX`, `PSEUDO-ONLINE`, `real iFruit Phone`, `Modded vehicle hash`, `Snapshot Current Ped`, `F9`) or internal file paths (`session_config.ini`, `profile.lso`) anywhere in the UI or notifications.
- Keep technical/debug information strictly in internal log files (`LSO_Data/lso.log`) and config files—never on the player's screen.
