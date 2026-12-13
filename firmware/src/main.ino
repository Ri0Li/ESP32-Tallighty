#include <Arduino.h>
#include <WiFi.h>
#include <SocketIOclient.h>
#include <ArduinoJson.h>
#include <Preferences.h>
#include <Adafruit_GFX.h>
#include <Adafruit_NeoMatrix.h>
#include <Adafruit_NeoPixel.h>
#include <WebServer.h>
#include <DNSServer.h>
#include <LittleFS.h>
#include <Update.h>

#ifndef FIRMWARE_VERSION
#define FIRMWARE_VERSION "1.1.0"
#endif

#define PIN_BUTTON_UP   0
#define PIN_BUTTON_SET  1
#define PIN_BUTTON_DOWN 3
#define DATA_PIN_CAMERA 21
#define DATA_PIN_TALENT 20
#define AP_SSID_PREFIX "Tallighty-Setup-"
// Pre-MAC-suffix units stored this fixed SoftAP password in NVS.
#define AP_PASSWORD_LEGACY_DEFAULT "13051368"
// Two 8x8 panels, back-to-back, standing upright. r=0 → both GFX 0.
// Portal rotate uses +r on camera and -r on talent so the sandwich keeps
// one shared physical bottom (CW on the front is CCW on the back).
#define MATRIX_NATIVE_ROTATION 0
#define DEFAULT_CAMERA_ROTATION 0
// SoftAP always uses the classic captive-portal address.
static const IPAddress AP_IP(192, 168, 4, 1);
static const IPAddress AP_GW(192, 168, 4, 1);
static const IPAddress AP_MASK(255, 255, 255, 0);
// SoftAP SSID / STA hostname share a 6-digit eFuse MAC suffix.
// Default SoftAP password is "ts" + those digits (8 chars for WPA2).
String ap_id_suffix;
String ap_ssid;
String ap_password;
String device_hostname;

Adafruit_NeoMatrix matrixCamera = Adafruit_NeoMatrix(8, 8, DATA_PIN_CAMERA,
  NEO_MATRIX_TOP     + NEO_MATRIX_RIGHT +
  NEO_MATRIX_COLUMNS + NEO_MATRIX_PROGRESSIVE,
  NEO_GRB            + NEO_KHZ800);
Adafruit_NeoMatrix matrixTalent = Adafruit_NeoMatrix(8, 8, DATA_PIN_TALENT,
  NEO_MATRIX_TOP     + NEO_MATRIX_RIGHT +
  NEO_MATRIX_COLUMNS + NEO_MATRIX_PROGRESSIVE,
  NEO_GRB            + NEO_KHZ800);

WebServer server(80);
DNSServer dnsServer;
Preferences preferences;

bool captivePortalActive = false;
bool configWebServerActive = false;
bool hotspotUserDenied = false;
bool apManualHold = false;
// Fill-exit can keep SoftAP up through the radio handoff. The portal does not request that exit.
bool portalSessionHold = false;
unsigned long fillExitStaAtMs = 0;
// Fill enter used to drop STA inside the same moment the panels go bright.
// That radio change, on top of the fill current, is deferred.
unsigned long fillStaDropAtMs = 0;
unsigned long portalLastStartAttemptMs = 0;
const unsigned long PORTAL_START_RETRY_MS = 5000;

String wifi_ssid;
String wifi_password;
String ta_server_ip;
const int ta_server_port  = 4455;
SocketIOclient socket;

String deviceId = "";
// Stable TA listener identity (internalId). Reused on every connect so the
// server rematches one client instead of accumulating duplicates per IP.
String listenerClientId = "";
bool listenerClientSent = false;
bool isProgram = false;
bool isPreview = false;
String devicesPayload = "[]";
String busOptionsPayload = "[]";
String deviceStatesPayload = "[]";
bool socketConnected = false;
String pendingServerDeviceId = "";
bool pendingServerDeviceIsReassign = false;
enum WiFiConnectPhase { WIFI_PHASE_OFF, WIFI_CONNECTING, WIFI_CONNECTED, WIFI_FAILED };
WiFiConnectPhase wifiPhase = WIFI_PHASE_OFF;
unsigned long wifiPhaseStartedMs = 0;
unsigned long wifiLastRetryMs = 0;
const unsigned long WIFI_CONNECT_TIMEOUT_MS = 20000;
const unsigned long WIFI_RETRY_INTERVAL_MS = 30000;

const unsigned long BUTTON_DOUBLE_MS = 500;
// Short debounce so a quick press-release-press still registers as two clicks.
const unsigned long BUTTON_CLICK_DEBOUNCE_MS = 20;
const unsigned long OP_SWAP_FEEDBACK_MS = 1500;
const int CAMERA_NUM_MIN = 1;
const int CAMERA_NUM_NORMAL_MAX = 10;
const int CAMERA_NUM_ADVANCED_MAX = 99;
int targetCameraNum = 1;
int pendingCameraNum = 1;
int camTextBrightnessPercent = 5;
int camBgBrightnessPercent = 5;
int talTextBrightnessPercent = 5;
int talBgBrightnessPercent = 5;
int committedCamTextBrightnessPercent = 5;
int committedCamBgBrightnessPercent = 5;
int committedTalTextBrightnessPercent = 5;
int committedTalBgBrightnessPercent = 5;
int cameraRotation = DEFAULT_CAMERA_ROTATION;
bool screensSwapped = false;
bool hideCameraNumber = false;
bool advancedCamera = false;
// Tally mode: Operator keeps tally; Talent face is a white fill light.
bool talentFillAssist = false;
// Portal brightness test: red/green tally-style feedback (sliders still apply live).
bool portalBrightnessTestActive = false;
// Portal fill-light preview while setup SoftAP is up (not the same as fill-light mode).
bool portalFillPreviewActive = false;
unsigned long opSwapFeedbackUntilMs = 0;
unsigned long opHotspotFeedbackUntilMs = 0;
bool webSocketConfigured = false;
bool socketBegun = false;
bool configurationApplyPending = false;
unsigned long configurationApplyAtMs = 0;
bool factoryResetPending = false;
unsigned long factoryResetAtMs = 0;
const unsigned long FACTORY_RESET_RESTART_DELAY_MS = 1200;
const unsigned long FACTORY_RESET_BUTTON_HOLD_MS = 3000;
unsigned long factoryResetButtonHoldSinceMs = 0;
const unsigned long FILL_LIGHT_HOLD_MS = 5000;
// Tally mode: hold UP or DOWN to toggle setup hotspot (Wi‑Fi icon ~1.5s).
const unsigned long HOTSPOT_BUTTON_HOLD_MS = 1500;
const unsigned long FILL_BRIGHTNESS_HOLD_MS = 450;
const unsigned long FILL_BRIGHTNESS_REPEAT_MS = 175;
const int FILL_BRIGHTNESS_STEP = 5;
enum FillFaceMask : uint8_t {
  FILL_FACE_OPERATOR = 0,
  FILL_FACE_TALENT = 1,
  FILL_FACE_BOTH = 2,
  FILL_FACE_OFF = 3
};
// Short SET in fill mode: BOTH → TALENT → OPERATOR → OFF → BOTH…
static const uint8_t FILL_FACE_NEXT[] = {
  FILL_FACE_OFF,
  FILL_FACE_OPERATOR,
  FILL_FACE_TALENT,
  FILL_FACE_BOTH,
};
enum FillLightMode : uint8_t { FILL_MODE_COLOUR = 0, FILL_MODE_FX = 1 };
enum FillFx : uint8_t {
  FILL_FX_BREATHE = 0,
  FILL_FX_COLOUR_WASH = 1,
  FILL_FX_STROBE = 2,
  FILL_FX_PULSE = 3,
  FILL_FX_LIGHTNING = 4,
  FILL_FX_FIRE = 5,
  FILL_FX_CANDLE = 6,
  FILL_FX_PAPARAZZI = 7,
  FILL_FX_POLICE = 8,
  FILL_FX_AMBULANCE = 9
};
const uint8_t FILL_COLOUR_COUNT = 9;
const uint8_t FILL_FX_COUNT = 10;
bool fillLightActive = false;
uint8_t fillFaceMask = FILL_FACE_BOTH;
uint8_t fillMode = FILL_MODE_COLOUR;
uint8_t fillColourIndex = 0;
uint8_t fillRed = 255;
uint8_t fillGreen = 255;
uint8_t fillBlue = 255;
uint8_t fillFxIndex = FILL_FX_BREATHE;
uint8_t fillFxSpeedPct = 50;
const uint8_t FILL_FX_SPEED_STEP = 10;
int fillBrightnessPct = 100;
bool otaRebootPending = false;
unsigned long otaRebootAtMs = 0;
const unsigned long OTA_RESTART_DELAY_MS = 1200;
bool portalRoutesRegistered = false;
bool littleFsMounted = false;
static const char *const IMPORT_CONFIG_PATH = "/import-config.json";
static const char *const IMPORT_CONFIG_FAILED_PATH = "/import-config.failed";

bool applyImportedConfig(JsonDocument &doc, String &error);
void tryImportConfigFromLittleFs();
unsigned long startupDisplayInitializedMs = 0;
unsigned long socketStatusDeadlineMs = 0;
const unsigned long SOCKET_STATUS_TIMEOUT_MS = 10000;
const unsigned long STARTUP_RGB_TEST_MS = 3000;
const unsigned long STATUS_PULSE_MS = 4000;
const unsigned long LINK_DROP_GRACE_MS = 5000;

enum StatusUi {
  STATUS_BOOT_RGB,
  STATUS_SETUP,
  STATUS_WIFI_CONNECTING,
  STATUS_SOCKET_CONNECTING,
  STATUS_NO_SERVER,
  STATUS_WIFI_FAIL,
  STATUS_SERVER_DOWN,
  STATUS_TALLY,
  STATUS_TALLY_GRACE
};
StatusUi statusUi = STATUS_BOOT_RGB;
bool everFullyOk = false;
bool wifiConnectCycleFailed = false;
bool socketConnectCycleFailed = false;
unsigned long linkDropSinceMs = 0;

const char* statusUiName(StatusUi status) {
  switch (status) {
    case STATUS_BOOT_RGB: return "BOOT_RGB";
    case STATUS_SETUP: return "SETUP";
    case STATUS_WIFI_CONNECTING: return "WIFI_CONNECTING";
    case STATUS_SOCKET_CONNECTING: return "SOCKET_CONNECTING";
    case STATUS_NO_SERVER: return "NO_SERVER";
    case STATUS_WIFI_FAIL: return "WIFI_FAIL";
    case STATUS_SERVER_DOWN: return "SERVER_DOWN";
    case STATUS_TALLY: return "TALLY";
    case STATUS_TALLY_GRACE: return "TALLY_GRACE";
    default: return "?";
  }
}

void setHotspotUserDenied(bool denied, const char* reason) {
  if (hotspotUserDenied == denied) return;
  hotspotUserDenied = denied;
  Serial.printf("[hotspot] userDenied=%d (%s)\n", denied ? 1 : 0, reason);
}

const uint8_t IMAGES_CHARS[][8] = {
{ 0b00010000,0b00110000,0b00010000,0b00010000,0b00010000,0b00010000,0b00010000,0b00111000 },
{ 0b00111000,0b01000100,0b00000100,0b00000100,0b00001000,0b00010000,0b00100000,0b01111100 },
{ 0b00111000,0b01000100,0b00000100,0b00011000,0b00000100,0b00000100,0b01000100,0b00111000 },
{ 0b00000100,0b00001100,0b00010100,0b00100100,0b01000100,0b01111100,0b00000100,0b00000100 },
{ 0b01111100,0b01000000,0b01000000,0b01111000,0b00000100,0b00000100,0b01000100,0b00111000 },
{ 0b00111000,0b01000100,0b01000000,0b01111000,0b01000100,0b01000100,0b01000100,0b00111000 },
{ 0b01111100,0b00000100,0b00000100,0b00001000,0b00010000,0b00100000,0b00100000,0b00100000 },
{ 0b00111000,0b01000100,0b01000100,0b00111000,0b01000100,0b01000100,0b01000100,0b00111000 },
{ 0b00111000,0b01000100,0b01000100,0b01000100,0b00111100,0b00000100,0b01000100,0b00111000 },
{ 0b00111000,0b01000100,0b01000100,0b01000100,0b01000100,0b01000100,0b01000100,0b00111000 }
};

const int IMAGES_CHARS_LEN = sizeof(IMAGES_CHARS) / sizeof(IMAGES_CHARS[0]);
// IMAGES[7] — status icon (row-major; MSB = leftmost pixel, same as IMAGES_CHARS).
const uint8_t WIFI_ICON[8] = {
  0x3c, 0x42, 0x81, 0x3c, 0x42, 0x00, 0x18, 0x18
};
// Swap-screens menu icon (MSB = leftmost pixel, same as WIFI_ICON).
const uint8_t SWAP_ICON[8] = {
  0x38, 0x44, 0x44, 0x44, 0x5f, 0x4e, 0x04, 0x00
};
void serveLittleFsFile(const char* littleFsPath, const char* contentType) {
  server.sendHeader("Cache-Control", "no-cache, no-store, must-revalidate");
  server.sendHeader("Pragma", "no-cache");
  if (!littleFsMounted) {
    server.send(503, "text/html; charset=utf-8",
      F("<!doctype html><html><body><h1>Setup page unavailable</h1>"
        "<p>LittleFS mount failed. Flash the filesystem image "
        "(pio run -c platformio.c3-mini.ini -e c3-mini -t uploadfs).</p>"
        "</body></html>"));
    return;
  }
  File file = LittleFS.open(littleFsPath, "r");
  if (!file) {
    Serial.printf("[portal] %s missing — run uploadfs\n", littleFsPath);
    server.send(404, "text/html; charset=utf-8",
      F("<!doctype html><html><body><h1>Setup page missing</h1>"
        "<p>Upload LittleFS (pio run -t uploadfs).</p>"
        "</body></html>"));
    return;
  }
  const size_t fileSize = file.size();
  Serial.printf("[portal] serve uri=%s file=%s size=%u heap=%u\n",
                server.uri().c_str(), littleFsPath, static_cast<unsigned>(fileSize),
                ESP.getFreeHeap());
  // Chunked stream with yield — SoftAP + large HTML is more reliable than a
  // single NetworkClient::write(Stream) pass under memory pressure.
  server.setContentLength(fileSize);
  server.send(200, contentType, "");
  uint8_t buf[1024];
  size_t sent = 0;
  while (file.available()) {
    const size_t n = file.read(buf, sizeof(buf));
    if (n == 0) break;
    size_t off = 0;
    while (off < n) {
      const size_t w = server.client().write(buf + off, n - off);
      if (w == 0) {
        Serial.printf("[portal] write stall after %u/%u\n",
                      static_cast<unsigned>(sent + off),
                      static_cast<unsigned>(fileSize));
        file.close();
        return;
      }
      off += w;
      yield();
    }
    sent += n;
  }
  file.close();
  if (sent != fileSize) {
    Serial.printf("[portal] incomplete sent=%u expected=%u\n",
                  static_cast<unsigned>(sent), static_cast<unsigned>(fileSize));
  }
}

void serveLittleFsHtml(const char* littleFsPath) {
  serveLittleFsFile(littleFsPath, "text/html; charset=utf-8");
}

void handlePortalThemeCss() {
  serveLittleFsFile("/portal-theme.css", "text/css; charset=utf-8");
}

void handlePortalPage() {
  serveLittleFsHtml(fillLightActive ? "/fill.html" : "/index.html");
}

void handleTallyPortalPage() { serveLittleFsHtml("/index.html"); }

void handleFillPortalPage() { serveLittleFsHtml("/fill.html"); }

// Tally / portal UI 0–100% → ~0–60% NeoPixel headroom (text over background).
uint8_t effectiveBrightnessPercent(int logicalPercent) {
  const int clamped = constrain(logicalPercent, 0, 100);
  if (clamped == 0) return 0;
  const uint8_t roundedPercent = (6 * clamped + 5) / 10;
  return roundedPercent > 0 ? roundedPercent : 1;
}

uint8_t effectiveTextBrightnessPercent(const Adafruit_NeoMatrix& matrix) {
  return effectiveBrightnessPercent((&matrix == &matrixCamera) ? camTextBrightnessPercent
                                                                 : talTextBrightnessPercent);
}

uint8_t effectiveBackgroundBrightnessPercent(const Adafruit_NeoMatrix& matrix) {
  return effectiveBrightnessPercent((&matrix == &matrixCamera) ? camBgBrightnessPercent
                                                                  : talBgBrightnessPercent);
}

uint8_t panelBrightnessPercent(const Adafruit_NeoMatrix& matrix) {
  return max(effectiveTextBrightnessPercent(matrix), effectiveBackgroundBrightnessPercent(matrix));
}

uint32_t colorAtBrightness(Adafruit_NeoMatrix& matrix, uint8_t red, uint8_t green,
                           uint8_t blue, uint8_t brightnessPercent) {
  if (brightnessPercent == 0) return matrix.Color(0, 0, 0);
  const uint8_t panelPercent = panelBrightnessPercent(matrix);
  if (panelPercent == 0) return matrix.Color(0, 0, 0);
  const auto scale = [brightnessPercent, panelPercent](uint8_t component) {
    return static_cast<uint8_t>((static_cast<uint16_t>(component) * brightnessPercent +
                                 panelPercent / 2) / panelPercent);
  };
  return matrix.Color(scale(red), scale(green), scale(blue));
}

uint32_t textColor(Adafruit_NeoMatrix& matrix, uint8_t red, uint8_t green, uint8_t blue) {
  return colorAtBrightness(matrix, red, green, blue, effectiveTextBrightnessPercent(matrix));
}

