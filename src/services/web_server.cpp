// ABOUTME: Route handlers and self-contained setup/status web UI
// ABOUTME: Uses ArduinoJson for API payloads and supports customisable bin types
#include "src/services/web_server.h"
#include "src/services/bin_type_json.h"
#include <ArduinoJson.h>
#include <algorithm>
#include <cctype>

namespace bindicator {

static const char* kIndexHtml = R"HTML(<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Bindicator</title>
<style>
  :root { --bg:#111418; --card:#1a1f26; --border:#2b323c; --text:#eef2f6; --muted:#9aa5b1; --accent:#2ecc71; --danger:#e74c3c; --blue:#3b82f6; }
  * { box-sizing:border-box; }
  body { margin:0; font-family:-apple-system,BlinkMacSystemFont,"Segoe UI",Roboto,sans-serif; background:var(--bg); color:var(--text); line-height:1.5; }
  .wrap { max-width:720px; margin:0 auto; padding:20px 16px 48px; }
  h1 { margin:0 0 4px; font-size:1.6rem; }
  h2 { margin:0 0 12px; font-size:1.1rem; }
  .sub { color:var(--muted); margin:0 0 20px; font-size:.9rem; }
  .card { background:var(--card); border:1px solid var(--border); border-radius:12px; padding:16px; margin-bottom:16px; }
  .row { display:flex; gap:10px; flex-wrap:wrap; align-items:center; }
  .between { justify-content:space-between; }
  .badge { display:inline-block; padding:4px 10px; border-radius:999px; font-size:.8rem; font-weight:600; background:#2b323c; }
  .badge.BIN_DUE { background:#7c2d12; color:#fed7aa; }
  .badge.COMPLETED { background:#14532d; color:#bbf7d0; }
  .badge.IDLE { background:#1e3a5f; color:#bfdbfe; }
  .badge.SETUP { background:#713f12; color:#fef08a; }
  .badge.ERROR_WIFI, .badge.ERROR_API { background:#7f1d1d; color:#fecaca; }
  .pill { display:inline-flex; align-items:center; gap:6px; padding:4px 10px; border-radius:999px; background:#232a33; font-size:.85rem; }
  .dot { width:10px; height:10px; border-radius:50%; display:inline-block; }
  label { display:block; font-size:.82rem; color:var(--muted); margin-bottom:4px; }
  input[type=text], input[type=password], input[type=number], select {
    width:100%; padding:8px 10px; border-radius:8px; border:1px solid var(--border);
    background:#111418; color:var(--text); font-size:.92rem;
  }
  input[type=color] { width:44px; height:36px; border:1px solid var(--border); border-radius:8px; background:#111418; cursor:pointer; padding:2px; }
  .field { flex:1 1 180px; margin-bottom:10px; }
  button, .btn {
    display:inline-flex; align-items:center; justify-content:center; padding:8px 14px;
    border-radius:8px; border:1px solid var(--border); background:#252c36; color:var(--text);
    font-size:.88rem; font-weight:500; cursor:pointer; text-decoration:none;
  }
  button.primary, .btn.primary { background:var(--blue); border-color:var(--blue); color:#fff; }
  button.success { background:#16a34a; border-color:#16a34a; color:#fff; }
  button.danger { background:transparent; border-color:#7f1d1d; color:#fca5a5; }
  button:disabled { opacity:.5; cursor:not-allowed; }
  .bin-row { display:grid; grid-template-columns:1.2fr 1.4fr auto auto; gap:8px; align-items:end; padding:10px; border:1px solid var(--border); border-radius:10px; margin-bottom:8px; background:#14181e; }
  @media (max-width:560px) { .bin-row { grid-template-columns:1fr 1fr; } }
  .msg { margin-top:8px; font-size:.85rem; color:var(--muted); min-height:1.2em; }
  .msg.ok { color:#86efac; }
  .msg.err { color:#fca5a5; }
  .mt { margin-top:10px; }
  .upcoming { margin-top:12px; padding-top:12px; border-top:1px solid var(--border); }
  .upcoming-title { font-size:.82rem; color:var(--muted); margin-bottom:8px; }
  .upcoming-row { display:flex; justify-content:space-between; align-items:center; gap:10px; padding:6px 0; font-size:.9rem; }
  .upcoming-date { font-weight:600; }
  .upcoming-none { color:var(--muted); font-size:.85rem; }
  .progress { width:100%; height:8px; background:#111418; border:1px solid var(--border); border-radius:999px; overflow:hidden; margin-top:10px; display:none; }
  .progress-fill { height:100%; width:0%; background:var(--blue); transition:width .15s linear; }
  input[type=file] { width:100%; color:var(--muted); font-size:.88rem; }
</style>
</head>
<body>
<div class="wrap">
  <div class="row between">
    <div>
      <h1>Bindicator</h1>
      <p class="sub">Bin collection reminder &amp; setup</p>
    </div>
    <span id="state-badge" class="badge">LOADING</span>
  </div>

  <div class="card">
    <div class="row between">
      <div>
        <strong>Due today:</strong>
        <span id="due-bins" class="sub">Loading...</span>
      </div>
      <div class="row">
        <button id="btn-done" class="success" style="display:none" onclick="postAction('/api/done')">Mark Done</button>
        <button id="btn-undo" style="display:none" onclick="postAction('/api/undo')">Undo</button>
        <button id="btn-check" onclick="checkNow()">Check Now</button>
      </div>
    </div>
    <div id="upcoming-box" class="upcoming" style="display:none">
      <div class="upcoming-title">Next upcoming (next 6 weeks):</div>
      <div id="upcoming-list"></div>
    </div>
    <div id="status-msg" class="msg"></div>
  </div>

  <div class="card">
    <div class="row between">
      <h2>Bin Types</h2>
      <div class="row">
        <button type="button" onclick="addBinRow()">+ Add Bin</button>
        <button type="button" class="primary" onclick="saveBins()">Save Bins</button>
      </div>
    </div>
    <p class="sub">Each bin matches Google Calendar event titles containing its pattern (case-insensitive).</p>
    <div id="bins-list"></div>
    <div id="bins-msg" class="msg"></div>
  </div>

  <div class="card">
    <h2>Google Calendar</h2>
    <div class="row between">
      <div id="auth-status" class="sub">Checking authorisation...</div>
      <a class="btn primary" href="/oauth">Sign in with Google</a>
    </div>
    <div class="row mt">
      <div class="field">
        <label for="calendar-select">Select Calendar</label>
        <select id="calendar-select" onchange="document.getElementById('calendar-id').value=this.value">
          <option value="">(Click "Load Calendars" to fetch)</option>
        </select>
      </div>
      <button type="button" onclick="loadCalendars()">Load Calendars</button>
    </div>
    <div class="row">
      <div class="field">
        <label for="calendar-id">Calendar ID</label>
        <input id="calendar-id" type="text" placeholder="primary">
      </div>
      <button type="button" class="primary" onclick="saveCalendar()">Save Calendar</button>
    </div>
    <div id="cal-msg" class="msg"></div>
  </div>

  <div class="card">
    <h2>Schedule &amp; Timezone</h2>
    <div class="row">
      <div class="field">
        <label for="timezone">Timezone (IANA or POSIX TZ)</label>
        <input id="timezone" type="text" list="tz-list" placeholder="Europe/London">
        <datalist id="tz-list">
          <option value="Europe/London">
          <option value="Europe/Dublin">
          <option value="Europe/Paris">
          <option value="Europe/Berlin">
          <option value="America/New_York">
          <option value="America/Chicago">
          <option value="America/Denver">
          <option value="America/Los_Angeles">
          <option value="Australia/Sydney">
          <option value="Pacific/Auckland">
          <option value="Asia/Tokyo">
          <option value="UTC">
        </datalist>
      </div>
      <div class="field" style="max-width:140px">
        <label for="reset-hour">Reset Hour (0-23)</label>
        <input id="reset-hour" type="number" min="0" max="23" value="3">
      </div>
      <button type="button" class="primary" onclick="saveSettings()">Save</button>
    </div>
    <div id="settings-msg" class="msg"></div>
  </div>

  <div class="card">
    <h2>Wi-Fi</h2>
    <div class="row">
      <div class="field">
        <label for="wifi-ssid">Network Name (SSID)</label>
        <input id="wifi-ssid" type="text" placeholder="Home Wi-Fi">
      </div>
      <div class="field">
        <label for="wifi-pass">Password</label>
        <input id="wifi-pass" type="password" placeholder="Enter password to update">
      </div>
      <button type="button" class="primary" onclick="saveWifi()">Save Wi-Fi</button>
    </div>
    <div id="wifi-msg" class="msg"></div>
  </div>

  <div class="card">
    <div class="row between">
      <h2>Firmware Update</h2>
      <span id="fw-version" class="sub">Loading...</span>
    </div>
    <p class="sub">Upload a compiled <code>.bin</code> firmware image over Wi-Fi, or run <code>make ota</code> from the repo.</p>
    <div class="row">
      <div class="field">
        <label for="ota-file">Firmware file (.bin)</label>
        <input id="ota-file" type="file" accept=".bin,application/octet-stream">
      </div>
      <button id="btn-ota" type="button" class="primary" onclick="uploadFirmware()">Upload Firmware</button>
    </div>
    <div id="ota-progress" class="progress"><div id="ota-progress-fill" class="progress-fill"></div></div>
    <div id="ota-msg" class="msg"></div>
  </div>
</div>

<script>
let bins = [];

function rgbToHex(r, g, b) {
  return '#' + [r, g, b].map(v => Math.max(0, Math.min(255, Number(v) || 0)).toString(16).padStart(2, '0')).join('');
}

function hexToRgb(hex) {
  const m = /^#?([0-9a-f]{2})([0-9a-f]{2})([0-9a-f]{2})$/i.exec(hex || '#00ff00');
  return m ? { r: parseInt(m[1], 16), g: parseInt(m[2], 16), b: parseInt(m[3], 16) } : { r: 0, g: 255, b: 0 };
}

function setMsg(id, text, cls) {
  const el = document.getElementById(id);
  el.textContent = text;
  el.className = 'msg ' + (cls || '');
}

function renderBins() {
  const list = document.getElementById('bins-list');
  list.innerHTML = '';
  bins.forEach((b, idx) => {
    const row = document.createElement('div');
    row.className = 'bin-row';
    row.innerHTML =
      '<div><label>Name</label><input type="text" value="' + esc(b.name) + '" placeholder="recycling" oninput="bins[' + idx + '].name=this.value"></div>' +
      '<div><label>Calendar Pattern</label><input type="text" value="' + esc(b.pattern) + '" placeholder="(recycling)" oninput="bins[' + idx + '].pattern=this.value"></div>' +
      '<div><label>Colour</label><input type="color" value="' + rgbToHex(b.r, b.g, b.b) + '" oninput="const c=hexToRgb(this.value);bins[' + idx + '].r=c.r;bins[' + idx + '].g=c.g;bins[' + idx + '].b=c.b;"></div>' +
      '<div><button type="button" class="danger" onclick="removeBinRow(' + idx + ')">Remove</button></div>';
    list.appendChild(row);
  });
}

function esc(s) {
  return String(s || '').replace(/&/g,'&amp;').replace(/"/g,'&quot;').replace(/</g,'&lt;').replace(/>/g,'&gt;');
}

function addBinRow() {
  bins.push({ name: '', pattern: '', r: 0, g: 180, b: 255 });
  renderBins();
}

function removeBinRow(idx) {
  bins.splice(idx, 1);
  renderBins();
}

async function saveBins() {
  const cleaned = bins.map(b => ({
    name: (b.name || '').trim(),
    pattern: (b.pattern || '').trim(),
    r: Number(b.r) || 0,
    g: Number(b.g) || 0,
    b: Number(b.b) || 0
  })).filter(b => b.name && b.pattern);
  if (!cleaned.length) {
    setMsg('bins-msg', 'Add at least one bin with both a name and a calendar pattern.', 'err');
    return;
  }
  const r = await fetch('/api/config/bins', {
    method: 'POST',
    headers: { 'Content-Type': 'application/json' },
    body: JSON.stringify(cleaned)
  });
  if (r.ok) {
    bins = cleaned;
    renderBins();
    setMsg('bins-msg', 'Saved bin types.', 'ok');
    refreshStatus();
  } else {
    setMsg('bins-msg', 'Failed to save bin types.', 'err');
  }
}

async function loadCalendars() {
  setMsg('cal-msg', 'Loading calendars...', '');
  const r = await fetch('/api/calendars');
  if (!r.ok) { setMsg('cal-msg', 'Could not fetch calendars.', 'err'); return; }
  const cals = await r.json();
  const sel = document.getElementById('calendar-select');
  sel.innerHTML = '';
  const current = document.getElementById('calendar-id').value;
  cals.forEach(c => {
    const opt = document.createElement('option');
    opt.value = c.id;
    opt.textContent = (c.summary || c.id) + ' (' + c.id + ')';
    if (c.id === current) opt.selected = true;
    sel.appendChild(opt);
  });
  setMsg('cal-msg', cals.length ? ('Loaded ' + cals.length + ' calendars.') : 'No calendars returned (check Google sign-in).', cals.length ? 'ok' : 'err');
}

async function saveCalendar() {
  const id = document.getElementById('calendar-id').value.trim();
  if (!id) { setMsg('cal-msg', 'Calendar ID cannot be empty.', 'err'); return; }
  const r = await fetch('/api/calendar', {
    method: 'POST',
    headers: { 'Content-Type': 'application/json' },
    body: JSON.stringify({ calendar_id: id })
  });
  setMsg('cal-msg', r.ok ? 'Saved calendar ID.' : 'Failed to save calendar ID.', r.ok ? 'ok' : 'err');
  if (r.ok) refreshStatus();
}

async function saveSettings() {
  const timezone = document.getElementById('timezone').value.trim();
  const reset_hour = parseInt(document.getElementById('reset-hour').value, 10);
  const r = await fetch('/api/config/settings', {
    method: 'POST',
    headers: { 'Content-Type': 'application/json' },
    body: JSON.stringify({ timezone, reset_hour })
  });
  setMsg('settings-msg', r.ok ? 'Saved settings.' : 'Invalid settings.', r.ok ? 'ok' : 'err');
}

async function saveWifi() {
  const ssid = document.getElementById('wifi-ssid').value.trim();
  const password = document.getElementById('wifi-pass').value;
  if (!ssid || !password) { setMsg('wifi-msg', 'Enter both SSID and password.', 'err'); return; }
  const r = await fetch('/api/wifi', {
    method: 'POST',
    headers: { 'Content-Type': 'application/json' },
    body: JSON.stringify({ ssid, password })
  });
  setMsg('wifi-msg', r.ok ? 'Wi-Fi credentials saved. Connecting...' : 'Failed to save Wi-Fi.', r.ok ? 'ok' : 'err');
}

function waitForReboot(prevVersion) {
  const startedAt = Date.now();
  const poll = async () => {
    try {
      const r = await fetch('/status');
      if (r.ok) {
        const s = await r.json();
        if (s.firmware_version && s.firmware_version !== prevVersion) {
          document.getElementById('fw-version').textContent = s.firmware_version;
          setMsg('ota-msg', 'Rebooted on firmware: ' + s.firmware_version, 'ok');
          refreshStatus();
          return;
        }
        if (Date.now() - startedAt > 5000) {
          setMsg('ota-msg', 'Device is back online (' + (s.firmware_version || 'ready') + ').', 'ok');
          refreshStatus();
          return;
        }
      }
    } catch (e) {
      // Expected while device is rebooting
    }
    if (Date.now() - startedAt < 45000) {
      setTimeout(poll, 1500);
    } else {
      setMsg('ota-msg', 'Reboot is taking longer than expected — refresh the page in a moment.', '');
    }
  };
  setTimeout(poll, 2500);
}

function uploadFirmware() {
  const input = document.getElementById('ota-file');
  const file = input.files && input.files[0];
  if (!file) {
    setMsg('ota-msg', 'Choose a compiled .bin firmware file first.', 'err');
    return;
  }
  const btn = document.getElementById('btn-ota');
  const bar = document.getElementById('ota-progress');
  const fill = document.getElementById('ota-progress-fill');
  const prevVersion = document.getElementById('fw-version').textContent;

  btn.disabled = true;
  btn.textContent = 'Uploading...';
  bar.style.display = 'block';
  fill.style.width = '0%';
  setMsg('ota-msg', 'Uploading ' + file.name + ' (' + Math.round(file.size / 1024) + ' KB)...', '');

  const form = new FormData();
  form.append('firmware', file, file.name);

  const xhr = new XMLHttpRequest();
  xhr.open('POST', '/api/ota');
  xhr.setRequestHeader('X-Firmware-Size', String(file.size));
  xhr.upload.onprogress = (ev) => {
    if (ev.lengthComputable && ev.total > 0) {
      const pct = Math.min(100, Math.round((ev.loaded / ev.total) * 100));
      fill.style.width = pct + '%';
      setMsg('ota-msg', 'Uploading... ' + pct + '%', '');
    }
  };
  xhr.onload = () => {
    btn.disabled = false;
    btn.textContent = 'Upload Firmware';
    let data = {};
    try { data = JSON.parse(xhr.responseText || '{}'); } catch (e) {}
    if (xhr.status >= 200 && xhr.status < 300 && data.ok) {
      fill.style.width = '100%';
      setMsg('ota-msg', 'Upload complete — rebooting Bindicator...', 'ok');
      waitForReboot(prevVersion);
    } else {
      setMsg('ota-msg', data.error || ('Upload failed (HTTP ' + xhr.status + ').'), 'err');
    }
  };
  xhr.onerror = () => {
    btn.disabled = false;
    btn.textContent = 'Upload Firmware';
    setMsg('ota-msg', 'Connection interrupted during upload.', 'err');
  };
  xhr.send(form);
}

async function postAction(path) {
  const r = await fetch(path, { method: 'POST' });
  setMsg('status-msg', r.ok ? 'Updated.' : 'Request failed.', r.ok ? 'ok' : 'err');
  setTimeout(refreshStatus, 250);
}

function parseYmd(ymd) {
  const parts = String(ymd || '').split('-').map(Number);
  if (parts.length !== 3) return null;
  return new Date(parts[0], parts[1] - 1, parts[2]);
}

function formatUpcomingDay(dateStr, todayStr) {
  const dt = parseYmd(dateStr);
  const today = parseYmd(todayStr);
  if (!dt) return dateStr;
  const label = dt.toLocaleDateString(undefined, { weekday: 'short', day: 'numeric', month: 'short' });
  if (today) {
    const diffDays = Math.round((dt - today) / 86400000);
    if (diffDays === 0) return 'Today (' + label + ')';
    if (diffDays === 1) return 'Tomorrow (' + label + ')';
  }
  return label;
}

function renderUpcoming(data) {
  const box = document.getElementById('upcoming-box');
  const list = document.getElementById('upcoming-list');
  if (!data || !Array.isArray(data.upcoming) || !data.upcoming.length) {
    box.style.display = 'none';
    return;
  }
  list.innerHTML = data.upcoming.map(item => {
    const right = item.found
      ? '<span class="upcoming-date">' + esc(formatUpcomingDay(item.date, data.today)) + '</span>'
      : '<span class="upcoming-none">Not found in next 6 weeks</span>';
    return '<div class="upcoming-row">' +
      '<span class="pill"><span class="dot" style="background:' + rgbToHex(item.r, item.g, item.b) + '"></span>' + esc(item.name) + '</span>' +
      right + '</div>';
  }).join('');
  box.style.display = '';
}

async function checkNow() {
  const btn = document.getElementById('btn-check');
  btn.disabled = true;
  btn.textContent = 'Checking...';
  setMsg('status-msg', 'Checking Google Calendar (next 6 weeks)...', '');
  try {
    const r = await fetch('/api/check', { method: 'POST' });
    const data = await r.json();
    if (r.ok && data.checked) {
      renderUpcoming(data);
      const foundCount = (data.upcoming || []).filter(b => b.found).length;
      setMsg('status-msg', 'Checked next 6 weeks (' + foundCount + '/' + (data.upcoming || []).length + ' bin types found).', 'ok');
    } else {
      document.getElementById('upcoming-box').style.display = 'none';
      setMsg('status-msg', data.error || 'Could not check calendar.', 'err');
    }
    setTimeout(refreshStatus, 250);
  } catch (e) {
    setMsg('status-msg', 'Request failed.', 'err');
  } finally {
    btn.disabled = false;
    btn.textContent = 'Check Now';
  }
}

let statusPollTimer = null;
let formHydrated = false;

function scheduleStatusPoll(state) {
  if (statusPollTimer) clearTimeout(statusPollTimer);
  const delay = state === 'LOADING' ? 1000 : 5000;
  statusPollTimer = setTimeout(refreshStatus, delay);
}

async function refreshStatus() {
  let state = null;
  try {
    const r = await fetch('/status');
    if (r.ok) {
      const s = await r.json();
      state = s.state;
      const badge = document.getElementById('state-badge');
      badge.textContent = s.state;
      badge.className = 'badge ' + s.state;

      const due = document.getElementById('due-bins');
      if (s.due_bins && s.due_bins.length) {
        due.innerHTML = s.due_bins.map(b =>
          '<span class="pill"><span class="dot" style="background:' + rgbToHex(b.r, b.g, b.b) + '"></span>' + esc(b.name) + '</span>'
        ).join(' ');
      } else {
        due.textContent = 'None';
      }

      document.getElementById('btn-done').style.display = s.state === 'BIN_DUE' ? '' : 'none';
      document.getElementById('btn-undo').style.display = s.state === 'COMPLETED' ? '' : 'none';
      document.getElementById('auth-status').textContent = s.authorised ? 'Signed in to Google Calendar' : 'Not signed in yet';
      if (s.firmware_version) {
        document.getElementById('fw-version').textContent = s.firmware_version;
      }
      if (!formHydrated) {
        formHydrated = true;
        if (!document.getElementById('calendar-id').value) document.getElementById('calendar-id').value = s.calendar_id || 'primary';
        if (!document.getElementById('wifi-ssid').value) document.getElementById('wifi-ssid').value = s.wifi_ssid || '';
        if (!document.getElementById('timezone').value) document.getElementById('timezone').value = s.timezone || 'Europe/London';
        document.getElementById('reset-hour').value = s.reset_hour ?? 3;
      }
    }
  } catch (e) {
    // Ignore transient network errors while polling
  }
  scheduleStatusPoll(state);
}

async function init() {
  await refreshStatus();
  const br = await fetch('/api/config/bins');
  if (br.ok) {
    bins = await br.json();
    renderBins();
  }
}

init();
</script>
</body>
</html>)HTML";

static std::string escapeHtmlAttr(const std::string& input) {
    std::string out;
    out.reserve(input.size());
    for (char c : input) {
        switch (c) {
            case '&': out += "&amp;"; break;
            case '"': out += "&quot;"; break;
            case '<': out += "&lt;"; break;
            case '>': out += "&gt;"; break;
            default: out += c; break;
        }
    }
    return out;
}

WebServer::WebServer(HttpServer& httpServer, Network& network, ConfigService& config,
                     AuthService& auth, CalendarService& calendar,
                     StateProvider& stateProvider, FirmwareUpdater& firmwareUpdater,
                     WebServerCallbacks callbacks)
    : httpServer_(httpServer), network_(network), config_(config), auth_(auth),
      calendar_(calendar), stateProvider_(stateProvider),
      firmwareUpdater_(firmwareUpdater), callbacks_(std::move(callbacks)) {
    registerRoutes();
}

std::string WebServer::resolveDeviceHost(const HttpRequest& req) const {
    for (const auto& kv : req.headers) {
        std::string lowerKey = kv.first;
        std::transform(lowerKey.begin(), lowerKey.end(), lowerKey.begin(),
                       [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        if (lowerKey == "host" && !kv.second.empty()) {
            return kv.second;
        }
    }
    std::string ip = network_.getLocalIp();
    return ip.empty() ? "192.168.4.1" : ip;
}

void WebServer::registerRoutes() {
    httpServer_.on("/status", "GET", [this](const HttpRequest&) -> HttpResponse {
        auto state = stateProvider_.getState();
        auto dueBins = stateProvider_.getDueBins();

        JsonDocument doc;
        doc["state"] = stateToString(state);
        doc["configured"] = config_.isConfigured();
        doc["authorised"] = auth_.isAuthorised();
        doc["wifi_ssid"] = config_.getWifiSSID();
        doc["calendar_id"] = config_.getCalendarId();
        doc["timezone"] = config_.getTimezone();
        doc["reset_hour"] = config_.getResetHour();
        doc["firmware_version"] = firmwareUpdater_.currentVersion();
        doc["local_ip"] = network_.getLocalIp();

        if (!dueBins.empty()) {
            JsonArray arr = doc["due_bins"].to<JsonArray>();
            for (const auto& bt : dueBins) {
                JsonObject obj = arr.add<JsonObject>();
                obj["name"] = bt.name;
                obj["pattern"] = bt.pattern;
                obj["r"] = bt.colour.r;
                obj["g"] = bt.colour.g;
                obj["b"] = bt.colour.b;
            }
        }

        std::string out;
        serializeJson(doc, out);
        return {200, out, "application/json"};
    });

    httpServer_.on("/api/calendars", "GET", [this](const HttpRequest&) -> HttpResponse {
        auto calendars = calendar_.listCalendars();
        JsonDocument doc;
        JsonArray arr = doc.to<JsonArray>();
        for (const auto& cal : calendars) {
            JsonObject obj = arr.add<JsonObject>();
            obj["id"] = cal.first;
            obj["summary"] = cal.second;
        }
        std::string out;
        serializeJson(doc, out);
        return {200, out, "application/json"};
    });

    httpServer_.on("/api/wifi", "POST", [this](const HttpRequest& req) -> HttpResponse {
        JsonDocument doc;
        if (deserializeJson(doc, req.body) || !doc.is<JsonObjectConst>()) {
            return {400, R"({"error":"invalid JSON"})", "application/json"};
        }
        std::string ssid = doc["ssid"] | "";
        std::string password = doc["password"] | "";
        if (ssid.empty() || password.empty()) {
            return {400, R"({"error":"ssid and password are required"})", "application/json"};
        }
        config_.setWifiSSID(ssid);
        config_.setWifiPassword(password);
        if (callbacks_.onWifiUpdated) callbacks_.onWifiUpdated();
        return {200, R"({"ok":true})", "application/json"};
    });

    httpServer_.on("/api/calendar", "POST", [this](const HttpRequest& req) -> HttpResponse {
        JsonDocument doc;
        if (deserializeJson(doc, req.body) || !doc.is<JsonObjectConst>()) {
            return {400, R"({"error":"invalid JSON"})", "application/json"};
        }
        std::string calendarId = doc["calendar_id"] | "";
        if (calendarId.empty()) {
            return {400, R"({"error":"calendar_id is required"})", "application/json"};
        }
        config_.setCalendarId(calendarId);
        if (callbacks_.onConfigUpdated) callbacks_.onConfigUpdated();
        return {200, R"({"ok":true})", "application/json"};
    });

    httpServer_.on("/api/config/bins", "GET", [this](const HttpRequest&) -> HttpResponse {
        auto bins = config_.getBinTypes();
        return {200, bin_type_json::serialise(bins), "application/json"};
    });

    httpServer_.on("/api/config/bins", "POST", [this](const HttpRequest& req) -> HttpResponse {
        bool ok = false;
        auto bins = bin_type_json::parse(req.body, &ok);
        if (!ok || bins.empty()) {
            return {400, R"({"error":"expected non-empty JSON array of bin types"})", "application/json"};
        }
        for (const auto& bt : bins) {
            if (bt.name.empty() || bt.pattern.empty()) {
                return {400, R"({"error":"each bin type must have a name and pattern"})", "application/json"};
            }
        }
        config_.setBinTypes(bins);
        if (callbacks_.onConfigUpdated) callbacks_.onConfigUpdated();
        return {200, R"({"ok":true})", "application/json"};
    });

    httpServer_.on("/api/config/settings", "GET", [this](const HttpRequest&) -> HttpResponse {
        JsonDocument doc;
        doc["timezone"] = config_.getTimezone();
        doc["reset_hour"] = config_.getResetHour();
        doc["firmware_version"] = firmwareUpdater_.currentVersion();
        std::string out;
        serializeJson(doc, out);
        return {200, out, "application/json"};
    });

    httpServer_.on("/api/config/settings", "POST", [this](const HttpRequest& req) -> HttpResponse {
        JsonDocument doc;
        if (deserializeJson(doc, req.body) || !doc.is<JsonObjectConst>()) {
            return {400, R"({"error":"invalid JSON"})", "application/json"};
        }
        if (doc["timezone"].is<const char*>()) {
            std::string tz = doc["timezone"].as<const char*>();
            if (!tz.empty()) {
                config_.setTimezone(tz);
            }
        }
        if (doc["reset_hour"].is<int>()) {
            int hr = doc["reset_hour"].as<int>();
            if (hr < 0 || hr > 23) {
                return {400, R"({"error":"reset_hour must be 0-23"})", "application/json"};
            }
            config_.setResetHour(hr);
        }
        if (callbacks_.onConfigUpdated) callbacks_.onConfigUpdated();
        return {200, R"({"ok":true})", "application/json"};
    });

    httpServer_.on("/api/check", "POST", [this](const HttpRequest&) -> HttpResponse {
        if (callbacks_.onCheckRequested) callbacks_.onCheckRequested();

        JsonDocument doc;
        doc["window_days"] = CalendarService::DEFAULT_UPCOMING_DAYS;

        if (!auth_.isAuthorised()) {
            doc["ok"] = true;
            doc["checked"] = false;
            doc["error"] = "Not signed in to Google Calendar";
            doc["upcoming"].to<JsonArray>();
            std::string out;
            serializeJson(doc, out);
            return {200, out, "application/json"};
        }

        UpcomingResult upcoming = calendar_.checkUpcoming(CalendarService::DEFAULT_UPCOMING_DAYS);
        if (!upcoming.success) {
            doc["ok"] = false;
            doc["checked"] = false;
            doc["error"] = "Could not fetch upcoming events from Google Calendar";
            doc["upcoming"].to<JsonArray>();
            std::string out;
            serializeJson(doc, out);
            return {502, out, "application/json"};
        }

        doc["ok"] = true;
        doc["checked"] = true;
        doc["today"] = upcoming.today;
        JsonArray arr = doc["upcoming"].to<JsonArray>();
        for (const auto& item : upcoming.bins) {
            JsonObject obj = arr.add<JsonObject>();
            obj["name"] = item.binType.name;
            obj["pattern"] = item.binType.pattern;
            obj["r"] = item.binType.colour.r;
            obj["g"] = item.binType.colour.g;
            obj["b"] = item.binType.colour.b;
            obj["found"] = item.found;
            if (item.found) {
                obj["date"] = item.date;
                obj["summary"] = item.summary;
            }
        }
        std::string out;
        serializeJson(doc, out);
        return {200, out, "application/json"};
    });

    httpServer_.on("/api/done", "POST", [this](const HttpRequest&) -> HttpResponse {
        if (callbacks_.onMarkDone) callbacks_.onMarkDone();
        return {200, R"({"ok":true})", "application/json"};
    });

    httpServer_.on("/api/undo", "POST", [this](const HttpRequest&) -> HttpResponse {
        if (callbacks_.onUndoDone) callbacks_.onUndoDone();
        return {200, R"({"ok":true})", "application/json"};
    });

    httpServer_.onUpload(
        "/api/ota", "POST",
        [this](const HttpRequest& req) -> HttpResponse {
            return handleOtaComplete(req);
        },
        [this](const UploadChunk& chunk) {
            handleOtaChunk(chunk);
        }
    );

    httpServer_.on("/oauth_callback", "GET", [this](const HttpRequest& req) -> HttpResponse {
        auto it = req.params.find("code");
        if (it == req.params.end() || it->second.empty()) {
            return {400, R"({"error":"missing code parameter"})", "application/json"};
        }
        bool success = auth_.handleCallback(it->second);
        if (success) {
            if (callbacks_.onOAuthCompleted) callbacks_.onOAuthCompleted();
            return {200,
                    "<!DOCTYPE html><html><body style=\"font-family:sans-serif;padding:24px\">"
                    "<h1>Authorisation successful</h1>"
                    "<p>Google Calendar is now connected.</p>"
                    "<p><a href=\"/\">Return to Bindicator</a></p></body></html>",
                    "text/html; charset=utf-8"};
        }
        return {500, R"({"error":"token exchange failed"})", "application/json"};
    });

    httpServer_.on("/oauth", "GET", [this](const HttpRequest& req) -> HttpResponse {
        std::string host = resolveDeviceHost(req);
        std::string authUrl = auth_.startAuthFlow(host);
        std::string html =
            "<!DOCTYPE html><html><head><meta charset=\"utf-8\">"
            "<meta name=\"viewport\" content=\"width=device-width,initial-scale=1\">"
            "<title>Bindicator Setup</title></head>"
            "<body style=\"font-family:sans-serif;padding:24px\">"
            "<h1>Authorise Google Calendar</h1>"
            "<p><a href=\"" + escapeHtmlAttr(authUrl) + "\">Sign in with Google</a></p>"
            "<p><a href=\"/\">Back</a></p>"
            "</body></html>";
        return {200, html, "text/html; charset=utf-8"};
    });

    httpServer_.on("/", "GET", [](const HttpRequest&) -> HttpResponse {
        return {200, kIndexHtml, "text/html; charset=utf-8"};
    });
}

void WebServer::handleOtaChunk(const UploadChunk& chunk) {
    switch (chunk.phase) {
        case UploadPhase::START:
            otaStarted_ = true;
            otaActive_ = false;
            otaFailed_ = false;
            otaFinishedNotified_ = false;
            otaErrorStatus_ = 500;
            otaError_.clear();
            otaBytesWritten_ = 0;
            otaExpectedSize_ = chunk.contentLength;

            if (callbacks_.onOtaStart && !callbacks_.onOtaStart()) {
                otaFailed_ = true;
                otaErrorStatus_ = 503;
                otaError_ = "Device is busy checking calendar; please retry in a moment";
                return;
            }

            if (!firmwareUpdater_.begin(chunk.contentLength)) {
                otaFailed_ = true;
                otaErrorStatus_ = 400;
                otaError_ = firmwareUpdater_.lastError();
                if (otaError_.empty()) otaError_ = "Could not start firmware update";
                if (callbacks_.onOtaFinish) {
                    callbacks_.onOtaFinish(false);
                    otaFinishedNotified_ = true;
                }
                return;
            }

            otaActive_ = true;
            if (callbacks_.onOtaProgress) {
                callbacks_.onOtaProgress(0, otaExpectedSize_);
            }
            break;

        case UploadPhase::WRITE:
            if (!otaActive_ || otaFailed_) {
                return;
            }
            if (!firmwareUpdater_.write(chunk.data, chunk.length)) {
                otaFailed_ = true;
                otaActive_ = false;
                otaErrorStatus_ = 500;
                otaError_ = firmwareUpdater_.lastError();
                if (otaError_.empty()) otaError_ = "Failed writing firmware chunk";
                firmwareUpdater_.abort();
                if (callbacks_.onOtaFinish) {
                    callbacks_.onOtaFinish(false);
                    otaFinishedNotified_ = true;
                }
                return;
            }
            otaBytesWritten_ += chunk.length;
            if (callbacks_.onOtaProgress) {
                callbacks_.onOtaProgress(otaBytesWritten_, otaExpectedSize_);
            }
            break;

        case UploadPhase::END:
            if (!otaActive_ || otaFailed_) {
                return;
            }
            otaActive_ = false;
            if (otaBytesWritten_ == 0) {
                otaFailed_ = true;
                otaErrorStatus_ = 400;
                otaError_ = "Empty firmware file";
                firmwareUpdater_.abort();
                return;
            }
            if (!firmwareUpdater_.end()) {
                otaFailed_ = true;
                otaErrorStatus_ = 400;
                otaError_ = firmwareUpdater_.lastError();
                if (otaError_.empty()) otaError_ = "Firmware validation failed";
            }
            break;

        case UploadPhase::ABORTED:
            if (otaActive_) {
                firmwareUpdater_.abort();
                otaActive_ = false;
            }
            if (!otaFailed_) {
                otaFailed_ = true;
                otaErrorStatus_ = 400;
                otaError_ = "Firmware upload aborted";
            }
            if (!otaFinishedNotified_ && callbacks_.onOtaFinish) {
                callbacks_.onOtaFinish(false);
                otaFinishedNotified_ = true;
            }
            break;
    }
}

HttpResponse WebServer::handleOtaComplete(const HttpRequest&) {
    JsonDocument doc;
    if (!otaStarted_) {
        doc["ok"] = false;
        doc["error"] = "No firmware file uploaded";
        std::string out;
        serializeJson(doc, out);
        return {400, out, "application/json"};
    }

    if (otaActive_) {
        // Upload finished without an explicit END chunk
        firmwareUpdater_.abort();
        otaActive_ = false;
        otaFailed_ = true;
        otaErrorStatus_ = 400;
        if (otaError_.empty()) otaError_ = "Incomplete firmware upload";
    }

    bool failed = otaFailed_;
    int status = otaErrorStatus_;
    std::string error = otaError_;
    size_t bytes = otaBytesWritten_;
    bool alreadyNotified = otaFinishedNotified_;

    // Reset per-upload state so subsequent requests start clean
    otaStarted_ = false;
    otaActive_ = false;
    otaFailed_ = false;
    otaFinishedNotified_ = false;
    otaError_.clear();
    otaBytesWritten_ = 0;
    otaExpectedSize_ = 0;

    if (failed) {
        if (!alreadyNotified && callbacks_.onOtaFinish) {
            callbacks_.onOtaFinish(false);
        }
        doc["ok"] = false;
        doc["error"] = error.empty() ? "Firmware update failed" : error;
        std::string out;
        serializeJson(doc, out);
        return {status, out, "application/json"};
    }

    if (callbacks_.onOtaFinish) {
        callbacks_.onOtaFinish(true);
    }

    doc["ok"] = true;
    doc["bytes"] = bytes;
    doc["message"] = "Firmware updated, rebooting...";
    std::string out;
    serializeJson(doc, out);
    return {200, out, "application/json"};
}

}  // namespace bindicator
