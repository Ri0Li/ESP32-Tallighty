const THEME_KEY = "tallighty-config:theme";
const LANG_KEY = "tallighty-config:lang";

const FILL_COLOUR_KEYS = [
  "fillColWhite",
  "fillColWarm",
  "fillColRed",
  "fillColOrange",
  "fillColYellow",
  "fillColGreen",
  "fillColCyan",
  "fillColBlue",
  "fillColMagenta",
];

const FILL_FX_KEYS = [
  "fillFxBreathe",
  "fillFxStrobe",
  "fillFxRainbow",
  "fillFxSparkle",
  "fillFxScanner",
  "fillFxWave",
  "fillFxChase",
  "fillFxFire",
  "fillFxRipple",
  "fillFxComet",
  "fillFxTwinkle",
  "fillFxHueCycle",
];

const I18N = {
  en: {
    title: "Tallighty Config",
    language: "Language",
    themeToggle: "Theme",
    aboutTitle: "About",
    aboutHint:
      "Simulates the device setup portal in your browser: same sections and controls, backed by tallighty-config JSON. No firmware flashing, no ESP network calls.",
    deviceHint:
      "To apply on hardware: captive portal <strong>Config → Upload</strong>, or scripts/flash-with-config.sh with the exported JSON.",
    configTitle: "Import / export",
    configHint:
      "Import a device export to restore the simulator, or start fresh. Export when done as tallighty-config.json.",
    configFile: "Import (.json)",
    importFile: "Import",
    exportJson: "Export JSON",
    newConfig: "New config",
    showSecrets: "Show Wi‑Fi / hotspot passwords",
    secretWarn: "Passwords are visible. Files contain secrets — share only with people you trust.",
    settingsHint: "Portal simulator — edits update the in-memory config. Export JSON to use on a device.",
    summaryTitle: "Summary",
    editTitle: "Advanced: raw JSON",
    editHint: 'Power users only. Must keep format: "tallighty-config". Applying refreshes all form fields.',
    applyEdit: "Apply to forms",
    pickFile: "Choose a .json file first.",
    invalidJson: "Invalid JSON.",
    invalidFormat: 'Expected format "tallighty-config".',
    unsupportedVersion: "Unsupported config version.",
    loaded: "Config imported — forms updated.",
    newCreated: "Blank config ready.",
    exported: "Export started.",
    applied: "JSON applied to forms.",
    confirmNew: "Reset simulator to blank defaults? Unsaved edits will be lost.",
    firmware: "Firmware",
    wifi: "Wi-Fi",
    wifiName: "SSID",
    wifiPassword: "Password",
    ssidExample: "e.g. HomeWiFi",
    passExample: "e.g. password",
    hotspotTitle: "Hotspot",
    hotspotHint: "Setup AP password. Must be 8–63 characters.",
    hotspotPassword: "Password",
    hotspotPassExample: "min. 8 characters",
    serverTitle: "Server",
    serverHost: "Host",
    serverExample: "e.g. 192.168.1.100",
    cameraNumber: "Camera",
    hideCameraNumber: "Hide number",
    advancedCamera: "Advanced 1–99",
    talentFillAssist: "Talent fill",
    talentFillAssistHint: "Operator: tally · Talent: white fill",
    textBrightness: "Aa",
    backgroundBrightness: "Bg",
    brightnessTitle: "Brightness",
    brightnessTest: "Test",
    brightnessWebHint: "Live LED preview is only available on the device captive portal.",
    cameraFace: "Operator",
    talentFace: "Talent",
    rotateLeft: "Left",
    rotateRight: "Right",
    resetRotation: "Reset",
    swapScreens: "Flip",
    fillTitle: "Fill light",
    fillBrightness: "Brightness",
    fillFaces: "Faces",
    fillFaceOperator: "Operator",
    fillFaceTalent: "Talent",
    fillFaceBoth: "Both",
    fillMode: "Mode",
    fillModeColour: "Colour",
    fillModeFx: "FX",
    fillColour: "Colour",
    fillFx: "Effect",
    fillColWhite: "White",
    fillColWarm: "Warm white",
    fillColRed: "Red",
    fillColOrange: "Orange",
    fillColYellow: "Yellow",
    fillColGreen: "Green",
    fillColCyan: "Cyan",
    fillColBlue: "Blue",
    fillColMagenta: "Magenta",
    fillFxBreathe: "Breathe",
    fillFxStrobe: "Strobe",
    fillFxRainbow: "Rainbow",
    fillFxSparkle: "Sparkle",
    fillFxScanner: "Scanner",
    fillFxWave: "Wave",
    fillFxChase: "Chase",
    fillFxFire: "Fire",
    fillFxRipple: "Ripple",
    fillFxComet: "Comet",
    fillFxTwinkle: "Twinkle",
    fillFxHueCycle: "Hue cycle",
    wifiSsid: "Wi‑Fi SSID",
    wifiPass: "Wi‑Fi password",
    hotspotPass: "Hotspot password",
    server: "Server",
    camera: "Camera",
    rotation: "Rotation",
    screenSwap: "Screens swapped",
    hideCam: "Hide camera #",
    advancedCam: "Advanced camera",
    talentFill: "Talent fill",
    fillFacesSummary: "Fill faces",
    fillModeSummary: "Fill mode",
    yes: "Yes",
    no: "No",
    notSet: "—",
    cameraDown: "Decrease camera number",
    cameraUp: "Increase camera number",
  },
  zh: {
    title: "Tallighty 設定模擬",
    language: "語言",
    themeToggle: "主題",
    aboutTitle: "說明",
    aboutHint:
      "在瀏覽器模擬裝置設定 portal：相同版面與欄位，以 tallighty-config JSON 儲存。不燒錄韌體、不連線 ESP。",
    deviceHint:
      "套用至硬體：captive portal「<strong>設定檔 → 上傳</strong>」，或 scripts/flash-with-config.sh。",
    configTitle: "匯入／匯出",
    configHint: "匯入裝置匯出檔以還原模擬器，或重新開始。完成後匯出為 tallighty-config.json。",
    configFile: "匯入 (.json)",
    importFile: "匯入",
    exportJson: "匯出 JSON",
    newConfig: "新設定",
    showSecrets: "顯示 Wi‑Fi／熱點密碼",
    secretWarn: "密碼已顯示。檔案含機密 — 請只分享給信任對象。",
    settingsHint: "Portal 模擬器 — 編輯會更新記憶體內設定。匯出 JSON 供裝置使用。",
    summaryTitle: "摘要",
    editTitle: "進階：原始 JSON",
    editHint: '進階使用者。須保留 format: "tallighty-config"。套用後會更新所有表單。',
    applyEdit: "套用到表單",
    pickFile: "請先選擇 .json 檔案。",
    invalidJson: "JSON 無效。",
    invalidFormat: '需要 format: "tallighty-config"。',
    unsupportedVersion: "不支援的設定版本。",
    loaded: "已匯入 — 表單已更新。",
    newCreated: "已建立空白設定。",
    exported: "已開始匯出。",
    applied: "JSON 已套用到表單。",
    confirmNew: "重設為空白預設？未匯出的變更將會遺失。",
    firmware: "韌體",
    wifi: "Wi-Fi",
    wifiName: "SSID",
    wifiPassword: "密碼",
    ssidExample: "例如 HomeWiFi",
    passExample: "例如 password",
    hotspotTitle: "熱點",
    hotspotHint: "設定熱點密碼。須為 8–63 字元。",
    hotspotPassword: "密碼",
    hotspotPassExample: "至少 8 字元",
    serverTitle: "伺服器",
    serverHost: "主機",
    serverExample: "例如 192.168.1.100",
    cameraNumber: "機號",
    hideCameraNumber: "隱藏號碼",
    advancedCamera: "進階 1–99",
    talentFillAssist: "人才補光",
    talentFillAssistHint: "操作員：tally · 人才：白光補光",
    textBrightness: "Aa",
    backgroundBrightness: "底",
    brightnessTitle: "亮度",
    brightnessTest: "試燈",
    brightnessWebHint: "即時 LED 預覽僅在裝置 captive portal 可用。",
    cameraFace: "操作員",
    talentFace: "人才面",
    rotateLeft: "左",
    rotateRight: "右",
    resetRotation: "重設",
    swapScreens: "調轉",
    fillTitle: "補光燈",
    fillBrightness: "亮度",
    fillFaces: "面",
    fillFaceOperator: "操作員",
    fillFaceTalent: "人才",
    fillFaceBoth: "兩面",
    fillMode: "模式",
    fillModeColour: "顏色",
    fillModeFx: "效果",
    fillColour: "顏色",
    fillFx: "效果",
    fillColWhite: "白",
    fillColWarm: "暖白",
    fillColRed: "紅",
    fillColOrange: "橙",
    fillColYellow: "黃",
    fillColGreen: "綠",
    fillColCyan: "青",
    fillColBlue: "藍",
    fillColMagenta: "紫紅",
    fillFxBreathe: "呼吸",
    fillFxStrobe: "閃爍",
    fillFxRainbow: "彩虹",
    fillFxSparkle: "火花",
    fillFxScanner: "掃描",
    fillFxWave: "波浪",
    fillFxChase: "追逐",
    fillFxFire: "火焰",
    fillFxRipple: "漣漪",
    fillFxComet: "彗星",
    fillFxTwinkle: "閃爍星",
    fillFxHueCycle: "色相循環",
    wifiSsid: "Wi‑Fi 名稱",
    wifiPass: "Wi‑Fi 密碼",
    hotspotPass: "熱點密碼",
    server: "伺服器",
    camera: "攝影機",
    rotation: "旋轉",
    screenSwap: "螢幕對調",
    hideCam: "隱藏機位",
    advancedCam: "進階機位",
    talentFill: "人才補光",
    fillFacesSummary: "補光面",
    fillModeSummary: "補光模式",
    yes: "是",
    no: "否",
    notSet: "—",
    cameraDown: "減少機號",
    cameraUp: "增加機號",
  },
};