void constrainFaceBrightness() {
  camTextBrightnessPercent = constrain(camTextBrightnessPercent, 0, 100);
  camBgBrightnessPercent = constrain(camBgBrightnessPercent, 0, 100);
  talTextBrightnessPercent = constrain(talTextBrightnessPercent, 0, 100);
  talBgBrightnessPercent = constrain(talBgBrightnessPercent, 0, 100);
}

void syncCommittedBrightness() {
  committedCamTextBrightnessPercent = camTextBrightnessPercent;
  committedCamBgBrightnessPercent = camBgBrightnessPercent;
  committedTalTextBrightnessPercent = talTextBrightnessPercent;
  committedTalBgBrightnessPercent = talBgBrightnessPercent;
}

void applyDisplaySettings() {
  constrainFaceBrightness();
  cameraRotation = constrain(cameraRotation, 0, 3);
  uint8_t camPanel = panelBrightnessPercent(matrixCamera);
  uint8_t talPanel = panelBrightnessPercent(matrixTalent);
  if (talentFillAssist) {
    // Talent fill uses tal_bg at full UI range (like fill-light mode); ensure the
    // physical matrix that shows Talent has enough NeoPixel headroom when flipped.
    const uint8_t fillPanel = static_cast<uint8_t>(constrain(talBgBrightnessPercent, 0, 100));
    if (screensSwapped) camPanel = max(camPanel, fillPanel);
    else talPanel = max(talPanel, fillPanel);
  }
  matrixCamera.setBrightness((camPanel * 255 + 50) / 100);
  matrixTalent.setBrightness((talPanel * 255 + 50) / 100);
  // Camera +r, talent -r: same physical bottom when rotation changes.
  const int r = cameraRotation;
  matrixCamera.setRotation((MATRIX_NATIVE_ROTATION + r) % 4);
  matrixTalent.setRotation((MATRIX_NATIVE_ROTATION - r + 4) % 4);
}

uint32_t talentAssistFillColor(Adafruit_NeoMatrix& matrix) {
  const uint8_t pct = static_cast<uint8_t>(constrain(talBgBrightnessPercent, 0, 100));
  if (pct == 0) return matrix.Color(0, 0, 0);
  const uint8_t panelPercent = max(panelBrightnessPercent(matrix), pct);
  const uint8_t component =
      static_cast<uint8_t>((static_cast<uint16_t>(255) * pct + panelPercent / 2) / panelPercent);
  return matrix.Color(component, component, component);
}

uint8_t tallyBackgroundComponent(const Adafruit_NeoMatrix& matrix, uint8_t component) {
  const uint8_t bgPercent = effectiveBackgroundBrightnessPercent(matrix);
  if (bgPercent == 0) return 0;
  const uint8_t panelPercent = panelBrightnessPercent(matrix);
  if (panelPercent == 0) return 0;
  return (static_cast<uint16_t>(component) * bgPercent + panelPercent / 2) / panelPercent;
}

uint32_t selectedTallyColor(Adafruit_NeoMatrix& matrix) {
  if (isProgram) {
    return matrix.Color(tallyBackgroundComponent(matrix, 255), 0, 0);
  }
  if (isPreview) {
    return matrix.Color(0, tallyBackgroundComponent(matrix, 255), 0);
  }
  return matrix.Color(0, 0, 0);
}

int cameraMax() {
  return advancedCamera ? CAMERA_NUM_ADVANCED_MAX : CAMERA_NUM_NORMAL_MAX;
}

bool shouldHideCameraDigit() {
  return hideCameraNumber || advancedCamera;
}

void persistDisplaySettings() {
  if (!preferences.begin("tally-store", false)) return;
  preferences.putUChar("camera", targetCameraNum);
  // NVS keys are 15 characters max. "camera_device_id" is 16 and fails
  // KEY_TOO_LONG, so the linked camera never survived a reboot.
  preferences.putString("cam_dev_id", deviceId);
  preferences.putUChar("cam_txt", camTextBrightnessPercent);
  preferences.putUChar("cam_bg", camBgBrightnessPercent);
  preferences.putUChar("tal_txt", talTextBrightnessPercent);
  preferences.putUChar("tal_bg", talBgBrightnessPercent);
  preferences.putUChar("text_pct", camTextBrightnessPercent);
  preferences.putUChar("bg_pct", camBgBrightnessPercent);
  preferences.putUChar("bright_schema", 5);
  preferences.putUChar("rotation", cameraRotation);
  preferences.putUChar("screen_swap", screensSwapped ? 1 : 0);
  preferences.putUChar("hide_cam", hideCameraNumber ? 1 : 0);
  preferences.putUChar("adv_cam", advancedCamera ? 1 : 0);
  preferences.putUChar("tal_fill", talentFillAssist ? 1 : 0);
  preferences.end();
}

unsigned long fillSettingsLastPersistMs = 0;
const unsigned long FILL_SETTINGS_PERSIST_MIN_MS = 600;

void persistFillLightSettings() {
  if (!preferences.begin("tally-store", false)) return;
  preferences.putUChar("fill_bri", constrain(fillBrightnessPct, 0, 100));
  preferences.putUChar("fill_faces", fillFaceMask);
  preferences.putUChar("fill_mode", fillMode);
  preferences.putUChar("fill_col", fillColourIndex);
  preferences.putUChar("fill_rgb_r", fillRed);
  preferences.putUChar("fill_rgb_g", fillGreen);
  preferences.putUChar("fill_rgb_b", fillBlue);
  preferences.putUChar("fill_fx", fillFxIndex);
  preferences.putUChar("fill_spd", constrain(fillFxSpeedPct, 0, 100));
  preferences.end();
  fillSettingsLastPersistMs = millis();
}

void persistFillLightSettingsThrottled() {
  const unsigned long now = millis();
  if (fillSettingsLastPersistMs != 0 &&
      now - fillSettingsLastPersistMs < FILL_SETTINGS_PERSIST_MIN_MS) {
    return;
  }
  persistFillLightSettings();
}

void applyFillMatrixBrightness();

unsigned fillFxSpeedTimeNumerator(uint8_t speedPct) {
  const uint8_t spd = constrain(speedPct, 0, 100);
  if (spd <= 50) {
    return 400u - (static_cast<unsigned>(spd) * 300u + 25u) / 50u;
  }
  // Bias 51–100 faster: at 100, num≈8 (~3× faster peak than the old floor of 25).
  return 100u - (static_cast<unsigned>(spd - 50) * 92u + 25u) / 50u;
}

unsigned long fillFxEffectNow(unsigned long now) {
  const unsigned num = fillFxSpeedTimeNumerator(fillFxSpeedPct);
  return max(1ul, (now * 100ul) / num);
}

void fillColourRgb(uint8_t index, uint8_t& red, uint8_t& green, uint8_t& blue);

void syncFillRgbFromIndex() {
  fillColourRgb(fillColourIndex, fillRed, fillGreen, fillBlue);
}

void stepFillColour(int direction) {
  if (direction > 0) {
    fillColourIndex = (fillColourIndex + 1) % FILL_COLOUR_COUNT;
  } else if (direction < 0) {
    fillColourIndex =
        (fillColourIndex + FILL_COLOUR_COUNT - 1) % FILL_COLOUR_COUNT;
  }
  syncFillRgbFromIndex();
  persistFillLightSettings();
}

void stepFillFxIndex(int direction) {
  if (direction > 0) {
    fillFxIndex = (fillFxIndex + 1) % FILL_FX_COUNT;
  } else if (direction < 0) {
    fillFxIndex = (fillFxIndex + FILL_FX_COUNT - 1) % FILL_FX_COUNT;
  }
  persistFillLightSettings();
}

void stepFillFxSpeed(int direction) {
  const int delta = direction > 0 ? FILL_FX_SPEED_STEP : -FILL_FX_SPEED_STEP;
  const int next = constrain(static_cast<int>(fillFxSpeedPct) + delta, 0, 100);
  if (next == fillFxSpeedPct) return;
  fillFxSpeedPct = static_cast<uint8_t>(next);
  persistFillLightSettings();
}

void stepFillShortUpDown(int direction) {
  // On-device UP/DOWN always steps colour (FX is portal-only).
  if (fillMode != FILL_MODE_COLOUR) {
    fillMode = FILL_MODE_COLOUR;
  }
  stepFillColour(direction);
}

void adjustFillBrightness(int delta) {
  const int next = constrain(fillBrightnessPct + delta, 0, 100);
  if (next == fillBrightnessPct) return;
  fillBrightnessPct = next;
  applyFillMatrixBrightness();
  persistFillLightSettingsThrottled();
}

void loadFillLightSettings() {
  fillBrightnessPct = 100;
  fillFaceMask = FILL_FACE_BOTH;
  fillMode = FILL_MODE_COLOUR;
  fillColourIndex = 0;
  syncFillRgbFromIndex();
  fillFxIndex = FILL_FX_BREATHE;
  fillFxSpeedPct = 50;
  if (!preferences.begin("tally-store", true)) return;
  fillBrightnessPct = constrain(preferences.getUChar("fill_bri", 100), 0, 100);
  fillFaceMask = constrain(preferences.getUChar("fill_faces", FILL_FACE_BOTH), 0, 3);
  fillMode = preferences.getUChar("fill_mode", FILL_MODE_COLOUR) == FILL_MODE_FX
               ? FILL_MODE_FX
               : FILL_MODE_COLOUR;
  fillColourIndex = preferences.getUChar("fill_col", 0) % FILL_COLOUR_COUNT;
  fillFxIndex = preferences.getUChar("fill_fx", FILL_FX_BREATHE) % FILL_FX_COUNT;
  fillFxSpeedPct = constrain(preferences.getUChar("fill_spd", 50), 0, 100);
  if (preferences.isKey("fill_rgb_r")) {
    fillRed = preferences.getUChar("fill_rgb_r", 255);
    fillGreen = preferences.getUChar("fill_rgb_g", 255);
    fillBlue = preferences.getUChar("fill_rgb_b", 255);
  } else {
    syncFillRgbFromIndex();
  }
  preferences.end();
}

void fillColourRgb(uint8_t index, uint8_t& red, uint8_t& green, uint8_t& blue) {
  switch (index % FILL_COLOUR_COUNT) {
    case 0: red = 255; green = 255; blue = 255; break; // white
    case 1: red = 255; green = 180; blue = 80; break;  // warm white
    case 2: red = 255; green = 0; blue = 0; break;     // red
    case 3: red = 255; green = 96; blue = 0; break;    // orange
    case 4: red = 255; green = 220; blue = 0; break;   // yellow
    case 5: red = 0; green = 255; blue = 0; break;     // green
    case 6: red = 0; green = 220; blue = 255; break;   // cyan
    case 7: red = 0; green = 64; blue = 255; break;    // blue
    default: red = 255; green = 0; blue = 220; break;  // magenta
  }
}

void hsvToRgb(uint8_t hue, uint8_t sat, uint8_t val, uint8_t& red, uint8_t& green, uint8_t& blue) {
  if (sat == 0) {
    red = green = blue = val;
    return;
  }
  const uint8_t region = hue / 43;
  const uint8_t remainder = (hue - (region * 43)) * 6;
  const uint8_t p = (val * (255 - sat)) >> 8;
  const uint8_t q = (val * (255 - ((sat * remainder) >> 8))) >> 8;
  const uint8_t t = (val * (255 - ((sat * (255 - remainder)) >> 8))) >> 8;
  switch (region) {
    case 0: red = val; green = t; blue = p; break;
    case 1: red = q; green = val; blue = p; break;
    case 2: red = p; green = val; blue = t; break;
    case 3: red = p; green = q; blue = val; break;
    case 4: red = t; green = p; blue = val; break;
    default: red = val; green = p; blue = q; break;
  }
}

uint8_t scaleColourComponent(uint8_t component, uint8_t factor) {
  return static_cast<uint8_t>((static_cast<uint16_t>(component) * factor + 127) / 255);
}

// LEDs and the C3 share VBUS, and the board only has 100nF on that rail.
// Full-white on both 8x8 panels is about 7.7A. Serial showed
// "E BOD: Brownout detector was triggered" right after fill enter while
// SoftAP was still serving the portal. Cap estimated LED current so 100%
// means as bright as that supply can hold; dimmer colours and one face
// stay brighter because they draw less.
const uint16_t FILL_LED_BUDGET_MA = 500;

uint8_t fillSupplyBrightness(uint8_t requested) {
  uint8_t panels = 0;
  if (fillFaceMask == FILL_FACE_OPERATOR || fillFaceMask == FILL_FACE_BOTH) panels++;
  if (fillFaceMask == FILL_FACE_TALENT || fillFaceMask == FILL_FACE_BOTH) panels++;
  if (panels == 0 || requested == 0) return 0;
  // FX can hit full white even when the saved colour is not white.
  const uint8_t red = fillMode == FILL_MODE_FX ? 255 : fillRed;
  const uint8_t green = fillMode == FILL_MODE_FX ? 255 : fillGreen;
  const uint8_t blue = fillMode == FILL_MODE_FX ? 255 : fillBlue;
  // ~20mA per channel at 255, 64 LEDs per panel, then the brightness scale.
  const uint32_t ma =
      (static_cast<uint32_t>(red) + green + blue) * 20 * 64 / 255 * panels * requested / 255;
  if (ma <= FILL_LED_BUDGET_MA) return requested;
  const uint32_t limited = static_cast<uint32_t>(requested) * FILL_LED_BUDGET_MA / ma;
  const uint8_t capped = limited > 0 ? static_cast<uint8_t>(limited) : 1;
  static uint8_t lastLogged = 0;
  if (capped != lastLogged) {
    lastLogged = capped;
    Serial.printf("[fill] current limit bri %u -> %u (%umA budget)\n",
                  requested, capped, static_cast<unsigned>(FILL_LED_BUDGET_MA));
  }
  return capped;
}

void applyFillMatrixBrightness() {
  const int clamped = constrain(fillBrightnessPct, 0, 100);
  const uint8_t requested =
      clamped == 0 ? 0 : static_cast<uint8_t>((static_cast<uint16_t>(clamped) * 255 + 50) / 100);
  const uint8_t bri = fillSupplyBrightness(requested);
  matrixCamera.setBrightness(bri);
  matrixTalent.setBrightness(bri);
  const int r = constrain(cameraRotation, 0, 3);
  matrixCamera.setRotation((MATRIX_NATIVE_ROTATION + r) % 4);
  matrixTalent.setRotation((MATRIX_NATIVE_ROTATION - r + 4) % 4);
}

bool fillLightsOperator() {
  return fillFaceMask == FILL_FACE_OPERATOR || fillFaceMask == FILL_FACE_BOTH;
}

bool fillLightsTalent() {
  return fillFaceMask == FILL_FACE_TALENT || fillFaceMask == FILL_FACE_BOTH;
}

