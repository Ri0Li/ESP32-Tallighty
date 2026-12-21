/* Local stand-in for the Tallighty portal APIs. This page does not talk to a light. */
const STORE_KEY = "tallighty-web-config";
const PRESET_SCALES = [20, 40, 60, 80];
const MIX_KEYS = [
  ["camTextBrightness", "cam_text_brightness", 40],
  ["camBgBrightness", "cam_bg_brightness", 15],
  ["talTextBrightness", "tal_text_brightness", 75],
  ["talBgBrightness", "tal_bg_brightness", 32]
];
const scaledMix = scale => Object.fromEntries(MIX_KEYS.map(([key, _form, fallback]) => [key, Math.round(fallback * scale / 100)]));
const defaultPresets = () => PRESET_SCALES.map(scaledMix);
const factoryState = () => ({
  hasPassword: false,
  password: "",
  camera: 1,
  ssid: "",
  wifiPass: "",
  server: "",
  camTextBrightness: 24,
  camBgBrightness: 9,
  talTextBrightness: 45,
  talBgBrightness: 19,
  brightnessPreset: 2,
  presets: defaultPresets(),
  rotation: 0,
  screenSwap: false,
  hideCameraNumber: false,
  apSsid: "Tally-042",
  factorySsid: "Tally-042"
});
let STATE = factoryState();
let sessionAuthed = false;
try {
  const saved = JSON.parse(localStorage.getItem(STORE_KEY) || "null");
  if (saved && typeof saved === "object") STATE = Object.assign(factoryState(), saved);
} catch (e) {}
const persistState = () => {
  try { localStorage.setItem(STORE_KEY, JSON.stringify(STATE)); } catch (e) {}
};
const liveMix = () => Object.fromEntries(MIX_KEYS.map(([key]) => [key, Number(STATE[key])]));
const applyLiveMix = mix => { MIX_KEYS.forEach(([key]) => { STATE[key] = Number(mix[key]); }); };
const recallLocalPreset = index => {
  index = Math.min(3, Math.max(0, index));
  STATE.brightnessPreset = index;
  applyLiveMix(STATE.presets[index] || defaultPresets()[index]);
};
const storeLiveIntoPreset = index => {
  index = Math.min(3, Math.max(0, index));
  STATE.brightnessPreset = index;
  STATE.presets[index] = liveMix();
};
const authed = () => !STATE.hasPassword || sessionAuthed;
const jsonReply = (payload, status = 200) => ({
  ok: status >= 200 && status < 300,
  status,
  json: async () => payload,
  text: async () => typeof payload === "string" ? payload : JSON.stringify(payload)
});
const textReply = (text, status = 200) => jsonReply(text, status);
const parseForm = body => {
  const params = body instanceof URLSearchParams ? body : new URLSearchParams(String(body || ""));
  const fields = {};
  params.forEach((value, key) => { fields[key] = value; });
  return fields;
};
const validPortalValue = (value, maxLength) => {
  const text = String(value || "");
  if (!text.length || text.length > maxLength) return false;
  for (let i = 0; i < text.length; ++i) {
    const code = text.charCodeAt(i);
    if (code < 0x20 || code === 0x7f) return false;
  }
  return true;
};
const clampPresetChannel = (value, fallback) => {
  const number = Number(value);
  if (!Number.isFinite(number)) return fallback;
  return Math.min(100, Math.max(0, Math.round(number)));
};
const setupPresetPayload = presets => PRESET_SCALES.map((level, index) => {
  const mix = (presets && presets[index]) || {};
  const preset = { level };
  MIX_KEYS.forEach(([key]) => {
    if (mix[key] == null || mix[key] === "") return;
    preset[key] = clampPresetChannel(mix[key], 0);
  });
  return preset;
});
const readSetupPresets = doc => {
  const raw = Array.isArray(doc && doc.presets)
    ? doc.presets
    : (doc && doc.display && Array.isArray(doc.display.presets) ? doc.display.presets : null);
  if (!raw || !raw.length) return null;
  const next = defaultPresets();
  let found = false;
  raw.slice(0, 4).forEach((preset, index) => {
    if (!preset || typeof preset !== "object") return;
    const level = Number(preset.level);
    const byLevel = PRESET_SCALES.indexOf(level);
    const slot = byLevel >= 0 ? byLevel : index;
    if (slot < 0 || slot > 3) return;
    const nextPreset = Object.assign({}, next[slot]);
    MIX_KEYS.forEach(([key]) => {
      if (preset[key] == null || preset[key] === "") return;
      nextPreset[key] = clampPresetChannel(preset[key], nextPreset[key]);
    });
    next[slot] = nextPreset;
    found = true;
  });
  return found ? next : null;
};
const applyImportedPresets = presets => {
  if (!presets) return;
  STATE.presets = presets.map((preset, index) => Object.assign({}, defaultPresets()[index], preset));
};
const localSetupBackupDoc = () => ({
  format: "tallighty-setup",
  version: 1,
  wifi: { ssid: STATE.ssid, pass: STATE.wifiPass },
  server: { ip: STATE.server },
  presets: setupPresetPayload(STATE.presets)
});
function downloadSetupBackup() {
  const blob = new Blob([JSON.stringify(localSetupBackupDoc(), null, 2)], { type: "application/json" });
  const link = document.createElement("a");
  link.href = URL.createObjectURL(blob);
  link.download = "tallighty-setup.json";
  link.click();
  URL.revokeObjectURL(link.href);
}
async function localFetch(url, options = {}) {
  const parsed = new URL(url, "http://local.tallighty");
  const path = parsed.pathname;
  const method = String(options.method || "GET").toUpperCase();
  if (method === "GET" && path === "/session") {
    return jsonReply({ hasPassword: STATE.hasPassword, authed: authed() });
  }
  if (method === "GET" && path === "/display-state") {
    if (STATE.hasPassword && !sessionAuthed) return jsonReply({ locked: true, hasPassword: true });
    return jsonReply({
      locked: false,
      hasPassword: STATE.hasPassword,
      camera: STATE.camera,
      cameraMin: 1,
      cameraMax: 9,
      ssid: STATE.ssid,
      wifiPassSet: !!STATE.wifiPass,
      wifiPass: STATE.wifiPass,
      server: STATE.server,
      camTextBrightness: STATE.camTextBrightness,
      camBgBrightness: STATE.camBgBrightness,
      talTextBrightness: STATE.talTextBrightness,
      talBgBrightness: STATE.talBgBrightness,
      brightnessPreset: STATE.brightnessPreset,
      presetScales: PRESET_SCALES,
      presets: STATE.presets,
      rotation: STATE.rotation,
      screenSwap: STATE.screenSwap,
      hideCameraNumber: STATE.hideCameraNumber,
      version: "web-config",
      apSsid: STATE.apSsid,
      factorySsid: STATE.factorySsid,
      apSuffix: "042",
      stationConnected: false,
      stationIp: ""
    });
  }
  if (method === "GET" && path === "/scan") {
    if (!authed()) return textReply("Password required.", 401);
    return jsonReply({ networks: [] });
  }
  if (method === "GET" && path === "/devices") {
    if (!authed()) return textReply("Password required.", 401);
    return jsonReply([]);
  }
  const fields = parseForm(options.body);
  if (method === "POST" && path === "/portal-login") {
    if (fields.pass !== STATE.password) return textReply("Wrong password.", 401);
    sessionAuthed = true;
    return textReply("OK");
  }
  if (method === "POST" && path === "/portal-password") {
    if (!authed()) return textReply("Password required.", 401);
    if (fields.pass !== fields.pass2) return textReply("Use 4 to 32 characters, typed the same way twice", 400);
    const pass = String(fields.pass || "");
    if (pass.length < 4 || pass.length > 32) return textReply("Use 4 to 32 characters, typed the same way twice", 400);
    STATE.password = pass;
    STATE.hasPassword = true;
    sessionAuthed = true;
    persistState();
    return textReply("Password saved.");
  }
  if (method === "POST" && path === "/reset-rotation") {
    if (!authed()) return textReply("Password required.", 401);
    STATE.rotation = 0;
    STATE.screenSwap = false;
    persistState();
    return textReply("Rotation reset.");
  }
  if (method === "POST" && path === "/save-wifi") {
    if (!authed()) return textReply("Password required.", 401);
    const ssid = String(fields.ssid || "");
    let pass = String(fields.pass || "");
    if (!validPortalValue(ssid, 32) || pass.length > 63 || pass.includes("\n") || pass.includes("\r")) {
      return textReply("Invalid Wi-Fi name.", 400);
    }
    if (!pass && ssid === STATE.ssid && STATE.wifiPass) pass = STATE.wifiPass;
    STATE.ssid = ssid;
    STATE.wifiPass = pass;
    persistState();
    return textReply("Wi-Fi settings saved.");
  }
  if (method === "POST" && path === "/save-server") {
    if (!authed()) return textReply("Password required.", 401);
    const server = String(fields.server || "");
    if (!validPortalValue(server, 253)) return textReply("Invalid Tally Arbiter computer address.", 400);
    STATE.server = server;
    persistState();
    return textReply("Tally Arbiter computer address saved.");
  }
  if (method === "POST" && path === "/save-hotspot") {
    if (!authed()) return textReply("Password required.", 401);
    const name = String(fields.ap_ssid || "");
    if (!validPortalValue(name, 32)) return textReply("Hotspot name must be 1–32 characters.", 400);
    STATE.apSsid = name;
    persistState();
    return textReply("Hotspot name saved.");
  }
  if (method === "POST" && (path === "/preview-display" || path === "/save-display" || path === "/save-preset")) {
    if (!authed()) return textReply("Password required.", 401);
    STATE.camera = Math.min(9, Math.max(1, Number(fields.camera) || STATE.camera));
    const preset = Math.min(3, Math.max(0, Number(fields.brightness_preset) || 0));
    STATE.hideCameraNumber = fields.hide_camera_number === "1";
    STATE.rotation = Math.min(3, Math.max(0, Number(fields.rotation) || 0));
    STATE.screenSwap = fields.screen_swap === "1";
    if (path === "/preview-display" && fields.recall_preset === "1") {
      recallLocalPreset(preset);
    } else {
      STATE.brightnessPreset = preset;
      MIX_KEYS.forEach(([key, formKey]) => {
        if (formKey in fields) STATE[key] = Math.min(100, Math.max(0, Number(fields[formKey]) || 0));
      });
      if (path === "/save-display" || path === "/save-preset") storeLiveIntoPreset(preset);
    }
    persistState();
    return textReply(path === "/save-preset" ? "Brightness preset saved." : "Display settings saved.");
  }
  if (method === "POST" && path === "/config/import") {
    if (!authed()) return textReply("Password required.", 401);
    let doc;
    try { doc = JSON.parse(String(options.body || "")); } catch (e) { return textReply("Invalid JSON.", 400); }
    const fmt = doc && doc.format;
    const setupRestore = (!STATE.hasPassword) || parsed.searchParams.get("setup") === "1";
    if (setupRestore) {
      if (fmt !== "tallighty-setup" && fmt !== "tallighty-config") return textReply("Invalid config format.", 400);
    } else if (fmt !== "tallighty-config") {
      return textReply("Invalid config format.", 400);
    }
    const wifi = doc.wifi && typeof doc.wifi === "object" ? doc.wifi : {};
    const serverCfg = doc.server && typeof doc.server === "object" ? doc.server : {};
    if ("ssid" in wifi) STATE.ssid = String(wifi.ssid || "");
    if ("pass" in wifi) STATE.wifiPass = String(wifi.pass || "");
    if ("ip" in serverCfg) STATE.server = String(serverCfg.ip || "");
    if (setupRestore) applyImportedPresets(readSetupPresets(doc));
    persistState();
    return textReply("Config imported.");
  }
  if (method === "POST" && path === "/finish-setup") {
    if (!authed()) return textReply("Password required.", 401);
    if (!STATE.hasPassword) return textReply("Set a settings password first.", 400);
    if (!STATE.ssid || !STATE.server) return textReply("Wi-Fi name and Tally Arbiter computer address are required.", 400);
    persistState();
    return textReply("Setup finished.");
  }
  if (method === "POST" && path === "/finish-configuration") {
    if (!authed()) return textReply("Password required.", 401);
    return jsonReply({ stationConnected: false, apSsid: STATE.apSsid });
  }
  if (method === "POST" && path === "/reset-all-settings") {
    if (!authed()) return textReply("Password required.", 401);
    STATE = factoryState();
    sessionAuthed = false;
    persistState();
    return textReply("Settings cleared. Restarting...");
  }
  return textReply("Not found.", 404);
}