/** @type {object | null} */
let currentConfig = null;
let formSyncPause = 0;

const $ = (id) => document.getElementById(id);

function tr(key) {
  const lang = $("language")?.value || "en";
  return I18N[lang]?.[key] ?? I18N.en[key] ?? key;
}

function withCodeHtml(text) {
  return text
    .replace(/tallighty-config\.json/g, "<code>tallighty-config.json</code>")
    .replace(/scripts\/flash-with-config\.sh/g, "<code>scripts/flash-with-config.sh</code>")
    .replace(/tallighty-config/g, "<code>tallighty-config</code>");
}

function applyI18n() {
  document.documentElement.lang = $("language")?.value === "zh" ? "zh-Hant" : "en";
  document.querySelectorAll("[data-i]").forEach((el) => {
    const key = el.getAttribute("data-i");
    if (!key || el.tagName === "OPTION") return;
    const text = tr(key);
    if (el.tagName === "BUTTON" && !el.querySelector(".btn-label")) {
      el.textContent = text;
    } else if (el.classList.contains("lbl") || el.classList.contains("cap")) {
      el.textContent = text;
    } else {
      el.innerHTML = withCodeHtml(text);
    }
  });
  document.querySelectorAll("[data-placeholder]").forEach((el) => {
    el.placeholder = tr(el.getAttribute("data-placeholder"));
  });
  document.querySelectorAll("[data-aria]").forEach((el) => {
    const t = tr(el.getAttribute("data-aria"));
    el.setAttribute("aria-label", t);
    el.setAttribute("title", t);
  });
  document.title = tr("title");
  $("themeToggle")?.setAttribute("aria-label", tr("themeToggle"));
  populateFillOptionLabels();
  renderSummary();
}