void drawFillPanel(Adafruit_NeoMatrix& matrix, bool lit, uint8_t intensity) {
  if (!lit || intensity == 0 || fillBrightnessPct <= 0) {
    matrix.fillScreen(0);
    return;
  }
  const uint8_t baseR = fillRed;
  const uint8_t baseG = fillGreen;
  const uint8_t baseB = fillBlue;

  if (fillMode == FILL_MODE_COLOUR) {
    matrix.fillScreen(matrix.Color(scaleColourComponent(baseR, intensity),
                                   scaleColourComponent(baseG, intensity),
                                   scaleColourComponent(baseB, intensity)));
    return;
  }

  const unsigned long fxNow = fillFxEffectNow(millis());
  auto paintSolid = [&](uint8_t mix) {
    matrix.fillScreen(matrix.Color(scaleColourComponent(baseR, mix),
                                   scaleColourComponent(baseG, mix),
                                   scaleColourComponent(baseB, mix)));
  };
  auto paintRgb = [&](uint8_t r, uint8_t g, uint8_t b, uint8_t mix) {
    matrix.fillScreen(matrix.Color(scaleColourComponent(r, mix),
                                   scaleColourComponent(g, mix),
                                   scaleColourComponent(b, mix)));
  };
  auto breatheTriangle = [&](unsigned periodMs) -> uint8_t {
    const uint8_t phase = static_cast<uint8_t>((fxNow / periodMs) & 0xFF);
    return phase < 128 ? phase * 2 : (255 - phase) * 2;
  };

  switch (fillFxIndex) {
    // Soft cinema-style inhale/exhale on the selected colour.
    case FILL_FX_BREATHE: {
      const uint8_t triangle = breatheTriangle(22);
      const uint8_t floor = 56;
      const uint8_t level = triangle < floor ? floor : triangle;
      paintSolid(scaleColourComponent(intensity, level));
      break;
    }
    // Slow, even hue drift across the whole panel.
    case FILL_FX_COLOUR_WASH: {
      uint8_t r = 0, g = 0, b = 0;
      hsvToRgb(static_cast<uint8_t>(fxNow / 90), 210, intensity, r, g, b);
      matrix.fillScreen(matrix.Color(r, g, b));
      break;
    }
    // Short bursts with longer gaps — usable as a photo strobe.
    case FILL_FX_STROBE: {
      const unsigned t = fxNow % 520;
      if (t < 70 || (t >= 140 && t < 190)) paintSolid(intensity);
      else matrix.fillScreen(0);
      break;
    }
    // Double-beat “lub-dub” on the selected colour.
    case FILL_FX_PULSE: {
      const unsigned t = fxNow % 1100;
      uint8_t level = 48;
      if (t < 90) level = static_cast<uint8_t>(48 + (t * 207) / 90);
      else if (t < 150) level = static_cast<uint8_t>(255 - ((t - 90) * 207) / 60);
      else if (t < 240) level = static_cast<uint8_t>(48 + ((t - 150) * 180) / 90);
      else if (t < 300) level = static_cast<uint8_t>(228 - ((t - 240) * 180) / 60);
      paintSolid(scaleColourComponent(intensity, level));
      break;
    }
    // Dim ambient with rare bright flashes (storm lightning).
    case FILL_FX_LIGHTNING: {
      const unsigned slot = fxNow / 45;
      const unsigned h = (slot * 2654435761u) ^ (slot >> 5);
      const bool strike = (h & 0x3FF) < 4;
      const bool decay = (h & 0x3FF) < 10;
      uint8_t level = intensity / 14;
      if (strike) level = intensity;
      else if (decay) level = intensity / 2;
      paintSolid(level);
      break;
    }
    // Warm panel flicker (campfire / torch), uniform across the face.
    case FILL_FX_FIRE: {
      const uint8_t flicker =
          static_cast<uint8_t>(165 + ((fxNow / 18) * 41u + (fxNow >> 4)) % 90);
      const uint8_t r = max(baseR, static_cast<uint8_t>(210));
      const uint8_t g = min(max(baseG, static_cast<uint8_t>(55)), static_cast<uint8_t>(130));
      const uint8_t b = min(baseB, static_cast<uint8_t>(35));
      paintRgb(r, g, b, scaleColourComponent(intensity, flicker));
      break;
    }
    // Slow warm swell with gentle flame-like jitter.
    case FILL_FX_CANDLE: {
      const uint8_t triangle = breatheTriangle(32);
      const uint8_t jitter =
          static_cast<uint8_t>(235 + ((fxNow / 22) * 17u + (fxNow >> 3)) % 20);
      const uint8_t level = scaleColourComponent(triangle < 80 ? 80 : triangle, jitter);
      const uint8_t r = max(baseR, static_cast<uint8_t>(255));
      const uint8_t g = max(min(baseG, static_cast<uint8_t>(200)), static_cast<uint8_t>(120));
      const uint8_t b = min(baseB, static_cast<uint8_t>(60));
      paintRgb(r, g, b, scaleColourComponent(intensity, level));
      break;
    }
    // TV-room flicker plus occasional camera-flash pops.
    case FILL_FX_PAPARAZZI: {
      const unsigned bucket = fxNow / 35;
      const uint8_t tv = static_cast<uint8_t>(175 + ((bucket * 41u + (bucket >> 4)) & 0x4F));
      const bool flash = ((bucket * 0x9E37u) & 0xFFu) > 248;
      paintSolid(flash ? intensity : scaleColourComponent(intensity, tv));
      break;
    }
    // Alternating red / blue emergency wash (ignores base colour).
    case FILL_FX_POLICE: {
      const bool blue = ((fxNow / 320) % 2) == 0;
      if (blue) paintRgb(0, 48, 255, intensity);
      else paintRgb(255, 0, 0, intensity);
      break;
    }
    // Fast red / white emergency pattern.
    case FILL_FX_AMBULANCE: {
      const int phase = static_cast<int>((fxNow / 110) % 4);
      if (phase == 0 || phase == 1) paintRgb(255, 0, 0, intensity);
      else if (phase == 2) paintRgb(255, 255, 255, intensity);
      else matrix.fillScreen(0);
      break;
    }
    default: {
      uint8_t r = 0, g = 0, b = 0;
      hsvToRgb(static_cast<uint8_t>(fxNow / 90), 210, intensity, r, g, b);
      matrix.fillScreen(matrix.Color(r, g, b));
      break;
    }
  }
}

void renderFillLight() {
  applyFillMatrixBrightness();
  drawFillPanel(matrixCamera, fillLightsOperator(), 255);
  drawFillPanel(matrixTalent, fillLightsTalent(), 255);
}

void stopWebSocketClient();
void stopHotspotHardware();
void startCaptivePortal();
void configureWebSocket();
void startConfigWebServer();
void startWiFiConnect();
void updateStatusUi();
void syncSoftApPolicy();

void enterFillLightMode() {
  if (fillLightActive) return;
  fillLightActive = true;
  stopWebSocketClient();
  apManualHold = false;
  portalSessionHold = false;
  fillExitStaAtMs = 0;
  fillStaDropAtMs = 0;
  portalBrightnessTestActive = false;
  portalFillPreviewActive = false;
  socketConnected = false;
  isProgram = false;
  isPreview = false;
  wifiPhase = WIFI_PHASE_OFF;
  setHotspotUserDenied(false, "fill mode AP");
  startConfigWebServer();
  if (captivePortalActive) {
    // SoftAP stays up. STA drop waits so it is not the same moment the
    // panels light and the phone pulls fill.html (that stack browned out).
    WiFi.setAutoReconnect(false);
    fillStaDropAtMs = millis() + 300;
    Serial.println("[fill] enter (portal stays up)");
  } else {
    WiFi.disconnect(true, false);
    startCaptivePortal();
    Serial.println("[fill] enter (SoftAP on, fill portal)");
  }
#ifdef C3_MINI_WIFI_COMPAT
  // Quieter radio while the matrices are the large load on VBUS.
  WiFi.setTxPower(WIFI_POWER_2dBm);
#endif
}

void exitFillLightMode(bool keepPortalForClient) {
  if (!fillLightActive) return;
  persistFillLightSettings();
  fillLightActive = false;
  portalFillPreviewActive = false;
  const bool keepPortal = keepPortalForClient && captivePortalActive;
  fillStaDropAtMs = 0;
  if (!keepPortal) {
    stopHotspotHardware();
  }
#ifdef C3_MINI_WIFI_COMPAT
  WiFi.setTxPower(WIFI_POWER_8_5dBm);
#endif
  applyDisplaySettings();
  wifiPhase = WIFI_PHASE_OFF;
  wifiConnectCycleFailed = false;
  socketConnectCycleFailed = false;
  socketStatusDeadlineMs = 0;
  linkDropSinceMs = 0;
  if (keepPortal) {
    // Answer the browser first. STA join (AP→AP+STA) is deferred so this
    // request is not the one that restarts the radio under the phone.
    portalSessionHold = true;
    wifiLastRetryMs = millis();
    fillExitStaAtMs = wifi_ssid.length() > 0 ? millis() + 300 : 0;
  } else {
    WiFi.mode(WIFI_STA);
    wifiLastRetryMs = 0;
    portalLastStartAttemptMs = millis() - PORTAL_START_RETRY_MS;
    fillExitStaAtMs = 0;
  }
  configureWebSocket();
  startConfigWebServer();
  if (!keepPortal && wifi_ssid.length() > 0) {
    startWiFiConnect();
  }
  updateStatusUi();
  syncSoftApPolicy();
  Serial.println(keepPortal ? "[fill] exit (portal stays up)" : "[fill] exit (radio restore)");
}

void toggleFillLightMode() {
  if (fillLightActive) {
    exitFillLightMode(false);
  } else {
    enterFillLightMode();
  }
}

// Map eFuse MAC into 6 decimal digits. Same chip => same SoftAP identity.
// Default password = "ts" + suffix (WPA2 needs ≥8 characters).
void initDeviceWifiIdentity() {
  const uint64_t mac = ESP.getEfuseMac();
  char suffix[7];
  snprintf(suffix, sizeof(suffix), "%06u",
           static_cast<unsigned>(mac % 1000000ULL));
  ap_id_suffix = String(suffix);
  ap_ssid = String(AP_SSID_PREFIX) + ap_id_suffix;
  device_hostname = String("tallighty-") + ap_id_suffix;
  ap_password = String("ts") + ap_id_suffix;
}

// Stable listener UUID for Tally Arbiter `internalId`. Prefer NVS; otherwise
// derive from eFuse MAC so the same chip always presents the same identity.
void initListenerClientId() {
  char macId[24];
  const uint64_t mac = ESP.getEfuseMac();
  snprintf(macId, sizeof(macId), "tallighty-%04X%08X",
           static_cast<unsigned>((mac >> 32) & 0xFFFFU),
           static_cast<unsigned>(mac & 0xFFFFFFFFULL));
  const String chipId = String(macId);

  if (!preferences.begin("tally-store", false)) {
    listenerClientId = chipId;
    return;
  }
  listenerClientId = preferences.isKey("listener_id")
                       ? preferences.getString("listener_id", "")
                       : String("");
  if (listenerClientId.length() == 0 || listenerClientId.length() > 64) {
    listenerClientId = chipId;
    preferences.putString("listener_id", listenerClientId);
  }
  preferences.end();
  Serial.printf("[boot] listener internalId=%s\n", listenerClientId.c_str());
}

void initDisplay() {
  matrixCamera.begin();
  matrixTalent.begin();
  matrixCamera.setTextWrap(false);
  matrixTalent.setTextWrap(false);
  applyDisplaySettings();
  startupDisplayInitializedMs = millis();
}

void clearDisplays() {
  matrixCamera.fillScreen(0);
  matrixTalent.fillScreen(0);
}

void showDisplays() {
  matrixCamera.show();
  matrixTalent.show();
}

static inline Adafruit_NeoMatrix* matForOffset(int offsetX) {
  const bool talentSide = offsetX >= 8;
  if (screensSwapped) {
    return talentSide ? &matrixCamera : &matrixTalent;
  }
  return talentSide ? &matrixTalent : &matrixCamera;
}

static inline int localX(int globalX) {
  return globalX % 8;
}

static void drawFromArray(const uint8_t arr[][8], int arrLen, int index, int offsetX, uint32_t color) {
  if (index < 0 || index >= arrLen) return;
  Adafruit_NeoMatrix* m = matForOffset(offsetX);
  const int lx = localX(offsetX);
  for (int row = 0; row < 8; row++) {
    uint8_t rowb = arr[index][row];
    for (int bit = 0; bit < 8; bit++) {
      if (rowb & (1 << (7 - bit))) {
        const int x = lx + bit;
        if (x >= 0 && x < 8) m->drawPixel(x, row, color);
      }
    }
  }
}

void drawCameraDigit(int offsetX, int camNum, uint32_t color);
void drawHotspotIcon(int offsetX, uint8_t red, uint8_t green, uint8_t blue);
void drawMenuIconAt(int offsetX, const uint8_t icon[8], uint32_t iconColor);
void drawSwapIconAt(int offsetX, uint32_t iconColor);
void hotspotIconRgb(uint8_t& red, uint8_t& green, uint8_t& blue);
void drawPortalTallyPreviewBackground(Adafruit_NeoMatrix& matrix, int offsetX, int bgPercent);
void drawPortalBrightnessTestFace(Adafruit_NeoMatrix& matrix, int offsetX, int textPercent,
                                  int bgPercent);
bool hotspotFeedbackActive();
void renderHotspotFeedbackOverlay();
bool stationWifiConnected();
bool isFullyOk();
void renderTallyPanels();
void renderStatusUi();

void renderSystem() {
  if (factoryResetPending) {
    renderFactoryResetPendingUi();
    return;
  }
  if (factoryResetButtonHoldSinceMs != 0 && allFactoryResetButtonsPressed()) {
    renderFactoryResetButtonHold();
    return;
  }
  if (fillLightActive) {
    renderFillLight();
    return;
  }
  if (portalFillPreviewActive && captivePortalActive) {
    renderFillLight();
    return;
  }
  if (statusUi == STATUS_TALLY || statusUi == STATUS_TALLY_GRACE) {
    renderTallyPanels();
    return;
  }
  renderStatusUi();
  if (hotspotFeedbackActive()) {
    renderHotspotFeedbackOverlay();
  } else if (opSwapFeedbackUntilMs != 0 && millis() < opSwapFeedbackUntilMs) {
    Adafruit_NeoMatrix* front = matForOffset(0);
    front->fillRect(localX(0), 0, 8, 8, 0);
    const uint32_t iconColor = screensSwapped
                                 ? textColor(*front, 0, 255, 0)
                                 : textColor(*front, 96, 208, 255);
    drawSwapIconAt(0, iconColor);
  }
}

void renderTallyPanels() {
  applyDisplaySettings();
  const int frontX = 0;
  const int backX = 8;
  Adafruit_NeoMatrix* backDisplay = matForOffset(backX);
  const int backLocalX = localX(backX);
  Adafruit_NeoMatrix* frontDisplay = matForOffset(frontX);
  const int frontLocalX = localX(frontX);
  if (hotspotFeedbackActive()) {
    renderHotspotFeedbackOverlay();
    return;
  }
  if (opSwapFeedbackUntilMs != 0 && millis() < opSwapFeedbackUntilMs) {
    frontDisplay->fillRect(frontLocalX, 0, 8, 8, 0);
    const uint32_t iconColor = screensSwapped
                                 ? textColor(*frontDisplay, 0, 255, 0)
                                 : textColor(*frontDisplay, 96, 208, 255);
    drawSwapIconAt(frontX, iconColor);
    if (talentFillAssist) {
      backDisplay->fillRect(backLocalX, 0, 8, 8, talentAssistFillColor(*backDisplay));
    } else {
      backDisplay->fillRect(backLocalX, 0, 8, 8, selectedTallyColor(*backDisplay));
      if (!shouldHideCameraDigit()) {
        drawCameraDigit(backX, targetCameraNum, textColor(*backDisplay, 255, 255, 255));
      }
    }
    return;
  }

  if (portalBrightnessTestActive && captivePortalActive) {
    drawPortalBrightnessTestFace(*frontDisplay, frontX, camTextBrightnessPercent,
                                 camBgBrightnessPercent);
    drawPortalBrightnessTestFace(*backDisplay, backX, talTextBrightnessPercent,
                                 talBgBrightnessPercent);
    return;
  }

  // Operator face (offset 0): always tally when in tally mode.
  frontDisplay->fillRect(frontLocalX, 0, 8, 8, selectedTallyColor(*frontDisplay));
  if (!shouldHideCameraDigit()) {
    drawCameraDigit(frontX, targetCameraNum, textColor(*frontDisplay, 255, 255, 255));
  }

  // Talent face (offset 8): optional white fill assist, else same tally.
  if (talentFillAssist) {
    backDisplay->fillRect(backLocalX, 0, 8, 8, talentAssistFillColor(*backDisplay));
  } else {
    backDisplay->fillRect(backLocalX, 0, 8, 8, selectedTallyColor(*backDisplay));
    if (!shouldHideCameraDigit()) {
      drawCameraDigit(backX, targetCameraNum, textColor(*backDisplay, 255, 255, 255));
    }
  }
}

void drawCameraDigit(int offsetX, int camNum, uint32_t color) {
  const int digit = abs(camNum) % 10;
  const int bitmapIndex = (digit == 0) ? 9 : digit - 1;
  drawFromArray(IMAGES_CHARS, IMAGES_CHARS_LEN, bitmapIndex, offsetX, color);
}

void drawHotspotIconAt(int offsetX, uint32_t iconColor) {
  Adafruit_NeoMatrix* m = matForOffset(offsetX);
  const int lx = localX(offsetX);
  for (int y = 0; y < 8; y++) {
    const uint8_t rowb = WIFI_ICON[y];
    for (int x = 0; x < 8; x++) {
      if (rowb & (1 << (7 - x))) {
        const int px = lx + x;
        if (px >= 0 && px < 8) m->drawPixel(px, y, iconColor);
      }
    }
  }
}

void drawHotspotIcon(int offsetX, uint8_t red, uint8_t green, uint8_t blue) {
  Adafruit_NeoMatrix* m = matForOffset(offsetX);
  drawHotspotIconAt(offsetX, textColor(*m, red, green, blue));
}

void drawSwapIconAt(int offsetX, uint32_t iconColor) {
  drawMenuIconAt(offsetX, SWAP_ICON, iconColor);
}

void drawPortalTallyPreviewBackground(Adafruit_NeoMatrix& matrix, int offsetX, int bgPercent) {
  const int lx = localX(offsetX);
  const uint8_t bgPct = effectiveBrightnessPercent(bgPercent);
  const uint32_t redHalf = colorAtBrightness(matrix, 255, 0, 0, bgPct);
  const uint32_t greenHalf = colorAtBrightness(matrix, 0, 255, 0, bgPct);
  for (int y = 0; y < 8; y++) {
    for (int x = 0; x < 4; x++) {
      matrix.drawPixel(lx + x, y, redHalf);
    }
    for (int x = 4; x < 8; x++) {
      matrix.drawPixel(lx + x, y, greenHalf);
    }
  }
}

void drawPortalBrightnessTestFace(Adafruit_NeoMatrix& matrix, int offsetX, int textPercent,
                                  int bgPercent) {
  drawPortalTallyPreviewBackground(matrix, offsetX, bgPercent);
  if (!shouldHideCameraDigit()) {
    const uint8_t textPct = effectiveBrightnessPercent(textPercent);
    drawCameraDigit(offsetX, targetCameraNum,
                    colorAtBrightness(matrix, 255, 255, 255, textPct));
  }
}

void drawMenuIconAt(int offsetX, const uint8_t icon[8], uint32_t iconColor) {
  Adafruit_NeoMatrix* m = matForOffset(offsetX);
  const int lx = localX(offsetX);
  for (int y = 0; y < 8; y++) {
    const uint8_t rowb = icon[y];
    for (int x = 0; x < 8; x++) {
      if (rowb & (1 << (7 - x))) {
        const int px = lx + x;
        if (px >= 0 && px < 8) m->drawPixel(px, y, iconColor);
      }
    }
  }
}

void hotspotIconRgb(uint8_t& red, uint8_t& green, uint8_t& blue) {
  if (!captivePortalActive) {
    red = 0; green = 85; blue = 255;
    return;
  }
  if (isFullyOk()) {
    red = 255; green = 0; blue = 0;
    return;
  }
  red = 255; green = 255; blue = 255;
}

bool hotspotFeedbackActive() {
  return opHotspotFeedbackUntilMs != 0 && millis() < opHotspotFeedbackUntilMs;
}

