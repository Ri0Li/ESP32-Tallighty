const THEME_KEY = "tallighty-config:theme";
const LANG_KEY = "tallighty-config:lang";

const I18N = {
  en: {
    title: "ESP32 Tallighty Setup",
    language: "Language",
    themeToggle: "Theme",
    aboutTitle: "About",
    aboutHint:
      "Simulates the device setup portal in your browser: same sections and controls, including fill light, backed by tallighty-config JSON. No firmware flashing, no ESP network calls.",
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
    textBrightness: "Aa",
    backgroundBrightness: "Bg",
    brightnessTitle: "Brightness",
    brightnessTest: "Test pattern",
    brightnessWebHint: "Live LED preview is only available on the device captive portal.",
    cameraFace: "Operator",
    talentFace: "Talent",
    rotateLeft: "Left",
    rotateRight: "Right",
    resetRotation: "Reset",
    swapScreens: "Flip",
    wifiSsid: "Wi‑Fi SSID",
    wifiPass: "Wi‑Fi password",
    hotspotPass: "Hotspot password",
    server: "Server",
    camera: "Camera",
    rotation: "Rotation",
    screenSwap: "Screens swapped",
    hideCam: "Hide camera #",
    advancedCam: "Advanced camera",
    yes: "Yes",
    no: "No",
    notSet: "—",
    cameraDown: "Decrease camera number",
    cameraUp: "Increase camera number",
    fillTitle: "Fill light",
    fillModeDeviceHint:
      "Hold SET on the device for about 5 seconds to switch Fill light and Tally. This page does not switch mode.",
    fillFacesHint: "Tap a side on or off. Brightness is shared.",
    fillFaces: "Lit faces",
    fillFaceOperator: "Operator",
    fillFaceTalent: "Talent",
    fillFaceBoth: "Both",
    fillFaceOff: "Off",
    fillMode: "Mode",
    fillModeColour: "Colour",
    fillModeFx: "FX",
    fillColour: "Colour",
    fillHue: "Hue",
    fillSaturation: "Saturation",
    fillLightness: "Lightness",
    fillColourPreview: "Colour preview",
    colourSpace: "Colour space",
    colourSpaceHsl: "HSL",
    colourSpaceRgb: "RGB",
    fillRed: "Red",
    fillGreen: "Green",
    fillBlue: "Blue",
    fillBrightness: "Brightness",
    fillFx: "Effect",
    fillFxSpeed: "FX speed",
    fillFxBreathe: "Breathe",
    fillFxColourWash: "Colour wash",
    fillFxStrobe: "Strobe",
    fillFxPulse: "Pulse",
    fillFxLightning: "Lightning",
    fillFxFire: "Fire",
    fillFxCandle: "Candle",
    fillFxPaparazzi: "Paparazzi",
    fillFxPolice: "Police",
    fillFxAmbulance: "Ambulance",
  },
  zh: {
    title: "ESP32 Tallighty Setup",
    language: "語言",
    themeToggle: "主題",
    aboutTitle: "說明",
    aboutHint:
      "在瀏覽器模擬裝置設定 portal：相同版面與欄位（含補光燈），以 tallighty-config JSON 儲存。不燒錄韌體、不連線 ESP。",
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
    textBrightness: "Aa",
    backgroundBrightness: "底",
    brightnessTitle: "亮度",
    brightnessTest: "測試圖案",
    brightnessWebHint: "即時 LED 預覽僅在裝置 captive portal 可用。",
    cameraFace: "操作員",
    talentFace: "人才面",
    rotateLeft: "左",
    rotateRight: "右",
    resetRotation: "重設",
    swapScreens: "調轉",
    wifiSsid: "Wi‑Fi 名稱",
    wifiPass: "Wi‑Fi 密碼",
    hotspotPass: "熱點密碼",
    server: "伺服器",
    camera: "攝影機",
    rotation: "旋轉",
    screenSwap: "螢幕對調",
    hideCam: "隱藏機位",
    advancedCam: "進階機位",
    yes: "是",
    no: "否",
    notSet: "—",
    cameraDown: "減少機號",
    cameraUp: "增加機號",
    fillTitle: "補光燈",
    fillModeDeviceHint: "機身按住 SET 約 5 秒切換補光燈與 Tally。此頁不會切換模式。",
    fillFacesHint: "撳選邊面。兩面共用亮度。",
    fillFaces: "點亮",
    fillFaceOperator: "操作員",
    fillFaceTalent: "人才面",
    fillFaceBoth: "兩面",
    fillFaceOff: "關",
    fillMode: "模式",
    fillModeColour: "顏色",
    fillModeFx: "效果",
    fillColour: "顏色",
    fillHue: "色調",
    fillSaturation: "飽和度",
    fillLightness: "明度",
    fillColourPreview: "顏色預覽",
    colourSpace: "色彩空間",
    colourSpaceHsl: "HSL",
    colourSpaceRgb: "RGB",
    fillRed: "紅",
    fillGreen: "綠",
    fillBlue: "藍",
    fillBrightness: "亮度",
    fillFx: "效果",
    fillFxSpeed: "效果速度",
    fillFxBreathe: "呼吸",
    fillFxColourWash: "幻彩",
    fillFxStrobe: "頻閃",
    fillFxPulse: "脈搏",
    fillFxLightning: "閃電",
    fillFxFire: "火焰",
    fillFxCandle: "蠟燭",
    fillFxPaparazzi: "狗仔閃光",
    fillFxPolice: "警燈",
    fillFxAmbulance: "救護",
  },
};