function defaultConfig() {
  return {
    format: "tallighty-config",
    version: 1,
    firmware: "",
    wifi: { ssid: "", pass: "" },
    hotspot: { pass: "" },
    server: { ip: "" },
    display: {
      camera: 1,
      camTextBrightness: 5,
      camBgBrightness: 5,
      talTextBrightness: 5,
      talBgBrightness: 5,
      rotation: 0,
      screenSwap: false,
      hideCameraNumber: false,
      advancedCamera: false,
      talentFillAssist: false,
    },
    fill: {
      brightness: 50,
      faces: 2,
      mode: 0,
      colour: 0,
      fx: 0,
    },
  };
}

function normalizeConfig(cfg) {
  if (!cfg || typeof cfg !== "object") return defaultConfig();
  cfg.format = "tallighty-config";
  cfg.version = cfg.version ?? 1;
  cfg.wifi = cfg.wifi && typeof cfg.wifi === "object" ? cfg.wifi : {};
  cfg.hotspot = cfg.hotspot && typeof cfg.hotspot === "object" ? cfg.hotspot : {};
  cfg.server = cfg.server && typeof cfg.server === "object" ? cfg.server : {};
  cfg.display = cfg.display && typeof cfg.display === "object" ? cfg.display : {};
  cfg.fill = cfg.fill && typeof cfg.fill === "object" ? cfg.fill : {};
  delete cfg.apSuffix;
  return cfg;
}