void renderHotspotFeedbackOverlay() {
  uint8_t iconR, iconG, iconB;
  hotspotIconRgb(iconR, iconG, iconB);
  for (int offsetX = 0; offsetX <= 8; offsetX += 8) {
    Adafruit_NeoMatrix* m = matForOffset(offsetX);
    const int lx = localX(offsetX);
    m->fillRect(lx, 0, 8, 8, 0);
    drawHotspotIconAt(offsetX, textColor(*m, iconR, iconG, iconB));
  }
}

void showBootSplash() {
  const uint8_t startupBrightness = (10 * 255 + 50) / 100;
  matrixCamera.setBrightness(startupBrightness);
  matrixTalent.setBrightness(startupBrightness);
  matrixCamera.fillScreen(matrixCamera.Color(255, 0, 0));
  matrixTalent.fillScreen(matrixTalent.Color(255, 0, 0));
  showDisplays();
}

uint8_t statusPulsePercent() {
  const unsigned long pulsePhase = millis() % STATUS_PULSE_MS;
  const unsigned long halfPeriod = STATUS_PULSE_MS / 2;
  const unsigned long risingPhase = (pulsePhase <= halfPeriod)
                                      ? pulsePhase
                                      : STATUS_PULSE_MS - pulsePhase;
  return 2 + ((risingPhase * 8) / halfPeriod);
}

void renderStatusPulse(uint8_t bgR, uint8_t bgG, uint8_t bgB, bool fillBackground) {
  const uint8_t pulsePercent = statusPulsePercent();
  const uint8_t pulseBrightness = (pulsePercent * 255 + 50) / 100;
  matrixCamera.setBrightness(pulseBrightness);
  matrixTalent.setBrightness(pulseBrightness);
  if (fillBackground) {
    matrixCamera.fillScreen(matrixCamera.Color(bgR, bgG, bgB));
    matrixTalent.fillScreen(matrixTalent.Color(bgR, bgG, bgB));
  }
  uint8_t iconR, iconG, iconB;
  hotspotIconRgb(iconR, iconG, iconB);
  drawHotspotIconAt(0, matrixCamera.Color(iconR, iconG, iconB));
  drawHotspotIconAt(8, matrixTalent.Color(iconR, iconG, iconB));
}

void renderBootRgb() {
  const unsigned long elapsedMs = millis() - startupDisplayInitializedMs;
  const uint8_t phase = elapsedMs / 1000;
  const uint8_t startupBrightness = (10 * 255 + 50) / 100;
  matrixCamera.setBrightness(startupBrightness);
  matrixTalent.setBrightness(startupBrightness);
  matrixCamera.fillScreen(matrixCamera.Color(phase == 0 ? 255 : 0,
                                             phase == 1 ? 255 : 0,
                                             phase == 2 ? 255 : 0));
  matrixTalent.fillScreen(matrixTalent.Color(phase == 0 ? 255 : 0,
                                             phase == 1 ? 255 : 0,
                                             phase == 2 ? 255 : 0));
}

void renderStatusUi() {
  switch (statusUi) {
    case STATUS_BOOT_RGB:
      renderBootRgb();
      break;
    case STATUS_SETUP:
    case STATUS_WIFI_FAIL:
      renderStatusPulse(255, 0, 0, true);
      break;
    case STATUS_SERVER_DOWN:
      renderStatusPulse(255, 0, 0, true);
      break;
    case STATUS_NO_SERVER:
      renderStatusPulse(128, 0, 128, true);
      break;
    case STATUS_WIFI_CONNECTING:
    case STATUS_SOCKET_CONNECTING:
      renderStatusPulse(0, 0, 0, false);
      break;
    default:
      break;
  }
}

bool stationWifiConnected() {
  return WiFi.status() == WL_CONNECTED;
}

bool isFullyOk() {
  return stationWifiConnected() && webSocketConfigured && socketConnected;
}

bool statusRequiresSoftAp() {
  switch (statusUi) {
    case STATUS_SETUP:
    case STATUS_WIFI_FAIL:
    case STATUS_NO_SERVER:
    case STATUS_SERVER_DOWN:
      return true;
    case STATUS_BOOT_RGB:
      return wifi_ssid.length() == 0 || !everFullyOk;
    default:
      return false;
  }
}

bool softApDesired() {
  if (fillLightActive || portalSessionHold) return true;
  // Setup / fault statuses always need the portal. Clear sticky denial from
  // finish-config or button-off so the device cannot be stranded with red UI
  // and SoftAP permanently off.
  if (statusRequiresSoftAp()) {
    setHotspotUserDenied(false, "fault/setup needs SoftAP");
    return true;
  }
  if (hotspotUserDenied) return false;
  if (statusUi == STATUS_TALLY) return apManualHold;
  if (statusUi == STATUS_TALLY_GRACE) return false;
  // WIFI_CONNECTING / SOCKET_CONNECTING: keep AP unless user denied.
  return true;
}

void stopHotspotHardware();
void startCaptivePortal();

void syncSoftApPolicy() {
  if (softApDesired()) {
    if (!captivePortalActive &&
        millis() - portalLastStartAttemptMs >= PORTAL_START_RETRY_MS) {
      startCaptivePortal();
    }
  } else if (captivePortalActive && !(statusUi == STATUS_TALLY && apManualHold)) {
    stopHotspotHardware();
  }
}

void updateStatusUi() {
  const StatusUi previous = statusUi;

  if (millis() - startupDisplayInitializedMs < STARTUP_RGB_TEST_MS) {
    statusUi = STATUS_BOOT_RGB;
  } else {
    const bool wifiOk = stationWifiConnected();
    if (wifi_ssid.length() == 0) {
      linkDropSinceMs = 0;
      statusUi = STATUS_SETUP;
    } else if (!wifiOk) {
      if (everFullyOk) {
        if (linkDropSinceMs == 0) linkDropSinceMs = millis();
        if (millis() - linkDropSinceMs < LINK_DROP_GRACE_MS) {
          statusUi = STATUS_TALLY_GRACE;
        } else {
          statusUi = STATUS_WIFI_FAIL;
        }
      } else if (!wifiConnectCycleFailed && wifiPhase == WIFI_CONNECTING) {
        statusUi = STATUS_WIFI_CONNECTING;
      } else {
        statusUi = STATUS_WIFI_FAIL;
      }
    } else if (!webSocketConfigured) {
      linkDropSinceMs = 0;
      statusUi = STATUS_NO_SERVER;
    } else if (!socketConnected) {
      if (everFullyOk) {
        if (linkDropSinceMs == 0) linkDropSinceMs = millis();
        if (millis() - linkDropSinceMs < LINK_DROP_GRACE_MS) {
          statusUi = STATUS_TALLY_GRACE;
        } else {
          socketConnectCycleFailed = true;
          statusUi = STATUS_SERVER_DOWN;
        }
      } else if (!socketConnectCycleFailed) {
        if (socketStatusDeadlineMs == 0) {
          socketStatusDeadlineMs = millis() + SOCKET_STATUS_TIMEOUT_MS;
        } else if (millis() >= socketStatusDeadlineMs) {
          socketConnectCycleFailed = true;
          statusUi = STATUS_SERVER_DOWN;
        } else {
          statusUi = STATUS_SOCKET_CONNECTING;
        }
      } else {
        statusUi = STATUS_SERVER_DOWN;
      }
    } else {
      linkDropSinceMs = 0;
      socketStatusDeadlineMs = 0;
      socketConnectCycleFailed = false;
      wifiConnectCycleFailed = false;
      if (!everFullyOk) {
        everFullyOk = true;
        applyDisplaySettings();
      }
      if (statusUi != STATUS_TALLY) {
        // Portal mode switch asked to keep the phone on the AP once tally is up.
        apManualHold = portalSessionHold;
        portalSessionHold = false;
      }
      setHotspotUserDenied(false, "fully OK / tally");
      statusUi = STATUS_TALLY;
    }
  }

  if (statusUi != previous) {
    Serial.printf("[status] %s -> %s\n", statusUiName(previous), statusUiName(statusUi));
  }
}
#ifdef C3_MINI_WIFI_COMPAT

void configureC3MiniPortalWiFi() {
  WiFi.setSleep(WIFI_PS_NONE);
  WiFi.setTxPower(WIFI_POWER_8_5dBm);
}
#endif

void startWiFiConnect() {
  if (wifi_ssid.length() == 0) {
    wifiPhase = WIFI_FAILED;
    wifiConnectCycleFailed = true;
    Serial.println("[wifi] STA connect skipped (no SSID)");
    return;
  }
  WiFi.mode(captivePortalActive ? WIFI_AP_STA : WIFI_STA);
  WiFi.setSleep(WIFI_PS_NONE);
  WiFi.setAutoReconnect(true);
  if (device_hostname.length() > 0) {
    WiFi.setHostname(device_hostname.c_str());
  }
#ifdef C3_MINI_WIFI_COMPAT
  configureC3MiniPortalWiFi();
#endif
  Serial.printf("[wifi] STA connecting ssid=%s hostname=%s apActive=%d\n",
                wifi_ssid.c_str(), device_hostname.c_str(), captivePortalActive ? 1 : 0);
  if (wifi_password.length() > 0) {
    WiFi.begin(wifi_ssid.c_str(), wifi_password.c_str());
  } else {
    WiFi.begin(wifi_ssid.c_str());
  }
  wifiPhase = WIFI_CONNECTING;
  wifiPhaseStartedMs = millis();
}

void pollWiFiConnect() {
  if (wifiPhase != WIFI_CONNECTING) {
    return;
  }
  if (WiFi.status() == WL_CONNECTED) {
    wifiPhase = WIFI_CONNECTED;
    wifiConnectCycleFailed = false;
    Serial.printf("[wifi] STA connected ip=%s\n", WiFi.localIP().toString().c_str());
    return;
  }
  if (millis() - wifiPhaseStartedMs >= WIFI_CONNECT_TIMEOUT_MS) {
    wifiPhase = WIFI_FAILED;
    wifiConnectCycleFailed = true;
    wifiLastRetryMs = millis();
    Serial.printf("[wifi] STA connect timeout ssid=%s status=%d\n",
                  wifi_ssid.c_str(), static_cast<int>(WiFi.status()));
  }
}

String jsonIdentifier(JsonVariantConst value) {
  if (value.is<const char*>()) return String(value.as<const char*>());
  String result;
  serializeJson(value, result);
  return result;
}

int cameraNumberFromName(const String& name) {
  int number = 0;
  bool foundNumber = false;
  for (size_t i = 0; i < name.length(); ++i) {
    if (isDigit(name[i])) {
      number = number * 10 + (name[i] - '0');
      foundNumber = true;
    } else if (foundNumber) {
      break;
    }
  }
  return number;
}

String busTypeForId(const String& busId) {
  JsonDocument buses;
  if (deserializeJson(buses, busOptionsPayload)) return "";
  for (JsonVariantConst bus : buses.as<JsonArrayConst>()) {
    if (jsonIdentifier(bus["id"]) == busId) {
      return String(bus["type"] | "");
    }
  }
  return "";
}

int cameraNumberForDeviceId(const String& deviceIdToFind) {
  JsonDocument devices;
  if (deserializeJson(devices, devicesPayload)) return 0;
  for (JsonVariantConst device : devices.as<JsonArrayConst>()) {
    if (jsonIdentifier(device["id"]) == deviceIdToFind) {
      return cameraNumberFromName(String(device["name"] | ""));
    }
  }
  return 0;
}

void refreshSelectedCameraTally(const char* origin);

String deviceIdForCameraNumber(int camera) {
  JsonDocument devices;
  if (deserializeJson(devices, devicesPayload)) return "";
  for (JsonVariantConst device : devices.as<JsonArrayConst>()) {
    if (cameraNumberFromName(String(device["name"] | "")) != camera) continue;
    const String id = jsonIdentifier(device["id"]);
    if (id.length() > 0) return id;
  }
  return "";
}

void registerListenerClient() {
  if (!socketBegun || !socketConnected) return;
  if (deviceId.length() == 0) return;
  if (listenerClientId.length() == 0) initListenerClientId();
  // Always reuse the same internalId. TA AddListenerClient rematches an
  // inactive row when deviceId+listenerType+ip match; without a stable id and
  // with repeated connects on camera switch, the UI accumulates duplicates.
  String listener = "[\"listenerclient_connect\",{\"deviceId\":\"" + deviceId +
                    "\",\"internalId\":\"" + listenerClientId +
                    "\",\"listenerType\":\"Tallighty-Node\",\"canBeReassigned\":true,"
                    "\"canBeFlashed\":true,\"supportsChat\":false}]";
  socket.sendEVENT(listener);
  listenerClientSent = true;
  Serial.printf("[socket] listenerclient_connect deviceId=%s internalId=%s\n",
                deviceId.c_str(), listenerClientId.c_str());
}

// Update the linked TA device for this already-registered listener (same
// socket / same internalId). Prefer this over another listenerclient_connect.
void reassignListenerClient(const String& oldDeviceId, const String& newDeviceId) {
  if (!socketBegun || !socketConnected) return;
  if (oldDeviceId.length() == 0 || newDeviceId.length() == 0) return;
  if (oldDeviceId == newDeviceId) return;
  if (!listenerClientSent) {
    registerListenerClient();
    return;
  }
  String payload = "[\"listener_reassign_object\",{\"oldDeviceId\":\"" + oldDeviceId +
                   "\",\"newDeviceId\":\"" + newDeviceId + "\"}]";
  socket.sendEVENT(payload);
  Serial.printf("[socket] listener_reassign_object %s→%s\n",
                oldDeviceId.c_str(), newDeviceId.c_str());
}

void clearSelectedDeviceStateCache() {
  deviceStatesPayload = "[]";
  isProgram = false;
  isPreview = false;
}

void applyLocalCameraSelection(int camera, const char* origin) {
  camera = constrain(camera, CAMERA_NUM_MIN, cameraMax());
  const int previousCamera = targetCameraNum;
  const String previousDeviceId = deviceId;
  targetCameraNum = pendingCameraNum = camera;
  pendingServerDeviceId = "";
  pendingServerDeviceIsReassign = false;
  // Drop previous camera's cached tally so leftovers cannot linger.
  clearSelectedDeviceStateCache();
  deviceId = deviceIdForCameraNumber(camera);
  Serial.printf("[cam] switch %d→%d deviceId=%s (%s)\n", previousCamera, camera,
                deviceId.length() > 0 ? deviceId.c_str() : "(none)", origin);
  persistDisplaySettings();
  // Same listener identity: update assignment in place — never mint a new client.
  if (previousDeviceId.length() > 0 && deviceId.length() > 0 &&
      previousDeviceId != deviceId) {
    reassignListenerClient(previousDeviceId, deviceId);
  } else if (!listenerClientSent) {
    registerListenerClient();
  }
  requestSelectedDeviceStateSnapshot();
}

bool cachedDeviceStatesAvailable() {
  JsonDocument states;
  return !deserializeJson(states, deviceStatesPayload) &&
         states.as<JsonArrayConst>().size() > 0;
}

void recomputeTallyFromCachedStates() {
  JsonDocument document;
  if (deserializeJson(document, deviceStatesPayload)) {
    return;
  }
  const JsonArrayConst states = document.as<JsonArrayConst>();
  isProgram = false;
  isPreview = false;
  for (JsonVariantConst state : states) {
    JsonArrayConst sources = state["sources"].as<JsonArrayConst>();
    if (sources.isNull() || sources.size() == 0) continue;
    const String deviceStateId = jsonIdentifier(state["deviceId"]);
    if (deviceId.length() > 0) {
      if (deviceStateId != deviceId) continue;
    } else if (cameraNumberForDeviceId(deviceStateId) != targetCameraNum) {
      continue;
    }
    const String busType = busTypeForId(jsonIdentifier(state["busId"]));
    if (busType == "program") isProgram = true;
    if (busType == "preview") isPreview = true;
  }
}

void sendSocketEvent(JsonDocument& packet) {
  if (!socketBegun || !socketConnected) return;
  String serialized;
  serializeJson(packet, serialized);
  socket.sendEVENT(serialized);
}

void requestSelectedDeviceStateSnapshot() {
  if (!socketBegun || !socketConnected) return;
  String id = deviceId;
  if (id.length() == 0) {
    id = deviceIdForCameraNumber(targetCameraNum);
  }
  if (id.length() == 0) {
    socket.sendEVENT("[\"devices\"]");
    return;
  }
  JsonDocument request;
  JsonArray event = request.to<JsonArray>();
  event.add("device_states");
  event.add(id);
  sendSocketEvent(request);
}

void applyServerCameraAssignment(const String& newDeviceId, const char* source) {
  const bool authoritativeReassign = strcmp(source, "reassign") == 0;
  const String previousDeviceId = deviceId;
  const int cameraNumber = cameraNumberForDeviceId(newDeviceId);
  if (cameraNumber < CAMERA_NUM_MIN || cameraNumber > CAMERA_NUM_ADVANCED_MAX) {
    pendingServerDeviceId = newDeviceId;
    pendingServerDeviceIsReassign = authoritativeReassign;
    deviceId = newDeviceId;
    persistDisplaySettings();
    if (authoritativeReassign && previousDeviceId.length() > 0 &&
        previousDeviceId != newDeviceId) {
      reassignListenerClient(previousDeviceId, newDeviceId);
    } else if (!listenerClientSent) {
      registerListenerClient();
    }
    if (socketBegun && socketConnected) socket.sendEVENT("[\"devices\"]");
    return;
  }
  deviceId = newDeviceId;
  pendingServerDeviceId = "";
  pendingServerDeviceIsReassign = false;
  persistDisplaySettings();
  if (authoritativeReassign) {
    const int previousCamera = targetCameraNum;
    if (cameraNumber > CAMERA_NUM_NORMAL_MAX) {
      advancedCamera = true;
      hideCameraNumber = true;
    }
    targetCameraNum = pendingCameraNum = constrain(cameraNumber, CAMERA_NUM_MIN, cameraMax());
    clearSelectedDeviceStateCache();
    Serial.printf("[cam] switch %d→%d deviceId=%s (reassign)\n", previousCamera,
                  targetCameraNum, deviceId.c_str());
    persistDisplaySettings();
    if (previousDeviceId.length() > 0 && previousDeviceId != newDeviceId) {
      reassignListenerClient(previousDeviceId, newDeviceId);
    } else if (!listenerClientSent) {
      registerListenerClient();
    }
    requestSelectedDeviceStateSnapshot();
  } else if (!listenerClientSent) {
    registerListenerClient();
  }
  if (socketBegun && socketConnected) socket.sendEVENT("[\"devices\"]");
}