const $ = id => document.getElementById(id);
const T = {
  en: {
    title: 'ESP32 Tallighty', language: 'Language', themeToggle: 'Theme',
    loginTitle: 'Login password',
    loginHint: 'This login password opens the settings page. It is not the Wi-Fi password. The hotspot itself has no password.',
    password: 'Login password', enter: 'Enter',
    setupTitle: 'Setup', setupAgain: 'Set up again',
    wifiSetupTitle: 'Wi-Fi setup', serverSetupTitle: 'Tally Arbiter server setup',
    hotspotSetupTitle: 'Hotspot setup', loginPasswordTitle: 'Login password',
    newSetup: 'New setup', restoreBackup: 'Restore backup',
    backupFile: 'Backup (.json)', backupPickFile: 'Choose a .json backup', badBackup: 'That backup file is not valid',
    back: 'Back', next: 'Next', confirm: 'Confirm',
    wifiNeeded: 'Enter the Wi-Fi name', serverNeeded: 'Enter the Tally Arbiter computer address',
    setupMissing: 'Enter the Wi-Fi name and the Tally Arbiter computer address',
    badWifiName: 'That Wi-Fi name is not valid', badServerAddress: 'That Tally Arbiter computer address is not valid',
    hotspotNeeded: 'Enter the hotspot name',
    passBlank: 'Blank',
    newPassword: 'Settings password', newPasswordAgain: 'Type it again',
    wifiName: 'Wi-Fi name', wifiPassword: 'Wi-Fi password', nearby: 'Nearby', chooseNetwork: 'Select…',
    reloadWifi: 'Reload',
    wifiLooking: 'Looking for networks…', wifiNone: 'No networks found. Type the Wi-Fi name.',
    serverLabel: 'Tally Arbiter computer address',
    hotspotName: 'Hotspot name',
    wifi: 'Wi-Fi', ipLabel: 'IP', wifiNotConnected: 'Not connected', ipNotConnected: 'Not connected',
    passwordTitle: 'Settings password',
    cameraNumber: 'Camera', taDevices: 'Devices', taDevicesEmpty: 'Not connected',
    hideCameraNumber: 'Hide number', cameraDown: 'Decrease camera number', cameraUp: 'Increase camera number',
    textBrightness: 'Aa', backgroundBrightness: 'Bg', brightnessTitle: 'Brightness',
    preset1: '20%', preset2: '40%', preset3: '60%', preset4: '80%',
    presetSaveAsk: 'Save?',
    cameraFace: 'Operator', talentFace: 'Talent',
    rotateLeft: 'Left', rotateRight: 'Right', resetRotation: 'Reset', swapScreens: 'Flip',
    saveDisplay: 'Save', buttonsHelp: 'Manual',
    helpSingleUpDown: 'UP/DOWN tap — cam ±1',
    helpHoldNav: 'Hold UP/DOWN — hotspot',
    helpShortSet: 'SET tap — brightness',
    helpHoldSet: 'Hold SET — hide number',
    helpFactoryReset: 'UP+DOWN — factory reset',
    helpBrightness: 'Settings page — sliders apply live',
    finish: 'Done', finishing: '…', finishOk: 'OK',
    saving: '…', saved: 'OK', failed: 'Err', resetAll: 'Reset', resetConfirm: 'Confirm?',
    resetting: '…', resetRestart: 'Restarting…', notSet: '—',
    footer: 'Designed and built with ❤️ by Rio.',
    wrongPassword: 'That password is not right',
    badPassword: 'Use 4 to 32 characters, typed the same way twice',
    mismatch: 'The two passwords do not match'
  },
  zh: {
    title: 'ESP32 Tallighty', language: '語言', themeToggle: '主題',
    loginTitle: '登入密碼',
    loginHint: '這個登入密碼用來打開設定頁，不是 Wi-Fi 密碼。熱點本身沒有密碼。',
    password: '登入密碼', enter: '進入',
    setupTitle: '設定', setupAgain: '重新設定',
    wifiSetupTitle: 'Wi-Fi 設定', serverSetupTitle: 'Tally Arbiter 設定',
    hotspotSetupTitle: '熱點設定', loginPasswordTitle: '登入密碼',
    newSetup: '全新設定', restoreBackup: '還原備份',
    backupFile: '備份檔 (.json)', backupPickFile: '請選擇 .json 備份', badBackup: '這個備份檔無效',
    back: '返回', next: '下一步', confirm: '確認',
    wifiNeeded: '請輸入 Wi-Fi 名稱', serverNeeded: '請輸入 Tally Arbiter 電腦位址',
    setupMissing: '請輸入 Wi-Fi 名稱同 Tally Arbiter 電腦位址',
    badWifiName: 'Wi-Fi 名稱無效', badServerAddress: 'Tally Arbiter 電腦位址無效',
    hotspotNeeded: '請輸入熱點名稱',
    passBlank: '空白',
    newPassword: '設定頁密碼', newPasswordAgain: '再輸入一次',
    wifiName: 'Wi-Fi 名稱', wifiPassword: 'Wi-Fi 密碼', nearby: '附近', chooseNetwork: '選擇…',
    reloadWifi: '重新整理',
    wifiLooking: '正在尋找網絡…', wifiNone: '找不到網絡，請輸入 Wi-Fi 名稱。',
    serverLabel: 'Tally Arbiter 電腦位址',
    hotspotName: '熱點名稱',
    wifi: 'Wi-Fi', ipLabel: 'IP', wifiNotConnected: '未連線', ipNotConnected: '未連線',
    passwordTitle: '設定頁密碼',
    cameraNumber: '機號', taDevices: '裝置', taDevicesEmpty: '未連線',
    hideCameraNumber: '隱藏號碼', cameraDown: '減少機號', cameraUp: '增加機號',
    textBrightness: 'Aa', backgroundBrightness: '底', brightnessTitle: '亮度',
    preset1: '20%', preset2: '40%', preset3: '60%', preset4: '80%',
    presetSaveAsk: '儲存？',
    cameraFace: '操作員', talentFace: '人才面',
    rotateLeft: '左', rotateRight: '右', resetRotation: '重設', swapScreens: '調轉',
    saveDisplay: '儲存', buttonsHelp: '說明書',
    helpSingleUpDown: '短按 UP/DOWN — 機號 ±1',
    helpHoldNav: '長按 UP/DOWN — 熱點',
    helpShortSet: '短按 SET — 亮度',
    helpHoldSet: '長按 SET — 隱藏號碼',
    helpFactoryReset: 'UP+DOWN — 原廠重設',
    helpBrightness: '設定頁 — 滑桿即時套用',
    finish: '完成', finishing: '…', finishOk: 'OK',
    saving: '…', saved: 'OK', failed: '失敗', resetAll: '重設', resetConfirm: '確認？',
    resetting: '…', resetRestart: '重啟中…', notSet: '—',
    footer: '由 Rio 設計製作',
    wrongPassword: '密碼不對',
    badPassword: '密碼請用 4 到 32 個字，兩次要一樣',
    mismatch: '兩次密碼不一樣'
  }
};
let lang = 'en';
try { localStorage.removeItem('tl-lang'); } catch (e) {}
const tr = k => (T[lang] && T[lang][k]) || T.en[k] || k;
const dirty = new Set();
const markDirty = key => { if (key) dirty.add(key); };
const clearDirty = (...keys) => keys.forEach(k => dirty.delete(k));
const isEditing = el => !!(el && (document.activeElement === el || dirty.has(el.id) || dirty.has(el.name)));
let previewBusy = false, previewPending = false, previewTimer = 0;
let brightnessPreset = 2;
let presetScales = [20, 40, 60, 80];
let brightnessDragging = false;
let presetSaveArmed = -1;
let presetPrimed = -1;
let presetBusy = false;
const presetLabel = index => (presetScales[index] != null ? presetScales[index] : [20, 40, 60, 80][index]) + '%';
const liveBrightness = mix => Math.round(Math.max(0, Math.min(100, Number(mix) || 0)));
const brightnessEditing = () => brightnessDragging || presetBusy;