function setStatus(message, ok) {
  const el = $("statusLine");
  el.textContent = message;
  el.classList.remove("ok", "bad");
  if (message) el.classList.add(ok ? "ok" : "bad");
}

function validateConfig(obj) {
  if (!obj || typeof obj !== "object") return tr("invalidJson");
  if (obj.format !== "tallighty-config") return tr("invalidFormat");
  const ver = obj.version ?? 1;
  if (ver < 1 || ver > 1) return tr("unsupportedVersion");
  return null;
}

function exportFilename() {
  return "tallighty-config.json";
}

function boolLabel(v) {
  return v ? tr("yes") : tr("no");
}

function maskSecret(value, show) {
  if (show || value == null || value === "") return String(value ?? tr("notSet"));
  return "••••••••";
}

function fillFaceLabel(faces) {
  const map = { 0: tr("fillFaceOperator"), 1: tr("fillFaceTalent"), 2: tr("fillFaceBoth") };
  return map[faces] ?? String(faces);
}

function fillModeLabel(mode) {
  return mode === 1 ? tr("fillModeFx") : tr("fillModeColour");
}

function updateConnectivityTiles() {
  const ssid = ($("ssid")?.value || "").trim();
  const server = ($("serverHost")?.value || "").trim();
  const apPass = ($("apPass")?.value || "").trim();
  if ($("wifiTileMeta")) $("wifiTileMeta").textContent = ssid || tr("notSet");
  if ($("serverTileMeta")) $("serverTileMeta").textContent = server || tr("notSet");
  if ($("hotspotTileMeta")) $("hotspotTileMeta").textContent = apPass || tr("notSet");
  $("wifiSection")?.classList.toggle("on", !!ssid);
  $("serverSection")?.classList.toggle("on", !!server);
  $("hotspotSection")?.classList.toggle("on", apPass.length >= 8);
}

function applyPasswordVisibility() {
  const show = $("showSecrets").checked;
  const type = show ? "text" : "password";
  $("wifiPass").type = type;
  $("apPass").type = type;
  $("secretWarn").hidden = !show;
}

function cameraMax() {
  return $("advancedCamera")?.value === "1" ? 99 : 10;
}

function syncCameraBounds() {
  const cam = $("camera");
  if (!cam) return;
  const max = cameraMax();
  cam.max = String(max);
  let v = Number(cam.value) || 1;
  if (v > max) {
    v = max;
    cam.value = String(v);
  }
  if (v < 1) cam.value = "1";
}