void updateDevices(JsonVariantConst data) {
  JsonArrayConst devices = data.as<JsonArrayConst>();
  if (devices.isNull()) devices = data["devices"].as<JsonArrayConst>();
  if (devices.isNull()) {
    return;
  }
  serializeJson(devices, devicesPayload);
  if (pendingServerDeviceId.length() > 0) {
    applyServerCameraAssignment(
        pendingServerDeviceId,
        pendingServerDeviceIsReassign ? "reassign" : "deviceId");
  } else if (deviceId.length() == 0) {
    const String matchedDeviceId = deviceIdForCameraNumber(targetCameraNum);
    if (matchedDeviceId.length() > 0) {
      deviceId = matchedDeviceId;
      persistDisplaySettings();
      // First device binding after connect — register once with stable id.
      if (!listenerClientSent) registerListenerClient();
    }
  }
  requestSelectedDeviceStateSnapshot();
  if (cachedDeviceStatesAvailable()) {
    recomputeTallyFromCachedStates();
    return;
  }
  isProgram = false;
  isPreview = false;
  for (JsonVariantConst device : devices) {
    const int cameraNumber = cameraNumberFromName(String(device["name"] | ""));
    const int mode = device["mode"] | 0;
    if (cameraNumber == targetCameraNum && mode != 0) {
      isProgram = mode == 1;
      isPreview = mode == 2;
    }
  }
}

void updateBusOptions(JsonVariantConst data) {
  JsonArrayConst buses = data.as<JsonArrayConst>();
  if (buses.isNull()) buses = data["bus_options"].as<JsonArrayConst>();
  if (buses.isNull()) {
    return;
  }
  serializeJson(buses, busOptionsPayload);
  if (cachedDeviceStatesAvailable()) recomputeTallyFromCachedStates();
}

void updateDeviceStates(JsonVariantConst data) {
  JsonArrayConst states = data.as<JsonArrayConst>();
  if (states.isNull()) states = data["device_states"].as<JsonArrayConst>();
  if (states.isNull()) {
    return;
  }

  // Keep only the selected camera's device — ignore other-device pushes so they
  // cannot overwrite tally, and never merge multi-device history into the cache.
  JsonDocument selectedDocument;
  JsonArray selectedStates = selectedDocument.to<JsonArray>();
  bool sawSelected = false;
  bool sawOther = false;
  for (JsonVariantConst state : states) {
    const String stateDeviceId = jsonIdentifier(state["deviceId"]);
    if (stateDeviceId.length() == 0) continue;
    if (deviceId.length() > 0) {
      if (stateDeviceId == deviceId) {
        selectedStates.add(state);
        sawSelected = true;
      } else {
        sawOther = true;
      }
    } else if (cameraNumberForDeviceId(stateDeviceId) == targetCameraNum) {
      selectedStates.add(state);
      sawSelected = true;
    } else {
      sawOther = true;
    }
  }
  if (!sawSelected && sawOther) {
    return;
  }

  serializeJson(selectedStates, deviceStatesPayload);
  recomputeTallyFromCachedStates();
}

void refreshSelectedCameraTally(const char* origin) {
  (void)origin;
  requestSelectedDeviceStateSnapshot();
  if (cachedDeviceStatesAvailable()) {
    recomputeTallyFromCachedStates();
  }
}

void socketEvent(socketIOmessageType_t type, uint8_t* payload, size_t length) {
  switch (type) {
    case sIOtype_CONNECT: {
      socketConnected = true;
      listenerClientSent = false;
      socketConnectCycleFailed = false;
      socketStatusDeadlineMs = 0;
      Serial.printf("[socket] connected %s:%d\n", ta_server_ip.c_str(), ta_server_port);
      registerListenerClient();
      requestSelectedDeviceStateSnapshot();
      break;
    }
    case sIOtype_DISCONNECT:
      socketConnected = false;
      listenerClientSent = false;
      Serial.println("[socket] disconnected");
      break;
    case sIOtype_ERROR:
      Serial.println("[socket] error");
      break;
    case sIOtype_EVENT: {
      JsonDocument event;
      if (deserializeJson(event, payload, length)) {
        return;
      }
      JsonArrayConst packet = event.as<JsonArrayConst>();
      if (packet.isNull() || packet.size() < 1) return;
      const String eventName = String(packet[0] | "");
      JsonVariantConst data = packet[1];
      if (eventName == "flash") {
        triggerHardwareFlashRoutine();
      } else if (eventName == "reassign") {
        if (packet.size() < 3 || !packet[1].is<const char*>() ||
            !packet[2].is<const char*>()) {
          return;
        }
        const String newDeviceId = String(packet[2].as<const char*>());
        if (newDeviceId.length() == 0 || newDeviceId.length() > 128) {
          return;
        }
        applyServerCameraAssignment(newDeviceId, "reassign");
      } else if (eventName == "deviceId") {
        if (data.is<const char*>()) {
          const String configuredDeviceId = String(data.as<const char*>());
          if (configuredDeviceId.length() > 0 && configuredDeviceId.length() <= 128) {
            applyServerCameraAssignment(configuredDeviceId, "deviceId");
          }
        }
      } else if (eventName == "bus_options") {
        updateBusOptions(data);
      } else if (eventName == "devices") {
        updateDevices(data);
      } else if (eventName == "device_states") {
        updateDeviceStates(data);
      }
      break;
    }
    default:
      break;
  }
}

void stopWebSocketClient() {
  if (socketBegun) {
    socket.disconnect();
  }
  socketConnected = false;
  listenerClientSent = false;
  socketBegun = false;
  webSocketConfigured = false;
}

void configureWebSocket() {
  webSocketConfigured = ta_server_ip.length() > 0;
  if (!webSocketConfigured) {
    stopWebSocketClient();
    Serial.println("[socket] not configured (no server IP)");
    Serial.flush();
    return;
  }
  if (socketBegun) {
    socket.disconnect();
    socketBegun = false;
  }
  socketConnected = false;
  listenerClientSent = false;
  socket.onEvent(socketEvent);
  socket.begin(ta_server_ip.c_str(), ta_server_port, "/socket.io/?EIO=3");
  socket.setReconnectInterval(5000);
  socketBegun = true;
  Serial.printf("[socket] begin %s:%d\n", ta_server_ip.c_str(), ta_server_port);
  Serial.flush();
}

bool mountLittleFs() {
  // Do not auto-format on mount failure: formatting wipes a previously
  // uploaded data/index.html and leaves the captive portal empty.
  littleFsMounted = LittleFS.begin(false);
  if (!littleFsMounted) {
    Serial.println("[boot] LittleFS mount FAIL — flash uploadfs (no auto-format)");
    Serial.flush();
    return false;
  }
  Serial.println("[boot] LittleFS mount ok");
  if (LittleFS.exists("/index.html")) {
    File index = LittleFS.open("/index.html", "r");
    const size_t size = index ? index.size() : 0;
    if (index) index.close();
    Serial.printf("[boot] /index.html present size=%u\n", static_cast<unsigned>(size));
  } else {
    Serial.println("[boot] /index.html MISSING — run: pio run -c platformio.c3-mini.ini -e c3-mini -t uploadfs");
  }
  Serial.flush();
  return true;
}

void initNetworkSubsystem() {
  mountLittleFs();
  initDeviceWifiIdentity();
  initListenerClientId();
  Serial.printf("[boot] SoftAP ssid=%s hostname=%s\n",
                ap_ssid.c_str(), device_hostname.c_str());
  Serial.flush();
  // Hostname must be set before SoftAP / STA bring-up.
  WiFi.setHostname(device_hostname.c_str());
  if (!preferences.begin("tally-store", false)) {
    Serial.println("[boot] preferences open failed");
  }
  const bool hasStoredSSID = preferences.isKey("ssid");
  if (hasStoredSSID) {
    String storedSSID = preferences.getString("ssid", "");
    if (storedSSID.length() > 0) {
      wifi_ssid = storedSSID;
    }
  }
  if (preferences.isKey("pass")) {
    wifi_password = preferences.getString("pass", "");
  }
  {
    const String storedApPass = preferences.isKey("ap_pass")
                                  ? preferences.getString("ap_pass", "")
                                  : String("");
    const String defaultApPass = String("ts") + ap_id_suffix;
    // Missing / invalid / old fixed default → "ts" + SSID digits.
    if (storedApPass.length() == 0 ||
        storedApPass == AP_PASSWORD_LEGACY_DEFAULT ||
        storedApPass.length() < 8 || storedApPass.length() > 63) {
      ap_password = defaultApPass;
      preferences.putString("ap_pass", ap_password);
    } else {
      ap_password = storedApPass;
    }
  }
  if (preferences.isKey("server_ip")) {
    String storedServer = preferences.getString("server_ip", "");
    if (storedServer.length() > 0) {
      ta_server_ip = storedServer;
    }
  }
  advancedCamera = preferences.getUChar("adv_cam", 0) != 0;
  hideCameraNumber = preferences.getUChar("hide_cam", 0) != 0;
  talentFillAssist = preferences.getUChar("tal_fill", 0) != 0;
  if (advancedCamera) hideCameraNumber = true;
  targetCameraNum = constrain(preferences.getUChar("camera", targetCameraNum),
                              CAMERA_NUM_MIN, cameraMax());
  pendingCameraNum = targetCameraNum;
  deviceId = preferences.isKey("cam_dev_id")
               ? preferences.getString("cam_dev_id", "")
               : String("");
  if (preferences.isKey("pending_camera")) preferences.remove("pending_camera");
  if (preferences.isKey("producer_user")) preferences.remove("producer_user");
  if (preferences.isKey("producer_pass")) preferences.remove("producer_pass");
  int legacyTextPercent = 5;
  int legacyBgPercent = 5;
  if (preferences.isKey("text_pct")) {
    legacyTextPercent = constrain(preferences.getUChar("text_pct", 5), 0, 100);
  } else if (preferences.isKey("bright_pct")) {
    legacyTextPercent = constrain(preferences.getUChar("bright_pct", 5), 0, 100);
  } else {
    const uint8_t legacyBrightness = preferences.getUChar("brightness", 26);
    legacyTextPercent = constrain((legacyBrightness * 50 + 127) / 255, 1, 50);
  }
  legacyBgPercent = preferences.isKey("bg_pct")
                      ? constrain(preferences.getUChar("bg_pct", legacyTextPercent), 0, 100)
                      : legacyTextPercent;
  if (preferences.isKey("cam_txt")) {
    camTextBrightnessPercent = constrain(preferences.getUChar("cam_txt", legacyTextPercent), 0, 100);
    camBgBrightnessPercent = constrain(preferences.getUChar("cam_bg", legacyBgPercent), 0, 100);
    talTextBrightnessPercent = constrain(preferences.getUChar("tal_txt", legacyTextPercent), 0, 100);
    talBgBrightnessPercent = constrain(preferences.getUChar("tal_bg", legacyBgPercent), 0, 100);
  } else {
    camTextBrightnessPercent = talTextBrightnessPercent = legacyTextPercent;
    camBgBrightnessPercent = talBgBrightnessPercent = legacyBgPercent;
  }
  preferences.putUChar("cam_txt", camTextBrightnessPercent);
  preferences.putUChar("cam_bg", camBgBrightnessPercent);
  preferences.putUChar("tal_txt", talTextBrightnessPercent);
  preferences.putUChar("tal_bg", talBgBrightnessPercent);
  preferences.putUChar("text_pct", camTextBrightnessPercent);
  preferences.putUChar("bg_pct", camBgBrightnessPercent);
  preferences.putUChar("bright_schema", 5);
  preferences.putUChar("hide_cam", hideCameraNumber ? 1 : 0);
  preferences.putUChar("adv_cam", advancedCamera ? 1 : 0);
  preferences.putUChar("tal_fill", talentFillAssist ? 1 : 0);
  if (preferences.isKey("bright_pct")) preferences.remove("bright_pct");
  if (preferences.isKey("brightness")) preferences.remove("brightness");
  const uint8_t storedRotation = constrain(preferences.getUChar("rotation", DEFAULT_CAMERA_ROTATION), 0, 3);
  cameraRotation = constrain(preferences.getUChar("rot_left", storedRotation), 0, 3);
  preferences.putUChar("rotation", cameraRotation);
  screensSwapped = preferences.getUChar("screen_swap", 0) != 0;
  if (preferences.isKey("rot_left")) preferences.remove("rot_left");
  if (preferences.isKey("rot_right")) preferences.remove("rot_right");
  if (preferences.isKey("flip")) preferences.remove("flip");
  syncCommittedBrightness();
  preferences.end();
  loadFillLightSettings();
  applyDisplaySettings();
  tryImportConfigFromLittleFs();
  Serial.printf("[boot] cfg ssid=%s server=%s cam=%d\n",
                wifi_ssid.length() ? wifi_ssid.c_str() : "(none)",
                ta_server_ip.length() ? ta_server_ip.c_str() : "(none)",
                targetCameraNum);
  Serial.flush();

  // SoftAP / portal must come up even with empty server IP and empty FS.
  // Bring WiFi up before WebServer / Socket.IO so FreeRTOS wifi locks exist.
  wifiLastRetryMs = millis();
  portalLastStartAttemptMs = millis() - PORTAL_START_RETRY_MS;
  updateStatusUi();
  Serial.println("[boot] SoftAP policy");
  Serial.flush();
  syncSoftApPolicy();
  Serial.println("[boot] config web server");
  Serial.flush();
  startConfigWebServer();

  configureWebSocket();
  if (wifi_ssid.length() > 0) {
    startWiFiConnect();
  }
}

void maintainNetworkConnections() {
  if (fillLightActive) return;
  if (wifi_ssid.length() > 0) {
    if (wifiPhase == WIFI_CONNECTING) {
      pollWiFiConnect();
    } else if (WiFi.status() != WL_CONNECTED) {
      if (wifiPhase == WIFI_CONNECTED) {
        wifiPhase = WIFI_FAILED;
        wifiConnectCycleFailed = true;
        Serial.printf("[wifi] STA lost link status=%d\n", static_cast<int>(WiFi.status()));
      }
      unsigned long now = millis();
      if (wifiPhase != WIFI_CONNECTING && now - wifiLastRetryMs >= WIFI_RETRY_INTERVAL_MS) {
        wifiLastRetryMs = now;
        startWiFiConnect();
      }
    }
    if (WiFi.status() == WL_CONNECTED) {
      if (wifiPhase != WIFI_CONNECTED) {
        wifiPhase = WIFI_CONNECTED;
        wifiConnectCycleFailed = false;
        Serial.printf("[wifi] STA recovered ip=%s\n", WiFi.localIP().toString().c_str());
      }
      if (webSocketConfigured && socketBegun) {
        socket.loop();
      }
    }
  }
  updateStatusUi();
  syncSoftApPolicy();
}

void triggerHardwareFlashRoutine() {
  for(int i = 0; i < 4; i++) {
    matrixCamera.fillScreen(matrixCamera.Color(255, 255, 255));
    matrixTalent.fillScreen(matrixTalent.Color(255, 255, 255));
    matrixCamera.show();
    matrixTalent.show();
    delay(100);
    matrixCamera.fillScreen(0);
    matrixTalent.fillScreen(0);
    matrixCamera.show();
    matrixTalent.show();
    delay(100);
  }
}

void stopHotspotHardware() {
  if (!captivePortalActive) return;
  Serial.println("[hotspot] SoftAP stop");
  dnsServer.stop();
  captivePortalActive = false;
  portalBrightnessTestActive = false;
  WiFi.softAPdisconnect(false);
  WiFi.mode(WIFI_STA);
}

void stopHotspot() {
  setHotspotUserDenied(true, "button off");
  apManualHold = false;
  portalSessionHold = false;
  fillExitStaAtMs = 0;
  fillStaDropAtMs = 0;
  stopHotspotHardware();
}

void enableHotspotFromButton() {
  setHotspotUserDenied(false, "button on");
  if (isFullyOk()) apManualHold = true;
  startCaptivePortal();
}

bool validPortalValue(const String& value, size_t maxLength) {
  if (value.length() == 0 || value.length() > maxLength) return false;
  for (size_t i = 0; i < value.length(); ++i) {
    const uint8_t c = static_cast<uint8_t>(value[i]);
    if (c < 0x20 || c == 0x7f) return false;
  }
  return true;
}

bool boundedIntegerArg(const char* name, int minimum, int maximum, int& result) {
  if (!server.hasArg(name)) return false;
  const String value = server.arg(name);
  if (value.length() == 0 || value.length() > 3) return false;
  for (size_t i = 0; i < value.length(); ++i) {
    if (!isDigit(value[i])) return false;
  }
  result = value.toInt();
  return result >= minimum && result <= maximum;
}

bool loadFaceBrightnessFromForm(int& camText, int& camBg, int& talText, int& talBg) {
  if (server.hasArg("cam_text_brightness")) {
    return boundedIntegerArg("cam_text_brightness", 0, 100, camText) &&
           boundedIntegerArg("cam_bg_brightness", 0, 100, camBg) &&
           boundedIntegerArg("tal_text_brightness", 0, 100, talText) &&
           boundedIntegerArg("tal_bg_brightness", 0, 100, talBg);
  }
  int legacyText = 0;
  int legacyBg = 0;
  if (!boundedIntegerArg("text_brightness", 0, 100, legacyText) ||
      !boundedIntegerArg("background_brightness", 0, 100, legacyBg)) {
    return false;
  }
  camText = talText = legacyText;
  camBg = talBg = legacyBg;
  return true;
}