const FILL_FX_KEYS = [
  "fillFxBreathe",
  "fillFxColourWash",
  "fillFxStrobe",
  "fillFxPulse",
  "fillFxLightning",
  "fillFxFire",
  "fillFxCandle",
  "fillFxPaparazzi",
  "fillFxPolice",
  "fillFxAmbulance",
];
const FILL_PRESET_RGB = [
  [255, 255, 255],
  [255, 180, 80],
  [255, 0, 0],
  [255, 96, 0],
  [255, 220, 0],
  [0, 255, 0],
  [0, 220, 255],
  [0, 64, 255],
  [255, 0, 220],
];
const FILL_HSL_IDS = ["fillHue", "fillSat", "fillLight"];
const FILL_RGB_IDS = ["fillRed", "fillGreen", "fillBlue"];
let colourSpace = "hsl";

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
    if (!key) return;
    if (el.tagName === "OPTION") {
      el.textContent = tr(key);
      return;
    }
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
  populateFillSelects();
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
      brightness: 100,
      faces: 2,
      mode: 0,
      colour: 0,
      rgb: { r: 255, g: 255, b: 255 },
      fx: 0,
      fxSpeed: 50,
    },
  };
}

function clampInt(value, min, max, fallback) {
  if (value == null || value === "") return fallback;
  const n = Number(value);
  if (!Number.isFinite(n)) return fallback;
  return Math.min(max, Math.max(min, Math.round(n)));
}

function modIndex(value, count, fallback) {
  if (value == null || value === "") return fallback;
  const n = Number(value);
  if (!Number.isFinite(n)) return fallback;
  return ((Math.trunc(n) % count) + count) % count;
}

function ensureFill(fill) {
  fill.brightness = clampInt(fill.brightness, 0, 100, 100);
  fill.faces = clampInt(fill.faces, 0, 3, 2);
  fill.mode = Number(fill.mode) === 1 ? 1 : 0;
  fill.colour = modIndex(fill.colour, FILL_PRESET_RGB.length, 0);
  fill.fx = modIndex(fill.fx, FILL_FX_KEYS.length, 0);
  fill.fxSpeed = clampInt(fill.fxSpeed, 0, 100, 50);
  const preset = FILL_PRESET_RGB[fill.colour];
  if (!fill.rgb || typeof fill.rgb !== "object") {
    fill.rgb = { r: preset[0], g: preset[1], b: preset[2] };
  } else {
    fill.rgb = {
      r: clampInt(fill.rgb.r, 0, 255, 255),
      g: clampInt(fill.rgb.g, 0, 255, 255),
      b: clampInt(fill.rgb.b, 0, 255, 255),
    };
  }
  return fill;
}