function syncCameraFlags() {
  const adv = $("advancedCameraCheck").checked;
  $("advancedCamera").value = adv ? "1" : "0";
  if (adv) {
    $("hideCameraNumberCheck").checked = true;
    $("hideCameraNumberCheck").disabled = true;
  } else {
    $("hideCameraNumberCheck").disabled = false;
  }
  $("hideCameraNumber").value = $("hideCameraNumberCheck").checked ? "1" : "0";
  $("talentFillAssist").value = $("talentFillAssistCheck").checked ? "1" : "0";
  syncCameraBounds();
}

function updateScreenSwapButton() {
  const on = $("screenSwap").value === "1";
  const b = $("toggleScreenSwap");
  if (!b) return;
  b.classList.toggle("ghost", !on);
  b.classList.toggle("success", on);
  b.classList.toggle("on", on);
}

function updateBrightnessOutputs() {
  const pairs = [
    ["camTextBrightness", "camTextBrightnessValue", "camTextBrightPill"],
    ["camBgBrightness", "camBgBrightnessValue", "camBgBrightPill"],
    ["talTextBrightness", "talTextBrightnessValue", "talTextBrightPill"],
    ["talBgBrightness", "talBgBrightnessValue", "talBgBrightPill"],
  ];
  for (const [id, outId, pillId] of pairs) {
    const el = $(id);
    if (!el) continue;
    $(outId).textContent = `${el.value}%`;
    $(pillId)?.style.setProperty("--v", el.value);
  }
  const fb = $("fillBrightness");
  if (fb) $("fillBrightnessValue").textContent = `${fb.value}%`;
}

function syncFillModeUi() {
  const modeFx = $("fillMode").value === "1";
  $("fillColour").disabled = modeFx;
  $("fillFx").disabled = !modeFx;
}

function populateFillSelects() {
  const colourSel = $("fillColour");
  const fxSel = $("fillFx");
  if (!colourSel || !fxSel) return;
  const colVal = colourSel.value || "0";
  const fxVal = fxSel.value || "0";
  colourSel.replaceChildren();
  FILL_COLOUR_KEYS.forEach((key, i) => {
    const o = document.createElement("option");
    o.value = String(i);
    o.dataset.i = key;
    o.textContent = tr(key);
    colourSel.appendChild(o);
  });
  fxSel.replaceChildren();
  FILL_FX_KEYS.forEach((key, i) => {
    const o = document.createElement("option");
    o.value = String(i);
    o.dataset.i = key;
    o.textContent = tr(key);
    fxSel.appendChild(o);
  });
  colourSel.value = colVal;
  fxSel.value = fxVal;
}

function populateFillOptionLabels() {
  $("fillColour")?.querySelectorAll("option").forEach((o) => {
    if (o.dataset.i) o.textContent = tr(o.dataset.i);
  });
  $("fillFx")?.querySelectorAll("option").forEach((o) => {
    if (o.dataset.i) o.textContent = tr(o.dataset.i);
  });
  ["fillFaceOperator", "fillFaceTalent", "fillFaceBoth"].forEach((key, i) => {
    const opt = $(`fillFaces`)?.querySelector(`option[value="${i}"]`);
    if (opt) opt.textContent = tr(key);
  });
}

function configToForm() {
  formSyncPause++;
  const cfg = normalizeConfig(currentConfig);
  const d = cfg.display;
  const fill = cfg.fill;
  $("ssid").value = cfg.wifi.ssid || "";
  $("wifiPass").value = cfg.wifi.pass || "";
  $("apPass").value = cfg.hotspot.pass || "";
  $("serverHost").value = cfg.server.ip || "";

  $("camera").value = String(d.camera ?? 1);
  $("advancedCameraCheck").checked = !!d.advancedCamera;
  $("hideCameraNumberCheck").checked = !!d.hideCameraNumber || !!d.advancedCamera;
  $("talentFillAssistCheck").checked = !!d.talentFillAssist;
  syncCameraFlags();

  $("camTextBrightness").value = String(d.camTextBrightness ?? 5);
  $("camBgBrightness").value = String(d.camBgBrightness ?? 5);
  $("talTextBrightness").value = String(d.talTextBrightness ?? 5);
  $("talBgBrightness").value = String(d.talBgBrightness ?? 5);

  $("rotation").value = String(d.rotation ?? 0);
  $("screenSwap").value = d.screenSwap ? "1" : "0";
  updateScreenSwapButton();

  $("fillBrightness").value = String(fill.brightness ?? 50);
  $("fillFaces").value = String(fill.faces ?? 2);
  $("fillMode").value = String(fill.mode ?? 0);
  populateFillSelects();
  $("fillColour").value = String(fill.colour ?? 0);
  $("fillFx").value = String(fill.fx ?? 0);
  syncFillModeUi();
  updateBrightnessOutputs();
  updateConnectivityTiles();
  applyPasswordVisibility();
  formSyncPause--;
}

