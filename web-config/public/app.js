const PRESET_SCALES = [20, 40, 60, 80];
const MIX_KEYS = ["camTextBrightness", "camBgBrightness", "talTextBrightness", "talBgBrightness"];
const scaledMix = scale => ({
  camTextBrightness: Math.round(40 * scale / 100),
  camBgBrightness: Math.round(15 * scale / 100),
  talTextBrightness: Math.round(75 * scale / 100),
  talBgBrightness: Math.round(32 * scale / 100)
});
const defaultPresets = () => PRESET_SCALES.map(scaledMix);
const factoryState = () => ({
  ssid: "",
  wifiPass: "",
  server: "",
  presets: defaultPresets()
});

let STATE = factoryState();
try { localStorage.removeItem("tallighty-web-config"); } catch (e) {}

const $ = id => document.getElementById(id);
const T = {
  en: {
    title: "ESP32 Tallighty", language: "Language", themeToggle: "Theme",
    wifiSetupTitle: "Wi-Fi",
    backupTitle: "Config JSON",
    jsonHint: "This page makes a config JSON. It does not change a light by itself.",
    backupFile: "Config (.json)", backupPickFile: "Choose a .json file",
    exportBackup: "Export JSON", resetConfig: "Reset", badBackup: "That backup file is not valid",
    imported: "Config loaded.", exported: "Config JSON downloaded.", resetDone: "Form reset.",
    wifiNeeded: "Enter the Wi-Fi name", serverNeeded: "Enter the Tally Arbiter computer address",
    badWifiName: "That Wi-Fi name is not valid",
    wifiName: "Wi-Fi name", wifiPassword: "Wi-Fi password",
    serverLabel: "Tally Arbiter computer address",
    textBrightness: "Aa", backgroundBrightness: "Bg", brightnessTitle: "Brightness",
    presetSaveAsk: "Save?",
    cameraFace: "Operator", talentFace: "Talent",
    footer: "Designed and built with ❤️ by Rio."
  },
  zh: {
    title: "ESP32 Tallighty", language: "語言", themeToggle: "主題",
    wifiSetupTitle: "Wi-Fi",
    backupTitle: "設定 JSON",
    jsonHint: "這一頁用來製作設定 JSON，不會自己更改燈具。",
    backupFile: "設定檔 (.json)", backupPickFile: "請選擇 .json 檔",
    exportBackup: "匯出 JSON", resetConfig: "重設", badBackup: "這個備份檔無效",
    imported: "已載入設定。", exported: "已下載設定 JSON。", resetDone: "已重設表單。",
    wifiNeeded: "請輸入 Wi-Fi 名稱", serverNeeded: "請輸入 Tally Arbiter 電腦位址",
    badWifiName: "Wi-Fi 名稱無效",
    wifiName: "Wi-Fi 名稱", wifiPassword: "Wi-Fi 密碼",
    serverLabel: "Tally Arbiter 電腦位址",
    textBrightness: "Aa", backgroundBrightness: "底", brightnessTitle: "亮度",
    presetSaveAsk: "儲存？",
    cameraFace: "操作員", talentFace: "人才面",
    footer: "由 Rio 設計製作"
  }
};

let lang = "en";
let brightnessPreset = 2;
let presetSaveArmed = -1;
let presetPrimed = -1;
const tr = key => (T[lang] && T[lang][key]) || T.en[key] || key;
const clamp = (value, min, max) => Math.min(max, Math.max(min, Math.round(Number(value) || 0)));
const liveMix = () => Object.fromEntries(MIX_KEYS.map(key => [key, clamp($(key).value, 0, 100)]));
const applyMix = mix => {
  MIX_KEYS.forEach(key => { $(key).value = clamp(mix[key], 0, 100); });
  updateBrightnessOutputs();
};
const setStatus = (text, bad) => {
  const el = $("pageStatus");
  el.textContent = text || "";
  el.classList.toggle("bad", !!bad);
};
const validName = (value, maxLength) => {
  const text = String(value || "");
  if (!text.length || text.length > maxLength) return false;
  for (let i = 0; i < text.length; ++i) {
    const code = text.charCodeAt(i);
    if (code < 0x20 || code === 0x7f) return false;
  }
  return true;
};
const readMix = source => {
  const mix = {};
  MIX_KEYS.forEach(key => { mix[key] = clamp(source && source[key], 0, 100); });
  return mix;
};
const presetPayload = presets => presets.map((preset, index) => Object.assign({ level: PRESET_SCALES[index] }, readMix(preset)));