bool loadFillArgumentsFromForm() {
  if (!server.hasArg("fill_brightness")) return true;
  int bri = fillBrightnessPct;
  int facesArg = fillFaceMask;
  int modeArg = fillMode;
  int colArg = fillColourIndex;
  int fxArg = fillFxIndex;
  int spdArg = fillFxSpeedPct;
  if (!boundedIntegerArg("fill_brightness", 0, 100, bri) ||
      !boundedIntegerArg("fill_faces", 0, 3, facesArg) ||
      !boundedIntegerArg("fill_mode", 0, 1, modeArg) ||
      !boundedIntegerArg("fill_fx", 0, static_cast<int>(FILL_FX_COUNT) - 1, fxArg) ||
      !boundedIntegerArg("fill_fx_speed", 0, 100, spdArg)) {
    return false;
  }
  fillBrightnessPct = bri;
  fillFaceMask = static_cast<uint8_t>(facesArg);
  fillMode = modeArg == static_cast<int>(FILL_MODE_FX) ? FILL_MODE_FX : FILL_MODE_COLOUR;
  fillFxIndex = static_cast<uint8_t>(fxArg);
  fillFxSpeedPct = static_cast<uint8_t>(spdArg);
  if (server.hasArg("fill_rgb_r") && server.hasArg("fill_rgb_g") &&
      server.hasArg("fill_rgb_b")) {
    int rArg = fillRed;
    int gArg = fillGreen;
    int bArg = fillBlue;
    if (!boundedIntegerArg("fill_rgb_r", 0, 255, rArg) ||
        !boundedIntegerArg("fill_rgb_g", 0, 255, gArg) ||
        !boundedIntegerArg("fill_rgb_b", 0, 255, bArg)) {
      return false;
    }
    fillRed = static_cast<uint8_t>(rArg);
    fillGreen = static_cast<uint8_t>(gArg);
    fillBlue = static_cast<uint8_t>(bArg);
  } else if (server.hasArg("fill_colour")) {
    if (!boundedIntegerArg("fill_colour", 0, static_cast<int>(FILL_COLOUR_COUNT) - 1,
                           colArg)) {
      return false;
    }
    fillColourIndex = static_cast<uint8_t>(colArg);
    syncFillRgbFromIndex();
  }
  return true;
}

bool loadDisplayArguments(int& camera, int& camText, int& camBg, int& talText, int& talBg,
                          int& newCameraRotation, bool& newScreensSwapped,
                          bool& newHideCameraNumber, bool& newAdvancedCamera) {
  int advArg = advancedCamera ? 1 : 0;
  int hideArg = hideCameraNumber ? 1 : 0;
  if (server.hasArg("advanced_camera")) {
    if (!boundedIntegerArg("advanced_camera", 0, 1, advArg)) return false;
  }
  if (server.hasArg("hide_camera_number")) {
    if (!boundedIntegerArg("hide_camera_number", 0, 1, hideArg)) return false;
  }
  newAdvancedCamera = advArg != 0;
  newHideCameraNumber = newAdvancedCamera || hideArg != 0;
  const int camMax = newAdvancedCamera ? CAMERA_NUM_ADVANCED_MAX : CAMERA_NUM_NORMAL_MAX;
  if (!boundedIntegerArg("camera", CAMERA_NUM_MIN, camMax, camera) ||
      !loadFaceBrightnessFromForm(camText, camBg, talText, talBg) ||
      !boundedIntegerArg("rotation", 0, 3, newCameraRotation)) return false;
  int swapArg = 0;
  if (server.hasArg("screen_swap")) {
    if (!boundedIntegerArg("screen_swap", 0, 1, swapArg)) return false;
    newScreensSwapped = swapArg != 0;
  } else {
    newScreensSwapped = screensSwapped;
  }
  return true;
}

void applyDisplayArguments(int camText, int camBg, int talText, int talBg, int newCameraRotation,
                           bool newScreensSwapped, bool newHideCameraNumber,
                           bool newAdvancedCamera) {
  camTextBrightnessPercent = camText;
  camBgBrightnessPercent = camBg;
  talTextBrightnessPercent = talText;
  talBgBrightnessPercent = talBg;
  cameraRotation = newCameraRotation;
  const bool swapChanged = screensSwapped != newScreensSwapped;
  screensSwapped = newScreensSwapped;
  advancedCamera = newAdvancedCamera;
  hideCameraNumber = newAdvancedCamera ? true : newHideCameraNumber;
  applyDisplaySettings();
  if (swapChanged) {
    // Same on-device cue as double-click SET: cyan = normal, green = swapped.
    opSwapFeedbackUntilMs = millis() + OP_SWAP_FEEDBACK_MS;
  }
  refreshSelectedCameraTally("portal");
}

void previewDisplaySettings() {
  int camera, camText, camBg, talText, talBg, newCameraRotation;
  bool newScreensSwapped, newHideCameraNumber, newAdvancedCamera;
  if (!loadDisplayArguments(camera, camText, camBg, talText, talBg, newCameraRotation,
                            newScreensSwapped, newHideCameraNumber, newAdvancedCamera)) {
    server.send(400, "text/plain", "Invalid display settings.");
    return;
  }
  bool brightnessPreview = false;
  if (server.hasArg("brightness_preview")) {
    int previewArg = 0;
    if (!boundedIntegerArg("brightness_preview", 0, 1, previewArg)) {
      server.send(400, "text/plain", "Invalid display settings.");
      return;
    }
    brightnessPreview = previewArg != 0;
  }
  portalBrightnessTestActive = brightnessPreview;
  portalFillPreviewActive = false;
  applyDisplayArguments(camText, camBg, talText, talBg, newCameraRotation, newScreensSwapped,
                        newHideCameraNumber, newAdvancedCamera);
  const int previousCamera = targetCameraNum;
  const int nextCamera = constrain(camera, CAMERA_NUM_MIN, cameraMax());
  targetCameraNum = pendingCameraNum = nextCamera;
  pendingServerDeviceId = "";
  pendingServerDeviceIsReassign = false;
  if (previousCamera != nextCamera) {
    const String previousDeviceId = deviceId;
    clearSelectedDeviceStateCache();
    deviceId = deviceIdForCameraNumber(nextCamera);
    Serial.printf("[cam] switch %d→%d deviceId=%s (portal preview)\n", previousCamera,
                  nextCamera, deviceId.length() > 0 ? deviceId.c_str() : "(none)");
    if (previousDeviceId.length() > 0 && deviceId.length() > 0 &&
        previousDeviceId != deviceId) {
      reassignListenerClient(previousDeviceId, deviceId);
    } else if (!listenerClientSent) {
      registerListenerClient();
    }
  }
  refreshSelectedCameraTally("portal preview");
  server.send(200, "text/plain", "Display preview updated.");
}

void saveDisplaySettings() {
  int camera, camText, camBg, talText, talBg, newCameraRotation;
  bool newScreensSwapped, newHideCameraNumber, newAdvancedCamera;
  if (!loadDisplayArguments(camera, camText, camBg, talText, talBg, newCameraRotation,
                            newScreensSwapped, newHideCameraNumber, newAdvancedCamera)) {
    server.send(400, "text/plain", "Invalid display settings.");
    return;
  }
  applyDisplayArguments(camText, camBg, talText, talBg, newCameraRotation, newScreensSwapped,
                        newHideCameraNumber, newAdvancedCamera);
  applyLocalCameraSelection(camera, "portal");
  persistDisplaySettings();
  syncCommittedBrightness();
  server.send(200, "text/plain", "Display settings saved.");
}

void handleFillState() {
  JsonDocument result;
  result["fillBrightness"] = fillBrightnessPct;
  result["fillFaces"] = fillFaceMask;
  result["fillMode"] = fillMode;
  result["fillColour"] = fillColourIndex;
  result["fillRgbR"] = fillRed;
  result["fillRgbG"] = fillGreen;
  result["fillRgbB"] = fillBlue;
  result["fillFx"] = fillFxIndex;
  result["fillFxSpeed"] = fillFxSpeedPct;
  result["fillActive"] = fillLightActive;
  result["version"] = FIRMWARE_VERSION;
  result["apSuffix"] = ap_id_suffix;
  String payload;
  serializeJson(result, payload);
  server.send(200, "application/json", payload);
}

void previewFillSettings() {
  if (!loadFillArgumentsFromForm()) {
    server.send(400, "text/plain", "Invalid fill settings.");
    return;
  }
  applyFillMatrixBrightness();
  applyDisplaySettings();
  if (!fillLightActive) {
    portalFillPreviewActive = true;
  }
  server.send(200, "text/plain", "Fill preview updated.");
}

void saveFillSettings() {
  if (!loadFillArgumentsFromForm()) {
    server.send(400, "text/plain", "Invalid fill settings.");
    return;
  }
  persistFillLightSettings();
  persistDisplaySettings();
  applyFillMatrixBrightness();
  applyDisplaySettings();
  if (!fillLightActive) {
    portalFillPreviewActive = true;
  }
  server.send(200, "text/plain", "Fill settings saved.");
}

void resetRotationSettings() {
  const bool swapChanged = screensSwapped;
  cameraRotation = DEFAULT_CAMERA_ROTATION;
  screensSwapped = false;
  applyDisplaySettings();
  persistDisplaySettings();
  if (swapChanged) {
    opSwapFeedbackUntilMs = millis() + OP_SWAP_FEEDBACK_MS;
  }
  refreshSelectedCameraTally("portal");
  server.send(200, "text/plain", "Rotation reset.");
}

void saveWiFiSettings() {
  const String newSSID = server.arg("ssid");
  const String newPass = server.arg("pass");
  if (!validPortalValue(newSSID, 32) || newPass.length() > 63 ||
      newPass.indexOf('\n') >= 0 || newPass.indexOf('\r') >= 0) {
    server.send(400, "text/plain", "Invalid Wi-Fi settings.");
    return;
  }
  if (!preferences.begin("tally-store", false)) {
    server.send(500, "text/plain", "Unable to save Wi-Fi settings.");
    return;
  }
  preferences.putString("ssid", newSSID);
  preferences.putString("pass", newPass);
  preferences.end();
  wifi_ssid = newSSID;
  wifi_password = newPass;
  configurationApplyPending = true;
  configurationApplyAtMs = millis() + 300;
  Serial.printf("[wifi] saved ssid=%s (reconnect pending)\n", wifi_ssid.c_str());
  server.send(200, "text/plain", "Wi-Fi settings saved. Reconnecting...");
}

bool validSoftApPassword(const String& value) {
  // WPA2 SoftAP requires 8–63 ASCII characters.
  if (value.length() < 8 || value.length() > 63) return false;
  for (size_t i = 0; i < value.length(); ++i) {
    const uint8_t c = static_cast<uint8_t>(value[i]);
    if (c < 0x20 || c == 0x7f) return false;
  }
  return true;
}

void saveHotspotSettings() {
  const String newApPass = server.arg("ap_pass");
  if (!validSoftApPassword(newApPass)) {
    server.send(400, "text/plain", "Hotspot password must be 8–63 characters.");
    return;
  }
  if (!preferences.begin("tally-store", false)) {
    server.send(500, "text/plain", "Unable to save hotspot settings.");
    return;
  }
  preferences.putString("ap_pass", newApPass);
  preferences.end();
  const bool changed = ap_password != newApPass;
  ap_password = newApPass;
  Serial.println("[hotspot] password saved");
  if (changed && captivePortalActive) {
    stopHotspotHardware();
    startCaptivePortal();
  }
  server.send(200, "text/plain", "Hotspot password saved.");
}

void saveServerSettings() {
  const String newServer = server.arg("server");
  if (!validPortalValue(newServer, 253)) {
    server.send(400, "text/plain", "Invalid Tally server setting.");
    return;
  }
  if (!preferences.begin("tally-store", false)) {
    server.send(500, "text/plain", "Unable to save Tally server setting.");
    return;
  }
  preferences.putString("server_ip", newServer);
  preferences.end();
  ta_server_ip = newServer;
  socketConnectCycleFailed = false;
  socketStatusDeadlineMs = 0;
  if (!everFullyOk) linkDropSinceMs = 0;
  configureWebSocket();
  server.send(200, "text/plain", "Tally server setting saved.");
}

void finishConfiguration() {
  const bool stationConnected = WiFi.status() == WL_CONNECTED;
  JsonDocument result;
  result["stationConnected"] = stationConnected;
  if (stationConnected) result["stationIp"] = WiFi.localIP().toString();
  String payload;
  serializeJson(result, payload);
  server.send(200, "application/json", payload);
  // Only suppress SoftAP while station looks OK; fault/setup statuses will
  // clear this via statusRequiresSoftAp() and bring the portal back.
  Serial.printf("[hotspot] finish-config stationConnected=%d\n", stationConnected ? 1 : 0);
  setHotspotUserDenied(stationConnected, "finish-config");
  apManualHold = false;
  portalSessionHold = false;
  fillExitStaAtMs = 0;
  fillStaDropAtMs = 0;
  stopHotspotHardware();
}

bool allFactoryResetButtonsPressed() {
  return digitalRead(PIN_BUTTON_UP) == LOW && digitalRead(PIN_BUTTON_DOWN) == LOW;
}

void resetInMemoryAfterFactoryClear() {
  wifi_ssid = "";
  wifi_password = "";
  ta_server_ip = "";
  ap_password = ap_id_suffix.length() > 0
                  ? String("ts") + ap_id_suffix
                  : String(AP_PASSWORD_LEGACY_DEFAULT);
  deviceId = "";
  listenerClientId = "";
  listenerClientSent = false;
  pendingServerDeviceId = "";
  pendingServerDeviceIsReassign = false;
  targetCameraNum = pendingCameraNum = 1;
  camTextBrightnessPercent = camBgBrightnessPercent = 5;
  talTextBrightnessPercent = talBgBrightnessPercent = 5;
  syncCommittedBrightness();
  cameraRotation = DEFAULT_CAMERA_ROTATION;
  screensSwapped = false;
}

bool clearTallyStoreNvs() {
  if (!preferences.begin("tally-store", false)) return false;
  preferences.clear();
  preferences.end();
  return true;
}

void scheduleFactoryReset() {
  if (!clearTallyStoreNvs()) {
    Serial.println("[reset] unable to clear saved settings");
    return;
  }
  resetInMemoryAfterFactoryClear();
  factoryResetPending = true;
  factoryResetAtMs = millis() + FACTORY_RESET_RESTART_DELAY_MS;
  Serial.println("[reset] settings cleared, restarting soon");
}

void renderFactoryResetButtonHold() {
  const uint8_t pulseBrightness = (statusPulsePercent() * 255 + 50) / 100;
  matrixCamera.setBrightness(pulseBrightness);
  matrixTalent.setBrightness(pulseBrightness);
  matrixCamera.fillScreen(matrixCamera.Color(255, 0, 0));
  matrixTalent.fillScreen(matrixTalent.Color(255, 0, 0));
}

void renderFactoryResetPendingUi() {
  const uint8_t startupBrightness = (10 * 255 + 50) / 100;
  matrixCamera.setBrightness(startupBrightness);
  matrixTalent.setBrightness(startupBrightness);
  matrixCamera.fillScreen(matrixCamera.Color(255, 0, 0));
  matrixTalent.fillScreen(matrixTalent.Color(255, 0, 0));
}

bool tryBootFactoryResetHold() {
  if (!allFactoryResetButtonsPressed()) return false;
  const unsigned long holdStartMs = millis();
  Serial.println("[reset] boot hold: UP+DOWN");
  while (allFactoryResetButtonsPressed()) {
    const unsigned long elapsedMs = millis() - holdStartMs;
    if (elapsedMs >= FACTORY_RESET_BUTTON_HOLD_MS) {
      if (!clearTallyStoreNvs()) {
        Serial.println("[reset] boot hold: NVS clear failed");
        return false;
      }
      renderFactoryResetPendingUi();
      showDisplays();
      Serial.println("[reset] boot hold: factory reset");
      delay(FACTORY_RESET_RESTART_DELAY_MS);
      ESP.restart();
    }
    renderFactoryResetButtonHold();
    showDisplays();
    delay(30);
  }
  return false;
}

void resetAllSettings() {
  if (!clearTallyStoreNvs()) {
    server.send(500, "text/plain", "Unable to clear saved settings.");
    return;
  }
  resetInMemoryAfterFactoryClear();
  factoryResetPending = true;
  factoryResetAtMs = millis() + FACTORY_RESET_RESTART_DELAY_MS;
  server.send(200, "text/plain", "Settings cleared. Restarting...");
}

void handleWiFiScan() {
  WiFi.mode(captivePortalActive ? WIFI_AP_STA : WIFI_STA);
  const int count = WiFi.scanNetworks(false, true);
  JsonDocument result;
  JsonArray networks = result["networks"].to<JsonArray>();
  for (int i = 0; i < count && i < 20; ++i) {
    const String ssid = WiFi.SSID(i);
    if (ssid.length() > 0 && ssid.length() <= 32) networks.add(ssid);
  }
  WiFi.scanDelete();
  String payload;
  serializeJson(result, payload);
  server.send(200, "application/json", payload);
}

