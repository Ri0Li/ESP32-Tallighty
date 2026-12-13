const STORAGE_KEY = "tallighty-config:library";
const THEME_KEY = "tallighty-config:theme";
const LANG_KEY = "tallighty-config:lang";

const I18N = {
  en: {
    title: "Tallighty Config",
    aboutTitle: "About",
    aboutHint:
      "Offline helper for tallighty-config JSON from the device captive portal. This site does not flash firmware or talk to your ESP32.",
    deviceHint:
      "To apply settings on a unit: join its setup hotspot, open the portal, use Config → Upload with the same JSON file.",
    configTitle: "Config file",
    configHint: "Pick an exported tallighty-config-XXXXXX.json, or load a copy saved in this browser.",
    configFile: "Config (.json)",
    loadFile: "Load file",
    download: "Download JSON",
    saveBrowser: "Save in browser",
    showSecrets: "Show Wi‑Fi / hotspot passwords",
    secretWarn: "Passwords are visible. Files contain secrets — share only with people you trust.",
    summaryTitle: "Summary",
    editTitle: "Edit JSON",
    editHint: 'Advanced: edit the raw export. Must keep format: "tallighty-config".',
    applyEdit: "Apply edits",
    storedTitle: "Saved in this browser",
    storedHint: "Configs stay in localStorage on this device only — not uploaded to Cloudflare.",
    clearStored: "Clear all saved",
    load: "Load",
    remove: "Remove",
    emptyStored: "No saved configs yet.",
    pickFile: "Choose a .json file first.",
    invalidJson: "Invalid JSON.",
    invalidFormat: 'Expected format "tallighty-config".',
    unsupportedVersion: "Unsupported config version.",
    loaded: "Config loaded.",
    saved: "Saved in this browser.",
    downloaded: "Download started.",
    applied: "Edits applied.",
    cleared: "Cleared saved configs.",
    confirmClear: "Remove all configs saved in this browser?",
    confirmRemove: "Remove this saved config?",
    apSuffix: "Hotspot id",
    firmware: "Firmware",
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
    fillBrightness: "Fill brightness",
  },
  zh: {
    title: "Tallighty 設定檔",
    aboutTitle: "說明",
    aboutHint: "離線檢視／編輯 captive portal 匯出的 tallighty-config JSON。此網站不會燒錄韌體，也不會連線 ESP32。",
    deviceHint: "要在裝置上套用：連上設備熱點、開啟 portal，在「設定檔 → 上傳」選同一個 JSON。",
    configTitle: "設定檔",
    configHint: "選擇 tallighty-config-XXXXXX.json，或從瀏覽器已儲存的清單載入。",
    configFile: "設定檔 (.json)",
    loadFile: "載入檔案",
    download: "下載 JSON",
    saveBrowser: "儲存到瀏覽器",
    showSecrets: "顯示 Wi‑Fi／熱點密碼",
    secretWarn: "密碼已顯示。檔案含機密 — 請只分享給信任對象。",
    summaryTitle: "摘要",
    editTitle: "編輯 JSON",
    editHint: '進階：編輯原始匯出。必須保留 format: "tallighty-config"。',
    applyEdit: "套用編輯",
    storedTitle: "此瀏覽器已儲存",
    storedHint: "僅存在本機 localStorage，不會上傳到 Cloudflare。",
    clearStored: "清除全部",
    load: "載入",
    remove: "移除",
    emptyStored: "尚無儲存的設定檔。",
    pickFile: "請先選擇 .json 檔案。",
    invalidJson: "JSON 無效。",
    invalidFormat: '需要 format: "tallighty-config"。',
    unsupportedVersion: "不支援的設定版本。",
    loaded: "已載入設定。",
    saved: "已儲存到瀏覽器。",
    downloaded: "已開始下載。",
    applied: "已套用編輯。",
    cleared: "已清除儲存項目。",
    confirmClear: "清除此瀏覽器所有已儲存設定？",
    confirmRemove: "移除此筆儲存？",
    apSuffix: "熱點代號",
    firmware: "韌體",
    wifiSsid: "Wi‑Fi 名稱",
    wifiPass: "Wi‑Fi 密碼",
    hotspotPass: "熱點密碼",
    server: "伺服器",
    camera: "攝影機",
    rotation: "旋轉",
    screenSwap: "螢幕對調",
    hideCam: "隱藏機位",
    advancedCam: "進階機位",
    talentFill: "Talent 補光",
    fillBrightness: "補光亮度",
  },
};

/** @type {object | null} */
let currentConfig = null;

const $ = (id) => document.getElementById(id);

function tr(key) {
  const lang = $("language")?.value || "en";
  return I18N[lang]?.[key] ?? I18N.en[key] ?? key;
}