function normalizeConfig(cfg) {
  if (!cfg || typeof cfg !== "object") return defaultConfig();
  cfg.format = "tallighty-config";
  cfg.version = cfg.version ?? 1;
  cfg.wifi = cfg.wifi && typeof cfg.wifi === "object" ? cfg.wifi : {};
  cfg.hotspot = cfg.hotspot && typeof cfg.hotspot === "object" ? cfg.hotspot : {};
  cfg.server = cfg.server && typeof cfg.server === "object" ? cfg.server : {};
  cfg.display = cfg.display && typeof cfg.display === "object" ? cfg.display : {};
  cfg.fill = ensureFill(cfg.fill && typeof cfg.fill === "object" ? cfg.fill : {});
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
}

function hslToRgb(h, s, l) {
  h = ((h % 360) + 360) % 360;
  s /= 100;
  l /= 100;
  const c = (1 - Math.abs(2 * l - 1)) * s;
  const x = c * (1 - Math.abs((h / 60) % 2 - 1));
  const m = l - c / 2;
  let r = 0;
  let g = 0;
  let b = 0;
  if (h < 60) [r, g, b] = [c, x, 0];
  else if (h < 120) [r, g, b] = [x, c, 0];
  else if (h < 180) [r, g, b] = [0, c, x];
  else if (h < 240) [r, g, b] = [0, x, c];
  else if (h < 300) [r, g, b] = [x, 0, c];
  else [r, g, b] = [c, 0, x];
  return [Math.round((r + m) * 255), Math.round((g + m) * 255), Math.round((b + m) * 255)];
}

function rgbToHsl(r, g, b) {
  r /= 255;
  g /= 255;
  b /= 255;
  const max = Math.max(r, g, b);
  const min = Math.min(r, g, b);
  const d = max - min;
  let h = 0;
  let s = 0;
  const l = (max + min) / 2;
  if (d > 0) {
    s = d / (1 - Math.abs(2 * l - 1));
    switch (max) {
      case r:
        h = ((g - b) / d + (g < b ? 6 : 0)) * 60;
        break;
      case g:
        h = ((b - r) / d + 2) * 60;
        break;
      default:
        h = ((r - g) / d + 4) * 60;
        break;
    }
  }
  return [Math.round(h), Math.round(s * 100), Math.round(l * 100)];
}

function faceMaskFromToggles(opOn, talOn) {
  if (opOn && talOn) return 2;
  if (opOn) return 0;
  if (talOn) return 1;
  return 3;
}

function togglesFromFaceMask(mask) {
  switch (+mask) {
    case 0:
      return { op: true, tal: false };
    case 1:
      return { op: false, tal: true };
    case 3:
      return { op: false, tal: false };
    default:
      return { op: true, tal: true };
  }
}

function syncFillFaceToggles() {
  const { op, tal } = togglesFromFaceMask($("fillFaces").value);
  const opBtn = $("fillFaceOp");
  const talBtn = $("fillFaceTalentBtn");
  opBtn.classList.toggle("on", op);
  talBtn.classList.toggle("on", tal);
  opBtn.setAttribute("aria-pressed", op ? "true" : "false");
  talBtn.setAttribute("aria-pressed", tal ? "true" : "false");
}

function syncFillModeUi() {
  const fx = $("fillMode").value === "1";
  $("fillColourSection").hidden = fx;
  $("fillFxSection").hidden = !fx;
  // Colour mode only hides FX. Disabled fields would be omitted from a device
  // POST, and the firmware rejects a fill save without fill_fx and fill_fx_speed.
}

function syncColourSpaceUi() {
  const rgb = colourSpace === "rgb";
  $("hslRows").hidden = rgb;
  $("rgbRows").hidden = !rgb;
  $("colourSpaceHsl").classList.toggle("on", !rgb);
  $("colourSpaceRgb").classList.toggle("on", rgb);
  $("colourSpaceHsl").setAttribute("aria-pressed", rgb ? "false" : "true");
  $("colourSpaceRgb").setAttribute("aria-pressed", rgb ? "true" : "false");
}