function syncFormToConfig() {
  if (formSyncPause > 0 || !currentConfig) return;
  syncCameraFlags();
  const cfg = normalizeConfig(currentConfig);

  cfg.wifi.ssid = $("ssid").value.trim();
  cfg.wifi.pass = $("wifiPass").value;
  cfg.hotspot.pass = $("apPass").value;
  cfg.server.ip = $("serverHost").value.trim();

  const d = cfg.display;
  d.camera = Number($("camera").value) || 1;
  d.camTextBrightness = Number($("camTextBrightness").value) || 0;
  d.camBgBrightness = Number($("camBgBrightness").value) || 0;
  d.talTextBrightness = Number($("talTextBrightness").value) || 0;
  d.talBgBrightness = Number($("talBgBrightness").value) || 0;
  d.rotation = Number($("rotation").value) || 0;
  d.screenSwap = $("screenSwap").value === "1";
  d.hideCameraNumber = $("hideCameraNumber").value === "1";
  d.advancedCamera = $("advancedCamera").value === "1";
  d.talentFillAssist = $("talentFillAssist").value === "1";

  const fill = cfg.fill;
  fill.brightness = Number($("fillBrightness").value) || 0;
  fill.faces = Number($("fillFaces").value) || 0;
  fill.mode = Number($("fillMode").value) || 0;
  fill.colour = Number($("fillColour").value) || 0;
  fill.fx = Number($("fillFx").value) || 0;

  currentConfig = cfg;
  $("fileMeta").textContent = exportFilename(cfg);
  const err = validateConfig(cfg);
  $("exportBtn").disabled = !!err;
  $("jsonEdit").disabled = !!err;
  $("applyEditBtn").disabled = !!err;
  if (!err) $("jsonEdit").value = JSON.stringify(cfg, null, 2);
  renderSummary();
  updateConnectivityTiles();
}

function renderSummary() {
  const list = $("summaryList");
  if (!list || !currentConfig) {
    list?.replaceChildren();
    return;
  }
  list.replaceChildren();
  const show = $("showSecrets").checked;
  const d = currentConfig.display || {};
  const wifi = currentConfig.wifi || {};
  const hotspot = currentConfig.hotspot || {};
  const server = currentConfig.server || {};
  const fill = currentConfig.fill || {};

  const rows = [
    [tr("firmware"), currentConfig.firmware || tr("notSet")],
    [tr("wifiSsid"), wifi.ssid || tr("notSet")],
    [tr("wifiPass"), maskSecret(wifi.pass, show), true],
    [tr("hotspotPass"), maskSecret(hotspot.pass, show), true],
    [tr("server"), server.ip || tr("notSet")],
    [tr("camera"), d.camera != null ? String(d.camera) : tr("notSet")],
    [tr("rotation"), d.rotation != null ? `${d.rotation}°` : tr("notSet")],
    [tr("screenSwap"), boolLabel(!!d.screenSwap)],
    [tr("hideCam"), boolLabel(!!d.hideCameraNumber)],
    [tr("advancedCam"), boolLabel(!!d.advancedCamera)],
    [tr("talentFill"), boolLabel(!!d.talentFillAssist)],
    [tr("fillBrightness"), fill.brightness != null ? `${fill.brightness}%` : tr("notSet")],
    [tr("fillFacesSummary"), fillFaceLabel(fill.faces)],
    [tr("fillModeSummary"), fillModeLabel(fill.mode)],
  ];

  for (const [label, value, secret] of rows) {
    const li = document.createElement("li");
    const a = document.createElement("span");
    a.textContent = label;
    const b = document.createElement("span");
    b.textContent = value;
    if (secret) b.classList.add("secret");
    li.append(a, b);
    list.append(li);
  }
}