const textTarget = el => el.querySelector('.btn-label') || (el.matches && el.matches('[data-i]') ? el : el.querySelector('[data-i]')) || el;
const resetButton = b => {
  clearTimeout(b.resetTimer);
  b.classList.remove('show-label');
  const t = textTarget(b);
  const key = t.dataset.i || b.dataset.i;
  if (key) t.textContent = tr(key);
};
const feedback = (b, text, delay = 1800) => {
  clearTimeout(b.resetTimer);
  b.classList.add('show-label');
  textTarget(b).textContent = text;
  if (delay) b.resetTimer = setTimeout(() => resetButton(b), delay);
};
function applyLang() {
  document.documentElement.lang = lang === 'zh' ? 'zh-Hant' : 'en';
  document.querySelectorAll('[data-i]').forEach(el => { el.textContent = tr(el.dataset.i); });
  document.querySelectorAll('[data-aria]').forEach(el => {
    const text = tr(el.dataset.aria);
    el.setAttribute('aria-label', text);
    el.setAttribute('title', text);
  });
  try { localStorage.setItem('tl-lang', lang); } catch (e) {}
  $('language').value = lang;
  applySetupHeading();
  renderSetupConfirm();
  renderLinkStatus();
  if ($('setupStepWifi') && !$('setupStepWifi').classList.contains('hidden')) {
    const hint = $('setupWifiHint');
    if (hint && !nearbyNetworks.length && hint.dataset.i) hint.textContent = tr(hint.dataset.i);
    renderNearbyNetworks();
  }
  updatePresetButtons();
}
function setStatus(id, text, bad) {
  const el = $(id);
  if (!el) return;
  el.textContent = text || '';
  el.classList.toggle('bad', !!bad);
}
function show(id) { $(id).classList.remove('hidden'); }
function hide(id) { $(id).classList.add('hidden'); }
const updateScreenSwapButton = () => {
  const on = $('screenSwap').value === '1';
  const b = $('toggleScreenSwap');
  b.classList.toggle('success', on);
  b.classList.toggle('on', on);
};
const updateBrightnessOutputs = () => {
  [
    ['camTextBrightness', 'camTextBrightnessValue', 'camTextBrightPill'],
    ['camBgBrightness', 'camBgBrightnessValue', 'camBgBrightPill'],
    ['talTextBrightness', 'talTextBrightnessValue', 'talTextBrightPill'],
    ['talBgBrightness', 'talBgBrightnessValue', 'talBgBrightPill']
  ].forEach(([id, outId, pillId]) => {
    const live = liveBrightness($(id).value);
    $(outId).textContent = live + '%';
    $(pillId).style.setProperty('--v', live);
  });
};
function syncHide() {
  $('hideCameraNumber').value = $('hideCameraNumberCheck').checked ? '1' : '0';
}
function updatePresetButtons() {
  document.querySelectorAll('#brightnessPresets [data-preset]').forEach(button => {
    const index = Number(button.dataset.preset);
    const selected = index === brightnessPreset;
    const asking = selected && presetSaveArmed === index;
    const label = asking ? tr('presetSaveAsk') : presetLabel(index);
    button.classList.toggle('on', selected);
    button.classList.toggle('success', asking);
    button.querySelector('.lbl').textContent = label;
    button.setAttribute('aria-label', label);
    button.setAttribute('title', label);
  });
  if ($('brightnessPreset')) $('brightnessPreset').value = String(brightnessPreset);
}
async function refreshDisplayState(force) {
  const state = await (await localFetch('/display-state', { cache: 'no-store' })).json();
  if (!state.locked) applyDisplayState(state, force);
  return state;
}
async function recallPreset(index) {
  presetBusy = true;
  presetSaveArmed = -1;
  brightnessPreset = index;
  updatePresetButtons();
  updateBrightnessOutputs();
  try {
    const body = new URLSearchParams(new FormData($('displayForm')));
    body.set('brightness_preset', String(index));
    body.set('recall_preset', '1');
    const r = await localFetch('/preview-display', {
      method: 'POST',
      headers: { 'Content-Type': 'application/x-www-form-urlencoded' },
      body
    });
    if (!r.ok) throw 0;
    await refreshDisplayState(true);
    presetPrimed = index;
  } catch (e) {
    presetPrimed = -1;
  } finally {
    presetBusy = false;
    updatePresetButtons();
  }
}
async function saveArmedPreset(index) {
  presetBusy = true;
  try {
    const body = new URLSearchParams(new FormData($('displayForm')));
    body.set('brightness_preset', String(index));
    const r = await localFetch('/save-preset', {
      method: 'POST',
      headers: { 'Content-Type': 'application/x-www-form-urlencoded' },
      body
    });
    if (!r.ok) throw 0;
    presetSaveArmed = -1;
    presetPrimed = index;
    await refreshDisplayState(true);
  } catch (e) {
    presetSaveArmed = index;
  } finally {
    presetBusy = false;
    updatePresetButtons();
  }
}
function applyDisplayState(d, force) {
  if (d.camera != null && (force || !isEditing($('camera')))) $('camera').value = d.camera;
  if (force || document.activeElement !== $('hideCameraNumberCheck')) {
    $('hideCameraNumberCheck').checked = !!d.hideCameraNumber;
    syncHide();
  }
  if (Array.isArray(d.presetScales) && d.presetScales.length) {
    presetScales = d.presetScales.map(value => Number(value));
  }
  if (d.brightnessPreset != null && (force || !brightnessEditing())) {
    const nextPreset = Math.max(0, Math.min(presetScales.length - 1, Number(d.brightnessPreset) || 0));
    if (nextPreset !== brightnessPreset) {
      presetSaveArmed = -1;
      presetPrimed = -1;
    }
    brightnessPreset = nextPreset;
  }
  const setBright = (id, value) => {
    if (value == null) return;
    if (!force && brightnessEditing()) return;
    $(id).value = value;
  };
  setBright('camTextBrightness', d.camTextBrightness);
  setBright('camBgBrightness', d.camBgBrightness);
  setBright('talTextBrightness', d.talTextBrightness);
  setBright('talBgBrightness', d.talBgBrightness);
  if (d.rotation != null) $('rotation').value = d.rotation;
  if (d.screenSwap != null) {
    $('screenSwap').value = d.screenSwap ? '1' : '0';
    updateScreenSwapButton();
  }
  if ($('setupApName') && d.factorySsid && !$('setupApName').value) $('setupApName').value = d.factorySsid;
  if ($('setupSsid') && d.ssid) $('setupSsid').value = $('setupSsid').value || d.ssid;
  if ($('setupServer') && d.server) $('setupServer').value = $('setupServer').value || d.server;
  updateBrightnessOutputs();
  updatePresetButtons();
  renderLinkStatus(d);
}
let lastLinkState = {};
function renderLinkStatus(d) {
  if (d) lastLinkState = d;
  const state = lastLinkState || {};
  const wifiName = String(state.ssid || '').trim();
  const ip = String(state.stationIp || '').trim();
  const connected = !!state.stationConnected && !!ip;
  if ($('linkWifi')) $('linkWifi').textContent = wifiName || tr('wifiNotConnected');
  if ($('linkIp')) $('linkIp').textContent = connected ? ip : tr('ipNotConnected');
}
async function preview() {
  if (previewBusy) { previewPending = true; return; }
  previewBusy = true;
  syncHide();
  try {
    await localFetch('/preview-display', {
      method: 'POST',
      headers: { 'Content-Type': 'application/x-www-form-urlencoded' },
      body: new URLSearchParams(new FormData($('displayForm')))
    });
  } catch (e) {}
  previewBusy = false;
  if (previewPending) { previewPending = false; preview(); }
}
async function refreshTaDevices() {
  const sel = $('taDevices');
  if (!sel) return;
  try {
    const r = await localFetch('/devices', { cache: 'no-store' });
    if (!r.ok) return;
    let list = await r.json();
    if (!Array.isArray(list)) list = [];
    const prev = sel.value;
    sel.length = 0;
    const empty = document.createElement('option');
    empty.value = '';
    empty.textContent = tr('taDevicesEmpty');
    empty.dataset.i = 'taDevicesEmpty';
    sel.appendChild(empty);
    list.forEach(d => {
      const number = Number(d && d.number);
      if (number < 1 || number > 9) return;
      const o = document.createElement('option');
      o.value = String(number);
      o.textContent = d.name || ('#' + number);
      sel.appendChild(o);
    });
    const cam = String(+$('camera').value || 1);
    if ([...sel.options].some(o => o.value === cam)) sel.value = cam;
    else if (prev && [...sel.options].some(o => o.value === prev)) sel.value = prev;
  } catch (e) {}
}
let nearbyNetworks = [];
let nearbyScanId = 0;
function renderNearbyNetworks() {
  const select = $('setupNetworks');
  const hint = $('setupWifiHint');
  if (!select || !hint) return;
  const current = ($('setupSsid').value || '').trim();
  select.innerHTML = '';
  const placeholder = document.createElement('option');
  placeholder.value = '';
  placeholder.dataset.i = 'chooseNetwork';
  placeholder.textContent = tr('chooseNetwork');
  select.appendChild(placeholder);
  nearbyNetworks.forEach(name => {
    const option = document.createElement('option');
    option.value = name;
    option.textContent = name;
    select.appendChild(option);
  });
  select.value = nearbyNetworks.includes(current) ? current : '';
  hint.hidden = nearbyNetworks.length > 0;
}
async function refreshNearbyNetworks() {
  const hint = $('setupWifiHint');
  const reload = $('setupWifiReload');
  const scanId = ++nearbyScanId;
  nearbyNetworks = [];
  if (reload) reload.disabled = true;
  if (hint) {
    hint.hidden = false;
    hint.dataset.i = 'wifiLooking';
    hint.textContent = tr('wifiLooking');
  }
  renderNearbyNetworks();
  try {
    const response = await localFetch('/scan');
    if (!response.ok) throw new Error(tr('failed'));
    const data = await response.json();
    if (scanId !== nearbyScanId) return;
    const seen = new Set();
    nearbyNetworks = (data.networks || []).map(name => String(name || '').trim()).filter(name => {
      if (!name || seen.has(name)) return false;
      seen.add(name);
      return true;
    });
    if (hint) {
      hint.dataset.i = nearbyNetworks.length ? 'wifiLooking' : 'wifiNone';
      hint.textContent = nearbyNetworks.length ? '' : tr('wifiNone');
    }
    renderNearbyNetworks();
  } catch (e) {
    if (scanId !== nearbyScanId) return;
    nearbyNetworks = [];
    if (hint) {
      hint.hidden = false;
      hint.dataset.i = 'wifiNone';
      hint.textContent = tr('wifiNone');
    }
    renderNearbyNetworks();
  } finally {
    if (scanId === nearbyScanId && reload) reload.disabled = false;
  }
}
async function send(url, form, button) {
  button.disabled = true;
  feedback(button, tr('saving'), 0);
  try {
    const r = await localFetch(url, {
      method: 'POST',
      headers: { 'Content-Type': 'application/x-www-form-urlencoded' },
      body: new URLSearchParams(new FormData(form))
    });
    await r.text();
    feedback(button, r.ok ? tr('saved') : tr('failed'), r.ok ? 4000 : 5000);
    if (r.ok) {
      if (url === '/save-display') clearDirty('camera');
    }
    return r.ok;
  } catch (e) {
    feedback(button, tr('failed'));
    return false;
  } finally {
    button.disabled = false;
  }
}
const bindBrightPill = wrap => {
  const input = wrap.querySelector('input[type=range]');
  let dragging = false;
  const setFromY = y => {
    const box = wrap.getBoundingClientRect();
    const t = Math.min(1, Math.max(0, 1 - (y - box.top) / box.height));
    const value = Math.round(t * 100);
    if (+input.value !== value) {
      input.value = value;
      input.dispatchEvent(new Event('input', { bubbles: true }));
    }
  };
  wrap.addEventListener('pointerdown', event => {
    dragging = true;
    brightnessDragging = true;
    wrap.setPointerCapture(event.pointerId);
    setFromY(event.clientY);
  });
  wrap.addEventListener('pointermove', event => { if (dragging) setFromY(event.clientY); });
  const end = () => { dragging = false; brightnessDragging = false; };
  wrap.addEventListener('pointerup', end);
  wrap.addEventListener('pointercancel', end);
  wrap.addEventListener('keydown', event => {
    let value = +input.value;
    if (event.key === 'ArrowUp' || event.key === 'ArrowRight') value += 5;
    else if (event.key === 'ArrowDown' || event.key === 'ArrowLeft') value -= 5;
    else return;
    event.preventDefault();
    input.value = Math.min(100, Math.max(0, value));
    input.dispatchEvent(new Event('input', { bubbles: true }));
  });
  wrap.tabIndex = 0;
};
let setupMode = '';
let setupFactorySsid = '';
let setupReentry = false;
let setupStep = 'choice';
let storedSsid = '';
let storedWifiPass = '';
let backupWifiPass = '';
let backupPresets = null;
const setupSteps = {
  choice: 'setupStepChoice',
  import: 'setupStepImport',
  wifi: 'setupStepWifi',
  server: 'setupStepServer',
  hotspot: 'setupStepHotspot',
  pass: 'setupStepPass',
  confirm: 'setupStepConfirm'
};
function unitHotspotName() {
  return (($('setupApName') && $('setupApName').value) || setupFactorySsid || '').trim();
}
function resolvedWifiPass() {
  const typed = String($('setupWifiPass').value || '');
  if (typed) return typed;
  if (setupMode === 'backup') return backupWifiPass || '';
  const ssid = ($('setupSsid').value || '').trim();
  if (setupReentry && ssid === storedSsid) return storedWifiPass || '';
  return '';
}
function renderSetupConfirm() {
  const ssid = ($('setupSsid').value || '').trim();
  const server = ($('setupServer').value || '').trim();
  const wifiPass = resolvedWifiPass();
  $('confirmSsid').textContent = ssid || tr('notSet');
  $('confirmWifiPass').textContent = wifiPass ? wifiPass : tr('passBlank');
  $('confirmServer').textContent = server || tr('notSet');
  $('confirmHotspot').textContent = unitHotspotName() || tr('notSet');
  $('confirmPortalPass').textContent = $('setupPass').value || tr('notSet');
}
function portalError(message) {
  const text = String(message || '').trim();
  const mapped = {
    'Enter the Wi-Fi name': 'wifiNeeded',
    'Enter the Tally Arbiter computer address': 'serverNeeded',
    'Wi-Fi and server are required.': 'setupMissing',
    'Wi-Fi SSID and server are required.': 'setupMissing',
    'Wi-Fi name and Tally Arbiter computer address are required.': 'setupMissing',
    'Invalid Wi-Fi SSID.': 'badWifiName',
    'Invalid Wi-Fi name.': 'badWifiName',
    'Invalid Wi-Fi settings.': 'badWifiName',
    'Invalid server IP.': 'badServerAddress',
    'Invalid Tally Arbiter computer address.': 'badServerAddress',
    'Invalid Tally server setting.': 'badServerAddress',
    'Invalid JSON.': 'badBackup',
    'Invalid config format.': 'badBackup',
    'That backup file is not valid': 'badBackup'
  };
  if (mapped[text]) return tr(mapped[text]);
  if (/\bSSID\b/i.test(text)) return tr('badWifiName');
  if (/\bserver\b/i.test(text) && /(invalid|required|setting)/i.test(text)) return tr('badServerAddress');
  return text || tr('failed');
}
function setupBackupDoc(ssid, pass, serverIp, presets) {
  const doc = {
    format: 'tallighty-setup',
    version: 1,
    wifi: { ssid: ssid, pass: pass },
    server: { ip: serverIp }
  };
  if (presets && presets.length) doc.presets = setupPresetPayload(presets);
  return doc;
}
function showSetupStep(step) {
  setupStep = step;
  Object.keys(setupSteps).forEach(name => {
    $(setupSteps[name]).classList.toggle('hidden', name !== step);
  });
  setStatus('setupStatus', '', false);
  applySetupHeading();
  if (step === 'wifi') refreshNearbyNetworks();
  if (step === 'confirm') renderSetupConfirm();
}
function validSetupPassword() {
  const pass = $('setupPass').value;
  const again = $('setupPass2').value;
  if (pass !== again) { setStatus('setupStatus', tr('mismatch'), true); return false; }
  if (pass.length < 4 || pass.length > 32) { setStatus('setupStatus', tr('badPassword'), true); return false; }
  return true;
}
async function postForm(url, data) {
  const response = await localFetch(url, {
    method: 'POST',
    headers: { 'Content-Type': 'application/x-www-form-urlencoded' },
    body: new URLSearchParams(data)
  });
  if (!response.ok) throw new Error(portalError(await response.text() || tr('failed')));
  return response;
}
async function importSetupBackup(file) {
  const text = await file.text();
  let doc;
  try { doc = JSON.parse(text); } catch (e) { throw new Error(tr('badBackup')); }
  const format = doc && doc.format;
  if (format !== 'tallighty-setup' && format !== 'tallighty-config') throw new Error(tr('badBackup'));
  const wifi = doc.wifi || {};
  const server = doc.server || {};
  const ssid = String(wifi.ssid || '').trim();
  const serverIp = String(server.ip || '').trim();
  if (!ssid) throw new Error(tr('wifiNeeded'));
  if (!serverIp) throw new Error(tr('serverNeeded'));
  // Keep the backup in the form only. Nothing is saved until Confirm.
  $('setupSsid').value = ssid;
  backupWifiPass = String(wifi.pass || '');
  $('setupWifiPass').value = backupWifiPass;
  $('setupServer').value = serverIp;
  if (!$('setupApName').value) $('setupApName').value = setupFactorySsid;
  backupPresets = readSetupPresets(doc);
}
async function confirmSetup() {
  const button = $('setupConfirmBtn');
  button.disabled = true;
  setStatus('setupStatus', tr('saving'), false);
  try {
    await postForm('/portal-password', { pass: $('setupPass').value, pass2: $('setupPass2').value });
    const ssid = ($('setupSsid').value || '').trim();
    const serverIp = ($('setupServer').value || '').trim();
    const wifiPass = resolvedWifiPass();
    if (setupMode === 'backup') {
      const response = await localFetch('/config/import?setup=1', {
        method: 'POST',
        headers: { 'Content-Type': 'application/json' },
        body: JSON.stringify(setupBackupDoc(ssid, wifiPass, serverIp, backupPresets))
      });
      if (!response.ok) throw new Error(portalError(await response.text() || tr('badBackup')));
    } else {
      await postForm('/save-wifi', { ssid: ssid, pass: wifiPass });
      await postForm('/save-server', { server: serverIp });
    }
    await postForm('/save-hotspot', { ap_ssid: unitHotspotName() });
    const done = await localFetch('/finish-setup', { method: 'POST' });
    if (!done.ok) throw new Error(portalError(await done.text() || tr('failed')));
    setStatus('setupStatus', tr('saved'), false);
    button.disabled = false;
    await returnToMainFromSetup();
    downloadSetupBackup();
  } catch (e) {
    setStatus('setupStatus', portalError(e.message) || tr('failed'), true);
    button.disabled = false;
  }
}
const setupHeadingKeys = {
  choice: 'setupTitle',
  import: 'restoreBackup',
  wifi: 'wifiSetupTitle',
  server: 'serverSetupTitle',
  hotspot: 'hotspotSetupTitle',
  pass: 'loginPasswordTitle',
  confirm: 'confirm'
};
function applySetupHeading() {
  const heading = $('setupHeading');
  if (!heading) return;
  const key = setupHeadingKeys[setupStep] || 'setupTitle';
  heading.dataset.i = key;
  heading.textContent = tr(key);
}
function prepareSetupView(state, reentry) {
  setupReentry = !!reentry;
  setupMode = '';
  setupFactorySsid = state.factorySsid || state.apSsid || '';
  storedSsid = state.ssid || '';
  storedWifiPass = String(state.wifiPass || '');
  $('setupWifiPass').value = setupReentry ? storedWifiPass : '';
  $('setupPass').value = '';
  $('setupPass2').value = '';
  $('setupImport').value = '';
  $('setupImportName').textContent = '';
  backupWifiPass = '';
  backupPresets = null;
  setupStep = 'choice';
  applySetupHeading();
  if (setupReentry) {
    $('setupSsid').value = state.ssid || '';
    $('setupServer').value = state.server || '';
    $('setupApName').value = state.apSsid || setupFactorySsid || '';
    $('setupChoiceBack').classList.remove('hidden');
  } else {
    if (setupFactorySsid) $('setupApName').value = setupFactorySsid;
    $('setupChoiceBack').classList.add('hidden');
  }
}
async function openSetupAgain() {
  try {
    const state = await (await localFetch('/display-state', { cache: 'no-store' })).json();
    if (state.locked) { hide('mainView'); show('loginView'); return; }
    applyDisplayState(state, true);
    prepareSetupView(state, true);
    hide('mainView');
    show('setupView');
    showSetupStep('choice');
  } catch (e) {}
}
async function returnToMainFromSetup() {
  setupReentry = false;
  $('setupChoiceBack').classList.add('hidden');
  hide('setupView');
  show('mainView');
  try {
    const state = await (await localFetch('/display-state', { cache: 'no-store' })).json();
    if (!state.locked) applyDisplayState(state, true);
  } catch (e) {}
  refreshTaDevices();
}
async function boot() {
  applyLang();
  const session = await (await localFetch('/session', { cache: 'no-store' })).json();
  if (session.hasPassword && !session.authed) {
    show('loginView');
    return;
  }
  const state = await (await localFetch('/display-state', { cache: 'no-store' })).json();
  if (state.locked) { show('loginView'); return; }
  applyDisplayState(state, true);
  if (!session.hasPassword) {
    prepareSetupView(state, false);
    show('setupView');
    showSetupStep('choice');
    return;
  }
  show('mainView');
  refreshTaDevices();
}