void handleDisplayState() {
  JsonDocument result;
  result["camera"] = targetCameraNum;
  result["ssid"] = wifi_ssid;
  result["server"] = ta_server_ip;
  result["camTextBrightness"] = camTextBrightnessPercent;
  result["camBgBrightness"] = camBgBrightnessPercent;
  result["talTextBrightness"] = talTextBrightnessPercent;
  result["talBgBrightness"] = talBgBrightnessPercent;
  result["textBrightness"] = camTextBrightnessPercent;
  result["backgroundBrightness"] = camBgBrightnessPercent;
  result["rotation"] = cameraRotation;
  result["screenSwap"] = screensSwapped;
  result["hideCameraNumber"] = shouldHideCameraDigit();
  result["advancedCamera"] = advancedCamera;
  result["cameraMax"] = cameraMax();
  result["version"] = FIRMWARE_VERSION;
  result["apPass"] = ap_password;
  result["apSuffix"] = ap_id_suffix;
  result["fillActive"] = fillLightActive;
  String payload;
  serializeJson(result, payload);
  server.send(200, "application/json", payload);
}

void handleFillModeEnter() {
  // Portal must not switch Fill/Tally. Hold SET still calls toggleFillLightMode().
  server.send(403, "text/plain", "Use the SET button to change mode.");
}

void handleFillModeExit() {
  server.send(403, "text/plain", "Use the SET button to change mode.");
}

void fillConfigExportDocument(JsonDocument& doc) {
  doc["format"] = "tallighty-config";
  doc["version"] = 1;
  doc["firmware"] = FIRMWARE_VERSION;
  doc["apSuffix"] = ap_id_suffix;
  JsonObject wifi = doc["wifi"].to<JsonObject>();
  wifi["ssid"] = wifi_ssid;
  wifi["pass"] = wifi_password;
  JsonObject hotspot = doc["hotspot"].to<JsonObject>();
  hotspot["pass"] = ap_password;
  JsonObject serverCfg = doc["server"].to<JsonObject>();
  serverCfg["ip"] = ta_server_ip;
  JsonObject display = doc["display"].to<JsonObject>();
  display["camera"] = targetCameraNum;
  display["camTextBrightness"] = camTextBrightnessPercent;
  display["camBgBrightness"] = camBgBrightnessPercent;
  display["talTextBrightness"] = talTextBrightnessPercent;
  display["talBgBrightness"] = talBgBrightnessPercent;
  display["rotation"] = cameraRotation;
  display["screenSwap"] = screensSwapped;
  display["hideCameraNumber"] = hideCameraNumber;
  display["advancedCamera"] = advancedCamera;
  display["talentFillAssist"] = talentFillAssist;
  JsonObject fill = doc["fill"].to<JsonObject>();
  fill["brightness"] = fillBrightnessPct;
  fill["faces"] = fillFaceMask;
  fill["mode"] = fillMode;
  fill["colour"] = fillColourIndex;
  JsonObject fillRgb = fill["rgb"].to<JsonObject>();
  fillRgb["r"] = fillRed;
  fillRgb["g"] = fillGreen;
  fillRgb["b"] = fillBlue;
  fill["fx"] = fillFxIndex;
  fill["fxSpeed"] = fillFxSpeedPct;
}

void handleConfigExport() {
  JsonDocument doc;
  fillConfigExportDocument(doc);
  String payload;
  serializeJsonPretty(doc, payload);
  const String exportName = ap_id_suffix.length() > 0
                              ? String("tallighty-config-") + ap_id_suffix + ".json"
                              : String("tallighty-config.json");
  server.sendHeader("Cache-Control", "no-store");
  server.sendHeader("Content-Disposition",
                    String("attachment; filename=\"") + exportName + "\"");
  server.send(200, "application/json", payload);
}

// USB CDC (115200): the line "export" prints one JSON line, same document as
// GET /config/export. It does not change Fill/Tally mode or the hotspot.
void serviceUsbConfigExport() {
  static char line[8];
  static uint8_t used = 0;
  static bool discard = false;
  while (Serial.available() > 0) {
    const int raw = Serial.read();
    if (raw < 0) break;
    const char c = static_cast<char>(raw);
    if (c == '\r') continue;
    if (c != '\n') {
      if (!discard && used < sizeof(line)) {
        line[used++] = c;
      } else {
        discard = true;
      }
      continue;
    }
    const bool exportCmd = !discard && used == 6 && line[0] == 'e' && line[1] == 'x' &&
                           line[2] == 'p' && line[3] == 'o' && line[4] == 'r' &&
                           line[5] == 't';
    used = 0;
    discard = false;
    if (!exportCmd) continue;
    JsonDocument doc;
    fillConfigExportDocument(doc);
    String payload;
    if (serializeJson(doc, payload) == 0 || payload.length() == 0) continue;
    Serial.println(payload);
    Serial.flush();
  }
}

bool applyImportedConfig(JsonDocument& doc, String& error) {
  if (!doc["format"].is<const char*>() ||
      strcmp(doc["format"], "tallighty-config") != 0) {
    error = "Invalid config format.";
    return false;
  }
  const int fileVersion = doc["version"] | 1;
  if (fileVersion < 1 || fileVersion > 1) {
    error = "Unsupported config version.";
    return false;
  }

  String newSsid = wifi_ssid;
  String newWifiPass = wifi_password;
  String newApPass = ap_password;
  String newServer = ta_server_ip;
  int newCamera = targetCameraNum;
  int newCamText = camTextBrightnessPercent;
  int newCamBg = camBgBrightnessPercent;
  int newTalText = talTextBrightnessPercent;
  int newTalBg = talBgBrightnessPercent;
  int newRotation = cameraRotation;
  bool newSwap = screensSwapped;
  bool newHide = hideCameraNumber;
  bool newAdv = advancedCamera;
  bool newTalFill = talentFillAssist;
  int newFillBri = fillBrightnessPct;
  uint8_t newFillFaces = fillFaceMask;
  uint8_t newFillMode = fillMode;
  uint8_t newFillCol = fillColourIndex;
  uint8_t newFillR = fillRed;
  uint8_t newFillG = fillGreen;
  uint8_t newFillB = fillBlue;
  uint8_t newFillFx = fillFxIndex;
  uint8_t newFillFxSpeed = fillFxSpeedPct;

  if (doc["wifi"].is<JsonObject>()) {
    JsonObject wifi = doc["wifi"].as<JsonObject>();
    if (wifi["ssid"].is<const char*>()) {
      newSsid = String(wifi["ssid"].as<const char*>());
      if (newSsid.length() > 0 && !validPortalValue(newSsid, 32)) {
        error = "Invalid Wi-Fi SSID.";
        return false;
      }
    }
    if (wifi["pass"].is<const char*>()) {
      newWifiPass = String(wifi["pass"].as<const char*>());
      if (newWifiPass.length() > 63 || newWifiPass.indexOf('\n') >= 0 ||
          newWifiPass.indexOf('\r') >= 0) {
        error = "Invalid Wi-Fi password.";
        return false;
      }
    }
  }

  if (doc["hotspot"].is<JsonObject>()) {
    JsonObject hotspot = doc["hotspot"].as<JsonObject>();
    if (hotspot["pass"].is<const char*>()) {
      newApPass = String(hotspot["pass"].as<const char*>());
      if (newApPass.length() < 8 || newApPass.length() > 63 ||
          !validPortalValue(newApPass, 63)) {
        error = "Invalid hotspot password.";
        return false;
      }
    }
  }

  if (doc["server"].is<JsonObject>()) {
    JsonObject serverCfg = doc["server"].as<JsonObject>();
    if (serverCfg["ip"].is<const char*>()) {
      newServer = String(serverCfg["ip"].as<const char*>());
      if (newServer.length() > 0 && !validPortalValue(newServer, 64)) {
        error = "Invalid server IP.";
        return false;
      }
    }
  }

  if (doc["display"].is<JsonObject>()) {
    JsonObject display = doc["display"].as<JsonObject>();
    if (!display["advancedCamera"].isNull()) newAdv = display["advancedCamera"].as<bool>();
    if (!display["hideCameraNumber"].isNull()) newHide = display["hideCameraNumber"].as<bool>();
    if (!display["talentFillAssist"].isNull()) {
      newTalFill = display["talentFillAssist"].as<bool>();
    }
    if (!display["screenSwap"].isNull()) newSwap = display["screenSwap"].as<bool>();
    if (!display["rotation"].isNull()) {
      newRotation = constrain(display["rotation"].as<int>(), 0, 3);
    }
    if (!display["camTextBrightness"].isNull()) {
      newCamText = constrain(display["camTextBrightness"].as<int>(), 0, 100);
    }
    if (!display["camBgBrightness"].isNull()) {
      newCamBg = constrain(display["camBgBrightness"].as<int>(), 0, 100);
    }
    if (!display["talTextBrightness"].isNull()) {
      newTalText = constrain(display["talTextBrightness"].as<int>(), 0, 100);
    }
    if (!display["talBgBrightness"].isNull()) {
      newTalBg = constrain(display["talBgBrightness"].as<int>(), 0, 100);
    }
    if (newAdv) newHide = true;
    const int camMax = newAdv ? CAMERA_NUM_ADVANCED_MAX : CAMERA_NUM_NORMAL_MAX;
    if (!display["camera"].isNull()) {
      newCamera = constrain(display["camera"].as<int>(), CAMERA_NUM_MIN, camMax);
    } else {
      newCamera = constrain(newCamera, CAMERA_NUM_MIN, camMax);
    }
  }

  if (doc["fill"].is<JsonObject>()) {
    JsonObject fill = doc["fill"].as<JsonObject>();
    if (!fill["brightness"].isNull()) {
      newFillBri = constrain(fill["brightness"].as<int>(), 0, 100);
    }
    if (!fill["faces"].isNull()) {
      newFillFaces = constrain(fill["faces"].as<int>(), 0, 3);
    }
    if (!fill["mode"].isNull()) {
      newFillMode = fill["mode"].as<int>() == FILL_MODE_FX ? FILL_MODE_FX : FILL_MODE_COLOUR;
    }
    if (!fill["colour"].isNull()) {
      newFillCol = static_cast<uint8_t>(fill["colour"].as<int>() % FILL_COLOUR_COUNT);
    }
    if (fill["rgb"].is<JsonObject>()) {
      JsonObject rgb = fill["rgb"].as<JsonObject>();
      if (!rgb["r"].isNull()) newFillR = constrain(rgb["r"].as<int>(), 0, 255);
      if (!rgb["g"].isNull()) newFillG = constrain(rgb["g"].as<int>(), 0, 255);
      if (!rgb["b"].isNull()) newFillB = constrain(rgb["b"].as<int>(), 0, 255);
    } else if (!fill["colour"].isNull()) {
      fillColourRgb(newFillCol, newFillR, newFillG, newFillB);
    }
    if (!fill["fx"].isNull()) {
      newFillFx = static_cast<uint8_t>(fill["fx"].as<int>() % FILL_FX_COUNT);
    }
    if (!fill["fxSpeed"].isNull()) {
      newFillFxSpeed = constrain(fill["fxSpeed"].as<int>(), 0, 100);
    }
  }

  if (!preferences.begin("tally-store", false)) {
    error = "Unable to save config.";
    return false;
  }
  preferences.putString("ssid", newSsid);
  preferences.putString("pass", newWifiPass);
  preferences.putString("ap_pass", newApPass);
  preferences.putString("server_ip", newServer);
  preferences.end();

  wifi_ssid = newSsid;
  wifi_password = newWifiPass;
  ap_password = newApPass;
  ta_server_ip = newServer;
  advancedCamera = newAdv;
  hideCameraNumber = newHide;
  talentFillAssist = newTalFill;
  screensSwapped = newSwap;
  cameraRotation = newRotation;
  camTextBrightnessPercent = newCamText;
  camBgBrightnessPercent = newCamBg;
  talTextBrightnessPercent = newTalText;
  talBgBrightnessPercent = newTalBg;
  fillBrightnessPct = newFillBri;
  fillFaceMask = newFillFaces;
  fillMode = newFillMode;
  fillColourIndex = newFillCol;
  fillRed = newFillR;
  fillGreen = newFillG;
  fillBlue = newFillB;
  fillFxIndex = newFillFx;
  fillFxSpeedPct = newFillFxSpeed;
  syncCommittedBrightness();
  persistDisplaySettings();
  persistFillLightSettings();
  applyDisplaySettings();
  applyLocalCameraSelection(newCamera, "config import");
  configureWebSocket();
  configurationApplyPending = true;
  configurationApplyAtMs = millis() + 300;
  return true;
}

void handleConfigImport() {
  if (server.method() != HTTP_POST) {
    server.send(405, "text/plain", "POST only.");
    return;
  }
  if (!server.hasArg("plain")) {
    server.send(400, "text/plain", "Expected JSON body.");
    return;
  }
  const String body = server.arg("plain");
  if (body.length() == 0 || body.length() > 8192) {
    server.send(400, "text/plain", "Invalid config size.");
    return;
  }
  JsonDocument doc;
  const DeserializationError err = deserializeJson(doc, body);
  if (err) {
    server.send(400, "text/plain", "Invalid JSON.");
    return;
  }
  String error;
  if (!applyImportedConfig(doc, error)) {
    server.send(400, "text/plain", error);
    return;
  }
  server.send(200, "text/plain", "Config imported.");
}

void tryImportConfigFromLittleFs() {
  if (!littleFsMounted || !LittleFS.exists(IMPORT_CONFIG_PATH)) {
    return;
  }
  File f = LittleFS.open(IMPORT_CONFIG_PATH, "r");
  if (!f) {
    Serial.println("[boot] import-config open failed");
    return;
  }
  const String body = f.readString();
  f.close();
  if (body.length() == 0 || body.length() > 8192) {
    Serial.println("[boot] import-config invalid size — removed");
    LittleFS.remove(IMPORT_CONFIG_PATH);
    return;
  }
  JsonDocument doc;
  const DeserializationError err = deserializeJson(doc, body);
  if (err) {
    Serial.println("[boot] import-config invalid JSON — removed");
    LittleFS.remove(IMPORT_CONFIG_PATH);
    return;
  }
  String applyError;
  if (applyImportedConfig(doc, applyError)) {
    Serial.println("[boot] applied /import-config.json (one-shot)");
    LittleFS.remove(IMPORT_CONFIG_PATH);
    if (LittleFS.exists(IMPORT_CONFIG_FAILED_PATH)) {
      LittleFS.remove(IMPORT_CONFIG_FAILED_PATH);
    }
  } else {
    Serial.printf("[boot] import-config apply failed: %s\n", applyError.c_str());
    LittleFS.remove(IMPORT_CONFIG_PATH);
    File failed = LittleFS.open(IMPORT_CONFIG_FAILED_PATH, "w");
    if (failed) {
      failed.print(applyError);
      failed.close();
    }
  }
}

void handleOtaStatus() {
  JsonDocument result;
  result["version"] = FIRMWARE_VERSION;
  result["hostname"] = device_hostname;
  result["ip"] = WiFi.localIP().toString();
  result["apIp"] = captivePortalActive ? WiFi.softAPIP().toString() : "";
  result["freeSketchSpace"] = ESP.getFreeSketchSpace();
  result["sketchSize"] = ESP.getSketchSize();
  String payload;
  serializeJson(result, payload);
  server.send(200, "application/json", payload);
}

static void handleOtaUpload(int command) {
  HTTPUpload &upload = server.upload();
  if (upload.status == UPLOAD_FILE_START) {
    Serial.printf("[ota] start cmd=%d name=%s\n", command, upload.filename.c_str());
    if (otaRebootPending) {
      return;
    }
    if (!Update.begin(UPDATE_SIZE_UNKNOWN, command)) {
      Serial.printf("[ota] begin failed: %s\n", Update.errorString());
    }
  } else if (upload.status == UPLOAD_FILE_WRITE) {
    if (Update.isRunning() &&
        Update.write(upload.buf, upload.currentSize) != upload.currentSize) {
      Serial.printf("[ota] write failed: %s\n", Update.errorString());
    }
  } else if (upload.status == UPLOAD_FILE_END) {
    if (Update.isRunning() && !Update.end(true)) {
      Serial.printf("[ota] end failed: %s\n", Update.errorString());
    } else if (!Update.hasError()) {
      Serial.printf("[ota] success bytes=%u\n", upload.totalSize);
    }
  } else if (upload.status == UPLOAD_FILE_ABORTED) {
    Update.abort();
    Serial.println("[ota] aborted");
  }
}

void handleOtaFirmwareUpload() {
  handleOtaUpload(U_FLASH);
}

void handleOtaFilesystemUpload() {
  handleOtaUpload(U_SPIFFS);
}

static void handleOtaFinish(const char *label) {
  if (Update.hasError()) {
    server.send(500, "text/plain", Update.errorString());
    return;
  }
  server.sendHeader("Connection", "close");
  server.send(200, "text/plain", String(label) + " OK. Rebooting...");
  otaRebootPending = true;
  otaRebootAtMs = millis() + OTA_RESTART_DELAY_MS;
}

void handleOtaFirmwareFinish() {
  handleOtaFinish("Firmware");
}

void handleOtaFilesystemFinish() {
  handleOtaFinish("Filesystem");
}

void applyOtaReboot() {
  if (!otaRebootPending || millis() < otaRebootAtMs) return;
  otaRebootPending = false;
  Serial.println("[ota] restarting");
  Serial.flush();
  delay(100);
  ESP.restart();
}

void handleDevicesList() {
  if (socketBegun && socketConnected) {
    socket.sendEVENT("[\"devices\"]");
  }
  JsonDocument src;
  JsonDocument result;
  JsonArray out = result.to<JsonArray>();
  if (!deserializeJson(src, devicesPayload)) {
    for (JsonVariantConst device : src.as<JsonArrayConst>()) {
      JsonObject row = out.add<JsonObject>();
      row["id"] = jsonIdentifier(device["id"]);
      row["name"] = device["name"] | "";
      row["number"] = cameraNumberFromName(String(device["name"] | ""));
    }
  }
  String payload;
  serializeJson(result, payload);
  server.send(200, "application/json", payload);
}

