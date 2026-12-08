# Los Santos Offline — Core Design Rules

## Rule #1: Real In-Game Assets & Native UI First
Everything in Los Santos Offline MUST prioritize real GTA V in-game assets, Scaleforms, native UI elements, and physical world interactions over custom placeholders:
- **Phone & Contacts**: Inject contacts (with `CHAR_*` portraits and real voice audio) into the native 3D **iFruit Phone (`cellphone_ifruit` Scaleform + `appcontacts`)**.
- **In-Game Web Browser**: Intercept `appinternet` on the 3D iFruit Phone and render authentic in-game `ShopUI_Title_*`, `CommonMenu`, and `MPCarHUD` assets with zero store or microtransaction links.
- **Mode Entry / Exit**: Support conflict-free hotkeys (`F6` / `F7`, controller Hold View / `LB+RB+View`) and the native Start/Pause Menu (`LS OFF` / `Y`). Never hijack Story Mode's `M` menu or `F9`.
- **Properties & Businesses**: Use real MLO interiors, physical world markers/doors, and interior desk terminals with unlimited multi-ownership.
- **Offline Architecture**: Strictly single-player offline Story Mode with portable local profiles (`profile.lso`) using mod-agnostic `JOAAT` vehicle hashes with graceful fallback.

## Rule #2: Authentic In-Universe UI (No Dev/Meta Jargon)
Every player-facing string—menus, titles, subtitles, banners, notifications, license plates, and help prompts—MUST read cleanly and authentically in-universe as **Los Santos Offline**:
- **"Los Santos Offline"** / **"OFFLINE"** is the authentic mode name.
- **NEVER** display technical/meta/debug tags (`LEGIT MODE`, `DEV SANDBOX`, `PSEUDO-ONLINE`) or internal file paths (`session_config.ini`, `profile.lso`) anywhere in the UI or notifications.
- Keep technical/debug information strictly in internal log files (`LSO_Data/lso.log`) and config files—never on the player's screen.