function renderColourSwatch(r, g, b, h, s, l) {
  $("fillColourSwatch").style.background = `rgb(${r}, ${g}, ${b})`;
  $("fillColourRgb").textContent = `RGB ${r} · ${g} · ${b}`;
  $("fillHueValue").textContent = `${h}°`;
  $("fillSatValue").textContent = `${s}%`;
  $("fillLightValue").textContent = `${l}%`;
  $("fillRedValue").textContent = String(r);
  $("fillGreenValue").textContent = String(g);
  $("fillBlueValue").textContent = String(b);
  $("fillSat").style.setProperty("--hsl-track", `linear-gradient(to right, hsl(${h}, 0%, ${l}%), hsl(${h}, 100%, ${l}%))`);
  $("fillLight").style.setProperty("--hsl-track", `linear-gradient(to right, #000, hsl(${h}, ${s}%, 50%), #fff)`);
  $("fillRed").style.setProperty("--hsl-track", `linear-gradient(to right, rgb(0,${g},${b}), rgb(255,${g},${b}))`);
  $("fillGreen").style.setProperty("--hsl-track", `linear-gradient(to right, rgb(${r},0,${b}), rgb(${r},255,${b}))`);
  $("fillBlue").style.setProperty("--hsl-track", `linear-gradient(to right, rgb(${r},${g},0), rgb(${r},${g},255))`);
}

function paintFillColour(r, g, b) {
  const [h, s, l] = rgbToHsl(r, g, b);
  $("fillRgbR").value = r;
  $("fillRgbG").value = g;
  $("fillRgbB").value = b;
  $("fillRed").value = r;
  $("fillGreen").value = g;
  $("fillBlue").value = b;
  $("fillHue").value = h;
  $("fillSat").value = s;
  $("fillLight").value = l;
  renderColourSwatch(r, g, b, h, s, l);
}

function updateColourUi() {
  let h;
  let s;
  let l;
  let r;
  let g;
  let b;
  if (colourSpace === "rgb") {
    r = +$("fillRed").value;
    g = +$("fillGreen").value;
    b = +$("fillBlue").value;
    [h, s, l] = rgbToHsl(r, g, b);
    $("fillHue").value = h;
    $("fillSat").value = s;
    $("fillLight").value = l;
  } else {
    h = +$("fillHue").value;
    s = +$("fillSat").value;
    l = +$("fillLight").value;
    [r, g, b] = hslToRgb(h, s, l);
    $("fillRed").value = r;
    $("fillGreen").value = g;
    $("fillBlue").value = b;
  }
  $("fillRgbR").value = r;
  $("fillRgbG").value = g;
  $("fillRgbB").value = b;
  renderColourSwatch(r, g, b, h, s, l);
}

function updateFillOutputs() {
  $("fillBrightnessValue").textContent = `${$("fillBrightness").value}%`;
  $("fillFxSpeedValue").textContent = `${$("fillFxSpeed").value}%`;
}

function populateFillSelects() {
  const fx = $("fillFx");
  if (!fx) return;
  const fv = fx.value || "0";
  fx.replaceChildren();
  FILL_FX_KEYS.forEach((key, i) => {
    const option = document.createElement("option");
    option.value = String(i);
    option.dataset.i = key;
    option.textContent = tr(key);
    fx.appendChild(option);
  });
  fx.value = FILL_FX_KEYS[Number(fv)] ? fv : "0";
}

function fillFaceLabel(mask) {
  switch (Number(mask)) {
    case 0:
      return tr("fillFaceOperator");
    case 1:
      return tr("fillFaceTalent");
    case 3:
      return tr("fillFaceOff");
    default:
      return tr("fillFaceBoth");
  }
}