void startCaptivePortal() {
  if (captivePortalActive) {
    return;
  }
  portalLastStartAttemptMs = millis();
  Serial.printf("[hotspot] SoftAP start ssid=%s hostname=%s\n",
                ap_ssid.c_str(), device_hostname.c_str());
  Serial.flush();
  WiFi.mode(fillLightActive ? WIFI_AP : WIFI_AP_STA);
  if (!fillLightActive && device_hostname.length() > 0) {
    WiFi.setHostname(device_hostname.c_str());
  }
#ifdef C3_MINI_WIFI_COMPAT
  WiFi.setSleep(WIFI_PS_NONE);
#endif
  // softAPConfig must run before softAP().
  if (!WiFi.softAPConfig(AP_IP, AP_GW, AP_MASK)) {
    Serial.println("[hotspot] softAPConfig FAILED (continuing)");
  }
  if (!WiFi.softAP(ap_ssid.c_str(), ap_password.c_str())) {
    Serial.println("[hotspot] SoftAP start FAILED");
    Serial.flush();
    return;
  }
#ifdef C3_MINI_WIFI_COMPAT
  // setTxPower requires AP or STA already started.
  configureC3MiniPortalWiFi();
#endif
  const IPAddress activeApIP = WiFi.softAPIP();
  dnsServer.setErrorReplyCode(DNSReplyCode::NoError);
  dnsServer.setTTL(0);
  if (!dnsServer.start(53, "*", activeApIP)) {
    Serial.println("[hotspot] DNS start FAILED (SoftAP still up)");
  }
  startConfigWebServer();
  captivePortalActive = true;
  Serial.printf("[hotspot] SoftAP OK ip=%s (expect %s)\n",
                activeApIP.toString().c_str(), AP_IP.toString().c_str());
  Serial.flush();
}

void startConfigWebServer() {
  if (!portalRoutesRegistered) {
    server.on("/", HTTP_GET, handlePortalPage);
    server.on("/index.html", HTTP_GET, handleTallyPortalPage);
    server.on("/tally", HTTP_GET, handleTallyPortalPage);
    server.on("/fill", HTTP_GET, handleFillPortalPage);
    server.on("/fill.html", HTTP_GET, handleFillPortalPage);
    server.on("/portal-theme.css", HTTP_GET, handlePortalThemeCss);
    // Captive-portal OS probes (Android / iOS / Windows / Kindle). Serve the
    // setup HTML with 200 so mini-browsers show the page (302 alone is flaky).
    server.on("/generate_204", HTTP_ANY, handlePortalPage);
    server.on("/gen_204", HTTP_ANY, handlePortalPage);
    server.on("/hotspot-detect.html", HTTP_ANY, handlePortalPage);
    server.on("/library/test/success.html", HTTP_ANY, handlePortalPage);
    server.on("/connecttest.txt", HTTP_ANY, handlePortalPage);
    server.on("/ncsi.txt", HTTP_ANY, handlePortalPage);
    server.on("/fwlink/", HTTP_ANY, handlePortalPage);
    server.on("/canonical.html", HTTP_ANY, handlePortalPage);
    server.on("/success.txt", HTTP_ANY, handlePortalPage);
    server.on("/scan", HTTP_GET, handleWiFiScan);
    server.on("/display-state", HTTP_GET, handleDisplayState);
    server.on("/fill-state", HTTP_GET, handleFillState);
    server.on("/devices", HTTP_GET, handleDevicesList);
    server.on("/preview-display", HTTP_POST, previewDisplaySettings);
    server.on("/save-display", HTTP_POST, saveDisplaySettings);
    server.on("/preview-fill", HTTP_POST, previewFillSettings);
    server.on("/save-fill", HTTP_POST, saveFillSettings);
    server.on("/mode/fill/enter", HTTP_POST, handleFillModeEnter);
    server.on("/mode/fill/exit", HTTP_POST, handleFillModeExit);
    server.on("/reset-rotation", HTTP_POST, resetRotationSettings);
    server.on("/save-wifi", HTTP_POST, saveWiFiSettings);
    server.on("/save-hotspot", HTTP_POST, saveHotspotSettings);
    server.on("/save-server", HTTP_POST, saveServerSettings);
    server.on("/finish-configuration", HTTP_POST, finishConfiguration);
    server.on("/reset-all-settings", HTTP_POST, resetAllSettings);
    server.on("/config/export", HTTP_GET, handleConfigExport);
    server.on("/config/import", HTTP_POST, handleConfigImport);
    server.on("/ota/status", HTTP_GET, handleOtaStatus);
    server.on("/ota/firmware", HTTP_POST, handleOtaFirmwareFinish, handleOtaFirmwareUpload);
    server.on("/ota/filesystem", HTTP_POST, handleOtaFilesystemFinish, handleOtaFilesystemUpload);
    server.onNotFound([]() {
      if (captivePortalActive) {
        // Any other probe host/path (DNS-hijacked) gets the portal page.
        handlePortalPage();
      } else {
        server.send(404, "text/plain", "Not found.");
      }
    });
    portalRoutesRegistered = true;
  }
  if (!configWebServerActive) {
    server.begin();
    configWebServerActive = true;
  }
}

void maintainCaptivePortal() {
  if (captivePortalActive) {
    dnsServer.processNextRequest();
  }
  if (configWebServerActive) {
    server.handleClient();
  }
}

void applyPendingFillExitStation() {
  if (fillExitStaAtMs == 0 || millis() < fillExitStaAtMs) return;
  fillExitStaAtMs = 0;
  if (fillLightActive || wifi_ssid.length() == 0) return;
  startWiFiConnect();
}

void applyPendingFillStaDrop() {
  if (fillStaDropAtMs == 0 || millis() < fillStaDropAtMs) return;
  fillStaDropAtMs = 0;
  if (!fillLightActive) return;
  WiFi.disconnect(false, false);
}

void applySavedNetworkConfiguration() {
  if (!configurationApplyPending || millis() < configurationApplyAtMs) return;
  configurationApplyPending = false;
  stopWebSocketClient();
  configureWebSocket();
  wifiPhase = WIFI_PHASE_OFF;
  wifiLastRetryMs = millis();
  wifiConnectCycleFailed = false;
  socketConnectCycleFailed = false;
  socketStatusDeadlineMs = 0;
  linkDropSinceMs = 0;
  everFullyOk = false;
  startWiFiConnect();
}

void applyFactoryReset() {
  if (!factoryResetPending || millis() < factoryResetAtMs) return;
  factoryResetPending = false;
  stopWebSocketClient();
  dnsServer.stop();
  WiFi.softAPdisconnect(true);
  WiFi.disconnect(true, true);
  ESP.restart();
}

void handleButtons() {
  static bool lastUpState = HIGH;
  static bool lastSetState = HIGH;
  static bool lastDownState = HIGH;
  static uint8_t upClickCount = 0;
  static uint8_t downClickCount = 0;
  static uint8_t setClickCount = 0;
  static unsigned long upPendingUntilMs = 0;
  static unsigned long downPendingUntilMs = 0;
  static unsigned long setPendingUntilMs = 0;
  static unsigned long setHoldSinceMs = 0;
  static bool setHoldConsumed = false;
  static unsigned long upHoldSinceMs = 0;
  static bool upHoldConsumed = false;
  static unsigned long upBrightnessRepeatMs = 0;
  static unsigned long downHoldSinceMs = 0;
  static bool downHoldConsumed = false;
  static unsigned long downBrightnessRepeatMs = 0;
  static unsigned long lastDebounceTimeUp = 0;
  static unsigned long lastDebounceTimeSet = 0;
  static unsigned long lastDebounceTimeDown = 0;
  static bool setStable = HIGH;
  static bool upStable = HIGH;
  static bool downStable = HIGH;

  bool readingUp = digitalRead(PIN_BUTTON_UP);
  bool readingSet = digitalRead(PIN_BUTTON_SET);
  bool readingDown = digitalRead(PIN_BUTTON_DOWN);
  unsigned long currentTime = millis();
  const bool factoryResetCombo = readingUp == LOW && readingDown == LOW;
  if (factoryResetCombo) {
    if (factoryResetButtonHoldSinceMs == 0) factoryResetButtonHoldSinceMs = currentTime;
    if (!factoryResetPending &&
        currentTime - factoryResetButtonHoldSinceMs >= FACTORY_RESET_BUTTON_HOLD_MS) {
      scheduleFactoryReset();
    }
    upClickCount = 0;
    downClickCount = 0;
    setClickCount = 0;
    setHoldSinceMs = 0;
    setHoldConsumed = false;
    upHoldSinceMs = 0;
    upHoldConsumed = false;
    downHoldSinceMs = 0;
    downHoldConsumed = false;
    lastUpState = readingUp;
    lastSetState = readingSet;
    lastDownState = readingDown;
    return;
  }
  factoryResetButtonHoldSinceMs = 0;

  if (readingSet != lastSetState) {
    lastDebounceTimeSet = currentTime;
  }
  if ((currentTime - lastDebounceTimeSet) > BUTTON_CLICK_DEBOUNCE_MS &&
      readingSet != setStable) {
    const bool wasSet = setStable;
    setStable = readingSet;
    if (wasSet == HIGH && setStable == LOW) {
      setHoldSinceMs = currentTime;
      setHoldConsumed = false;
    } else if (wasSet == LOW && setStable == HIGH) {
      if (setHoldConsumed) {
        setHoldSinceMs = 0;
      } else if (fillLightActive) {
        setClickCount = 1;
        setPendingUntilMs = currentTime + BUTTON_DOUBLE_MS;
      } else if (setClickCount == 0) {
        setClickCount = 1;
        setPendingUntilMs = currentTime + BUTTON_DOUBLE_MS;
      } else if (setClickCount == 1) {
        setClickCount = 2;
        setPendingUntilMs = currentTime + BUTTON_DOUBLE_MS;
      } else {
        setClickCount = 0;
        setPendingUntilMs = 0;
      }
      setHoldSinceMs = 0;
    }
  }
  if (setStable == LOW && !setHoldConsumed && setHoldSinceMs != 0 &&
      currentTime - setHoldSinceMs >= FILL_LIGHT_HOLD_MS) {
    setHoldConsumed = true;
    setClickCount = 0;
    setPendingUntilMs = 0;
    upClickCount = 0;
    downClickCount = 0;
    toggleFillLightMode();
  }

  if (readingUp != lastUpState) {
    lastDebounceTimeUp = currentTime;
  }
  if ((currentTime - lastDebounceTimeUp) > BUTTON_CLICK_DEBOUNCE_MS &&
      readingUp != upStable) {
    const bool wasUp = upStable;
    upStable = readingUp;
    if (wasUp == HIGH && upStable == LOW) {
      upHoldSinceMs = currentTime;
      upHoldConsumed = false;
      upBrightnessRepeatMs = 0;
      if (upClickCount == 0) {
        upClickCount = 1;
        upPendingUntilMs = currentTime + BUTTON_DOUBLE_MS;
      } else if (fillLightActive) {
        upClickCount = 0;
        upPendingUntilMs = 0;
      } else {
        upClickCount = 0;
        cameraRotation = (cameraRotation + 1) % 4;
        applyDisplaySettings();
        persistDisplaySettings();
      }
    } else if (wasUp == LOW && upStable == HIGH) {
      if (upHoldConsumed) {
        upClickCount = 0;
        upPendingUntilMs = 0;
        if (fillLightActive) {
          persistFillLightSettings();
        }
      }
      upHoldSinceMs = 0;
      upHoldConsumed = false;
    }
  }

  if (fillLightActive && upStable == LOW && upHoldSinceMs != 0) {
    if (!upHoldConsumed && currentTime - upHoldSinceMs >= FILL_BRIGHTNESS_HOLD_MS) {
      upHoldConsumed = true;
      upClickCount = 0;
      upPendingUntilMs = 0;
      adjustFillBrightness(-FILL_BRIGHTNESS_STEP);
      upBrightnessRepeatMs = currentTime;
    } else if (upHoldConsumed && currentTime - upBrightnessRepeatMs >= FILL_BRIGHTNESS_REPEAT_MS) {
      adjustFillBrightness(-FILL_BRIGHTNESS_STEP);
      upBrightnessRepeatMs = currentTime;
    }
  } else if (!fillLightActive && upStable == LOW && upHoldSinceMs != 0 && !upHoldConsumed &&
             currentTime - upHoldSinceMs >= HOTSPOT_BUTTON_HOLD_MS) {
    upHoldConsumed = true;
    upClickCount = 0;
    upPendingUntilMs = 0;
    if (captivePortalActive) {
      stopHotspot();
    } else {
      enableHotspotFromButton();
    }
    opHotspotFeedbackUntilMs = currentTime + OP_SWAP_FEEDBACK_MS;
  }

  if (readingDown != lastDownState) {
    lastDebounceTimeDown = currentTime;
  }
  if ((currentTime - lastDebounceTimeDown) > BUTTON_CLICK_DEBOUNCE_MS &&
      readingDown != downStable) {
    const bool wasDown = downStable;
    downStable = readingDown;
    if (wasDown == HIGH && downStable == LOW) {
      downHoldSinceMs = currentTime;
      downHoldConsumed = false;
      downBrightnessRepeatMs = 0;
      if (downClickCount == 0) {
        downClickCount = 1;
        downPendingUntilMs = currentTime + BUTTON_DOUBLE_MS;
      } else if (fillLightActive) {
        downClickCount = 0;
        downPendingUntilMs = 0;
      } else {
        downClickCount = 0;
        cameraRotation = (cameraRotation + 3) % 4;
        applyDisplaySettings();
        persistDisplaySettings();
      }
    } else if (wasDown == LOW && downStable == HIGH) {
      if (downHoldConsumed) {
        downClickCount = 0;
        downPendingUntilMs = 0;
        if (fillLightActive) {
          persistFillLightSettings();
        }
      }
      downHoldSinceMs = 0;
      downHoldConsumed = false;
    }
  }

  if (fillLightActive && downStable == LOW && downHoldSinceMs != 0) {
    if (!downHoldConsumed && currentTime - downHoldSinceMs >= FILL_BRIGHTNESS_HOLD_MS) {
      downHoldConsumed = true;
      downClickCount = 0;
      downPendingUntilMs = 0;
      adjustFillBrightness(FILL_BRIGHTNESS_STEP);
      downBrightnessRepeatMs = currentTime;
    } else if (downHoldConsumed &&
               currentTime - downBrightnessRepeatMs >= FILL_BRIGHTNESS_REPEAT_MS) {
      adjustFillBrightness(FILL_BRIGHTNESS_STEP);
      downBrightnessRepeatMs = currentTime;
    }
  } else if (!fillLightActive && downStable == LOW && downHoldSinceMs != 0 && !downHoldConsumed &&
             currentTime - downHoldSinceMs >= HOTSPOT_BUTTON_HOLD_MS) {
    downHoldConsumed = true;
    downClickCount = 0;
    downPendingUntilMs = 0;
    if (captivePortalActive) {
      stopHotspot();
    } else {
      enableHotspotFromButton();
    }
    opHotspotFeedbackUntilMs = currentTime + OP_SWAP_FEEDBACK_MS;
  }

  // Defer single-click actions until the button is released so a tally hotspot hold
  // (1.5s) is not preceded by the double-click window timeout (500ms) while still held.
  if (upClickCount == 1 && upStable == HIGH && currentTime >= upPendingUntilMs) {
    if (fillLightActive) {
      stepFillShortUpDown(1);
    } else {
      applyLocalCameraSelection(targetCameraNum - 1, "op up");
    }
    upClickCount = 0;
  }
  if (downClickCount == 1 && downStable == HIGH && currentTime >= downPendingUntilMs) {
    if (fillLightActive) {
      stepFillShortUpDown(-1);
    } else {
      applyLocalCameraSelection(targetCameraNum + 1, "op down");
    }
    downClickCount = 0;
  }
  if (setClickCount != 0 && setStable == HIGH && currentTime >= setPendingUntilMs) {
    if (fillLightActive) {
      if (setClickCount == 1) {
        fillFaceMask = FILL_FACE_NEXT[constrain(fillFaceMask, 0, 3)];
        persistFillLightSettings();
      }
    } else if (setClickCount == 1) {
      hideCameraNumber = !hideCameraNumber;
      persistDisplaySettings();
    } else if (setClickCount == 2) {
      screensSwapped = !screensSwapped;
      persistDisplaySettings();
      applyDisplaySettings();
      opSwapFeedbackUntilMs = currentTime + OP_SWAP_FEEDBACK_MS;
    }
    setClickCount = 0;
  }
  lastUpState = readingUp;
  lastSetState = readingSet;
  lastDownState = readingDown;
}

void setup() {
  Serial.begin(115200);
  delay(200);
  Serial.println();
  Serial.println("[boot] Tallighty setup start");
  initDisplay();
  showBootSplash();
  pinMode(PIN_BUTTON_UP, INPUT_PULLUP);
  pinMode(PIN_BUTTON_SET, INPUT_PULLUP);
  pinMode(PIN_BUTTON_DOWN, INPUT_PULLUP);
  tryBootFactoryResetHold();
  initNetworkSubsystem();
  Serial.println("[boot] setup done");
  Serial.flush();
}

void loop() {
  serviceUsbConfigExport();
  handleButtons();
  maintainCaptivePortal();
  if (fillLightActive) {
    applyPendingFillStaDrop();
    if (!captivePortalActive && millis() - portalLastStartAttemptMs >= PORTAL_START_RETRY_MS) {
      syncSoftApPolicy();
    }
  } else {
    applyPendingFillExitStation();
    applySavedNetworkConfiguration();
    maintainNetworkConnections();
  }
  applyFactoryReset();
  applyOtaReboot();
  clearDisplays();
  renderSystem();
  showDisplays();
  delay(30);
}
