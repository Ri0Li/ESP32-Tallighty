const $ = id => document.getElementById(id);
const SCALES = [30, 60, 100];
const T = {
  zh: {
    tagline: "設定檔", theme: "外觀", fileTitle: "設定檔",
    fileHint: "在瀏覽器裡編輯從燈匯出的設定。這裡不會燒錄，也不會連上燈。",
    importFile: "匯入", newConfig: "新設定", exportJson: "匯出",
    showSecrets: "顯示 Wi-Fi 密碼", linkTitle: "Wi-Fi 與 Tally 主機",
    wifiName: "Wi-Fi 名稱", wifiPassword: "Wi-Fi 密碼", serverLabel: "Tally 主機位址",
    cameraTitle: "機號", showNumber: "顯示機號", brightnessTitle: "亮度",
    brightnessHint: "三檔共用同一組比例。滑桿是最亮那一檔。操作面比演出面暗，數字比底色亮。",
    presetLow: "暗", presetMid: "中", presetHigh: "亮",
    opText: "操作面數字", opBg: "操作面底色", talentText: "演出面數字", talentBg: "演出面底色",
    pictureTitle: "畫面方向", turnLeft: "向左轉", turnRight: "向右轉", swap: "對調兩面",
    resetPicture: "回復", advanced: "進階", hotspotName: "熱點名稱",
    importNameHint: "燈在匯入時會略過熱點名稱，所以複製設定不會讓每盞燈變成同一個名字。",
    summaryTitle: "目前內容", rawTitle: "原始 JSON", applyRaw: "套用 JSON",
    footer: "這個網站只編輯設定檔。", chooseFile: "選擇檔案",
    wifi: "Wi-Fi", server: "Tally 主機", camera: "機號", preset: "亮度",
    hotspot: "熱點名稱", hidden: "隱藏機號", swapped: "已對調",
    loaded: "已讀取", created: "已建立新設定", exported: "已匯出", invalid: "這不是 Tallighty 的設定檔",
    notSet: "—"
  },
  en: {
    tagline: "Settings file", theme: "Theme", fileTitle: "Settings file",
    fileHint: "Edit a file exported from a light. This page does not flash anything and does not connect to a light.",
    importFile: "Import", newConfig: "New file", exportJson: "Export",
    showSecrets: "Show Wi-Fi password", linkTitle: "Wi-Fi and Tally host",
    wifiName: "Wi-Fi name", wifiPassword: "Wi-Fi password", serverLabel: "Tally host address",
    cameraTitle: "Camera", showNumber: "Show camera number", brightnessTitle: "Brightness",
    brightnessHint: "Three levels share one mix. Sliders set the brightest level. The operator side stays dimmer than the talent side, and the number stays brighter than the background.",
    presetLow: "Low", presetMid: "Mid", presetHigh: "High",
    opText: "Operator number", opBg: "Operator background", talentText: "Talent number", talentBg: "Talent background",
    pictureTitle: "Picture direction", turnLeft: "Turn left", turnRight: "Turn right", swap: "Swap sides",
    resetPicture: "Reset", advanced: "Advanced", hotspotName: "Hotspot name",
    importNameHint: "A light ignores the hotspot name on import, so copying a file does not make every unit identical.",
    summaryTitle: "Contents", rawTitle: "Raw JSON", applyRaw: "Apply JSON",
    footer: "This site only edits a settings file.", chooseFile: "Choose a file",
    wifi: "Wi-Fi", server: "Tally host", camera: "Camera", preset: "Brightness",
    hotspot: "Hotspot name", hidden: "Number hidden", swapped: "Sides swapped",
    loaded: "Loaded", created: "New file ready", exported: "Exported", invalid: "This is not a Tallighty settings file",
    notSet: "—"
  }
};
let lang = "zh";
try {
  const saved = localStorage.getItem("tl-lang");
  if (saved === "en" || saved === "zh") lang = saved;
} catch (e) {}
const tr = key => (T[lang] && T[lang][key]) || T.en[key] || key;
let config = null;
let showSecret = false;