function applyLang() {
  document.documentElement.lang = lang === "zh" ? "zh-Hant" : "en";
  document.querySelectorAll("[data-i]").forEach(el => { el.textContent = tr(el.dataset.i); });
  document.querySelectorAll("[data-aria]").forEach(el => {
    const text = tr(el.dataset.aria);
    el.setAttribute("aria-label", text);
    el.setAttribute("title", text);
  });
  try { localStorage.setItem("tl-lang", lang); } catch (e) {}
  $("language").value = lang;
  updatePresetButtons();
}
function updateBrightnessOutputs() {
  [
    ["camTextBrightness", "camTextBrightnessValue", "camTextBrightPill"],
    ["camBgBrightness", "camBgBrightnessValue", "camBgBrightPill"],
    ["talTextBrightness", "talTextBrightnessValue", "talTextBrightPill"],
    ["talBgBrightness", "talBgBrightnessValue", "talBgBrightPill"]
  ].forEach(([id, outId, pillId]) => {
    const live = clamp($(id).value, 0, 100);
    $(outId).textContent = live + "%";
    $(pillId).style.setProperty("--v", live);
  });
}
function updatePresetButtons() {
  document.querySelectorAll("#brightnessPresets [data-preset]").forEach(button => {
    const index = Number(button.dataset.preset);
    const selected = index === brightnessPreset;
    const asking = selected && presetSaveArmed === index;
    const label = asking ? tr("presetSaveAsk") : PRESET_SCALES[index] + "%";
    button.classList.toggle("on", selected);
    button.classList.toggle("success", asking);
    button.querySelector(".lbl").textContent = label;
    button.setAttribute("aria-label", label);
    button.setAttribute("title", label);
  });
}
function readFormIntoState() {
  STATE.ssid = ($("wifiSsid").value || "").trim();
  STATE.wifiPass = $("wifiPass").value || "";
  STATE.server = ($("server").value || "").trim();
}
function applyStateToForm() {
  $("wifiSsid").value = STATE.ssid || "";
  $("wifiPass").value = STATE.wifiPass || "";
  $("server").value = STATE.server || "";
  applyMix(STATE.presets[brightnessPreset] || defaultPresets()[brightnessPreset]);
  updatePresetButtons();
}
function recallPreset(index) {
  brightnessPreset = index;
  applyMix(STATE.presets[index] || defaultPresets()[index]);
  presetSaveArmed = -1;
  presetPrimed = index;
  updatePresetButtons();
}
function saveArmedPreset(index) {
  STATE.presets[index] = liveMix();
  brightnessPreset = index;
  presetSaveArmed = -1;
  presetPrimed = index;
  updatePresetButtons();
}
function configDocument() {
  readFormIntoState();
  return {
    format: "tallighty-config",
    version: 1,
    wifi: { ssid: STATE.ssid, pass: STATE.wifiPass },
    server: { ip: STATE.server },
    display: { presets: presetPayload(STATE.presets) }
  };
}
function downloadConfig() {
  const ssid = ($("wifiSsid").value || "").trim();
  const server = ($("server").value || "").trim();
  const wifiPass = $("wifiPass").value || "";
  if (!validName(ssid, 32)) { setStatus(ssid ? tr("badWifiName") : tr("wifiNeeded"), true); return; }
  if (!validName(server, 64)) { setStatus(tr("serverNeeded"), true); return; }
  if (wifiPass.length > 63) { setStatus(tr("badBackup"), true); return; }
  const blob = new Blob([JSON.stringify(configDocument(), null, 2)], { type: "application/json" });
  const link = document.createElement("a");
  link.href = URL.createObjectURL(blob);
  link.download = "tallighty-config.json";
  link.click();
  URL.revokeObjectURL(link.href);
  setStatus(tr("exported"), false);
}
function readPresets(doc) {
  const raw = doc && doc.display && Array.isArray(doc.display.presets) ? doc.display.presets : null;
  if (!raw || !raw.length) return null;
  const next = defaultPresets();
  raw.slice(0, 4).forEach((preset, index) => {
    if (!preset || typeof preset !== "object") return;
    const level = Number(preset.level);
    const byLevel = PRESET_SCALES.indexOf(level);
    const slot = byLevel >= 0 ? byLevel : index;
    if (slot < 0 || slot > 3) return;
    next[slot] = readMix(Object.assign({}, next[slot], preset));
  });
  return next;
}
async function importConfig(file) {
  let doc;
  try { doc = JSON.parse(await file.text()); } catch (e) { throw new Error(tr("badBackup")); }
  if (!doc || doc.format !== "tallighty-config" || Number(doc.version) !== 1) {
    throw new Error(tr("badBackup"));
  }
  const wifi = doc.wifi || {};
  const server = doc.server || {};
  STATE.ssid = String(wifi.ssid || "").trim();
  STATE.wifiPass = String(wifi.pass || "");
  STATE.server = String(server.ip || "").trim();
  const presets = readPresets(doc);
  STATE.presets = presets || defaultPresets();
  brightnessPreset = 2;
  presetSaveArmed = -1;
  presetPrimed = -1;
  applyStateToForm();
}
function resetConfigForm() {
  STATE = factoryState();
  brightnessPreset = 2;
  presetSaveArmed = -1;
  presetPrimed = -1;
  $("setupImport").value = "";
  $("setupImportName").textContent = "";
  applyStateToForm();
  setStatus(tr("resetDone"), false);
}
const bindBrightPill = wrap => {
  const input = wrap.querySelector("input[type=range]");
  let dragging = false;
  const setFromY = y => {
    const box = wrap.getBoundingClientRect();
    const t = Math.min(1, Math.max(0, 1 - (y - box.top) / box.height));
    const value = Math.round(t * 100);
    if (+input.value !== value) {
      input.value = value;
      input.dispatchEvent(new Event("input", { bubbles: true }));
    }
  };
  wrap.addEventListener("pointerdown", event => {
    dragging = true;
    wrap.setPointerCapture(event.pointerId);
    setFromY(event.clientY);
  });
  wrap.addEventListener("pointermove", event => { if (dragging) setFromY(event.clientY); });
  const end = () => { dragging = false; };
  wrap.addEventListener("pointerup", end);
  wrap.addEventListener("pointercancel", end);
  wrap.addEventListener("keydown", event => {
    let value = +input.value;
    if (event.key === "ArrowUp" || event.key === "ArrowRight") value += 5;
    else if (event.key === "ArrowDown" || event.key === "ArrowLeft") value -= 5;
    else return;
    event.preventDefault();
    input.value = Math.min(100, Math.max(0, value));
    input.dispatchEvent(new Event("input", { bubbles: true }));
  });
  wrap.tabIndex = 0;
};