['camTextBrightPill', 'camBgBrightPill', 'talTextBrightPill', 'talBgBrightPill'].forEach(id => bindBrightPill($(id)));
$('language').value = lang;
$('language').onchange = () => {
  lang = $('language').value;
  applyLang();
  if ($('setupStepConfirm') && !$('setupStepConfirm').classList.contains('hidden')) renderSetupConfirm();
};
const systemTheme = () => (window.matchMedia && window.matchMedia('(prefers-color-scheme: light)').matches) ? 'light' : 'dark';
const applyTheme = (theme, persist) => {
  document.documentElement.setAttribute('data-theme', theme);
  if (persist) try { localStorage.setItem('tl-theme', theme); } catch (e) {}
};
try {
  const stored = localStorage.getItem('tl-theme') || '';
  applyTheme(stored === 'light' || stored === 'dark' ? stored : systemTheme(), false);
} catch (e) { applyTheme(systemTheme(), false); }
$('themeToggle').onclick = () => {
  const current = document.documentElement.getAttribute('data-theme') || systemTheme();
  applyTheme(current === 'light' ? 'dark' : 'light', true);
};
if (window.matchMedia) {
  window.matchMedia('(prefers-color-scheme: light)').addEventListener('change', event => {
    try { if (localStorage.getItem('tl-theme')) return; } catch (e) {}
    applyTheme(event.matches ? 'light' : 'dark', false);
  });
}