function clamp(value, min, max, fallback) {
  const number = Number(value);
  if (!Number.isFinite(number)) return fallback;
  return Math.min(max, Math.max(min, Math.round(number)));
}
function blank() {
  return {
    format: "tallighty-config",
    version: 2,
    wifi: { ssid: "", pass: "" },
    hotspot: { ssid: "" },
    server: { ip: "" },
    display: {
      camera: 1,
      camTextBrightness: 40,
      camBgBrightness: 15,
      talTextBrightness: 75,
      talBgBrightness: 32,
      brightnessPreset: 1,
      rotation: 0,
      screenSwap: false,
      hideCameraNumber: false
    }
  };
}
function normalize(input) {
  if (!input || input.format !== "tallighty-config") throw new Error(tr("invalid"));
  const version = Number(input.version || 1);
  if (version < 1 || version > 2) throw new Error(tr("invalid"));
  const next = blank();
  const wifi = input.wifi || {};
  const display = input.display || {};
  const hotspot = input.hotspot || {};
  next.wifi.ssid = String(wifi.ssid || "").slice(0, 32);
  next.wifi.pass = String(wifi.pass || "").slice(0, 63);
  next.server.ip = String((input.server && input.server.ip) || "").slice(0, 253);
  next.hotspot.ssid = String(hotspot.ssid || "").slice(0, 32);
  next.display.camera = clamp(display.camera, 1, 9, 1);
  next.display.camTextBrightness = clamp(display.camTextBrightness, 0, 100, 40);
  next.display.camBgBrightness = clamp(display.camBgBrightness, 0, 100, 15);
  next.display.talTextBrightness = clamp(display.talTextBrightness, 0, 100, 75);
  next.display.talBgBrightness = clamp(display.talBgBrightness, 0, 100, 32);
  next.display.brightnessPreset = clamp(display.brightnessPreset, 0, 2, version >= 2 ? 1 : 2);
  next.display.rotation = clamp(display.rotation, 0, 3, 0);
  next.display.screenSwap = !!display.screenSwap;
  next.display.hideCameraNumber = !!display.hideCameraNumber;
  return next;
}
function applyLang() {
  document.documentElement.lang = lang === "zh" ? "zh-Hant" : "en";
  document.querySelectorAll("[data-i]").forEach(el => { el.textContent = tr(el.dataset.i); });
  $("language").value = lang;
  try { localStorage.setItem("tl-lang", lang); } catch (e) {}
  buildPresets();
  render();
}
function buildPresets() {
  const root = $("presets");
  if (!root) return;
  root.innerHTML = "";
  [tr("presetLow"), tr("presetMid"), tr("presetHigh")].forEach((label, index) => {
    const button = document.createElement("button");
    button.type = "button";
    button.className = "choice";
    button.dataset.preset = String(index);
    button.innerHTML = `${label}<small>${SCALES[index]}%</small>`;
    button.addEventListener("click", () => {
      if (!config) return;
      config.display.brightnessPreset = index;
      render();
    });
    root.appendChild(button);
  });
  const sliders = $("sliders");
  sliders.innerHTML = "";
  [
    ["camTextBrightness", "opText"],
    ["camBgBrightness", "opBg"],
    ["talTextBrightness", "talentText"],
    ["talBgBrightness", "talentBg"]
  ].forEach(([key, label]) => {
    const wrap = document.createElement("label");
    wrap.className = "field";
    wrap.innerHTML = `<span class="slider-label"><span>${tr(label)}</span><output id="out-${key}">0%</output></span><input id="slider-${key}" type="range" min="0" max="100">`;
    sliders.appendChild(wrap);
    wrap.querySelector("input").addEventListener("input", event => {
      if (!config) return;
      config.display[key] = clamp(event.target.value, 0, 100, 0);
      render();
    });
  });
}
function readForm() {
  if (!config) return;
  config.wifi.ssid = $("ssid").value;
  config.wifi.pass = $("wifiPass").value;
  config.server.ip = $("serverHost").value;
  config.hotspot.ssid = $("apName").value;
  config.display.camera = clamp($("camera").value, 1, 9, 1);
  config.display.hideCameraNumber = !$("showNumber").checked;
}
function render() {
  if (!config) return;
  const display = config.display;
  $("ssid").value = config.wifi.ssid;
  $("wifiPass").value = config.wifi.pass;
  $("wifiPass").type = showSecret ? "text" : "password";
  $("serverHost").value = config.server.ip;
  $("apName").value = config.hotspot.ssid;
  $("camera").value = display.camera;
  $("showNumber").checked = !display.hideCameraNumber;
  ["camTextBrightness", "camBgBrightness", "talTextBrightness", "talBgBrightness"].forEach(key => {
    const input = $("slider-" + key);
    if (!input) return;
    input.value = display[key];
    $("out-" + key).textContent = display[key] + "%";
  });
  document.querySelectorAll("#presets .choice").forEach(button => {
    button.classList.toggle("on", Number(button.dataset.preset) === display.brightnessPreset);
  });
  const secret = showSecret ? config.wifi.pass || tr("notSet") : (config.wifi.pass ? "••••" : tr("notSet"));
  const rows = [
    [tr("wifi"), config.wifi.ssid || tr("notSet")],
    [tr("wifiPassword"), secret],
    [tr("server"), config.server.ip || tr("notSet")],
    [tr("camera"), String(display.camera)],
    [tr("preset"), `${[tr("presetLow"), tr("presetMid"), tr("presetHigh")][display.brightnessPreset]} ${SCALES[display.brightnessPreset]}%`],
    [tr("hotspot"), config.hotspot.ssid || tr("notSet")],
    [tr("hidden"), display.hideCameraNumber ? "✓" : "—"],
    [tr("swapped"), display.screenSwap ? "✓" : "—"]
  ];
  $("summary").innerHTML = rows.map(([name, value]) => `<li><span>${name}</span><span>${value}</span></li>`).join("");
  if (document.activeElement !== $("rawJson")) $("rawJson").value = JSON.stringify(config, null, 2);
  $("settingsPanel").classList.remove("hidden");
}
function setStatus(text, bad) {
  $("statusLine").textContent = text || "";
  $("statusLine").classList.toggle("bad", !!bad);
}
function load(next, message) {
  config = normalize(next);
  render();
  setStatus(message || tr("loaded"), false);
}