function setConfig(cfg, statusMsg) {
  const normalized = normalizeConfig(structuredClone(cfg));
  const err = validateConfig(normalized);
  currentConfig = normalized;
  $("settingsPanel").hidden = false;
  if (err) {
    $("exportBtn").disabled = true;
    $("jsonEdit").disabled = true;
    $("applyEditBtn").disabled = true;
    if (statusMsg) setStatus(err, false);
    return;
  }
  configToForm();
  $("jsonEdit").value = JSON.stringify(normalized, null, 2);
  $("exportBtn").disabled = false;
  $("jsonEdit").disabled = false;
  $("applyEditBtn").disabled = false;
  $("fileMeta").textContent = exportFilename(normalized);
  renderSummary();
  if (statusMsg) setStatus(statusMsg, true);
}

async function importFromFile() {
  const input = $("configFile");
  const file = input.files?.[0];
  if (!file) {
    setStatus(tr("pickFile"), false);
    return;
  }
  let text;
  try {
    text = await file.text();
  } catch {
    setStatus(tr("invalidJson"), false);
    return;
  }
  let parsed;
  try {
    parsed = JSON.parse(text);
  } catch {
    setStatus(tr("invalidJson"), false);
    return;
  }
  setConfig(parsed, tr("loaded"));
}

function exportCurrent() {
  syncFormToConfig();
  if (!currentConfig || validateConfig(currentConfig)) return;
  const blob = new Blob([JSON.stringify(currentConfig, null, 2)], {
    type: "application/json",
  });
  const url = URL.createObjectURL(blob);
  const a = document.createElement("a");
  a.href = url;
  a.download = exportFilename(currentConfig);
  a.click();
  URL.revokeObjectURL(url);
  setStatus(tr("exported"), true);
}

function applyJsonEdits() {
  let parsed;
  try {
    parsed = JSON.parse($("jsonEdit").value);
  } catch {
    setStatus(tr("invalidJson"), false);
    return;
  }
  const err = validateConfig(parsed);
  if (err) {
    setStatus(err, false);
    return;
  }
  setConfig(parsed, tr("applied"));
}

function bindBrightPill(wrap) {
  const input = wrap.querySelector('input[type="range"]');
  if (!input) return;
  let dragging = false;
  const setFromY = (y) => {
    const r = wrap.getBoundingClientRect();
    const t = Math.min(1, Math.max(0, 1 - (y - r.top) / r.height));
    const v = Math.round(t * 100);
    if (Number(input.value) !== v) {
      input.value = String(v);
      input.dispatchEvent(new Event("input", { bubbles: true }));
    }
  };
  wrap.addEventListener("pointerdown", (e) => {
    dragging = true;
    wrap.setPointerCapture(e.pointerId);
    setFromY(e.clientY);
  });
  wrap.addEventListener("pointermove", (e) => {
    if (dragging) setFromY(e.clientY);
  });
  const end = () => {
    dragging = false;
  };
  wrap.addEventListener("pointerup", end);
  wrap.addEventListener("pointercancel", end);
  wrap.addEventListener("keydown", (e) => {
    let v = Number(input.value);
    if (e.key === "ArrowUp" || e.key === "ArrowRight") v += 5;
    else if (e.key === "ArrowDown" || e.key === "ArrowLeft") v -= 5;
    else return;
    e.preventDefault();
    input.value = String(Math.min(100, Math.max(0, v)));
    input.dispatchEvent(new Event("input", { bubbles: true }));
  });
  wrap.tabIndex = 0;
}

