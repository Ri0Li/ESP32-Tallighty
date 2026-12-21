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
#include <esp_system.h>

#ifndef FIRMWARE_VERSION
#define FIRMWARE_VERSION "1.2.0"
#endif

#define PIN_BUTTON_UP   0
#define PIN_BUTTON_SET  1
#define PIN_BUTTON_DOWN 3
#define DATA_PIN_CAMERA 21
#define DATA_PIN_TALENT 20
// Factory hotspot name is Tally- plus the last 3 decimal digits of the MAC.
#define AP_SSID_PREFIX "Tally-"
// Two 8x8 panels, back-to-back. r=0 → both GFX 0.
// Portal rotate uses +r on camera and -r on talent so the sandwich keeps
// one shared physical bottom (CW on the front is CCW on the back).
// The PCB is mounted upside down. Button direction is compensated in
// handleButtons (UP decreases the camera). The op dot is drawn in
// the rotated GFX frame, so it stays at the operator's visual bottom-right
// when rotation makes the number upright.
#define MATRIX_NATIVE_ROTATION 0
#define DEFAULT_CAMERA_ROTATION 0
// SoftAP always uses the classic captive-portal address.
static const IPAddress AP_IP(192, 168, 4, 1);
static const IPAddress AP_GW(192, 168, 4, 1);
static const IPAddress AP_MASK(255, 255, 255, 0);
// SoftAP SSID / STA hostname share a 3-digit eFuse MAC suffix.
// The hotspot is an open network. A password is required only for the portal.
String ap_id_suffix;
String factory_ap_ssid;
String ap_ssid;
String device_hostname;
String portalPassword;
String portalSessionToken;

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
// Idle timeout, or a finished hold-to-off, keeps the hotspot from restarting
// until the user holds UP or DOWN or a new setup/fault begins.
bool hotspotIdleSuppressed = false;
bool apManualHold = false;
// First-time setup (no saved Wi-Fi at boot). Its hotspot stays on until
// Confirm finishes setup; after that the hotspot only runs when the
// user holds UP or DOWN. Faults never start it by themselves.
bool firstSetupHotspot = false;
bool firstSetupStopPending = false;
unsigned long firstSetupStopAtMs = 0;
const unsigned long FIRST_SETUP_STOP_DELAY_MS = 1500;
unsigned long hotspotIdleSinceMs = 0;
unsigned long portalLastStartAttemptMs = 0;
const unsigned long PORTAL_START_RETRY_MS = 5000;
const unsigned long HOTSPOT_IDLE_MS = 5UL * 60UL * 1000UL;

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

const unsigned long BUTTON_DEBOUNCE_MS = 25;
// A SET tap cycles brightness. A longer SET hold toggles hide number.
// A short UP or DOWN tap changes the camera. A longer UP or DOWN hold
// toggles the hotspot only if the hold finishes.
const unsigned long SET_TAP_MAX_MS = 350;
const unsigned long HOTSPOT_HOLD_MS = 700;
// UP+DOWN together. The outer ring fills clockwise from the op-dot corner
// in red, slower than the old Flip fade-in. Reset only when that fill
// completes. Releasing earlier cancels.
const unsigned long FACTORY_RESET_COMBO_MS = 2400;
const int CAMERA_NUM_MIN = 1;
const int CAMERA_NUM_MAX = 9;
int targetCameraNum = 1;
int pendingCameraNum = 1;
int crossfadeFromNum = 1;
unsigned long crossfadeStartMs = 0;
bool crossfadeActive = false;
const unsigned long CROSSFADE_MS = 200;
// Reference mix at the bright end of one shared ladder. Presets scale every
// channel by the same amount, so Operator stays dimmer than Talent and the
// number stays brighter than the face.
const int DEFAULT_CAM_TEXT = 40;
const int DEFAULT_CAM_BG = 15;
const int DEFAULT_TAL_TEXT = 75;
const int DEFAULT_TAL_BG = 32;
const uint8_t PRESET_SCALE_PCT[] = {20, 40, 60, 80};
const int PRESET_COUNT = 4;
struct BrightnessMix {
  int camText;
  int camBg;
  int talText;
  int talBg;
};
BrightnessMix brightnessPresets[PRESET_COUNT];
int camTextBrightnessPercent = DEFAULT_CAM_TEXT;
int camBgBrightnessPercent = DEFAULT_CAM_BG;
int talTextBrightnessPercent = DEFAULT_TAL_TEXT;
int talBgBrightnessPercent = DEFAULT_TAL_BG;
int brightnessPreset = 2;
int cameraRotation = DEFAULT_CAMERA_ROTATION;
bool screensSwapped = false;
bool hideCameraNumber = false;
// Hide/unhide fades the digit in place. Boot and factory reset snap.
bool hideNumberFadeActive = false;
unsigned long hideNumberFadeStartMs = 0;
uint8_t hideNumberFadeFrom = 255;
const unsigned long HIDE_NUMBER_FADE_MS = 200;
unsigned long brightnessBarsStartMs = 0;
unsigned long brightnessBarsHoldUntilMs = 0;
const unsigned long BRIGHTNESS_BAR_IN_MS = 160;
const unsigned long BRIGHTNESS_BAR_HOLD_MS = 1100;
const unsigned long BRIGHTNESS_BAR_OUT_MS = 320;
const unsigned long OVERLAY_FADE_MS = 280;
bool webSocketConfigured = false;
bool socketBegun = false;
bool configurationApplyPending = false;
unsigned long configurationApplyAtMs = 0;
bool factoryResetPending = false;
unsigned long factoryResetAtMs = 0;
const unsigned long FACTORY_RESET_RESTART_DELAY_MS = 720;
unsigned long factoryResetButtonHoldSinceMs = 0;
bool hsHoldTurningOn = false;
enum StatusRingKind : uint8_t { RING_NONE = 0, RING_WIFI = 1, RING_SERVER = 2, RING_LINK = 3, RING_SETUP = 4 };
struct RingPx { int8_t x; int8_t y; };
struct Px { uint8_t r; uint8_t g; uint8_t b; };
struct DebouncedButton {
  uint8_t pin;
  bool down;
  bool lastReading;
  unsigned long changedMs;
};
enum BtnEdge : uint8_t { BTN_NONE = 0, BTN_PRESSED = 1, BTN_RELEASED = 2 };
bool bootChaseDone = false;
bool otaRebootPending = false;
unsigned long otaRebootAtMs = 0;
const unsigned long OTA_RESTART_DELAY_MS = 1200;
bool portalRoutesRegistered = false;
bool littleFsMounted = false;
static const char *const IMPORT_CONFIG_PATH = "/import-config.json";
static const char *const IMPORT_CONFIG_FAILED_PATH = "/import-config.failed";

bool applyImportedConfig(JsonDocument &doc, String &error, bool setupRestore);
void tryImportConfigFromLittleFs();
unsigned long socketStatusDeadlineMs = 0;
const unsigned long SOCKET_STATUS_TIMEOUT_MS = 10000;
const unsigned long LINK_DROP_GRACE_MS = 5000;

enum StatusUi {
  STATUS_BOOT,
  STATUS_SETUP,
  STATUS_WIFI_CONNECTING,
  STATUS_SOCKET_CONNECTING,
  STATUS_NO_SERVER,
  STATUS_WIFI_FAIL,
  STATUS_SERVER_DOWN,
  STATUS_TALLY,
  STATUS_TALLY_GRACE
};
StatusUi statusUi = STATUS_BOOT;
bool everFullyOk = false;
bool wifiConnectCycleFailed = false;
bool socketConnectCycleFailed = false;
unsigned long linkDropSinceMs = 0;