["camTextBrightPill", "camBgBrightPill", "talTextBrightPill", "talBgBrightPill"].forEach(id => bindBrightPill($(id)));
$("language").onchange = () => { lang = $("language").value; applyLang(); };
const systemTheme = () => (window.matchMedia && window.matchMedia("(prefers-color-scheme: light)").matches) ? "light" : "dark";
const applyTheme = (theme, persist) => {
  document.documentElement.setAttribute("data-theme", theme);
  if (persist) try { localStorage.setItem("tl-theme", theme); } catch (e) {}
};
try {
  const stored = localStorage.getItem("tl-theme") || "";
  applyTheme(stored === "light" || stored === "dark" ? stored : systemTheme(), false);
} catch (e) { applyTheme(systemTheme(), false); }
$("themeToggle").onclick = () => {
  const current = document.documentElement.getAttribute("data-theme") || systemTheme();
  applyTheme(current === "light" ? "dark" : "light", true);
};
if (window.matchMedia) {
  window.matchMedia("(prefers-color-scheme: light)").addEventListener("change", event => {
    try { if (localStorage.getItem("tl-theme")) return; } catch (e) {}
    applyTheme(event.matches ? "light" : "dark", false);
  });
}

$("setupImportPick").onclick = () => $("setupImport").click();
$("setupImport").addEventListener("change", async () => {
  const file = $("setupImport").files && $("setupImport").files[0];
  $("setupImportName").textContent = file ? file.name : "";
  if (!file) return;
  try {
    await importConfig(file);
    setStatus(tr("imported"), false);
  } catch (e) {
    setStatus(e.message || tr("badBackup"), true);
  }
});
$("exportBackup").onclick = downloadConfig;
$("resetConfig").onclick = resetConfigForm;
document.querySelectorAll("#brightnessPresets [data-preset]").forEach(button => {
  button.onclick = () => {
    const index = Number(button.dataset.preset);
    if (presetSaveArmed === index) { saveArmedPreset(index); return; }
    if (presetPrimed === index && brightnessPreset === index) {
      presetSaveArmed = index;
      updatePresetButtons();
      return;
    }
    recallPreset(index);
  };
});
$("configForm").addEventListener("input", event => {
  if (MIX_KEYS.includes(event.target.id)) updateBrightnessOutputs();
  readFormIntoState();
});

applyStateToForm();
applyLang();