function initFormHandlers() {
  const onFormChange = () => syncFormToConfig();

  $("settingsPanel").addEventListener("input", (e) => {
    if (e.target.matches('input[type="range"]')) updateBrightnessOutputs();
    onFormChange();
  });
  $("settingsPanel").addEventListener("change", (e) => {
    if (e.target.id === "fillMode") syncFillModeUi();
    onFormChange();
  });

  $("hideCameraNumberCheck").addEventListener("change", () => {
    syncCameraFlags();
    onFormChange();
  });
  $("advancedCameraCheck").addEventListener("change", () => {
    syncCameraFlags();
    onFormChange();
  });
  $("talentFillAssistCheck").addEventListener("change", () => {
    syncCameraFlags();
    onFormChange();
  });

  $("cameraDown").addEventListener("click", () => {
    $("camera").value = String(Math.max(1, (Number($("camera").value) || 1) - 1));
    syncFormToConfig();
  });
  $("cameraUp").addEventListener("click", () => {
    $("camera").value = String(Math.min(cameraMax(), (Number($("camera").value) || 1) + 1));
    syncFormToConfig();
  });

  $("rotateLeft").addEventListener("click", () => {
    $("rotation").value = String((Number($("rotation").value) + 3) % 4);
    syncFormToConfig();
  });
  $("rotateRight").addEventListener("click", () => {
    $("rotation").value = String((Number($("rotation").value) + 1) % 4);
    syncFormToConfig();
  });
  $("toggleScreenSwap").addEventListener("click", () => {
    $("screenSwap").value = $("screenSwap").value === "1" ? "0" : "1";
    updateScreenSwapButton();
    syncFormToConfig();
  });
  $("resetRotation").addEventListener("click", () => {
    $("rotation").value = "0";
    $("screenSwap").value = "0";
    updateScreenSwapButton();
    syncFormToConfig();
  });

  $("displayForm").addEventListener("submit", (e) => e.preventDefault());

  for (const id of ["camTextBrightPill", "camBgBrightPill", "talTextBrightPill", "talBgBrightPill"]) {
    bindBrightPill($(id));
  }
}

function initTheme() {
  const stored = localStorage.getItem(THEME_KEY);
  if (stored === "light" || stored === "dark") {
    document.documentElement.setAttribute("data-theme", stored);
  }
  $("themeToggle").setAttribute("aria-label", tr("themeToggle"));
  $("themeToggle").addEventListener("click", () => {
    const root = document.documentElement;
    const isLight =
      root.getAttribute("data-theme") === "light" ||
      (!root.getAttribute("data-theme") &&
        window.matchMedia("(prefers-color-scheme: light)").matches);
    const next = isLight ? "dark" : "light";
    root.setAttribute("data-theme", next);
    localStorage.setItem(THEME_KEY, next);
  });
}

function initLang() {
  const sel = $("language");
  const stored = localStorage.getItem(LANG_KEY);
  if (stored === "en" || stored === "zh") sel.value = stored;
  sel.addEventListener("change", () => {
    localStorage.setItem(LANG_KEY, sel.value);
    applyI18n();
  });
}

$("loadFileBtn").addEventListener("click", importFromFile);
$("configFile").addEventListener("change", () => {
  if ($("configFile").files?.[0]) importFromFile();
});
$("exportBtn").addEventListener("click", exportCurrent);
$("applyEditBtn").addEventListener("click", applyJsonEdits);
$("showSecrets").addEventListener("change", () => {
  applyPasswordVisibility();
  renderSummary();
});
$("newConfigBtn").addEventListener("click", () => {
  if (currentConfig && !confirm(tr("confirmNew"))) return;
  $("configFile").value = "";
  setConfig(defaultConfig(), tr("newCreated"));
});
initTheme();
initLang();
populateFillSelects();
initFormHandlers();
applyI18n();
setConfig(defaultConfig(), null);