$("language").value = lang;
$("language").onchange = () => { lang = $("language").value; applyLang(); };
$("themeToggle").onclick = () => {
  const next = document.documentElement.getAttribute("data-theme") === "dark" ? "light" : "dark";
  document.documentElement.setAttribute("data-theme", next);
  try { localStorage.setItem("tl-theme", next); } catch (e) {}
};
try {
  const theme = localStorage.getItem("tl-theme");
  if (theme === "light" || theme === "dark") document.documentElement.setAttribute("data-theme", theme);
} catch (e) {}
["ssid", "wifiPass", "serverHost", "apName", "camera"].forEach(id => {
  $(id).addEventListener("input", () => { readForm(); render(); });
});
$("showNumber").onchange = () => { readForm(); render(); };
$("cameraDown").onclick = () => { if (!config) return; config.display.camera = Math.max(1, config.display.camera - 1); render(); };
$("cameraUp").onclick = () => { if (!config) return; config.display.camera = Math.min(9, config.display.camera + 1); render(); };
$("rotateLeft").onclick = () => { if (!config) return; config.display.rotation = (config.display.rotation + 3) % 4; render(); };
$("rotateRight").onclick = () => { if (!config) return; config.display.rotation = (config.display.rotation + 1) % 4; render(); };
$("swapScreens").onclick = () => { if (!config) return; config.display.screenSwap = !config.display.screenSwap; render(); };
$("resetRotation").onclick = () => { if (!config) return; config.display.rotation = 0; config.display.screenSwap = false; render(); };
$("showSecrets").onchange = () => { showSecret = $("showSecrets").checked; render(); };
$("newConfigBtn").onclick = () => load(blank(), tr("created"));
$("configFile").addEventListener("change", () => {
  const file = $("configFile").files[0];
  $("configFileName").textContent = file ? file.name : "";
});
$("loadFileBtn").onclick = async () => {
  const file = $("configFile").files[0];
  if (!file) return;
  try { load(JSON.parse(await file.text())); }
  catch (e) { setStatus(e.message || tr("invalid"), true); }
};
$("exportBtn").onclick = () => {
  if (!config) return;
  readForm();
  const blob = new Blob([JSON.stringify(config, null, 2)], { type: "application/json" });
  const link = document.createElement("a");
  link.href = URL.createObjectURL(blob);
  link.download = "tallighty-config.json";
  link.click();
  setStatus(tr("exported"), false);
};
$("applyRaw").onclick = () => {
  try { load(JSON.parse($("rawJson").value)); }
  catch (e) { setStatus(e.message || tr("invalid"), true); }
};
buildPresets();
applyLang();