const char* statusUiName(StatusUi status) {
  switch (status) {
    case STATUS_BOOT: return "BOOT";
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

void setHotspotIdleSuppressed(bool suppressed, const char* reason) {
  if (hotspotIdleSuppressed == suppressed) return;
  hotspotIdleSuppressed = suppressed;
  Serial.printf("[hotspot] idleSuppressed=%d (%s)\n", suppressed ? 1 : 0, reason);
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

void handlePortalJs() {
  serveLittleFsFile("/portal.js", "application/javascript; charset=utf-8");
}

void handlePortalPage() { serveLittleFsHtml("/index.html"); }

// Tally / portal UI 0–100% → ~0–60% NeoPixel headroom (text over background).
uint8_t effectiveBrightnessPercent(int logicalPercent) {
  const int clamped = constrain(logicalPercent, 0, 100);
  if (clamped == 0) return 0;
  const uint8_t roundedPercent = (6 * clamped + 5) / 10;
  return roundedPercent > 0 ? roundedPercent : 1;
}

int scaledMixValue(int reference, int scalePercent) {
  return constrain((constrain(reference, 0, 100) * scalePercent + 50) / 100, 0, 100);
}

int scaledPercent(int reference) {
  // Live mix values are already the recalled preset levels.
  return constrain(reference, 0, 100);
}

void constrainMix(BrightnessMix& mix) {
  mix.camText = constrain(mix.camText, 0, 100);
  mix.camBg = constrain(mix.camBg, 0, 100);
  mix.talText = constrain(mix.talText, 0, 100);
  mix.talBg = constrain(mix.talBg, 0, 100);
}

BrightnessMix liveBrightnessMix() {
  return {camTextBrightnessPercent, camBgBrightnessPercent,
          talTextBrightnessPercent, talBgBrightnessPercent};
}

void applyBrightnessMix(const BrightnessMix& mix) {
  camTextBrightnessPercent = mix.camText;
  camBgBrightnessPercent = mix.camBg;
  talTextBrightnessPercent = mix.talText;
  talBgBrightnessPercent = mix.talBg;
  constrainFaceBrightness();
}

void fillDefaultBrightnessPresets(int camText, int camBg, int talText, int talBg) {
  for (int i = 0; i < PRESET_COUNT; ++i) {
    brightnessPresets[i] = {
      scaledMixValue(camText, PRESET_SCALE_PCT[i]),
      scaledMixValue(camBg, PRESET_SCALE_PCT[i]),
      scaledMixValue(talText, PRESET_SCALE_PCT[i]),
      scaledMixValue(talBg, PRESET_SCALE_PCT[i])
    };
  }
}

void recallBrightnessPreset(int index) {
  brightnessPreset = constrain(index, 0, PRESET_COUNT - 1);
  applyBrightnessMix(brightnessPresets[brightnessPreset]);
}

void storeLiveMixIntoPreset(int index) {
  index = constrain(index, 0, PRESET_COUNT - 1);
  brightnessPresets[index] = liveBrightnessMix();
  constrainMix(brightnessPresets[index]);
}

void presetNvsKey(char* key, size_t keySize, int index, const char* suffix) {
  snprintf(key, keySize, "p%d_%s", index, suffix);
}

bool physicalMatrixIsOperator(const Adafruit_NeoMatrix& matrix) {
  const bool isCameraMatrix = &matrix == &matrixCamera;
  return screensSwapped ? !isCameraMatrix : isCameraMatrix;
}

int textReferenceFor(const Adafruit_NeoMatrix& matrix) {
  return physicalMatrixIsOperator(matrix) ? camTextBrightnessPercent : talTextBrightnessPercent;
}

int backgroundReferenceFor(const Adafruit_NeoMatrix& matrix) {
  return physicalMatrixIsOperator(matrix) ? camBgBrightnessPercent : talBgBrightnessPercent;
}

uint8_t effectiveTextBrightnessPercent(const Adafruit_NeoMatrix& matrix) {
  return effectiveBrightnessPercent(scaledPercent(textReferenceFor(matrix)));
}

uint8_t effectiveBackgroundBrightnessPercent(const Adafruit_NeoMatrix& matrix) {
  return effectiveBrightnessPercent(scaledPercent(backgroundReferenceFor(matrix)));
}

uint8_t panelBrightnessPercent(const Adafruit_NeoMatrix& matrix) {
  return max(effectiveTextBrightnessPercent(matrix), effectiveBackgroundBrightnessPercent(matrix));
}

void constrainFaceBrightness() {
  camTextBrightnessPercent = constrain(camTextBrightnessPercent, 0, 100);
  camBgBrightnessPercent = constrain(camBgBrightnessPercent, 0, 100);
  talTextBrightnessPercent = constrain(talTextBrightnessPercent, 0, 100);
  talBgBrightnessPercent = constrain(talBgBrightnessPercent, 0, 100);
}

void applyDisplaySettings() {
  constrainFaceBrightness();
  brightnessPreset = constrain(brightnessPreset, 0, PRESET_COUNT - 1);
  cameraRotation = constrain(cameraRotation, 0, 3);
  const uint8_t camPanel = panelBrightnessPercent(matrixCamera);
  const uint8_t talPanel = panelBrightnessPercent(matrixTalent);
  matrixCamera.setBrightness((camPanel * 255 + 50) / 100);
  matrixTalent.setBrightness((talPanel * 255 + 50) / 100);
  // Camera +r, talent -r: same physical bottom when rotation changes.
  const int r = cameraRotation;
  matrixCamera.setRotation((MATRIX_NATIVE_ROTATION + r) % 4);
  matrixTalent.setRotation((MATRIX_NATIVE_ROTATION - r + 4) % 4);
}

uint8_t tallyBackgroundComponent(const Adafruit_NeoMatrix& matrix, uint8_t component) {
  const uint8_t bgPercent = effectiveBackgroundBrightnessPercent(matrix);
  if (bgPercent == 0) return 0;
  const uint8_t panelPercent = panelBrightnessPercent(matrix);
  if (panelPercent == 0) return 0;
  return (static_cast<uint16_t>(component) * bgPercent + panelPercent / 2) / panelPercent;
}

int cameraMax() {
  return CAMERA_NUM_MAX;
}

uint8_t hideNumberTargetCover() {
  return hideCameraNumber ? 0 : 255;
}

uint8_t hideNumberCover(unsigned long now) {
  const uint8_t target = hideNumberTargetCover();
  if (!hideNumberFadeActive) return target;
  const unsigned long elapsed = now - hideNumberFadeStartMs;
  if (elapsed >= HIDE_NUMBER_FADE_MS) {
    hideNumberFadeActive = false;
    return target;
  }
  const int from = hideNumberFadeFrom;
  const int to = target;
  return static_cast<uint8_t>(from + (to - from) * static_cast<int>(elapsed) /
                                         static_cast<int>(HIDE_NUMBER_FADE_MS));
}

void setHideCameraNumber(bool hide) {
  if (hideCameraNumber == hide) return;
  hideNumberFadeFrom = hideNumberCover(millis());
  hideCameraNumber = hide;
  hideNumberFadeStartMs = millis();
  hideNumberFadeActive = true;
}

void snapHideCameraNumber(bool hide) {
  hideCameraNumber = hide;
  hideNumberFadeActive = false;
  hideNumberFadeFrom = hide ? 0 : 255;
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
  preferences.putUChar("bri_preset", brightnessPreset);
  preferences.putUChar("bri_n", PRESET_COUNT);
  for (int i = 0; i < PRESET_COUNT; ++i) {
    char key[8];
    presetNvsKey(key, sizeof(key), i, "ct");
    preferences.putUChar(key, brightnessPresets[i].camText);
    presetNvsKey(key, sizeof(key), i, "cb");
    preferences.putUChar(key, brightnessPresets[i].camBg);
    presetNvsKey(key, sizeof(key), i, "tt");
    preferences.putUChar(key, brightnessPresets[i].talText);
    presetNvsKey(key, sizeof(key), i, "tb");
    preferences.putUChar(key, brightnessPresets[i].talBg);
  }
  preferences.putUChar("rotation", cameraRotation);
  preferences.putUChar("screen_swap", screensSwapped ? 1 : 0);
  preferences.putUChar("hide_cam", hideCameraNumber ? 1 : 0);
  preferences.end();
}

// Last 3 decimal digits of the eFuse MAC. Factory hotspot name is Tally-042.
void initDeviceWifiIdentity() {
  const uint64_t mac = ESP.getEfuseMac();
  char suffix[4];
  snprintf(suffix, sizeof(suffix), "%03u",
           static_cast<unsigned>(mac % 1000ULL));
  ap_id_suffix = String(suffix);
  factory_ap_ssid = String(AP_SSID_PREFIX) + ap_id_suffix;
  ap_ssid = factory_ap_ssid;
  device_hostname = String("tallighty-") + ap_id_suffix;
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

// Clockwise in the operator's view. Status chases share
// this direction and never run it backwards.
static const RingPx OUTER_RING[] = {
  {0, 0}, {1, 0}, {2, 0}, {3, 0}, {4, 0}, {5, 0}, {6, 0}, {7, 0},
  {7, 1}, {7, 2}, {7, 3}, {7, 4}, {7, 5}, {7, 6}, {7, 7},
  {6, 7}, {5, 7}, {4, 7}, {3, 7}, {2, 7}, {1, 7}, {0, 7},
  {0, 6}, {0, 5}, {0, 4}, {0, 3}, {0, 2}, {0, 1}
};
static const int OUTER_RING_LEN = sizeof(OUTER_RING) / sizeof(OUTER_RING[0]);

void blendPx(Px& pixel, uint8_t red, uint8_t green, uint8_t blue, uint8_t cover) {
  if (cover == 0) return;
  if (cover >= 255) {
    pixel.r = red;
    pixel.g = green;
    pixel.b = blue;
    return;
  }
  pixel.r = static_cast<uint8_t>(pixel.r + (static_cast<int>(red) - pixel.r) * cover / 255);
  pixel.g = static_cast<uint8_t>(pixel.g + (static_cast<int>(green) - pixel.g) * cover / 255);
  pixel.b = static_cast<uint8_t>(pixel.b + (static_cast<int>(blue) - pixel.b) * cover / 255);
}

void fillFace(Px face[8][8], uint8_t red, uint8_t green, uint8_t blue) {
  for (int y = 0; y < 8; ++y) {
    for (int x = 0; x < 8; ++x) {
      face[y][x].r = red;
      face[y][x].g = green;
      face[y][x].b = blue;
    }
  }
}

void blitFace(Adafruit_NeoMatrix& matrix, const Px face[8][8]) {
  for (int y = 0; y < 8; ++y) {
    for (int x = 0; x < 8; ++x) {
      matrix.drawPixel(x, y, matrix.Color(face[y][x].r, face[y][x].g, face[y][x].b));
    }
  }
}

int digitIndex(int camNum) {
  int digit = abs(camNum);
  if (digit < CAMERA_NUM_MIN) digit = CAMERA_NUM_MIN;
  if (digit > CAMERA_NUM_MAX) digit = CAMERA_NUM_MAX;
  return digit - 1;
}

bool digitPixelOn(int camNum, int x, int y) {
  if (y < 0 || y >= 8 || x < 0 || x >= 8) return false;
  const int index = digitIndex(camNum);
  if (index < 0 || index >= IMAGES_CHARS_LEN) return false;
  return (IMAGES_CHARS[index][y] & (1 << (7 - x))) != 0;
}

void drawCrossfadeDigit(Px face[8][8], uint8_t red, uint8_t green, uint8_t blue,
                        uint8_t hideCover) {
  if (hideCover == 0) return;
  uint8_t inAmount = 255;
  uint8_t outAmount = 0;
  int fromNum = targetCameraNum;
  if (crossfadeActive) {
    const unsigned long elapsed = millis() - crossfadeStartMs;
    if (elapsed >= CROSSFADE_MS) {
      crossfadeActive = false;
    } else {
      inAmount = static_cast<uint8_t>(elapsed * 255 / CROSSFADE_MS);
      outAmount = static_cast<uint8_t>(255 - inAmount);
      fromNum = crossfadeFromNum;
    }
  }
  for (int y = 0; y < 8; ++y) {
    for (int x = 0; x < 8; ++x) {
      const bool newOn = digitPixelOn(targetCameraNum, x, y);
      const bool oldOn = crossfadeActive && digitPixelOn(fromNum, x, y);
      uint8_t cover = 0;
      if (oldOn && newOn) cover = 255;
      else if (newOn) cover = inAmount;
      else if (oldOn) cover = outAmount;
      if (cover) {
        cover = static_cast<uint8_t>((static_cast<uint16_t>(cover) * hideCover) / 255);
        if (cover) blendPx(face[y][x], red, green, blue, cover);
      }
    }
  }
}

void textRgb(Adafruit_NeoMatrix& matrix, uint8_t& red, uint8_t& green, uint8_t& blue) {
  const uint8_t textPercent = effectiveTextBrightnessPercent(matrix);
  const uint8_t panelPercent = panelBrightnessPercent(matrix);
  if (textPercent == 0 || panelPercent == 0) {
    red = green = blue = 0;
    return;
  }
  const uint8_t value = static_cast<uint8_t>((static_cast<uint16_t>(255) * textPercent) / panelPercent);
  red = green = blue = value;
}

void backgroundRgb(Adafruit_NeoMatrix& matrix, bool showTally, uint8_t& red, uint8_t& green,
                   uint8_t& blue) {
  red = green = blue = 0;
  if (!showTally) return;
  const uint8_t component = tallyBackgroundComponent(matrix, 255);
  if (isProgram) red = component;
  else if (isPreview) green = component;
}

void drawChase(Px face[8][8], const RingPx* ring, int count, uint8_t red, uint8_t green,
               uint8_t blue, uint8_t alpha, int head) {
  if (alpha == 0 || count <= 0) return;
  const int tail = 10;
  for (int i = 0; i < tail; ++i) {
    const int index = (head - i + count * 4) % count;
    uint8_t cover = static_cast<uint8_t>((tail - i) * 255 / tail);
    cover = static_cast<uint8_t>((static_cast<uint16_t>(cover) * alpha) / 255);
    blendPx(face[ring[index].y][ring[index].x], red, green, blue, cover);
  }
}

uint8_t opDotShownR = 255, opDotShownG = 255, opDotShownB = 255;
uint8_t opDotFromR = 255, opDotFromG = 255, opDotFromB = 255;
uint8_t opDotToR = 255, opDotToG = 255, opDotToB = 255;
unsigned long opDotFadeMs = 0;
bool opDotReady = false;

void drawOpDot(Px face[8][8]) {
  const bool on = captivePortalActive;
  const uint8_t nextR = on ? 0 : 255;
  const uint8_t nextG = on ? 80 : 255;
  const uint8_t nextB = on ? 255 : 255;
  const unsigned long now = millis();
  if (!opDotReady) {
    opDotReady = true;
    opDotShownR = opDotToR = nextR;
    opDotShownG = opDotToG = nextG;
    opDotShownB = opDotToB = nextB;
    opDotFadeMs = now;
  } else if (nextR != opDotToR || nextG != opDotToG || nextB != opDotToB) {
    opDotFromR = opDotShownR;
    opDotFromG = opDotShownG;
    opDotFromB = opDotShownB;
    opDotToR = nextR;
    opDotToG = nextG;
    opDotToB = nextB;
    opDotFadeMs = now == 0 ? 1 : now;
  }
  const unsigned long elapsed = now - opDotFadeMs;
  if (opDotFadeMs == 0 || elapsed >= OVERLAY_FADE_MS) {
    opDotShownR = opDotToR;
    opDotShownG = opDotToG;
    opDotShownB = opDotToB;
  } else {
    const int span = static_cast<int>(OVERLAY_FADE_MS);
    const int t = static_cast<int>(elapsed);
    opDotShownR = static_cast<uint8_t>(opDotFromR + (static_cast<int>(opDotToR) - opDotFromR) * t / span);
    opDotShownG = static_cast<uint8_t>(opDotFromG + (static_cast<int>(opDotToG) - opDotFromG) * t / span);
    opDotShownB = static_cast<uint8_t>(opDotFromB + (static_cast<int>(opDotToB) - opDotFromB) * t / span);
  }
  blendPx(face[7][7], opDotShownR, opDotShownG, opDotShownB, 255);
}

StatusRingKind statusRingKind() {
  switch (statusUi) {
    case STATUS_SETUP:
      return RING_SETUP;
    case STATUS_WIFI_FAIL:
      return RING_WIFI;
    case STATUS_NO_SERVER:
    case STATUS_SERVER_DOWN:
      return RING_SERVER;
    case STATUS_WIFI_CONNECTING:
      return RING_LINK;
    case STATUS_SOCKET_CONNECTING:
      return RING_SERVER;
    default:
      return RING_NONE;
  }
}

void statusRingRgb(StatusRingKind kind, uint8_t& red, uint8_t& green, uint8_t& blue) {
  switch (kind) {
    case RING_WIFI:
      red = 255; green = 32; blue = 32; break;
    case RING_SERVER:
      red = 255; green = 255; blue = 255; break;
    case RING_LINK:
      red = 255; green = 32; blue = 32; break;
    case RING_SETUP:
      red = 0; green = 220; blue = 40; break;
    default:
      red = green = blue = 0; break;
  }
}

uint8_t statusFadeFromA = 0;
uint8_t statusFadeToA = 0;
uint8_t statusShownA = 0;
unsigned long statusFadeMs = 0;
uint8_t statusFromR = 0, statusFromG = 0, statusFromB = 0;
uint8_t statusToR = 0, statusToG = 0, statusToB = 0;
uint8_t statusShownR = 0, statusShownG = 0, statusShownB = 0;
bool statusOverlayReady = false;
// Fade progress advances by rendered-frame time, capped per frame, and starts
// on the first frame drawn after a change, so a long blocking save cannot
// skip the fade.
unsigned long statusFadeProgressMs = OVERLAY_FADE_MS;
unsigned long statusFadeLastFrameMs = 0;
bool statusFadePending = false;
const unsigned long OVERLAY_FADE_MAX_STEP_MS = 60;

void updateStatusOverlay(unsigned long now) {
  const StatusRingKind kind = statusRingKind();
  const uint8_t targetA = kind == RING_NONE ? 0 : 255;
  uint8_t nextR = statusToR;
  uint8_t nextG = statusToG;
  uint8_t nextB = statusToB;
  if (kind != RING_NONE) statusRingRgb(kind, nextR, nextG, nextB);
  if (!statusOverlayReady) {
    statusOverlayReady = true;
    statusFadeFromA = 0;
    statusShownA = 0;
    statusFadeToA = targetA;
    statusToR = statusShownR = nextR;
    statusToG = statusShownG = nextG;
    statusToB = statusShownB = nextB;
    statusFadeMs = now == 0 ? 1 : now;
    statusFadeProgressMs = 0;
    statusFadePending = true;
    statusFadeLastFrameMs = now;
    return;
  }
  if (targetA != statusFadeToA || nextR != statusToR || nextG != statusToG || nextB != statusToB) {
    statusFadeFromA = statusShownA;
    statusFromR = statusShownR;
    statusFromG = statusShownG;
    statusFromB = statusShownB;
    statusFadeToA = targetA;
    statusToR = nextR;
    statusToG = nextG;
    statusToB = nextB;
    statusFadeMs = now;
    statusFadeProgressMs = 0;
    statusFadePending = true;
  }
  if (statusFadePending) {
    // First frame drawn after the change: show the starting colour and begin
    // counting the fade from here.
    statusFadePending = false;
    statusFadeProgressMs = 0;
  } else if (statusFadeProgressMs < OVERLAY_FADE_MS) {
    unsigned long step = now - statusFadeLastFrameMs;
    if (step > OVERLAY_FADE_MAX_STEP_MS) step = OVERLAY_FADE_MAX_STEP_MS;
    statusFadeProgressMs += step;
  }
  statusFadeLastFrameMs = now;
  if (statusFadeProgressMs >= OVERLAY_FADE_MS) {
    statusShownA = statusFadeToA;
    statusShownR = statusToR;
    statusShownG = statusToG;
    statusShownB = statusToB;
    return;
  }
  const int span = static_cast<int>(OVERLAY_FADE_MS);
  const int t = static_cast<int>(statusFadeProgressMs);
  statusShownA = static_cast<uint8_t>(statusFadeFromA + (static_cast<int>(statusFadeToA) - statusFadeFromA) * t / span);
  statusShownR = static_cast<uint8_t>(statusFromR + (static_cast<int>(statusToR) - statusFromR) * t / span);
  statusShownG = static_cast<uint8_t>(statusFromG + (static_cast<int>(statusToG) - statusFromG) * t / span);
  statusShownB = static_cast<uint8_t>(statusFromB + (static_cast<int>(statusToB) - statusFromB) * t / span);
}

uint8_t brightnessBarAlpha(unsigned long now) {
  if (brightnessBarsStartMs == 0) return 0;
  const unsigned long age = now - brightnessBarsStartMs;
  const uint8_t inAmount = age >= BRIGHTNESS_BAR_IN_MS
                             ? 255
                             : static_cast<uint8_t>(age * 255 / BRIGHTNESS_BAR_IN_MS);
  if (now < brightnessBarsHoldUntilMs) return inAmount;
  const unsigned long out = now - brightnessBarsHoldUntilMs;
  if (out >= BRIGHTNESS_BAR_OUT_MS) return 0;
  const uint8_t fade = static_cast<uint8_t>(255 - out * 255 / BRIGHTNESS_BAR_OUT_MS);
  return static_cast<uint8_t>((static_cast<uint16_t>(inAmount) * fade) / 255);
}

// Each brightness stop lights two LEDs. Four stops light 2, 4, 6, then 8
// pixels and stay on the top row.
void drawBrightnessBar(Px face[8][8], int lit, uint8_t alpha) {
  if (alpha == 0) return;
  lit = constrain(lit, 0, PRESET_COUNT * 2);
  for (int i = 0; i < lit; ++i) {
    const int row = i / 8;
    const int x = i % 8;
    if (row >= 8) break;
    blendPx(face[row][x], 255, 220, 0, alpha);
  }
}

bool tallyColourVisible() {
  return statusUi == STATUS_TALLY || statusUi == STATUS_TALLY_GRACE;
}

uint8_t resetFillCoverage(unsigned long now) {
  if (factoryResetPending) return 255;
  if (factoryResetButtonHoldSinceMs == 0) return 0;
  const unsigned long elapsed = now - factoryResetButtonHoldSinceMs;
  if (elapsed >= FACTORY_RESET_COMBO_MS) return 255;
  return static_cast<uint8_t>(elapsed * 255 / FACTORY_RESET_COMBO_MS);
}

// Same corner-start ring fill as the status hold: clockwise from the op dot.
void drawResetRingFill(Px face[8][8], uint8_t coverage) {
  if (coverage == 0) return;
  int lit = (static_cast<int>(coverage) * OUTER_RING_LEN + 127) / 255;
  if (lit > OUTER_RING_LEN) lit = OUTER_RING_LEN;
  const int opDotIndex = 14;  // OUTER_RING[{7,7}], the op-dot corner
  for (int i = 1; i <= lit; ++i) {
    const int index = (opDotIndex + i) % OUTER_RING_LEN;
    blendPx(face[OUTER_RING[index].y][OUTER_RING[index].x], 255, 0, 0, 255);
  }
}

void renderSolidRed() {
  const uint8_t brightness = (40 * 255 + 50) / 100;
  matrixCamera.setBrightness(brightness);
  matrixTalent.setBrightness(brightness);
  matrixCamera.fillScreen(matrixCamera.Color(255, 0, 0));
  matrixTalent.fillScreen(matrixTalent.Color(255, 0, 0));
}

void renderResetFill(unsigned long elapsedMs) {
  applyDisplaySettings();
  uint8_t coverage = 255;
  if (elapsedMs < FACTORY_RESET_COMBO_MS) {
    coverage = static_cast<uint8_t>(elapsedMs * 255 / FACTORY_RESET_COMBO_MS);
  }
  Px face[8][8];
  fillFace(face, 0, 0, 0);
  drawResetRingFill(face, coverage);
  blitFace(matrixCamera, face);
  blitFace(matrixTalent, face);
}

void renderOperatorAndTalent() {
  applyDisplaySettings();
  const unsigned long now = millis();
  updateStatusOverlay(now);
  Adafruit_NeoMatrix* operatorMatrix = matForOffset(0);
  Adafruit_NeoMatrix* talentMatrix = matForOffset(8);
  const bool showTally = tallyColourVisible();
  uint8_t operatorR, operatorG, operatorB, talentR, talentG, talentB;
  backgroundRgb(*operatorMatrix, showTally, operatorR, operatorG, operatorB);
  backgroundRgb(*talentMatrix, showTally, talentR, talentG, talentB);
  Px operatorFace[8][8];
  Px talentFace[8][8];
  fillFace(operatorFace, operatorR, operatorG, operatorB);
  fillFace(talentFace, talentR, talentG, talentB);
  const uint8_t hideCover = hideNumberCover(now);
  uint8_t textR, textG, textB;
  textRgb(*operatorMatrix, textR, textG, textB);
  drawCrossfadeDigit(operatorFace, textR, textG, textB, hideCover);
  textRgb(*talentMatrix, textR, textG, textB);
  drawCrossfadeDigit(talentFace, textR, textG, textB, hideCover);

  if (statusShownA) {
    const int head = static_cast<int>((now / 50) % OUTER_RING_LEN);
    drawChase(operatorFace, OUTER_RING, OUTER_RING_LEN, statusShownR, statusShownG, statusShownB,
              statusShownA, head);
  }
  const uint8_t barAlpha = brightnessBarAlpha(now);
  if (barAlpha) {
    // One bar. Each stop lights 2 LEDs: level 1 lights 2, level 4 lights 8.
    const int level = constrain(brightnessPreset, 0, PRESET_COUNT - 1) + 1;
    drawBrightnessBar(operatorFace, level * 2, barAlpha);
  }
  // Visual bottom-right after rotation. Stays on top of rings.
  drawOpDot(operatorFace);
  const uint8_t resetCoverage = resetFillCoverage(now);
  drawResetRingFill(operatorFace, resetCoverage);
  drawResetRingFill(talentFace, resetCoverage);
  blitFace(*operatorMatrix, operatorFace);
  blitFace(*talentMatrix, talentFace);
}

void renderSystem() {
  if (factoryResetPending) {
    renderSolidRed();
    return;
  }
  if (!bootChaseDone) {
    clearDisplays();
    return;
  }
  renderOperatorAndTalent();
}

bool stationWifiConnected() {
  return WiFi.status() == WL_CONNECTED;
}


bool softApDesired() {
  if (apManualHold) return true;
  if (hotspotIdleSuppressed) return false;
  if (statusUi == STATUS_BOOT) return false;
  // Only first-time setup keeps the hotspot on by itself. Boot, connecting,
  // and later faults leave it off unless the user holds UP or DOWN.
  return firstSetupHotspot;
}

void stopHotspotHardware();
void startCaptivePortal();

void syncSoftApPolicy() {
  if (softApDesired()) {
    if (!captivePortalActive &&
        millis() - portalLastStartAttemptMs >= PORTAL_START_RETRY_MS) {
      startCaptivePortal();
    }
  } else if (captivePortalActive) {
    stopHotspotHardware();
  }
}

void updateStatusUi() {
  const StatusUi previous = statusUi;

  if (!bootChaseDone) {
    statusUi = STATUS_BOOT;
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

void noteCameraCrossfade(int previousCamera, int nextCamera) {
  if (previousCamera == nextCamera) return;
  crossfadeFromNum = previousCamera;
  crossfadeStartMs = millis();
  crossfadeActive = true;
}

void showBrightnessBars() {
  const unsigned long now = millis();
  if (brightnessBarsStartMs == 0 || now >= brightnessBarsHoldUntilMs + BRIGHTNESS_BAR_OUT_MS) {
    brightnessBarsStartMs = now;
  }
  brightnessBarsHoldUntilMs = now + BRIGHTNESS_BAR_HOLD_MS;
}

void applyLocalCameraSelection(int camera, const char* origin) {
  camera = constrain(camera, CAMERA_NUM_MIN, cameraMax());
  const int previousCamera = targetCameraNum;
  const String previousDeviceId = deviceId;
  noteCameraCrossfade(previousCamera, camera);
  targetCameraNum = pendingCameraNum = camera;
  pendingServerDeviceId = "";
  pendingServerDeviceIsReassign = false;
  deviceId = deviceIdForCameraNumber(camera);
  // Keep the current tally colour until the new camera's state arrives.
  // With no matching device there is nothing to wait for.
  if (deviceId.length() == 0) clearSelectedDeviceStateCache();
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
  if (cameraNumber < CAMERA_NUM_MIN) {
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
    const int shown = constrain(cameraNumber, CAMERA_NUM_MIN, CAMERA_NUM_MAX);
    noteCameraCrossfade(previousCamera, shown);
    targetCameraNum = pendingCameraNum = shown;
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
  const char *const portalFiles[] = {"/index.html", "/portal-theme.css", "/portal.js"};
  for (const char *path : portalFiles) {
    if (LittleFS.exists(path)) {
      File file = LittleFS.open(path, "r");
      const size_t size = file ? file.size() : 0;
      if (file) file.close();
      Serial.printf("[boot] %s present size=%u\n", path, static_cast<unsigned>(size));
    } else {
      Serial.printf("[boot] %s MISSING — run: pio run -c platformio.c3-mini.ini -e c3-mini -t uploadfs\n",
                    path);
    }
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
  if (preferences.isKey("ap_pass")) preferences.remove("ap_pass");
  {
    const String storedName = preferences.isKey("ap_ssid")
                                ? preferences.getString("ap_ssid", "")
                                : String("");
    bool nameOk = storedName.length() > 0 && storedName.length() <= 32;
    for (size_t i = 0; nameOk && i < storedName.length(); ++i) {
      const uint8_t c = static_cast<uint8_t>(storedName[i]);
      if (c < 0x20 || c == 0x7f) nameOk = false;
    }
    if (nameOk) ap_ssid = storedName;
  }
  portalPassword = preferences.isKey("portal_pass")
                     ? preferences.getString("portal_pass", "")
                     : String("");
  if (portalPassword.length() < 4 || portalPassword.length() > 32) portalPassword = "";
  if (preferences.isKey("server_ip")) {
    String storedServer = preferences.getString("server_ip", "");
    if (storedServer.length() > 0) {
      ta_server_ip = storedServer;
    }
  }
  snapHideCameraNumber(preferences.getUChar("hide_cam", 0) != 0);
  targetCameraNum = constrain(preferences.getUChar("camera", targetCameraNum),
                              CAMERA_NUM_MIN, cameraMax());
  pendingCameraNum = targetCameraNum;
  crossfadeFromNum = targetCameraNum;
  deviceId = preferences.isKey("cam_dev_id")
               ? preferences.getString("cam_dev_id", "")
               : String("");
  if (preferences.isKey("pending_camera")) preferences.remove("pending_camera");
  if (preferences.isKey("producer_user")) preferences.remove("producer_user");
  if (preferences.isKey("producer_pass")) preferences.remove("producer_pass");
  // One-time delete of leftover keys from older fill-light firmware.
  const char *const retiredFillKeys[] = {
    "tal_fill", "fill_bri", "fill_faces", "fill_mode", "fill_col",
    "fill_rgb_r", "fill_rgb_g", "fill_rgb_b", "fill_fx", "fill_spd"
  };
  for (const char *key : retiredFillKeys) {
    if (preferences.isKey(key)) preferences.remove(key);
  }
  const char *const retiredPresetKeys[] = {"p4_ct", "p4_cb", "p4_tt", "p4_tb"};
  for (const char *key : retiredPresetKeys) {
    if (preferences.isKey(key)) preferences.remove(key);
  }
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
  const bool hadCamTxt = preferences.isKey("cam_txt");
  const bool hadPreset = preferences.isKey("bri_preset");
  if (preferences.isKey("cam_txt")) {
    camTextBrightnessPercent = constrain(preferences.getUChar("cam_txt", legacyTextPercent), 0, 100);
    camBgBrightnessPercent = constrain(preferences.getUChar("cam_bg", legacyBgPercent), 0, 100);
    talTextBrightnessPercent = constrain(preferences.getUChar("tal_txt", legacyTextPercent), 0, 100);
    talBgBrightnessPercent = constrain(preferences.getUChar("tal_bg", legacyBgPercent), 0, 100);
  } else {
    camTextBrightnessPercent = talTextBrightnessPercent = legacyTextPercent;
    camBgBrightnessPercent = talBgBrightnessPercent = legacyBgPercent;
  }
  if (!hadCamTxt) {
    camTextBrightnessPercent = DEFAULT_CAM_TEXT;
    camBgBrightnessPercent = DEFAULT_CAM_BG;
    talTextBrightnessPercent = DEFAULT_TAL_TEXT;
    talBgBrightnessPercent = DEFAULT_TAL_BG;
    brightnessPreset = 2;
  } else if (!hadPreset) {
    // Older firmware stored the absolute levels. Keep that look at the brightest stop.
    brightnessPreset = PRESET_COUNT - 1;
  } else {
    brightnessPreset = preferences.getUChar("bri_preset", 1);
    const uint8_t storedPresetCount = preferences.isKey("bri_n")
                                        ? preferences.getUChar("bri_n", 5)
                                        : 0;
    if (storedPresetCount == 0) {
      // Previous three presets were 30%, 60%, 100%. Keep the same look.
      if (brightnessPreset <= 0) brightnessPreset = 1;
      else if (brightnessPreset == 1) brightnessPreset = 2;
      else brightnessPreset = PRESET_COUNT - 1;
    } else if (storedPresetCount == 5 && brightnessPreset >= PRESET_COUNT) {
      // Previous five presets ended at 100%. Clamp that stop onto 80%.
      brightnessPreset = PRESET_COUNT - 1;
    }
    brightnessPreset = constrain(brightnessPreset, 0, PRESET_COUNT - 1);
  }
  if (preferences.isKey("p0_ct")) {
    for (int i = 0; i < PRESET_COUNT; ++i) {
      char key[8];
      presetNvsKey(key, sizeof(key), i, "ct");
      brightnessPresets[i].camText = preferences.getUChar(key, DEFAULT_CAM_TEXT);
      presetNvsKey(key, sizeof(key), i, "cb");
      brightnessPresets[i].camBg = preferences.getUChar(key, DEFAULT_CAM_BG);
      presetNvsKey(key, sizeof(key), i, "tt");
      brightnessPresets[i].talText = preferences.getUChar(key, DEFAULT_TAL_TEXT);
      presetNvsKey(key, sizeof(key), i, "tb");
      brightnessPresets[i].talBg = preferences.getUChar(key, DEFAULT_TAL_BG);
      constrainMix(brightnessPresets[i]);
    }
  } else if (!hadPreset && hadCamTxt) {
    // Older firmware stored the live absolute levels. Keep that look on the brightest stop.
    fillDefaultBrightnessPresets(
      scaledMixValue(camTextBrightnessPercent, 10000 / PRESET_SCALE_PCT[PRESET_COUNT - 1]),
      scaledMixValue(camBgBrightnessPercent, 10000 / PRESET_SCALE_PCT[PRESET_COUNT - 1]),
      scaledMixValue(talTextBrightnessPercent, 10000 / PRESET_SCALE_PCT[PRESET_COUNT - 1]),
      scaledMixValue(talBgBrightnessPercent, 10000 / PRESET_SCALE_PCT[PRESET_COUNT - 1]));
    brightnessPresets[PRESET_COUNT - 1] = liveBrightnessMix();
  } else {
    fillDefaultBrightnessPresets(camTextBrightnessPercent, camBgBrightnessPercent,
                                 talTextBrightnessPercent, talBgBrightnessPercent);
  }
  recallBrightnessPreset(brightnessPreset);
  preferences.putUChar("cam_txt", camTextBrightnessPercent);
  preferences.putUChar("cam_bg", camBgBrightnessPercent);
  preferences.putUChar("tal_txt", talTextBrightnessPercent);
  preferences.putUChar("tal_bg", talBgBrightnessPercent);
  preferences.putUChar("text_pct", camTextBrightnessPercent);
  preferences.putUChar("bg_pct", camBgBrightnessPercent);
  preferences.putUChar("bri_preset", brightnessPreset);
  preferences.putUChar("bri_n", PRESET_COUNT);
  for (int i = 0; i < PRESET_COUNT; ++i) {
    char key[8];
    presetNvsKey(key, sizeof(key), i, "ct");
    preferences.putUChar(key, brightnessPresets[i].camText);
    presetNvsKey(key, sizeof(key), i, "cb");
    preferences.putUChar(key, brightnessPresets[i].camBg);
    presetNvsKey(key, sizeof(key), i, "tt");
    preferences.putUChar(key, brightnessPresets[i].talText);
    presetNvsKey(key, sizeof(key), i, "tb");
    preferences.putUChar(key, brightnessPresets[i].talBg);
  }
  preferences.putUChar("hide_cam", hideCameraNumber ? 1 : 0);
  if (preferences.isKey("bright_schema")) preferences.remove("bright_schema");
  if (preferences.isKey("bright_pct")) preferences.remove("bright_pct");
  if (preferences.isKey("brightness")) preferences.remove("brightness");
  const uint8_t storedRotation = constrain(preferences.getUChar("rotation", DEFAULT_CAMERA_ROTATION), 0, 3);
  cameraRotation = constrain(preferences.getUChar("rot_left", storedRotation), 0, 3);
  preferences.putUChar("rotation", cameraRotation);
  screensSwapped = preferences.getUChar("screen_swap", 0) != 0;
  if (preferences.isKey("rot_left")) preferences.remove("rot_left");
  if (preferences.isKey("rot_right")) preferences.remove("rot_right");
  if (preferences.isKey("flip")) preferences.remove("flip");
  preferences.end();
  applyDisplaySettings();
  tryImportConfigFromLittleFs();
  firstSetupHotspot = wifi_ssid.length() == 0;
  Serial.printf("[boot] cfg ssid=%s server=%s cam=%d\n",
                wifi_ssid.length() ? wifi_ssid.c_str() : "(none)",
                ta_server_ip.length() ? ta_server_ip.c_str() : "(none)",
                targetCameraNum);
  Serial.flush();

  // SoftAP / portal must come up even with empty server IP and empty FS.
  // Bring WiFi up before WebServer / Socket.IO so FreeRTOS wifi locks exist.
  wifiLastRetryMs = millis();
  portalLastStartAttemptMs = millis() - PORTAL_START_RETRY_MS;
  bootChaseDone = true;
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
  hotspotIdleSinceMs = 0;
  WiFi.softAPdisconnect(false);
  WiFi.mode(WIFI_STA);
}

void stopHotspot() {
  setHotspotIdleSuppressed(true, "hold off");
  apManualHold = false;
  stopHotspotHardware();
}

void enableHotspotFromButton() {
  setHotspotIdleSuppressed(false, "hold on");
  apManualHold = true;
  hotspotIdleSinceMs = 0;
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
  return boundedIntegerArg("cam_text_brightness", 0, 100, camText) &&
         boundedIntegerArg("cam_bg_brightness", 0, 100, camBg) &&
         boundedIntegerArg("tal_text_brightness", 0, 100, talText) &&
         boundedIntegerArg("tal_bg_brightness", 0, 100, talBg);
}

bool portalHasPassword() {
  return portalPassword.length() >= 4 && portalPassword.length() <= 32;
}

void ensurePortalSession() {
  if (portalSessionToken.length() == 32) return;
  char buf[33];
  for (int i = 0; i < 16; ++i) {
    snprintf(buf + i * 2, 3, "%02x", static_cast<unsigned>(esp_random() & 0xFF));
  }
  buf[32] = '\0';
  portalSessionToken = String(buf);
}

String portalCookieToken() {
  if (!server.hasHeader("Cookie")) return "";
  const String cookie = server.header("Cookie");
  const int key = cookie.indexOf("tl=");
  if (key < 0) return "";
  int end = cookie.indexOf(';', key);
  if (end < 0) end = cookie.length();
  String token = cookie.substring(key + 3, end);
  token.trim();
  return token;
}

bool portalAuthed() {
  if (!portalHasPassword()) return true;
  ensurePortalSession();
  return portalCookieToken() == portalSessionToken;
}

bool requirePortalAuth() {
  if (portalAuthed()) return true;
  server.send(401, "text/plain", "Password required.");
  return false;
}

void sendSessionCookie() {
  ensurePortalSession();
  server.sendHeader("Set-Cookie",
                    "tl=" + portalSessionToken + "; Path=/; HttpOnly; SameSite=Lax");
}

bool acceptableSecret(const String& value) {
  if (value.length() < 4 || value.length() > 32) return false;
  for (size_t i = 0; i < value.length(); ++i) {
    const uint8_t c = static_cast<uint8_t>(value[i]);
    if (c < 0x20 || c == 0x7f) return false;
  }
  return true;
}

void handleSession() {
  ensurePortalSession();
  JsonDocument result;
  result["hasPassword"] = portalHasPassword();
  result["authed"] = portalAuthed();
  String payload;
  serializeJson(result, payload);
  server.send(200, "application/json", payload);
}

void handlePortalLogin() {
  if (!portalHasPassword()) {
    sendSessionCookie();
    server.send(200, "text/plain", "OK");
    return;
  }
  if (server.arg("pass") != portalPassword) {
    delay(300);
    server.send(401, "text/plain", "Wrong password.");
    return;
  }
  sendSessionCookie();
  server.send(200, "text/plain", "OK");
}

void handlePortalPassword() {
  const String pass = server.arg("pass");
  const String again = server.arg("pass2");
  if (pass != again || !acceptableSecret(pass)) {
    server.send(400, "text/plain", "Use 4–32 characters, typed the same way twice.");
    return;
  }
  if (portalHasPassword()) {
    if (!requirePortalAuth()) return;
    // Already logged-in re-setup can save a new password without sending the old one.
    if (server.hasArg("current") && server.arg("current") != portalPassword) {
      server.send(400, "text/plain", "Current password does not match.");
      return;
    }
  }
  if (!preferences.begin("tally-store", false)) {
    server.send(500, "text/plain", "Unable to save password.");
    return;
  }
  preferences.putString("portal_pass", pass);
  preferences.end();
  portalPassword = pass;
  sendSessionCookie();
  server.send(200, "text/plain", "Password saved.");
}

bool loadDisplayArguments(int& camera, int& camText, int& camBg, int& talText, int& talBg,
                          int& newCameraRotation, bool& newScreensSwapped,
                          bool& newHideCameraNumber, int& newPreset) {
  int hideArg = hideCameraNumber ? 1 : 0;
  if (server.hasArg("hide_camera_number")) {
    if (!boundedIntegerArg("hide_camera_number", 0, 1, hideArg)) return false;
  }
  newHideCameraNumber = hideArg != 0;
  newPreset = brightnessPreset;
  if (server.hasArg("brightness_preset")) {
    if (!boundedIntegerArg("brightness_preset", 0, PRESET_COUNT - 1, newPreset)) return false;
  }
  if (!boundedIntegerArg("camera", CAMERA_NUM_MIN, CAMERA_NUM_MAX, camera) ||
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
                           bool newScreensSwapped, bool newHideCameraNumber, int newPreset) {
  const int previousPreset = brightnessPreset;
  const int previousCamText = camTextBrightnessPercent;
  const int previousCamBg = camBgBrightnessPercent;
  const int previousTalText = talTextBrightnessPercent;
  const int previousTalBg = talBgBrightnessPercent;
  camTextBrightnessPercent = camText;
  camBgBrightnessPercent = camBg;
  talTextBrightnessPercent = talText;
  talBgBrightnessPercent = talBg;
  cameraRotation = newCameraRotation;
  screensSwapped = newScreensSwapped;
  setHideCameraNumber(newHideCameraNumber);
  brightnessPreset = constrain(newPreset, 0, PRESET_COUNT - 1);
  applyDisplaySettings();
  if (previousPreset != brightnessPreset ||
      previousCamText != camTextBrightnessPercent ||
      previousCamBg != camBgBrightnessPercent ||
      previousTalText != talTextBrightnessPercent ||
      previousTalBg != talBgBrightnessPercent) {
    showBrightnessBars();
  }
  refreshSelectedCameraTally("portal");
}

void previewDisplaySettings() {
  if (!requirePortalAuth()) return;
  int camera, camText, camBg, talText, talBg, newCameraRotation, newPreset;
  bool newScreensSwapped, newHideCameraNumber;
  if (!loadDisplayArguments(camera, camText, camBg, talText, talBg, newCameraRotation,
                            newScreensSwapped, newHideCameraNumber, newPreset)) {
    server.send(400, "text/plain", "Invalid display settings.");
    return;
  }
  const bool recallPreset = server.hasArg("recall_preset") && server.arg("recall_preset") == "1";
  if (recallPreset) {
    recallBrightnessPreset(newPreset);
    camText = camTextBrightnessPercent;
    camBg = camBgBrightnessPercent;
    talText = talTextBrightnessPercent;
    talBg = talBgBrightnessPercent;
  }
  applyDisplayArguments(camText, camBg, talText, talBg, newCameraRotation, newScreensSwapped,
                        newHideCameraNumber, newPreset);
  if (recallPreset) persistDisplaySettings();
  const int previousCamera = targetCameraNum;
  const int nextCamera = constrain(camera, CAMERA_NUM_MIN, cameraMax());
  noteCameraCrossfade(previousCamera, nextCamera);
  targetCameraNum = pendingCameraNum = nextCamera;
  pendingServerDeviceId = "";
  pendingServerDeviceIsReassign = false;
  if (previousCamera != nextCamera) {
    const String previousDeviceId = deviceId;
    deviceId = deviceIdForCameraNumber(nextCamera);
    if (deviceId.length() == 0) clearSelectedDeviceStateCache();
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
  if (!requirePortalAuth()) return;
  int camera, camText, camBg, talText, talBg, newCameraRotation, newPreset;
  bool newScreensSwapped, newHideCameraNumber;
  if (!loadDisplayArguments(camera, camText, camBg, talText, talBg, newCameraRotation,
                            newScreensSwapped, newHideCameraNumber, newPreset)) {
    server.send(400, "text/plain", "Invalid display settings.");
    return;
  }
  applyDisplayArguments(camText, camBg, talText, talBg, newCameraRotation, newScreensSwapped,
                        newHideCameraNumber, newPreset);
  storeLiveMixIntoPreset(brightnessPreset);
  applyLocalCameraSelection(camera, "portal");
  persistDisplaySettings();
  server.send(200, "text/plain", "Display settings saved.");
}

void saveBrightnessPreset() {
  if (!requirePortalAuth()) return;
  int camera, camText, camBg, talText, talBg, newCameraRotation, newPreset;
  bool newScreensSwapped, newHideCameraNumber;
  if (!loadDisplayArguments(camera, camText, camBg, talText, talBg, newCameraRotation,
                            newScreensSwapped, newHideCameraNumber, newPreset)) {
    server.send(400, "text/plain", "Invalid display settings.");
    return;
  }
  applyDisplayArguments(camText, camBg, talText, talBg, newCameraRotation, newScreensSwapped,
                        newHideCameraNumber, newPreset);
  storeLiveMixIntoPreset(brightnessPreset);
  persistDisplaySettings();
  showBrightnessBars();
  server.send(200, "text/plain", "Brightness preset saved.");
}

void resetRotationSettings() {
  if (!requirePortalAuth()) return;
  cameraRotation = DEFAULT_CAMERA_ROTATION;
  screensSwapped = false;
  applyDisplaySettings();
  persistDisplaySettings();
  refreshSelectedCameraTally("portal");
  server.send(200, "text/plain", "Rotation reset.");
}

void saveWiFiSettings() {
  if (!requirePortalAuth()) return;
  const String newSSID = server.arg("ssid");
  const String newPass = server.arg("pass");
  if (!validPortalValue(newSSID, 32) || newPass.length() > 63 ||
      newPass.indexOf('\n') >= 0 || newPass.indexOf('\r') >= 0) {
    server.send(400, "text/plain", "Invalid Wi-Fi settings.");
    return;
  }
  // Blank password on re-setup keeps the saved Wi-Fi password when the name is unchanged.
  const String passToSave = (newPass.length() == 0 && newSSID == wifi_ssid && wifi_password.length() > 0)
                              ? wifi_password
                              : newPass;
  if (!preferences.begin("tally-store", false)) {
    server.send(500, "text/plain", "Unable to save Wi-Fi settings.");
    return;
  }
  preferences.putString("ssid", newSSID);
  preferences.putString("pass", passToSave);
  preferences.end();
  wifi_ssid = newSSID;
  wifi_password = passToSave;
  configurationApplyPending = true;
  configurationApplyAtMs = millis() + 300;
  Serial.printf("[wifi] saved ssid=%s (reconnect pending)\n", wifi_ssid.c_str());
  server.send(200, "text/plain", "Wi-Fi settings saved. Reconnecting...");
}

void saveHotspotSettings() {
  if (!requirePortalAuth()) return;
  const String name = server.arg("ap_ssid");
  if (!validPortalValue(name, 32)) {
    server.send(400, "text/plain", "Hotspot name must be 1–32 characters.");
    return;
  }
  if (!preferences.begin("tally-store", false)) {
    server.send(500, "text/plain", "Unable to save hotspot name.");
    return;
  }
  preferences.putString("ap_ssid", name);
  preferences.end();
  const bool changed = ap_ssid != name;
  ap_ssid = name;
  Serial.printf("[hotspot] name saved ssid=%s\n", ap_ssid.c_str());
  // During first setup, keep the current SoftAP up until Confirm finishes.
  // The saved name is used the next time the hotspot starts.
  if (changed && captivePortalActive && !firstSetupHotspot) {
    stopHotspotHardware();
    apManualHold = true;
    startCaptivePortal();
  }
  server.send(200, "text/plain", "Hotspot name saved.");
}

void saveServerSettings() {
  if (!requirePortalAuth()) return;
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

void handleFinishSetup() {
  if (!requirePortalAuth()) return;
  if (!portalHasPassword()) {
    server.send(400, "text/plain", "Set a settings password first.");
    return;
  }
  if (wifi_ssid.length() == 0 || ta_server_ip.length() == 0) {
    server.send(400, "text/plain", "Wi-Fi name and Tally Arbiter computer address are required.");
    return;
  }
  server.send(200, "text/plain", "Setup finished.");
  // Confirm is what closes the first-setup hotspot, after this response
  // has gone out. Saving the hotspot name earlier must not stop it.
  if (firstSetupHotspot && !firstSetupStopPending) {
    firstSetupStopPending = true;
    firstSetupStopAtMs = millis() + FIRST_SETUP_STOP_DELAY_MS;
  }
}

void finishConfiguration() {
  if (!requirePortalAuth()) return;
  const bool stationConnected = WiFi.status() == WL_CONNECTED;
  JsonDocument result;
  result["stationConnected"] = stationConnected;
  if (stationConnected) result["stationIp"] = WiFi.localIP().toString();
  result["apSsid"] = ap_ssid;
  String payload;
  serializeJson(result, payload);
  server.send(200, "application/json", payload);
}

bool allFactoryResetButtonsPressed() {
  return digitalRead(PIN_BUTTON_UP) == LOW && digitalRead(PIN_BUTTON_DOWN) == LOW;
}

void resetInMemoryAfterFactoryClear() {
  wifi_ssid = "";
  wifi_password = "";
  ta_server_ip = "";
  ap_ssid = factory_ap_ssid;
  portalPassword = "";
  deviceId = "";
  listenerClientId = "";
  listenerClientSent = false;
  pendingServerDeviceId = "";
  pendingServerDeviceIsReassign = false;
  targetCameraNum = pendingCameraNum = crossfadeFromNum = 1;
  crossfadeActive = false;
  fillDefaultBrightnessPresets(DEFAULT_CAM_TEXT, DEFAULT_CAM_BG, DEFAULT_TAL_TEXT, DEFAULT_TAL_BG);
  brightnessPreset = 2;
  recallBrightnessPreset(brightnessPreset);
  cameraRotation = DEFAULT_CAMERA_ROTATION;
  screensSwapped = false;
  snapHideCameraNumber(false);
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

bool tryBootFactoryResetHold() {
  if (!allFactoryResetButtonsPressed()) return false;
  const unsigned long holdStartMs = millis();
  Serial.println("[reset] boot hold: UP+DOWN");
  while (allFactoryResetButtonsPressed()) {
    const unsigned long elapsedMs = millis() - holdStartMs;
    renderResetFill(elapsedMs);
    showDisplays();
    if (elapsedMs >= FACTORY_RESET_COMBO_MS) {
      if (!clearTallyStoreNvs()) {
        Serial.println("[reset] boot hold: NVS clear failed");
        return false;
      }
      renderSolidRed();
      showDisplays();
      Serial.println("[reset] boot hold: factory reset");
      delay(FACTORY_RESET_RESTART_DELAY_MS);
      ESP.restart();
    }
    delay(20);
  }
  clearDisplays();
  showDisplays();
  return false;
}

void resetAllSettings() {
  if (!requirePortalAuth()) return;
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
  if (!requirePortalAuth()) return;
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
  if (!portalAuthed()) {
    JsonDocument locked;
    locked["locked"] = true;
    locked["hasPassword"] = true;
    String payload;
    serializeJson(locked, payload);
    server.send(200, "application/json", payload);
    return;
  }
  JsonDocument result;
  result["locked"] = false;
  result["hasPassword"] = portalHasPassword();
  result["camera"] = targetCameraNum;
  result["cameraMin"] = CAMERA_NUM_MIN;
  result["cameraMax"] = cameraMax();
  result["ssid"] = wifi_ssid;
  result["wifiPassSet"] = wifi_password.length() > 0;
  result["wifiPass"] = wifi_password;
  result["server"] = ta_server_ip;
  result["camTextBrightness"] = camTextBrightnessPercent;
  result["camBgBrightness"] = camBgBrightnessPercent;
  result["talTextBrightness"] = talTextBrightnessPercent;
  result["talBgBrightness"] = talBgBrightnessPercent;
  result["brightnessPreset"] = brightnessPreset;
  JsonArray scales = result["presetScales"].to<JsonArray>();
  JsonArray presets = result["presets"].to<JsonArray>();
  for (int i = 0; i < PRESET_COUNT; ++i) {
    scales.add(PRESET_SCALE_PCT[i]);
    JsonObject preset = presets.add<JsonObject>();
    preset["camTextBrightness"] = brightnessPresets[i].camText;
    preset["camBgBrightness"] = brightnessPresets[i].camBg;
    preset["talTextBrightness"] = brightnessPresets[i].talText;
    preset["talBgBrightness"] = brightnessPresets[i].talBg;
  }
  result["rotation"] = cameraRotation;
  result["screenSwap"] = screensSwapped;
  result["hideCameraNumber"] = hideCameraNumber;
  result["version"] = FIRMWARE_VERSION;
  result["apSsid"] = ap_ssid;
  result["factorySsid"] = factory_ap_ssid;
  result["apSuffix"] = ap_id_suffix;
  result["stationConnected"] = stationWifiConnected();
  if (stationWifiConnected()) result["stationIp"] = WiFi.localIP().toString();
  String payload;
  serializeJson(result, payload);
  server.send(200, "application/json", payload);
}

void fillConfigExportDocument(JsonDocument& doc) {
  doc["format"] = "tallighty-config";
  doc["version"] = 2;
  doc["firmware"] = FIRMWARE_VERSION;
  doc["apSuffix"] = ap_id_suffix;
  JsonObject wifi = doc["wifi"].to<JsonObject>();
  wifi["ssid"] = wifi_ssid;
  wifi["pass"] = wifi_password;
  // Recorded for the owner. Import ignores it so cloned units keep their own name.
  JsonObject hotspot = doc["hotspot"].to<JsonObject>();
  hotspot["ssid"] = ap_ssid;
  JsonObject serverCfg = doc["server"].to<JsonObject>();
  serverCfg["ip"] = ta_server_ip;
  JsonObject display = doc["display"].to<JsonObject>();
  display["camera"] = targetCameraNum;
  display["camTextBrightness"] = camTextBrightnessPercent;
  display["camBgBrightness"] = camBgBrightnessPercent;
  display["talTextBrightness"] = talTextBrightnessPercent;
  display["talBgBrightness"] = talBgBrightnessPercent;
  display["brightnessPreset"] = brightnessPreset;
  JsonArray presetMixes = display["presets"].to<JsonArray>();
  for (int i = 0; i < PRESET_COUNT; ++i) {
    JsonObject preset = presetMixes.add<JsonObject>();
    preset["camTextBrightness"] = brightnessPresets[i].camText;
    preset["camBgBrightness"] = brightnessPresets[i].camBg;
    preset["talTextBrightness"] = brightnessPresets[i].talText;
    preset["talBgBrightness"] = brightnessPresets[i].talBg;
  }
  display["rotation"] = cameraRotation;
  display["screenSwap"] = screensSwapped;
  display["hideCameraNumber"] = hideCameraNumber;
}

void fillSetupPresetArray(JsonArray presets) {
  for (int i = 0; i < PRESET_COUNT; ++i) {
    JsonObject preset = presets.add<JsonObject>();
    preset["level"] = PRESET_SCALE_PCT[i];
    preset["camTextBrightness"] = brightnessPresets[i].camText;
    preset["camBgBrightness"] = brightnessPresets[i].camBg;
    preset["talTextBrightness"] = brightnessPresets[i].talText;
    preset["talBgBrightness"] = brightnessPresets[i].talBg;
  }
}

void applyImportedPresetMixes(JsonArray presetMixes) {
  for (int i = 0; i < static_cast<int>(presetMixes.size()); ++i) {
    JsonObject preset = presetMixes[i].as<JsonObject>();
    int slot = i;
    if (!preset["level"].isNull()) {
      const int level = preset["level"].as<int>();
      for (int j = 0; j < PRESET_COUNT; ++j) {
        if (PRESET_SCALE_PCT[j] == level) {
          slot = j;
          break;
        }
      }
    }
    if (slot < 0 || slot >= PRESET_COUNT) continue;
    if (!preset["camTextBrightness"].isNull()) {
      brightnessPresets[slot].camText = constrain(preset["camTextBrightness"].as<int>(), 0, 100);
    }
    if (!preset["camBgBrightness"].isNull()) {
      brightnessPresets[slot].camBg = constrain(preset["camBgBrightness"].as<int>(), 0, 100);
    }
    if (!preset["talTextBrightness"].isNull()) {
      brightnessPresets[slot].talText = constrain(preset["talTextBrightness"].as<int>(), 0, 100);
    }
    if (!preset["talBgBrightness"].isNull()) {
      brightnessPresets[slot].talBg = constrain(preset["talBgBrightness"].as<int>(), 0, 100);
    }
  }
}

void fillSetupExportDocument(JsonDocument& doc) {
  doc["format"] = "tallighty-setup";
  doc["version"] = 1;
  JsonObject wifi = doc["wifi"].to<JsonObject>();
  wifi["ssid"] = wifi_ssid;
  wifi["pass"] = wifi_password;
  JsonObject serverCfg = doc["server"].to<JsonObject>();
  serverCfg["ip"] = ta_server_ip;
  JsonArray presets = doc["presets"].to<JsonArray>();
  fillSetupPresetArray(presets);
}

void handleConfigExport() {
  if (!requirePortalAuth()) return;
  const bool setupExport = server.hasArg("setup");
  JsonDocument doc;
  if (setupExport) fillSetupExportDocument(doc);
  else fillConfigExportDocument(doc);
  String payload;
  serializeJsonPretty(doc, payload);
  const String exportName = setupExport
                              ? String("tallighty-setup.json")
                              : (ap_id_suffix.length() > 0
                                   ? String("tallighty-config-") + ap_id_suffix + ".json"
                                   : String("tallighty-config.json"));
  server.sendHeader("Cache-Control", "no-store");
  server.sendHeader("Content-Disposition",
                    String("attachment; filename=\"") + exportName + "\"");
  server.send(200, "application/json", payload);
}

// USB CDC (115200): the line "export" prints one JSON line, same document as
// GET /config/export. It does not change the hotspot.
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

bool applyImportedConfig(JsonDocument& doc, String& error, bool setupRestore) {
  const char* format = doc["format"] | "";
  const bool setupFormat = strcmp(format, "tallighty-setup") == 0;
  const bool configFormat = strcmp(format, "tallighty-config") == 0;
  if (setupRestore) {
    if (!setupFormat && !configFormat) {
      error = "Invalid config format.";
      return false;
    }
  } else if (!configFormat) {
    error = "Invalid config format.";
    return false;
  }
  const int fileVersion = doc["version"] | 1;
  if (setupFormat) {
    if (fileVersion != 1) {
      error = "Unsupported config version.";
      return false;
    }
  } else if (fileVersion < 1 || fileVersion > 2) {
    error = "Unsupported config version.";
    return false;
  }

  String newSsid = wifi_ssid;
  String newWifiPass = wifi_password;
  String newServer = ta_server_ip;
  int newCamera = targetCameraNum;
  int newCamText = camTextBrightnessPercent;
  int newCamBg = camBgBrightnessPercent;
  int newTalText = talTextBrightnessPercent;
  int newTalBg = talBgBrightnessPercent;
  int newRotation = cameraRotation;
  int newPreset = brightnessPreset;
  bool newSwap = screensSwapped;
  bool newHide = hideCameraNumber;

  if (doc["wifi"].is<JsonObject>()) {
    JsonObject wifi = doc["wifi"].as<JsonObject>();
    if (wifi["ssid"].is<const char*>()) {
      newSsid = String(wifi["ssid"].as<const char*>());
      if (newSsid.length() > 0 && !validPortalValue(newSsid, 32)) {
        error = "Invalid Wi-Fi name.";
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

  // hotspot.ssid, hotspot.pass, and apSuffix are ignored on import so a
  // restored or cloned unit keeps its own hotspot name.

  if (doc["server"].is<JsonObject>()) {
    JsonObject serverCfg = doc["server"].as<JsonObject>();
    if (serverCfg["ip"].is<const char*>()) {
      newServer = String(serverCfg["ip"].as<const char*>());
      if (newServer.length() > 0 && !validPortalValue(newServer, 64)) {
        error = "Invalid Tally Arbiter computer address.";
        return false;
      }
    }
  }

  if (!setupRestore && doc["display"].is<JsonObject>()) {
    JsonObject display = doc["display"].as<JsonObject>();
    if (!display["hideCameraNumber"].isNull()) newHide = display["hideCameraNumber"].as<bool>();
    if (!display["screenSwap"].isNull()) newSwap = display["screenSwap"].as<bool>();
    if (!display["brightnessPreset"].isNull()) {
      newPreset = constrain(display["brightnessPreset"].as<int>(), 0, PRESET_COUNT - 1);
    }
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
    if (!display["camera"].isNull()) {
      newCamera = constrain(display["camera"].as<int>(), CAMERA_NUM_MIN, CAMERA_NUM_MAX);
    } else {
      newCamera = constrain(newCamera, CAMERA_NUM_MIN, CAMERA_NUM_MAX);
    }
  }

  if (!preferences.begin("tally-store", false)) {
    error = "Unable to save config.";
    return false;
  }
  preferences.putString("ssid", newSsid);
  preferences.putString("pass", newWifiPass);
  if (preferences.isKey("ap_pass")) preferences.remove("ap_pass");
  preferences.putString("server_ip", newServer);
  preferences.end();

  wifi_ssid = newSsid;
  wifi_password = newWifiPass;
  ta_server_ip = newServer;
  if (setupRestore) {
    // Restore the four saved presets only. Leave the current brightness
    // status alone: selected preset and live mix stay as they are.
    if (doc["presets"].is<JsonArray>()) {
      applyImportedPresetMixes(doc["presets"].as<JsonArray>());
      persistDisplaySettings();
    } else if (doc["display"].is<JsonObject>() && doc["display"]["presets"].is<JsonArray>()) {
      applyImportedPresetMixes(doc["display"]["presets"].as<JsonArray>());
      persistDisplaySettings();
    }
    configureWebSocket();
    configurationApplyPending = true;
    configurationApplyAtMs = millis() + 300;
    return true;
  }
  setHideCameraNumber(newHide);
  screensSwapped = newSwap;
  cameraRotation = newRotation;
  brightnessPreset = newPreset;
  camTextBrightnessPercent = newCamText;
  camBgBrightnessPercent = newCamBg;
  talTextBrightnessPercent = newTalText;
  talBgBrightnessPercent = newTalBg;
  if (doc["display"].is<JsonObject>() && doc["display"]["presets"].is<JsonArray>()) {
    applyImportedPresetMixes(doc["display"]["presets"].as<JsonArray>());
  } else {
    fillDefaultBrightnessPresets(camTextBrightnessPercent, camBgBrightnessPercent,
                                 talTextBrightnessPercent, talBgBrightnessPercent);
    storeLiveMixIntoPreset(brightnessPreset);
  }
  persistDisplaySettings();
  applyDisplaySettings();
  applyLocalCameraSelection(newCamera, "config import");
  configureWebSocket();
  configurationApplyPending = true;
  configurationApplyAtMs = millis() + 300;
  return true;
}

void handleConfigImport() {
  // First-time setup may import a backup before a portal password exists.
  // After a password is set, the portal stays locked without a session.
  if (portalHasPassword() && !requirePortalAuth()) return;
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
  const bool setupRestore = !portalHasPassword() || server.hasArg("setup");
  if (!applyImportedConfig(doc, error, setupRestore)) {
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
  if (applyImportedConfig(doc, applyError, false)) {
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
  if (!requirePortalAuth()) return;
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
  if (!portalAuthed()) return;
  handleOtaUpload(U_FLASH);
}

void handleOtaFilesystemUpload() {
  if (!portalAuthed()) return;
  handleOtaUpload(U_SPIFFS);
}

static void handleOtaFinish(const char *label) {
  if (!portalAuthed()) {
    server.send(401, "text/plain", "Password required.");
    return;
  }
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
  if (!requirePortalAuth()) return;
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
  WiFi.mode(WIFI_AP_STA);
  if (device_hostname.length() > 0) {
    WiFi.setHostname(device_hostname.c_str());
  }
#ifdef C3_MINI_WIFI_COMPAT
  WiFi.setSleep(WIFI_PS_NONE);
#endif
  // softAPConfig must run before softAP().
  if (!WiFi.softAPConfig(AP_IP, AP_GW, AP_MASK)) {
    Serial.println("[hotspot] softAPConfig FAILED (continuing)");
  }
  // Open network. The portal password is separate from the hotspot.
  if (!WiFi.softAP(ap_ssid.c_str())) {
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
  hotspotIdleSinceMs = millis();
  Serial.printf("[hotspot] SoftAP OK ip=%s (expect %s)\n",
                activeApIP.toString().c_str(), AP_IP.toString().c_str());
  Serial.flush();
}

void startConfigWebServer() {
  if (!portalRoutesRegistered) {
    server.on("/", HTTP_GET, handlePortalPage);
    server.on("/index.html", HTTP_GET, handlePortalPage);
    server.on("/portal-theme.css", HTTP_GET, handlePortalThemeCss);
    server.on("/portal.js", HTTP_GET, handlePortalJs);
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
    server.on("/session", HTTP_GET, handleSession);
    server.on("/portal-login", HTTP_POST, handlePortalLogin);
    server.on("/portal-password", HTTP_POST, handlePortalPassword);
    server.on("/scan", HTTP_GET, handleWiFiScan);
    server.on("/display-state", HTTP_GET, handleDisplayState);
    server.on("/devices", HTTP_GET, handleDevicesList);
    server.on("/preview-display", HTTP_POST, previewDisplaySettings);
    server.on("/save-display", HTTP_POST, saveDisplaySettings);
    server.on("/save-preset", HTTP_POST, saveBrightnessPreset);
    server.on("/reset-rotation", HTTP_POST, resetRotationSettings);
    server.on("/save-wifi", HTTP_POST, saveWiFiSettings);
    server.on("/save-hotspot", HTTP_POST, saveHotspotSettings);
    server.on("/save-server", HTTP_POST, saveServerSettings);
    server.on("/finish-configuration", HTTP_POST, finishConfiguration);
    server.on("/finish-setup", HTTP_POST, handleFinishSetup);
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
    const char* headerKeys[] = {"Cookie"};
    server.collectHeaders(headerKeys, 1);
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

void pollFirstSetupHotspotStop() {
  if (!firstSetupStopPending) return;
  if (static_cast<long>(millis() - firstSetupStopAtMs) < 0) return;
  firstSetupStopPending = false;
  firstSetupHotspot = false;
  apManualHold = false;
  setHotspotIdleSuppressed(true, "first setup finished");
  Serial.println("[hotspot] first setup finished, stopping");
  stopHotspotHardware();
}

void pollHotspotIdle() {
  if (!captivePortalActive) {
    hotspotIdleSinceMs = 0;
    return;
  }
  if (WiFi.softAPgetStationNum() > 0) {
    hotspotIdleSinceMs = 0;
    return;
  }
  const unsigned long now = millis();
  if (hotspotIdleSinceMs == 0) hotspotIdleSinceMs = now;
  if (now - hotspotIdleSinceMs >= HOTSPOT_IDLE_MS) {
    Serial.println("[hotspot] idle timeout, stopping");
    apManualHold = false;
    setHotspotIdleSuppressed(true, "idle timeout");
    stopHotspotHardware();
  }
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

DebouncedButton btnUp = {PIN_BUTTON_UP, false, false, 0};
DebouncedButton btnSet = {PIN_BUTTON_SET, false, false, 0};
DebouncedButton btnDown = {PIN_BUTTON_DOWN, false, false, 0};

BtnEdge pollButton(DebouncedButton& button, unsigned long now) {
  const bool reading = digitalRead(button.pin) == LOW;
  if (reading != button.lastReading) {
    button.lastReading = reading;
    button.changedMs = now;
  }
  if ((now - button.changedMs) >= BUTTON_DEBOUNCE_MS && reading != button.down) {
    button.down = reading;
    return button.down ? BTN_PRESSED : BTN_RELEASED;
  }
  return BTN_NONE;
}

void seedButton(DebouncedButton& button, unsigned long now) {
  button.down = digitalRead(button.pin) == LOW;
  button.lastReading = button.down;
  button.changedMs = now;
}

void cycleBrightnessPreset() {
  recallBrightnessPreset((brightnessPreset + 1) % PRESET_COUNT);
  applyDisplaySettings();
  persistDisplaySettings();
  showBrightnessBars();
}

void toggleHideCameraNumber() {
  setHideCameraNumber(!hideCameraNumber);
  persistDisplaySettings();
  Serial.printf("[display] hide number=%d\n", hideCameraNumber ? 1 : 0);
}

void stepCamera(int delta) {
  const int next = targetCameraNum + delta;
  if (next < CAMERA_NUM_MIN || next > CAMERA_NUM_MAX) {
    return;
  }
  applyLocalCameraSelection(next, delta < 0 ? "op up" : "op down");
}

void handleButtons() {
  static bool seeded = false;
  static bool setHolding = false;
  static bool setHoldFired = false;
  static unsigned long setDownMs = 0;
  static bool navHolding = false;
  static bool navHoldFired = false;
  static unsigned long navDownMs = 0;
  static int navDelta = 0;
  const unsigned long now = millis();
  if (!seeded) {
    seedButton(btnUp, now);
    seedButton(btnSet, now);
    seedButton(btnDown, now);
    seeded = true;
    return;
  }

  const BtnEdge upEdge = pollButton(btnUp, now);
  const BtnEdge setEdge = pollButton(btnSet, now);
  const BtnEdge downEdge = pollButton(btnDown, now);

  if (btnUp.down && btnDown.down) {
    if (factoryResetButtonHoldSinceMs == 0) factoryResetButtonHoldSinceMs = now;
    navHolding = false;
    setHolding = false;
    // Reset only after the corner ring fill finishes. An early release clears the hold.
    if (!factoryResetPending &&
        now - factoryResetButtonHoldSinceMs >= FACTORY_RESET_COMBO_MS) {
      scheduleFactoryReset();
    }
    return;
  }
  factoryResetButtonHoldSinceMs = 0;

  // PCB is mounted upside down: UP decreases the camera, DOWN increases it.
  // Camera steps on a short release so a longer hold can become the hotspot toggle.
  if (upEdge == BTN_PRESSED && !btnDown.down) {
    navHolding = true;
    navHoldFired = false;
    navDownMs = now;
    navDelta = -1;
    hsHoldTurningOn = !captivePortalActive;
  }
  if (downEdge == BTN_PRESSED && !btnUp.down) {
    navHolding = true;
    navHoldFired = false;
    navDownMs = now;
    navDelta = 1;
    hsHoldTurningOn = !captivePortalActive;
  }

  const bool navReleased =
      navHolding && ((navDelta < 0 && upEdge == BTN_RELEASED) ||
                     (navDelta > 0 && downEdge == BTN_RELEASED));
  if (navReleased) {
    if (!navHoldFired) {
      stepCamera(navDelta);
    }
    navHolding = false;
  }

  if (navHolding && !navHoldFired && now - navDownMs >= HOTSPOT_HOLD_MS) {
    navHoldFired = true;
    if (hsHoldTurningOn) enableHotspotFromButton();
    else stopHotspot();
  }

  if (setEdge == BTN_PRESSED) {
    setHolding = true;
    setHoldFired = false;
    setDownMs = now;
  } else if (setEdge == BTN_RELEASED && setHolding) {
    if (!setHoldFired && now - setDownMs <= SET_TAP_MAX_MS) {
      cycleBrightnessPreset();
    }
    setHolding = false;
  }

  if (setHolding && !setHoldFired && now - setDownMs >= HOTSPOT_HOLD_MS) {
    setHoldFired = true;
    toggleHideCameraNumber();
  }
}

void setup() {
  Serial.begin(115200);
  delay(200);
  Serial.println();
  Serial.println("[boot] Tallighty setup start");
  initDisplay();
  pinMode(PIN_BUTTON_UP, INPUT_PULLUP);
  pinMode(PIN_BUTTON_SET, INPUT_PULLUP);
  pinMode(PIN_BUTTON_DOWN, INPUT_PULLUP);
  tryBootFactoryResetHold();
  clearDisplays();
  showDisplays();
  initNetworkSubsystem();
  Serial.println("[boot] setup done");
  Serial.flush();
}

void loop() {
  serviceUsbConfigExport();
  handleButtons();
  maintainCaptivePortal();
  pollHotspotIdle();
  pollFirstSetupHotspotStop();
  applySavedNetworkConfiguration();
  maintainNetworkConnections();
  applyFactoryReset();
  applyOtaReboot();
  clearDisplays();
  renderSystem();
  showDisplays();
  delay(30);
}
