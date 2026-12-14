#pragma once

namespace lso_admin {

inline constexpr const char* kAdminUiHtml = R"HTML(<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="utf-8"/>
<meta name="viewport" content="width=device-width, initial-scale=1"/>
<title>SecuroServ // Los Santos Offline Server Terminal</title>
<style>
  :root {
    --bg: #080b11;
    --panel: #0f1520;
    --panel2: #151d2c;
    --border: #243047;
    --gold: #f5a623;
    --cyan: #38bdf8;
    --green: #22c55e;
    --red: #ef4444;
    --text: #e2e8f0;
    --muted: #8b9bb4;
  }
  * { box-sizing: border-box; }
  body {
    margin: 0; background: var(--bg); color: var(--text);
    font-family: 'Segoe UI', system-ui, -apple-system, sans-serif;
    font-size: 14px;
  }
  header {
    background: linear-gradient(90deg, #0b111c 0%, #141c2b 60%, #1a1510 100%);
    border-bottom: 2px solid var(--gold);
    padding: 14px 24px;
    display: flex; align-items: center; justify-content: space-between; flex-wrap: wrap; gap: 12px;
  }
  .brand { display: flex; align-items: center; gap: 12px; }
  .brand-badge {
    background: var(--gold); color: #090c12; font-weight: 900; letter-spacing: 1px;
    padding: 4px 10px; border-radius: 3px; font-size: 12px;
  }
  .brand h1 { margin: 0; font-size: 18px; letter-spacing: 0.5px; font-weight: 700; }
  .brand small { color: var(--muted); display: block; font-size: 11px; }
  .stats-bar { display: flex; gap: 16px; align-items: center; flex-wrap: wrap; font-size: 12px; }
  .stat-pill {
    background: var(--panel2); border: 1px solid var(--border);
    padding: 5px 10px; border-radius: 4px;
  }
  .stat-pill b { color: var(--cyan); }
  nav {
    display: flex; gap: 4px; padding: 10px 24px 0; background: #0c1018;
    border-bottom: 1px solid var(--border); flex-wrap: wrap;
  }
  .tab-btn {
    background: transparent; color: var(--muted); border: 1px solid transparent;
    border-bottom: none; padding: 9px 16px; cursor: pointer; font-weight: 600;
    border-radius: 5px 5px 0 0; font-size: 13px;
  }
  .tab-btn.active {
    background: var(--panel); color: var(--gold); border-color: var(--border);
    border-top: 2px solid var(--gold);
  }
  main { padding: 20px 24px; max-width: 1380px; margin: 0 auto; }
  .tab-pane { display: none; }
  .tab-pane.active { display: block; }
  .grid { display: grid; grid-template-columns: repeat(auto-fill, minmax(300px, 1fr)); gap: 14px; }
  .card {
    background: var(--panel); border: 1px solid var(--border); border-radius: 6px;
    padding: 16px; margin-bottom: 16px;
  }
  .card h2 {
    margin: 0 0 12px; font-size: 14px; text-transform: uppercase; letter-spacing: 0.8px;
    color: var(--gold); border-bottom: 1px solid var(--border); padding-bottom: 8px;
  }
  .switch-row {
    display: flex; align-items: center; justify-content: space-between;
    padding: 8px 0; border-bottom: 1px solid rgba(36,48,71,0.5);
  }
  .switch-row:last-child { border-bottom: none; }
  .switch-label { font-weight: 600; }
  .switch-sub { font-size: 11px; color: var(--muted); }
  .toggle {
    position: relative; width: 44px; height: 24px; display: inline-block; flex-shrink: 0;
  }
  .toggle input { opacity: 0; width: 0; height: 0; }
  .slider {
    position: absolute; cursor: pointer; inset: 0; background: #263248;
    border-radius: 24px; transition: .2s;
  }
  .slider:before {
    content: ""; position: absolute; height: 18px; width: 18px; left: 3px; bottom: 3px;
    background: #fff; border-radius: 50%; transition: .2s;
  }
  input:checked + .slider { background: var(--green); }
  input:checked + .slider:before { transform: translateX(20px); }
  .num-row {
    display: flex; align-items: center; justify-content: space-between; gap: 10px;
    padding: 7px 0; border-bottom: 1px solid rgba(36,48,71,0.4);
  }
  input[type=number], input[type=text], select {
    background: #0a0e16; color: var(--text); border: 1px solid var(--border);
    padding: 6px 9px; border-radius: 4px; font-size: 13px;
  }
  input[type=number] { width: 110px; }
  .btn {
    background: #1e293b; color: var(--text); border: 1px solid var(--border);
    padding: 6px 12px; border-radius: 4px; cursor: pointer; font-weight: 600; font-size: 12px;
  }
  .btn:hover { filter: brightness(1.18); }
  .btn-gold { background: var(--gold); color: #090c12; border-color: var(--gold); }
  .btn-cyan { background: #0284c7; color: #fff; border-color: #0284c7; }
  .btn-green { background: #16a34a; color: #fff; border-color: #16a34a; }
  .btn-red { background: #dc2626; color: #fff; border-color: #dc2626; }
  .btn-sm { padding: 4px 8px; font-size: 11px; }
  .player-card {
    background: var(--panel2); border: 1px solid var(--border); border-radius: 6px;
    padding: 14px; margin-bottom: 14px;
  }
  .player-card.banned { border-color: var(--red); background: #1c1016; }
  .player-head {
    display: flex; align-items: center; justify-content: space-between; flex-wrap: wrap; gap: 10px;
    margin-bottom: 10px;
  }
  .badge {
    display: inline-block; padding: 2px 7px; border-radius: 3px; font-size: 11px; font-weight: 700;
  }
  .b-online { background: rgba(34,197,94,0.2); color: var(--green); border: 1px solid var(--green); }
  .b-offline { background: rgba(139,155,180,0.15); color: var(--muted); border: 1px solid var(--border); }
  .b-banned { background: rgba(239,68,68,0.2); color: var(--red); border: 1px solid var(--red); }
  .prop-tag {
    display: inline-flex; align-items: center; gap: 5px; background: #0c121d;
    border: 1px solid var(--border); border-radius: 3px; padding: 2px 7px; margin: 2px; font-size: 11px;
  }
  .prop-tag button {
    background: none; border: none; color: var(--red); cursor: pointer; font-weight: 900; padding: 0;
  }
  .flex-row { display: flex; flex-wrap: wrap; gap: 8px; align-items: center; margin-top: 8px; }
  table { width: 100%; border-collapse: collapse; font-size: 12px; }
  th, td { text-align: left; padding: 8px 10px; border-bottom: 1px solid var(--border); }
  th { color: var(--gold); text-transform: uppercase; font-size: 11px; }
  #toast {
    position: fixed; bottom: 20px; right: 20px; background: #111827; color: #fff;
    border: 1px solid var(--gold); padding: 10px 16px; border-radius: 5px;
    display: none; z-index: 999; font-weight: 600;
  }
</style>
</head>
<body>
<header>
  <div class="brand">
    <div class="brand-badge">SECUROSERV // LSO</div>
    <div>
      <h1 id="srvName">Los Santos Offline Server Terminal</h1>
      <small id="srvMode">Connecting...</small>
    </div>
  </div>
  <div class="stats-bar">
    <div class="stat-pill">Active Job: <b id="srvMission">None</b></div>
    <div class="stat-pill">RPCs: <b id="srvRpcs">0</b></div>
    <div class="stat-pill">Tx OK: <b id="srvTx">0</b></div>
    <button class="btn btn-gold" onclick="apiPost('/api/reload', {}, 'Configs hot-reloaded')">Hot Reload Configs</button>
  </div>
</header>

<nav>
  <button class="tab-btn active" onclick="showTab('players', this)">Players &amp; Moderation</button>
  <button class="tab-btn" onclick="showTab('switches', this)">World &amp; Economy Switches</button>
  <button class="tab-btn" onclick="showTab('activities', this)">Activities &amp; Heists</button>
  <button class="tab-btn" onclick="showTab('ledger', this)">Transactions &amp; Server</button>
</nav>

<main>
  <div id="tab-players" class="tab-pane active">
    <div id="playersList"></div>
    <div class="card" style="border-color: rgba(239,68,68,0.5);">
      <h2 style="color: var(--red);">Server Moderation — Danger Zone</h2>
      <p style="color: var(--muted); margin-top: 0;">Wipe all character databases (`data/players/*.db`) and reset the player index on this server.</p>
      <button class="btn btn-red" onclick="resetServer(this)">Reset All Server Characters</button>
    </div>
  </div>

  <div id="tab-switches" class="tab-pane">
    <div class="grid">
      <div class="card">
        <h2>Freemode &amp; World Rules (Hot Switches)</h2>
        <div id="boolSwitches"></div>
      </div>
      <div class="card">
        <h2>Economy &amp; Progression Multipliers</h2>
        <div id="numTunables"></div>
      </div>
    </div>
  </div>

  <div id="tab-activities" class="tab-pane">
    <div class="grid">
      <div class="card">
        <h2>Story &amp; Side Activities</h2>
        <div id="activitiesList"></div>
      </div>
      <div class="card">
        <h2>Heists</h2>
        <div id="heistsList"></div>
      </div>
    </div>
  </div>

  <div id="tab-ledger" class="tab-pane">
    <div class="card">
      <h2>Recent Authoritative Transactions</h2>
      <table>
        <thead><tr><th>Time</th><th>UUID</th><th>Type</th><th>Reason</th><th>Cash</th><th>RP</th><th>Status</th></tr></thead>
        <tbody id="txBody"></tbody>
      </table>
    </div>
  </div>
</main>

<div id="toast"></div>

<script>
let STATE = null;
const BOOL_KEYS = [
  ['ENABLE_COPS', 'Enable Cops & Wanted Level', 'LSPD response & police bust raids'],
  ['ENABLE_BUSINESS_RAIDS', 'Enable Business Raids', 'Periodic police/rival raids on stocked businesses'],
  ['ENABLE_GANG_WARS', 'Enable Gang Wars & Ambushes', 'Ambient gang attacks & sell drop-off ambushes'],
  ['ENABLE_FREEMODE_EVENTS', 'Enable Freemode Events', 'Exotic Exports, Smuggler Drops & Gang Attacks'],
  ['ENABLE_DLC_TRAFFIC', 'Enable DLC Ambient Traffic', 'Stream GTAO DLC cars in traffic & parking lots'],
  ['ENABLE_CUTSCENES', 'Enable Mocap Cutscenes', 'Play GTAO intro & setup-complete cutscenes'],
  ['ENABLE_BOSS_ROLE_CHECKS', 'Require CEO / MC Boss Role', 'Require SecuroServ CEO or MC President for terminals'],
  ['ALLOW_MULTI_OWNERSHIP', 'Allow Unlimited Multi-Ownership', 'Own all 48 properties simultaneously'],
  ['ENABLE_MP_AUDIO_LOADMPDATA', 'Mount GTAO Voice & Audio Banks', 'LoadMPData audio banks for contacts'],
  ['DISABLE_SHARK_CARDS', 'Disable Shark Cards', 'Keep microtransactions disabled offline']
];
const NUM_KEYS = [
  ['PAYOUT_MULTIPLIER', 'Global Cash Payout Mult'],
  ['RP_MULTIPLIER', 'Global RP Multiplier'],
  ['WEB_PRICE_MULTIPLIER', 'Global Web Price Mult'],
  ['VEH_PRICE_MULTIPLIER', 'Vehicle Price Mult'],
  ['PROP_PRICE_MULTIPLIER', 'Property Price Mult'],
  ['BUSINESS_PRODUCTION_MULT', 'Business Production Mult'],
  ['HEIST_PAYOUT_MULT', 'Heist Payout Mult'],
  ['SP_ACTIVITY_PAYOUT_MULT', 'SP Activity Cash Mult'],
  ['SP_ACTIVITY_RP_MULT', 'SP Activity RP Mult'],
  ['STARTING_BANK', 'New Char Starting Bank ($)'],
  ['STARTING_CASH', 'New Char Starting Cash ($)']
];

function showTab(id, btn) {
  document.querySelectorAll('.tab-pane').forEach(p => p.classList.remove('active'));
  document.querySelectorAll('.tab-btn').forEach(b => b.classList.remove('active'));
  document.getElementById('tab-' + id).classList.add('active');
  btn.classList.add('active');
}

function toast(msg) {
  const el = document.getElementById('toast');
  el.textContent = msg;
  el.style.display = 'block';
  clearTimeout(window._tTimer);
  window._tTimer = setTimeout(() => el.style.display = 'none', 2600);
}

async function apiPost(url, body, okMsg) {
  const res = await fetch(url, {
    method: 'POST',
    headers: {'Content-Type': 'application/json'},
    body: JSON.stringify(body)
  });
  const data = await res.json();
  if (data.ok) {
    toast(okMsg || 'Updated');
    await refresh();
  } else {
    toast('Error: ' + (data.error || 'Failed'));
  }
}

function setTunable(key, val) {
  apiPost('/api/tunables', {key, value: String(val)}, key + ' = ' + val);
}

function grantMoneyLevel(uuid) {
  const cash = parseInt(document.getElementById('gc_' + uuid).value || '0', 10);
  const bank = parseInt(document.getElementById('gb_' + uuid).value || '0', 10);
  const rank = parseInt(document.getElementById('gr_' + uuid).value || '0', 10);
  const rp   = parseInt(document.getElementById('grp_' + uuid).value || '0', 10);
  apiPost('/api/player/grant', {uuid, addCash: cash, addBank: bank, setRank: rank, addRp: rp}, 'Updated character');
}

function modProp(uuid, propId, grant) {
  if (!propId) return;
  apiPost('/api/player/property', {uuid, propId, grant: grant ? 1 : 0}, (grant ? 'Granted ' : 'Revoked ') + propId);
}

function banPlayer(uuid, ban) {
  apiPost('/api/player/ban', {uuid, ban: ban ? 1 : 0, reason: ban ? 'Banned by server admin' : ''}, ban ? 'User banned' : 'User unbanned');
}

let _armDel = null;
function deletePlayer(uuid, btn) {
  if (_armDel !== uuid) {
    _armDel = uuid;
    btn.textContent = 'Confirm Delete?';
    setTimeout(() => { if (_armDel === uuid) { _armDel = null; btn.textContent = 'Delete Character'; } }, 3500);
    return;
  }
  _armDel = null;
  apiPost('/api/player/delete', {uuid}, 'Character deleted');
}

let _armReset = false;
function resetServer(btn) {
  if (!_armReset) {
    _armReset = true;
    btn.textContent = 'Click Again to Confirm FULL RESET';
    setTimeout(() => { _armReset = false; btn.textContent = 'Reset All Server Characters'; }, 4000);
    return;
  }
  _armReset = false;
  btn.textContent = 'Reset All Server Characters';
  apiPost('/api/server/reset', {}, 'All server characters reset');
}

function renderPlayers(s) {
  const wrap = document.getElementById('playersList');
  if (!s.players.length) {
    wrap.innerHTML = '<div class="card"><p style="color:var(--muted);margin:0;">No characters registered yet. Launch GTA V and enter Los Santos Offline to register.</p></div>';
    return;
  }
  const propOpts = s.allProps.map(p => `<option value="${p}">${p}</option>`).join('');
  wrap.innerHTML = s.players.map(p => {
    const statusBadge = p.banned
      ? `<span class="badge b-banned">BANNED (${p.banReason || 'Admin'})</span>`
      : (p.online ? '<span class="badge b-online">ONLINE</span>' : '<span class="badge b-offline">OFFLINE</span>');
    const propTags = p.props.map(pr =>
      `<span class="prop-tag">${pr} <button title="Revoke" onclick="modProp('${p.uuid}','${pr}',false)">&times;</button></span>`
    ).join('') || '<span style="color:var(--muted);font-size:12px;">No properties</span>';
    return `
      <div class="player-card ${p.banned ? 'banned' : ''}">
        <div class="player-head">
          <div>
            <strong style="font-size:16px;color:var(--gold);">${p.displayName}</strong>
            <span style="color:var(--muted);margin-left:8px;font-size:12px;">${p.uuid} · Slot ${p.charSlot}</span>
            <div style="margin-top:4px;">Rank <b style="color:var(--cyan);">${p.rank}</b> (${p.rp} RP) · Bank <b style="color:var(--green);">$${p.bank.toLocaleString()}</b> · Cash <b style="color:var(--green);">$${p.cash.toLocaleString()}</b></div>
          </div>
          <div class="flex-row">
            ${statusBadge}
            ${p.banned
              ? `<button class="btn btn-green btn-sm" onclick="banPlayer('${p.uuid}', false)">Unban</button>`
              : `<button class="btn btn-red btn-sm" onclick="banPlayer('${p.uuid}', true)">Ban User</button>`}
            <button class="btn btn-red btn-sm" onclick="deletePlayer('${p.uuid}', this)">Delete Character</button>
          </div>
        </div>
        <div class="flex-row">
          <label style="font-size:11px;color:var(--muted);">+Cash <input type="number" id="gc_${p.uuid}" value="0"/></label>
          <label style="font-size:11px;color:var(--muted);">+Bank <input type="number" id="gb_${p.uuid}" value="100000"/></label>
          <label style="font-size:11px;color:var(--muted);">Set Rank <input type="number" id="gr_${p.uuid}" value="0" min="0" max="8000"/></label>
          <label style="font-size:11px;color:var(--muted);">+RP <input type="number" id="grp_${p.uuid}" value="0"/></label>
          <button class="btn btn-gold btn-sm" onclick="grantMoneyLevel('${p.uuid}')">Apply Cash / Level</button>
        </div>
        <div class="flex-row">
          <select id="gp_${p.uuid}">${propOpts}</select>
          <button class="btn btn-cyan btn-sm" onclick="modProp('${p.uuid}', document.getElementById('gp_${p.uuid}').value, true)">Grant Property</button>
        </div>
        <div style="margin-top:8px;">${propTags}</div>
      </div>`;
  }).join('');
}

function renderSwitches(s) {
  const bWrap = document.getElementById('boolSwitches');
  bWrap.innerHTML = BOOL_KEYS.map(([k, title, sub]) => {
    const on = (s.tunables[k] || '1') !== '0';
    return `
      <div class="switch-row">
        <div><div class="switch-label">${title}</div><div class="switch-sub">${k} · ${sub}</div></div>
        <label class="toggle">
          <input type="checkbox" ${on ? 'checked' : ''} onchange="setTunable('${k}', this.checked ? 1 : 0)"/>
          <span class="slider"></span>
        </label>
      </div>`;
  }).join('');

  const nWrap = document.getElementById('numTunables');
  nWrap.innerHTML = NUM_KEYS.map(([k, title]) => {
    const val = s.tunables[k] ?? '1.0';
    return `
      <div class="num-row">
        <div><div class="switch-label">${title}</div><div class="switch-sub">${k}</div></div>
        <div class="flex-row" style="margin:0;">
          <input type="number" step="0.1" id="tn_${k}" value="${val}"/>
          <button class="btn btn-cyan btn-sm" onclick="setTunable('${k}', document.getElementById('tn_${k}').value)">Set</button>
        </div>
      </div>`;
  }).join('');
}

function renderActsHeists(s) {
  document.getElementById('activitiesList').innerHTML = s.activities.map(a => `
    <div class="switch-row">
      <div><div class="switch-label">${a.name}</div><div class="switch-sub">$${a.payout} · ${a.rp} RP</div></div>
      <label class="toggle">
        <input type="checkbox" ${a.enabled ? 'checked' : ''} onchange="apiPost('/api/activity', {id:'${a.id}', enabled: this.checked?1:0}, '${a.name}')"/>
        <span class="slider"></span>
      </label>
    </div>`).join('');

  document.getElementById('heistsList').innerHTML = s.heists.map(h => `
    <div class="switch-row">
      <div><div class="switch-label">${h.name}</div><div class="switch-sub">Finale $${h.finalePayout} · ${h.finaleRp} RP</div></div>
      <label class="toggle">
        <input type="checkbox" ${h.enabled ? 'checked' : ''} onchange="apiPost('/api/heist', {id:'${h.id}', enabled: this.checked?1:0}, '${h.name}')"/>
        <span class="slider"></span>
      </label>
    </div>`).join('');
}

function renderLedger(s) {
  document.getElementById('txBody').innerHTML = (s.tx || []).slice().reverse().map(t => `
    <tr>
      <td>${t.time}</td><td>${t.uuid}</td><td>${t.kind}</td><td>${t.reason}</td>
      <td style="color:${t.cash>=0?'var(--green)':'var(--red)'}">$${t.cash}</td>
      <td style="color:var(--cyan)">+${t.rp}</td>
      <td>${t.ok ? '<span style="color:var(--green)">OK</span>' : '<span style="color:var(--red)">DENIED</span>'}</td>
    </tr>`).join('');
}

async function refresh() {
  const res = await fetch('/api/state');
  const s = await res.json();
  STATE = s;
  document.getElementById('srvName').textContent = s.serverName;
  document.getElementById('srvMode').textContent = s.activeMode + ' · Interior: ' + s.activeInterior;
  document.getElementById('srvMission').textContent = s.activeMission;
  document.getElementById('srvRpcs').textContent = s.totalRpcs;
  document.getElementById('srvTx').textContent = s.totalTxApproved;

  // Only re-render inputs if user isn't actively typing in an input
  const ae = document.activeElement;
  if (!ae || (ae.tagName !== 'INPUT' && ae.tagName !== 'SELECT')) {
    renderPlayers(s);
    renderSwitches(s);
    renderActsHeists(s);
  }
  renderLedger(s);
}

refresh();
setInterval(refresh, 3000);
</script>
</body>
</html>)HTML";

} // namespace lso_admin