function applyI18n() {
  document.querySelectorAll("[data-i]").forEach((el) => {
    const key = el.getAttribute("data-i");
    if (!key) return;
    const text = tr(key);
    if (el.tagName === "BUTTON") {
      el.textContent = text;
    } else {
      el.innerHTML = text
        .replace(/tallighty-config/g, "<code>tallighty-config</code>")
        .replace(/tallighty-config-XXXXXX\.json/g, "<code>tallighty-config-XXXXXX.json</code>");
    }
  });
  document.title = tr("title");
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

function exportFilename(cfg) {
  const suffix = cfg?.apSuffix || "";
  return suffix ? `tallighty-config-${suffix}.json` : "tallighty-config.json";
}

function maskSecret(value, show) {
  if (show || value == null || value === "") return String(value ?? "—");
  return "••••••••";
}

function boolLabel(v) {
  return v ? "Yes" : "No";
}

function renderSummary() {
  const section = $("summarySection");
  const list = $("summaryList");
  list.replaceChildren();
  if (!currentConfig) {
    section.hidden = true;
    return;
  }
  section.hidden = false;
  const show = $("showSecrets").checked;
  const d = currentConfig.display || {};
  const wifi = currentConfig.wifi || {};
  const hotspot = currentConfig.hotspot || {};
  const server = currentConfig.server || {};
  const fill = currentConfig.fill || {};

  const rows = [
    [tr("apSuffix"), currentConfig.apSuffix || "—"],
    [tr("firmware"), currentConfig.firmware || "—"],
    [tr("wifiSsid"), wifi.ssid || "—"],
    [tr("wifiPass"), maskSecret(wifi.pass, show), true],
    [tr("hotspotPass"), maskSecret(hotspot.pass, show), true],
    [tr("server"), server.ip || "—"],
    [tr("camera"), d.camera != null ? String(d.camera) : "—"],
    [tr("rotation"), d.rotation != null ? `${d.rotation}°` : "—"],
    [tr("screenSwap"), boolLabel(!!d.screenSwap)],
    [tr("hideCam"), boolLabel(!!d.hideCameraNumber)],
    [tr("advancedCam"), boolLabel(!!d.advancedCamera)],
    [tr("talentFill"), boolLabel(!!d.talentFillAssist)],
    [tr("fillBrightness"), fill.brightness != null ? `${fill.brightness}%` : "—"],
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

  $("fileMeta").textContent = exportFilename(currentConfig);
  $("secretWarn").hidden = !show;
}

function setConfig(cfg, statusMsg) {
  currentConfig = cfg;
  const err = validateConfig(cfg);
  const valid = !err;
  $("downloadBtn").disabled = !valid;
  $("saveBrowserBtn").disabled = !valid;
  $("jsonEdit").disabled = !valid;
  $("applyEditBtn").disabled = !valid;
  if (valid) {
    $("jsonEdit").value = JSON.stringify(cfg, null, 2);
    renderSummary();
    if (statusMsg) setStatus(statusMsg, true);
  } else {
    $("summarySection").hidden = true;
    $("fileMeta").textContent = "—";
    if (statusMsg) setStatus(err, false);
  }
}

function readLibrary() {
  try {
    const raw = localStorage.getItem(STORAGE_KEY);
    if (!raw) return [];
    const parsed = JSON.parse(raw);
    return Array.isArray(parsed) ? parsed : [];
  } catch {
    return [];
  }
}

function writeLibrary(items) {
  localStorage.setItem(STORAGE_KEY, JSON.stringify(items));
}

function renderLibrary() {
  const items = readLibrary();
  const wrap = $("storedList");
  wrap.replaceChildren();
  $("clearStoredBtn").hidden = items.length === 0;
  if (!items.length) {
    const p = document.createElement("p");
    p.className = "hint";
    p.textContent = tr("emptyStored");
    wrap.append(p);
    return;
  }
  for (const item of items) {
    const row = document.createElement("div");
    row.className = "stored-item";
    const info = document.createElement("div");
    const name = document.createElement("div");
    name.className = "name";
    name.textContent = item.name || exportFilename(item.config);
    const meta = document.createElement("div");
    meta.className = "meta";
    meta.textContent = new Date(item.savedAt).toLocaleString();
    info.append(name, meta);
    const actions = document.createElement("div");
    actions.className = "stored-actions";
    const loadBtn = document.createElement("button");
    loadBtn.type = "button";
    loadBtn.className = "btn go";
    loadBtn.textContent = tr("load");
    loadBtn.addEventListener("click", () => setConfig(structuredClone(item.config), tr("loaded")));
    const rmBtn = document.createElement("button");
    rmBtn.type = "button";
    rmBtn.className = "btn bad";
    rmBtn.textContent = tr("remove");
    rmBtn.addEventListener("click", () => {
      if (!confirm(tr("confirmRemove"))) return;
      writeLibrary(readLibrary().filter((x) => x.id !== item.id));
      renderLibrary();
    });
    actions.append(loadBtn, rmBtn);
    row.append(info, actions);
    wrap.append(row);
  }
}

async function loadFromFileInput() {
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

function downloadCurrent() {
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
  setStatus(tr("downloaded"), true);
}

function saveToBrowser() {
  if (!currentConfig || validateConfig(currentConfig)) return;
  const items = readLibrary();
  const id = crypto.randomUUID();
  items.unshift({
    id,
    name: exportFilename(currentConfig),
    savedAt: Date.now(),
    config: structuredClone(currentConfig),
  });
  writeLibrary(items.slice(0, 24));
  renderLibrary();
  setStatus(tr("saved"), true);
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

function initTheme() {
  const stored = localStorage.getItem(THEME_KEY);
  if (stored === "light" || stored === "dark") {
    document.documentElement.setAttribute("data-theme", stored);
  }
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
    renderSummary();
    renderLibrary();
  });
}

$("loadFileBtn").addEventListener("click", loadFromFileInput);
$("configFile").addEventListener("change", () => {
  if ($("configFile").files?.[0]) loadFromFileInput();
});
$("downloadBtn").addEventListener("click", downloadCurrent);
$("saveBrowserBtn").addEventListener("click", saveToBrowser);
$("applyEditBtn").addEventListener("click", applyJsonEdits);
$("showSecrets").addEventListener("change", renderSummary);
$("clearStoredBtn").addEventListener("click", () => {
  if (!confirm(tr("confirmClear"))) return;
  localStorage.removeItem(STORAGE_KEY);
  renderLibrary();
  setStatus(tr("cleared"), true);
});

initTheme();
initLang();
applyI18n();
renderLibrary();