$('loginForm').onsubmit = async event => {
  event.preventDefault();
  try {
    const response = await localFetch('/portal-login', {
      method: 'POST',
      headers: { 'Content-Type': 'application/x-www-form-urlencoded' },
      body: new URLSearchParams({ pass: $('loginPass').value })
    });
    if (!response.ok) throw new Error(tr('wrongPassword'));
    hide('loginView');
    await boot();
  } catch (e) { setStatus('loginStatus', e.message || tr('failed'), true); }
};
$('setupAgain').onclick = () => openSetupAgain();
$('setupChoiceBack').onclick = () => returnToMainFromSetup();
$('setupNewBtn').onclick = () => { setupMode = 'new'; showSetupStep('wifi'); };
$('setupBackupBtn').onclick = () => { setupMode = 'backup'; showSetupStep('import'); };
$('setupImportPick').onclick = () => $('setupImport').click();
$('setupImport').addEventListener('change', () => {
  const file = $('setupImport').files && $('setupImport').files[0];
  $('setupImportName').textContent = file ? file.name : '';
});
$('setupImportBack').onclick = () => showSetupStep('choice');
$('setupImportNext').onclick = async () => {
  const file = $('setupImport').files && $('setupImport').files[0];
  if (!file) { setStatus('setupStatus', tr('backupPickFile'), true); return; }
  try {
    await importSetupBackup(file);
    showSetupStep('pass');
  } catch (e) { setStatus('setupStatus', portalError(e.message) || tr('badBackup'), true); }
};
$('setupSsid').addEventListener('input', () => renderNearbyNetworks());
$('setupNetworks').onchange = () => {
  if ($('setupNetworks').value) {
    $('setupSsid').value = $('setupNetworks').value;
    $('setupWifiPass').focus();
  }
};
$('setupWifiReload').onclick = () => refreshNearbyNetworks();
$('setupWifiBack').onclick = () => showSetupStep('choice');
$('setupWifiNext').onclick = () => {
  if (!($('setupSsid').value || '').trim()) { setStatus('setupStatus', tr('wifiNeeded'), true); return; }
  showSetupStep('server');
};
$('setupServerBack').onclick = () => showSetupStep('wifi');
$('setupServerNext').onclick = () => {
  if (!($('setupServer').value || '').trim()) { setStatus('setupStatus', tr('serverNeeded'), true); return; }
  showSetupStep('hotspot');
};
$('setupHotspotBack').onclick = () => showSetupStep('server');
$('setupHotspotNext').onclick = () => {
  if (!unitHotspotName()) { setStatus('setupStatus', tr('hotspotNeeded'), true); return; }
  showSetupStep('pass');
};
$('setupPassBack').onclick = () => showSetupStep(setupMode === 'backup' ? 'import' : 'hotspot');
$('setupPassNext').onclick = () => {
  if (!validSetupPassword()) return;
  if (setupMode !== 'backup') {
    if (!($('setupSsid').value || '').trim()) { setStatus('setupStatus', tr('wifiNeeded'), true); return; }
    if (!($('setupServer').value || '').trim()) { setStatus('setupStatus', tr('serverNeeded'), true); return; }
  }
  showSetupStep('confirm');
};
$('setupConfirmBack').onclick = () => showSetupStep('pass');
$('setupConfirmBtn').onclick = () => confirmSetup();