function configToForm() {
  formSyncPause++;
  const cfg = normalizeConfig(currentConfig);
  const d = cfg.display;
  $("ssid").value = cfg.wifi.ssid || "";
  $("wifiPass").value = cfg.wifi.pass || "";
  $("apPass").value = cfg.hotspot.pass || "";
  $("serverHost").value = cfg.server.ip || "";

  $("camera").value = String(d.camera ?? 1);
  $("advancedCameraCheck").checked = !!d.advancedCamera;
  $("hideCameraNumberCheck").checked = !!d.hideCameraNumber || !!d.advancedCamera;
  syncCameraFlags();

  $("camTextBrightness").value = String(d.camTextBrightness ?? 5);
  $("camBgBrightness").value = String(d.camBgBrightness ?? 5);
  $("talTextBrightness").value = String(d.talTextBrightness ?? 5);
  $("talBgBrightness").value = String(d.talBgBrightness ?? 5);

  $("rotation").value = String(d.rotation ?? 0);
  $("screenSwap").value = d.screenSwap ? "1" : "0";
  updateScreenSwapButton();

  const fill = cfg.fill;
  $("fillBrightness").value = String(fill.brightness);
  $("fillFaces").value = String(fill.faces);
  syncFillFaceToggles();
  $("fillMode").value = String(fill.mode);
  $("fillFx").value = String(fill.fx);
  $("fillFxSpeed").value = String(fill.fxSpeed);
  paintFillColour(fill.rgb.r, fill.rgb.g, fill.rgb.b);
  syncFillModeUi();
  syncColourSpaceUi();
  updateFillOutputs();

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

  const fill = cfg.fill;
  fill.brightness = clampInt($("fillBrightness").value, 0, 100, 100);
  fill.faces = clampInt($("fillFaces").value, 0, 3, 2);
  fill.mode = $("fillMode").value === "1" ? 1 : 0;
  fill.colour = modIndex(fill.colour, FILL_PRESET_RGB.length, 0);
  fill.fx = clampInt($("fillFx").value, 0, FILL_FX_KEYS.length - 1, 0);
  fill.fxSpeed = clampInt($("fillFxSpeed").value, 0, 100, 50);
  fill.rgb = {
    r: clampInt($("fillRgbR").value, 0, 255, 255),
    g: clampInt($("fillRgbG").value, 0, 255, 255),
    b: clampInt($("fillRgbB").value, 0, 255, 255),
  };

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
  const rgb = fill.rgb || {};
  const fxName = tr(FILL_FX_KEYS[Number(fill.fx)] || FILL_FX_KEYS[0]);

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
    [tr("fillBrightness"), fill.brightness != null ? `${fill.brightness}%` : tr("notSet")],
    [tr("fillFaces"), fill.faces != null ? fillFaceLabel(fill.faces) : tr("notSet")],
    [tr("fillMode"), Number(fill.mode) === 1 ? tr("fillModeFx") : tr("fillModeColour")],
    [tr("fillColour"), rgb.r != null ? `${rgb.r} · ${rgb.g} · ${rgb.b}` : tr("notSet")],
    [tr("fillFx"), fxName],
    [tr("fillFxSpeed"), fill.fxSpeed != null ? `${fill.fxSpeed}%` : tr("notSet")],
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
    const id = e.target.id;
    if (FILL_HSL_IDS.includes(id) || FILL_RGB_IDS.includes(id)) {
      if (FILL_RGB_IDS.includes(id)) colourSpace = "rgb";
      if (FILL_HSL_IDS.includes(id)) colourSpace = "hsl";
      updateColourUi();
    } else if (id === "fillBrightness" || id === "fillFxSpeed") {
      updateFillOutputs();
    } else if (e.target.matches('input[type="range"]')) {
      updateBrightnessOutputs();
    }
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
  $("fillForm").addEventListener("submit", (e) => e.preventDefault());

  const toggleFillFace = (which) => {
    const opBtn = $("fillFaceOp");
    const talBtn = $("fillFaceTalentBtn");
    const opOn = which === "op" ? !opBtn.classList.contains("on") : opBtn.classList.contains("on");
    const talOn = which === "tal" ? !talBtn.classList.contains("on") : talBtn.classList.contains("on");
    $("fillFaces").value = String(faceMaskFromToggles(opOn, talOn));
    syncFillFaceToggles();
    syncFormToConfig();
  };
  $("fillFaceOp").addEventListener("click", (e) => {
    e.preventDefault();
    toggleFillFace("op");
  });
  $("fillFaceTalentBtn").addEventListener("click", (e) => {
    e.preventDefault();
    toggleFillFace("tal");
  });
  $("colourSpaceHsl").addEventListener("click", (e) => {
    e.preventDefault();
    colourSpace = "hsl";
    syncColourSpaceUi();
  });
  $("colourSpaceRgb").addEventListener("click", (e) => {
    e.preventDefault();
    colourSpace = "rgb";
    syncColourSpaceUi();
  });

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
initFormHandlers();
applyI18n();
setConfig(defaultConfig(), null);