$('camera').addEventListener('input', () => { markDirty('camera'); });
$('cameraDown').onclick = () => {
  $('camera').value = Math.max(1, (+$('camera').value || 1) - 1);
  refreshTaDevices();
  preview();
};
$('cameraUp').onclick = () => {
  $('camera').value = Math.min(9, (+$('camera').value || 1) + 1);
  refreshTaDevices();
  preview();
};
$('taDevices').onchange = event => {
  const number = +event.target.value;
  if (number >= 1 && number <= 9) { $('camera').value = number; preview(); }
};
$('hideCameraNumberCheck').onchange = () => { syncHide(); preview(); };
$('rotateLeft').onclick = event => {
  event.preventDefault();
  $('rotation').value = (+$('rotation').value + 1) % 4;
  preview();
};
$('rotateRight').onclick = event => {
  event.preventDefault();
  $('rotation').value = (+$('rotation').value + 3) % 4;
  preview();
};
$('toggleScreenSwap').onclick = event => {
  event.preventDefault();
  $('screenSwap').value = $('screenSwap').value === '1' ? '0' : '1';
  updateScreenSwapButton();
  preview();
};
$('resetRotation').onclick = async event => {
  event.preventDefault();
  const b = event.currentTarget;
  b.disabled = true;
  feedback(b, tr('saving'), 0);
  try {
    $('rotation').value = 0;
    $('screenSwap').value = '0';
    updateScreenSwapButton();
    const r = await localFetch('/reset-rotation', { method: 'POST' });
    if (!r.ok) throw 0;
    feedback(b, tr('saved'));
  } catch (e) {
    feedback(b, tr('failed'));
  } finally {
    b.disabled = false;
  }
};
document.querySelectorAll('#brightnessPresets [data-preset]').forEach(button => {
  button.onclick = event => {
    event.preventDefault();
    if (presetBusy) return;
    const index = Number(button.dataset.preset);
    if (presetSaveArmed === index) {
      saveArmedPreset(index);
      return;
    }
    if (presetPrimed === index && brightnessPreset === index) {
      presetSaveArmed = index;
      updatePresetButtons();
      return;
    }
    recallPreset(index);
  };
});
$('displayForm').onsubmit = event => {
  event.preventDefault();
  syncHide();
  send('/save-display', event.target, event.submitter);
};
$('displayForm').oninput = event => {
  if (['camTextBrightness', 'camBgBrightness', 'talTextBrightness', 'talBgBrightness'].includes(event.target.id)) {
    updateBrightnessOutputs();
    clearTimeout(previewTimer);
    previewTimer = setTimeout(() => preview(), 120);
  } else if (event.target.id === 'camera') {
    refreshTaDevices();
    preview();
  }
};
$('finish').onclick = async event => {
  event.preventDefault();
  const b = event.currentTarget;
  b.disabled = true;
  feedback(b, tr('finishing'), 0);
  try {
    const r = await localFetch('/finish-configuration', { method: 'POST' });
    if (!r.ok) throw 0;
    await r.json();
    feedback(b, tr('finishOk'), 5000);
  } catch (e) {
    feedback(b, tr('failed'));
  } finally {
    b.disabled = false;
  }
};
let resetAllArmed = false, resetAllArmTimer = 0;
$('resetAll').onclick = async event => {
  event.preventDefault();
  event.stopPropagation();
  const b = event.currentTarget;
  if (!resetAllArmed) {
    resetAllArmed = true;
    feedback(b, tr('resetConfirm'), 0);
    clearTimeout(resetAllArmTimer);
    resetAllArmTimer = setTimeout(() => { resetAllArmed = false; resetButton(b); }, 4000);
    return;
  }
  clearTimeout(resetAllArmTimer);
  resetAllArmed = false;
  b.disabled = true;
  feedback(b, tr('resetting'), 0);
  try {
    const r = await localFetch('/reset-all-settings', { method: 'POST' });
    if (!r.ok) throw 0;
    feedback(b, tr('resetRestart'), 0);
    window.location.reload();
  } catch (e) {
    feedback(b, tr('failed'));
    b.disabled = false;
  }
};
setInterval(async () => {
  if ($('mainView').classList.contains('hidden')) return;
  try {
    const r = await localFetch('/display-state', { cache: 'no-store' });
    if (!r.ok) return;
    const d = await r.json();
    if (d.locked) return;
    applyDisplayState(d, false);
  } catch (e) {}
  refreshTaDevices();
}, 2000);
updateBrightnessOutputs();
updatePresetButtons();
updateScreenSwapButton();
boot().catch(() => setStatus('loginStatus', tr('failed'), true));
