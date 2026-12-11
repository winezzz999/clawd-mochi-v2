/*
 * ╔══════════════════════════════════════════════════════════════╗
 *   CLAWD MOCHI v2 — ESP32-C3 + ST7789 1.54" 240×240
 *   Claude Code 桌面伴侣 — 12种表情 + 待机动画
 *
 *   Wiring:
 *     SDA → GPIO 10  (hardware SPI MOSI)
 *     SCL → GPIO 8   (hardware SPI SCK)
 *     RST → GPIO 2
 *     DC  → GPIO 1
 *     CS  → GPIO 4
 *     BL  → GPIO 3
 *     VCC → 3V3
 *     GND → GND
 *
 *   WiFi AP: "ClaWD-Mochi"  pw: clawd1234  → http://192.168.4.1
 *   WiFi STA: 连家里路由器（改下面的 SSID 和密码）
 * ╚══════════════════════════════════════════════════════════════╝
 */

// ── 家里 WiFi（改成你自己的，让电脑能同时上网+控制Clawd）────
// 真实的 WiFi 名称/密码放在同目录的 wifi_secrets.h（已加入 .gitignore，不会上传）
//   wifi_secrets.h 内容示例：
//     #define STA_SSID "你的WiFi名"
//     #define STA_PASS "你的WiFi密码"
#if __has_include("wifi_secrets.h")
  #include "wifi_secrets.h"
#else
  // 保持 "your-wifi-name" = 不连家里 WiFi，只开热点（setup() 里据此跳过 STA）
  #define STA_SSID "your-wifi-name"
  #define STA_PASS ""
#endif
// 静态 IP（防止路由器换 IP，根据你家网络改）
IPAddress staticIP(192, 168, 1, 104);
IPAddress gateway(192, 168, 1, 1);
IPAddress subnet(255, 255, 255, 0);
IPAddress dns(192, 168, 1, 1);

#include <Adafruit_GFX.h>
#include <Adafruit_ST7789.h>
#include <SPI.h>
#include <math.h>
#include <WiFi.h>
#include <WebServer.h>

// ── Pins ──────────────────────────────────────────────────────
#define TFT_CS  4
#define TFT_DC  1
#define TFT_RST 2
#define TFT_BLK 3

Adafruit_ST7789 tft = Adafruit_ST7789(TFT_CS, TFT_DC, TFT_RST);

// ── WiFi ──────────────────────────────────────────────────────
const char* AP_SSID = "ClaWD-Mochi";
const char* AP_PASS = "clawd1234";
WebServer server(80);
String staIP = "";  // 家里WiFi分配的内网IP

// ── Display ───────────────────────────────────────────────────
#define DISP_W 240
#define DISP_H 240

// ── Eye constants ─────────────────────────────────────────────
#define EYE_W   30
#define EYE_H   60
#define EYE_GAP 120
#define EYE_OX  0
#define EYE_OY  40

// ── Colours ───────────────────────────────────────────────────
uint16_t C_ORANGE, C_DARKBG, C_MUTED, C_GREEN;
uint16_t C_PINK, C_BLUE, C_YELLOW, C_RED;
#define C_WHITE ST77XX_WHITE
#define C_BLACK ST77XX_BLACK

// ── View types ────────────────────────────────────────────────
#define VIEW_IDLE         0
#define VIEW_EYES_NORMAL  1
#define VIEW_EYES_SQUISH  2
#define VIEW_CODE         3
#define VIEW_DRAW         4
#define VIEW_THINKING     5
#define VIEW_HAPPY        6
#define VIEW_HEART        7
#define VIEW_SURPRISED    8
#define VIEW_SLEEPY       9
#define VIEW_LOADING      10
#define VIEW_SAD          11
#define VIEW_LOVE         12

uint8_t  currentView   = VIEW_IDLE;
bool     busy          = false;
bool     backlightOn   = true;
uint8_t  animSpeed     = 1;

uint16_t animBgColor   = 0;
uint16_t drawBgColor   = 0;

// ── Idle animation state ──────────────────────────────────────
bool     idleMode      = true;
unsigned long lastIdleMs = 0;
int      idlePhase     = 0;    // 0=rest, 1=blink1, 2=rest, 3=lookL, 4=rest, 5=blink2, 6=rest, 7=lookR
int16_t  idleGazeX     = 0;    // 当前注视偏移
#define  IDLE_BLINK_MS 3500   // 眨眼间隔
#define  IDLE_GAZE_MS  7000   // 视线移动间隔

// ── Demo sequence (auto-play every expression once) ──────────
bool     demoMode        = false;
uint8_t  demoStep        = 0;
unsigned long lastDemoMs = 0;
#define DEMO_STEP_MS 2000     // 每个表情展示时长（毫秒）
const char* DEMO_SEQ[] = {
  "normal", "squish", "thinking", "happy", "heart",
  "surprised", "sleepy", "loading", "sad", "love", "idle"
};
const uint8_t DEMO_LEN = sizeof(DEMO_SEQ) / sizeof(DEMO_SEQ[0]);

// ── Animation state ──────────────────────────────────────────
uint8_t  loadingDot   = 0;
unsigned long moodAnimMs  = 0;
uint8_t  moodStep        = 0;
int16_t  loveHeartY[3]    = {18, 42, 18};
int16_t  loveHeartBaseY[3] = {18, 42, 18};

// ── Terminal ──────────────────────────────────────────────────
#define TERM_COLS      15
#define TERM_ROWS       8
#define TERM_CHAR_W    12
#define TERM_CHAR_H    20
#define TERM_PAD_X      8
#define TERM_PAD_Y     18

bool    termMode    = false;
String  termLines[TERM_ROWS];
uint8_t termRow     = 0;
uint8_t termCol     = 0;

// ── Logo data ─────────────────────────────────────────────────
#define LOGO_CX 120
#define LOGO_CY 105

#define LOGO_TRI_COUNT 162
static const int16_t LOGO_TRIS[][6] PROGMEM = {
  {120,105,65,134,100,114},{120,105,100,114,101,113},{120,105,101,113,100,112},
  {120,105,100,112,99,112},{120,105,99,112,93,111},{120,105,93,111,73,111},
  {120,105,73,111,55,110},{120,105,55,110,38,109},{120,105,38,109,34,108},
  {120,105,34,108,30,103},{120,105,30,103,30,100},{120,105,30,100,34,98},
  {120,105,34,98,39,98},{120,105,39,98,50,99},{120,105,50,99,67,100},
  {120,105,67,100,80,101},{120,105,80,101,98,103},{120,105,98,103,101,103},
  {120,105,101,103,101,102},{120,105,101,102,100,101},{120,105,100,101,100,100},
  {120,105,100,100,82,88},{120,105,82,88,63,76},{120,105,63,76,53,69},
  {120,105,53,69,48,65},{120,105,48,65,45,61},{120,105,45,61,44,54},
  {120,105,44,54,49,49},{120,105,49,49,55,49},{120,105,55,49,57,49},
  {120,105,57,49,64,55},{120,105,64,55,78,66},{120,105,78,66,96,79},
  {120,105,96,79,99,81},{120,105,99,81,100,81},{120,105,100,81,100,80},
  {120,105,100,80,99,78},{120,105,99,78,89,60},{120,105,89,60,78,41},
  {120,105,78,41,73,34},{120,105,73,34,72,29},{120,105,72,29,72,28},
  {120,105,72,28,72,27},{120,105,72,27,71,26},{120,105,71,26,71,25},
  {120,105,71,25,71,24},{120,105,71,24,77,16},{120,105,77,16,80,15},
  {120,105,80,15,87,16},{120,105,87,16,91,19},{120,105,91,19,95,29},
  {120,105,95,29,103,46},{120,105,103,46,114,68},{120,105,114,68,118,75},
  {120,105,118,75,119,81},{120,105,119,81,120,83},{120,105,120,83,121,83},
  {120,105,121,83,121,82},{120,105,121,82,122,69},{120,105,122,69,124,54},
  {120,105,124,54,126,34},{120,105,126,34,126,28},{120,105,126,28,129,21},
  {120,105,129,21,135,18},{120,105,135,18,139,20},{120,105,139,20,143,25},
  {120,105,143,25,142,28},{120,105,142,28,140,42},{120,105,140,42,136,64},
  {120,105,136,64,133,78},{120,105,133,78,135,78},{120,105,135,78,136,76},
  {120,105,136,76,144,67},{120,105,144,67,156,51},{120,105,156,51,162,45},
  {120,105,162,45,168,38},{120,105,168,38,172,35},{120,105,172,35,180,35},
  {120,105,180,35,185,43},{120,105,185,43,183,52},{120,105,183,52,175,62},
  {120,105,175,62,168,71},{120,105,168,71,159,83},{120,105,159,83,153,94},
  {120,105,153,94,154,94},{120,105,154,94,155,94},{120,105,155,94,176,90},
  {120,105,176,90,188,88},{120,105,188,88,201,85},{120,105,201,85,208,88},
  {120,105,208,88,208,91},{120,105,208,91,206,97},{120,105,206,97,191,101},
  {120,105,191,101,174,104},{120,105,174,104,148,110},{120,105,148,110,148,111},
  {120,105,148,111,148,111},{120,105,148,111,160,112},{120,105,160,112,165,112},
  {120,105,165,112,177,112},{120,105,177,112,200,114},{120,105,200,114,205,118},
  {120,105,205,118,209,123},{120,105,209,123,208,126},{120,105,208,126,199,131},
  {120,105,199,131,187,128},{120,105,187,128,159,121},{120,105,159,121,149,119},
  {120,105,149,119,147,119},{120,105,147,119,147,120},{120,105,147,120,156,128},
  {120,105,156,128,170,141},{120,105,170,141,189,158},{120,105,189,158,190,163},
  {120,105,190,163,188,166},{120,105,188,166,185,166},{120,105,185,166,169,153},
  {120,105,169,153,162,148},{120,105,162,148,148,136},{120,105,148,136,147,136},
  {120,105,147,136,147,137},{120,105,147,137,150,142},{120,105,150,142,168,168},
  {120,105,168,168,169,176},{120,105,169,176,168,179},{120,105,168,179,163,180},
  {120,105,163,180,158,179},{120,105,158,179,148,165},{120,105,148,165,137,149},
  {120,105,137,149,129,134},{120,105,129,134,128,135},{120,105,128,135,123,189},
  {120,105,123,189,120,192},{120,105,120,192,115,194},{120,105,115,194,110,191},
  {120,105,110,191,108,185},{120,105,108,185,110,174},{120,105,110,174,113,160},
  {120,105,113,160,116,148},{120,105,116,148,118,134},{120,105,118,134,119,129},
  {120,105,119,129,119,129},{120,105,119,129,118,129},{120,105,118,129,107,144},
  {120,105,107,144,91,166},{120,105,91,166,78,180},{120,105,78,180,75,181},
  {120,105,75,181,70,178},{120,105,70,178,70,173},{120,105,70,173,73,169},
  {120,105,73,169,91,146},{120,105,91,146,102,132},{120,105,102,132,109,124},
  {120,105,109,124,109,123},{120,105,109,123,108,123},{120,105,108,123,61,153},
  {120,105,61,153,52,155},{120,105,52,155,49,151},{120,105,49,151,49,146},
  {120,105,49,146,51,144},{120,105,51,144,65,134},{120,105,65,134,65,134},
};

#define LOGO_SEG_COUNT 162
static const int16_t LOGO_SEGS[][4] PROGMEM = {
  {65,134,100,114},{100,114,101,113},{101,113,100,112},{100,112,99,112},
  {99,112,93,111},{93,111,73,111},{73,111,55,110},{55,110,38,109},
  {38,109,34,108},{34,108,30,103},{30,103,30,100},{30,100,34,98},
  {34,98,39,98},{39,98,50,99},{50,99,67,100},{67,100,80,101},
  {80,101,98,103},{98,103,101,103},{101,103,101,102},{101,102,100,101},
  {100,101,100,100},{100,100,82,88},{82,88,63,76},{63,76,53,69},
  {53,69,48,65},{48,65,45,61},{45,61,44,54},{44,54,49,49},
  {49,49,55,49},{55,49,57,49},{57,49,64,55},{64,55,78,66},
  {78,66,96,79},{96,79,99,81},{99,81,100,81},{100,81,100,80},
  {100,80,99,78},{99,78,89,60},{89,60,78,41},{78,41,73,34},
  {73,34,72,29},{72,29,72,28},{72,28,72,27},{72,27,71,26},
  {71,26,71,25},{71,25,71,24},{71,24,77,16},{77,16,80,15},
  {80,15,87,16},{87,16,91,19},{91,19,95,29},{95,29,103,46},
  {103,46,114,68},{114,68,118,75},{118,75,119,81},{119,81,120,83},
  {120,83,121,83},{121,83,121,82},{121,82,122,69},{122,69,124,54},
  {124,54,126,34},{126,34,126,28},{126,28,129,21},{129,21,135,18},
  {135,18,139,20},{139,20,143,25},{143,25,142,28},{142,28,140,42},
  {140,42,136,64},{136,64,133,78},{133,78,135,78},{135,78,136,76},
  {136,76,144,67},{144,67,156,51},{156,51,162,45},{162,45,168,38},
  {168,38,172,35},{172,35,180,35},{180,35,185,43},{185,43,183,52},
  {183,52,175,62},{175,62,168,71},{168,71,159,83},{159,83,153,94},
  {153,94,154,94},{154,94,155,94},{155,94,176,90},{176,90,188,88},
  {188,88,201,85},{201,85,208,88},{208,88,208,91},{208,91,206,97},
  {206,97,191,101},{191,101,174,104},{174,104,148,110},{148,110,148,111},
  {148,111,148,111},{148,111,160,112},{160,112,165,112},{165,112,177,112},
  {177,112,200,114},{200,114,205,118},{205,118,209,123},{209,123,208,126},
  {208,126,199,131},{199,131,187,128},{187,128,159,121},{159,121,149,119},
  {149,119,147,119},{147,119,147,120},{147,120,156,128},{156,128,170,141},
  {170,141,189,158},{189,158,190,163},{190,163,188,166},{188,166,185,166},
  {185,166,169,153},{169,153,162,148},{162,148,148,136},{148,136,147,136},
  {147,136,147,137},{147,137,150,142},{150,142,168,168},{168,168,169,176},
  {169,176,168,179},{168,179,163,180},{163,180,158,179},{158,179,148,165},
  {148,165,137,149},{137,149,129,134},{129,134,128,135},{128,135,123,189},
  {123,189,120,192},{120,192,115,194},{115,194,110,191},{110,191,108,185},
  {108,185,110,174},{110,174,113,160},{113,160,116,148},{116,148,118,134},
  {118,134,119,129},{119,129,119,129},{119,129,118,129},{118,129,107,144},
  {107,144,91,166},{91,166,78,180},{78,180,75,181},{75,181,70,178},
  {70,178,70,173},{70,173,73,169},{73,169,91,146},{91,146,102,132},
  {102,132,109,124},{109,124,109,123},{109,123,108,123},{108,123,61,153},
  {61,153,52,155},{52,155,49,151},{49,151,49,146},{49,146,51,144},
  {51,144,65,134},{65,134,65,134},
};

// ═════════════════════════════════════════════════════════════
//  HELPERS
// ═════════════════════════════════════════════════════════════

int speedMs(int ms) {
  if (animSpeed == 3) return ms / 2;
  if (animSpeed == 1) return ms * 2;
  return ms;
}

uint16_t hexToRgb565(String hex) {
  hex.replace("#", "");
  if (hex.length() != 6) return C_WHITE;
  long v = strtol(hex.c_str(), nullptr, 16);
  return tft.color565((v >> 16) & 0xFF, (v >> 8) & 0xFF, v & 0xFF);
}

void setBacklight(bool on) {
  backlightOn = on;
  digitalWrite(TFT_BLK, on ? HIGH : LOW);
}

void initColours() {
  C_ORANGE = tft.color565(218, 17, 0);
  C_DARKBG = tft.color565(10,  12,  16);
  C_MUTED  = tft.color565(90,  88,  86);
  C_GREEN  = tft.color565(80, 220, 130);
  C_PINK   = tft.color565(255, 105, 180);
  C_BLUE   = tft.color565(80,  160, 255);
  C_YELLOW = tft.color565(255, 220, 60);
  C_RED    = tft.color565(220, 40,  40);
  animBgColor = C_ORANGE;
  drawBgColor = C_ORANGE;
}

// ═════════════════════════════════════════════════════════════
//  LOGO
// ═════════════════════════════════════════════════════════════

void drawLogoFilled(uint16_t bg, uint16_t fg) {
  tft.fillScreen(bg);
  for (uint16_t i = 0; i < LOGO_TRI_COUNT; i++) {
    tft.fillTriangle(
      pgm_read_word(&LOGO_TRIS[i][0]), pgm_read_word(&LOGO_TRIS[i][1]),
      pgm_read_word(&LOGO_TRIS[i][2]), pgm_read_word(&LOGO_TRIS[i][3]),
      pgm_read_word(&LOGO_TRIS[i][4]), pgm_read_word(&LOGO_TRIS[i][5]),
      fg);
  }
  tft.setTextColor(fg); tft.setTextSize(2);
  tft.setCursor(LOGO_CX - 54, 210); tft.print("Anthropic");
  tft.setCursor(LOGO_CX - 53, 210); tft.print("Anthropic");
}

// ═════════════════════════════════════════════════════════════
//  EYE HELPERS
// ═════════════════════════════════════════════════════════════

inline int16_t eyeLX(int16_t ox) {
  return (DISP_W - (EYE_W * 2 + EYE_GAP)) / 2 + EYE_OX + ox;
}
inline int16_t eyeRX(int16_t ox) { return eyeLX(ox) + EYE_W + EYE_GAP; }
inline int16_t eyeY()            { return (DISP_H - EYE_H) / 2 - EYE_OY; }
inline int16_t eyeCY()           { return eyeY() + EYE_H / 2; }

// ═════════════════════════════════════════════════════════════
//  VIEW DRAWING FUNCTIONS
// ═════════════════════════════════════════════════════════════

// ── Helper: draw a highlight dot in eyes (makes them look alive) ──
void drawEyeHighlight(int16_t lx, int16_t rx, int16_t ey) {
  // Small white dot near top-left of each eye for a "glassy" look
  tft.fillRect(lx + 4, ey + 8,  5, 5, C_WHITE);
  tft.fillRect(rx + 4, ey + 8,  5, 5, C_WHITE);
}

// ── 0/1. NORMAL / IDLE EYES — square pixel eyes ────────────
void drawNormalEyes(int16_t ox = 0, bool blink = false) {
  tft.fillScreen(animBgColor);
  const int16_t lx = eyeLX(ox), rx = eyeRX(ox), ey = eyeY();
  if (!blink) {
    tft.fillRect(lx, ey, EYE_W, EYE_H, C_BLACK);
    tft.fillRect(rx, ey, EYE_W, EYE_H, C_BLACK);
    drawEyeHighlight(lx, rx, ey);
  } else {
    tft.fillRect(lx, ey + EYE_H/2 - 3, EYE_W, 6, C_BLACK);
    tft.fillRect(rx, ey + EYE_H/2 - 3, EYE_W, 6, C_BLACK);
  }
}

// ── 2. SQUISH EYES — > < happy squint with blush ──────────
void drawChevron(int16_t cx, int16_t cy, int16_t arm, int16_t reach,
                 uint8_t thk, bool rightFacing, uint16_t col) {
  for (int8_t t = -(int8_t)thk; t <= (int8_t)thk; t++) {
    if (rightFacing) {
      tft.drawLine(cx - reach/2, cy - arm + t, cx + reach/2, cy + t,      col);
      tft.drawLine(cx + reach/2, cy + t,       cx - reach/2, cy + arm + t, col);
    } else {
      tft.drawLine(cx + reach/2, cy - arm + t, cx - reach/2, cy + t,      col);
      tft.drawLine(cx - reach/2, cy + t,       cx + reach/2, cy + arm + t, col);
    }
  }
}

void drawSquishEyes(bool closed = false) {
  tft.fillScreen(animBgColor);
  const int16_t lx = eyeLX(0), rx = eyeRX(0), cy = eyeCY();
  const int16_t arm   = EYE_H / 2;
  const int16_t reach = EYE_W / 2;
  const int16_t lcx   = lx + EYE_W / 2;
  const int16_t rcx   = rx + EYE_W / 2;

  // Blush circles (soft pink, behind everything)
  uint16_t blushC = tft.color565(255, 140, 120);
  tft.fillCircle(lx - 2,  cy + 14, 8, blushC);
  tft.fillCircle(rx + EYE_W + 2, cy + 14, 8, blushC);

  if (!closed) {
    // > < chevrons
    drawChevron(lcx, cy, arm, reach, 10, true,  C_BLACK);
    drawChevron(rcx, cy, arm, reach, 10, false, C_BLACK);
    // Small smile underneath
    const int16_t mx = DISP_W/2, my = cy + EYE_H/2 + 8;
    for (int8_t a = -10; a <= 10; a += 2) {
      int16_t sy = my - (a*a) / 14;
      tft.drawPixel(mx + a, sy,     C_BLACK);
      tft.drawPixel(mx + a, sy + 1, C_BLACK);
    }
  } else {
    // Closed eyes: thick flat lines
    tft.fillRect(lx, cy - 4, EYE_W, 8, C_BLACK);
    tft.fillRect(rx, cy - 4, EYE_W, 8, C_BLACK);
    // Small closed-mouth smile
    const int16_t mx = DISP_W/2, my = cy + EYE_H/2 + 8;
    for (int8_t a = -8; a <= 8; a += 2) {
      int16_t sy = my - (a*a) / 18;
      tft.drawPixel(mx + a, sy, C_BLACK);
    }
  }
}

// ── 3. CODE VIEW ────────────────────────────────────────────
void drawCodeView() {
  termMode = false;
  tft.fillScreen(C_DARKBG);
  tft.fillRect(0, 0,          DISP_W, 4, C_ORANGE);
  tft.fillRect(0, DISP_H - 4, DISP_W, 4, C_ORANGE);
  tft.setTextColor(C_ORANGE); tft.setTextSize(4);
  tft.setCursor((DISP_W - 144) / 2, DISP_H / 2 - 52); tft.print("Claude");
  tft.setTextColor(C_WHITE);  tft.setTextSize(4);
  tft.setCursor((DISP_W - 96) / 2,  DISP_H / 2 + 8);  tft.print("Code");
  tft.fillRect((DISP_W - 96) / 2, DISP_H / 2 + 52, 96, 3, C_ORANGE);
}

// ── 5. THINKING — eyes looking up, animated bouncing dots ───
#define THINK_DOT_COUNT 3
#define THINK_DOT_GAP   14   // spacing between dot centers
#define THINK_TEXT_Y    (eyeY() + EYE_H + 14)     // = 124
#define THINK_DOT_Y     (THINK_TEXT_Y + 28)        // = 152 (clear gap from text)
#define THINK_DOT_R     4
#define THINK_BOUNCE    5    // bounce-up pixels for active dot

// Thinking animation state
unsigned long lastThinkMs   = 0;
uint8_t      thinkActiveDot  = 0;

void drawThinkingEyes() {
  tft.fillScreen(C_DARKBG);
  const int16_t lx = eyeLX(0), rx = eyeRX(0), ey = eyeY();

  // Half-height pupils = looking up (processing/thinking look)
  int16_t pupilH = EYE_H / 2;
  int16_t pupilY = ey;
  tft.fillRect(lx, pupilY, EYE_W, pupilH, C_BLACK);
  tft.fillRect(rx, pupilY, EYE_W, pupilH, C_BLACK);

  // Eye highlights
  tft.fillRect(lx + 20, pupilY + 4, 4, 4, C_WHITE);
  tft.fillRect(rx + 20, pupilY + 4, 4, 4, C_WHITE);

  // "thinking" label (centered, textSize 2 = 12px/char)
  tft.setTextColor(C_ORANGE); tft.setTextSize(2);
  const char* label = "thinking";
  int16_t labelW = strlen(label) * 12;
  tft.setCursor((DISP_W - labelW) / 2, THINK_TEXT_Y);
  tft.print(label);
}

// Draw all 3 dots fresh (called once after drawThinkingEyes)
void drawThinkingDots(uint8_t active) {
  // 3 dots centered: totalW = 3*(2R) + 2*gap
  int16_t totalW = THINK_DOT_COUNT * (THINK_DOT_R * 2)
                 + (THINK_DOT_COUNT - 1) * THINK_DOT_GAP;
  int16_t startX = (DISP_W - totalW) / 2 + THINK_DOT_R;

  for (uint8_t i = 0; i < THINK_DOT_COUNT; i++) {
    int16_t cx = startX + i * (THINK_DOT_R * 2 + THINK_DOT_GAP);
    bool isActive = (i == active);
    uint16_t color = isActive ? C_ORANGE : C_MUTED;
    int16_t dotY   = isActive ? THINK_DOT_Y - THINK_BOUNCE : THINK_DOT_Y;
    int16_t r      = isActive ? THINK_DOT_R + 1 : THINK_DOT_R;
    tft.fillCircle(cx, dotY, r, color);
  }
}

// Incremental update: only redraw the 2 dots that changed
void updateThinkingDots(uint8_t prev, uint8_t active) {
  int16_t totalW = THINK_DOT_COUNT * (THINK_DOT_R * 2)
                 + (THINK_DOT_COUNT - 1) * THINK_DOT_GAP;
  int16_t startX = (DISP_W - totalW) / 2 + THINK_DOT_R;

  // Drop previous dot back to baseline
  int16_t px = startX + prev * (THINK_DOT_R * 2 + THINK_DOT_GAP);
  tft.fillCircle(px, THINK_DOT_Y - THINK_BOUNCE, THINK_DOT_R + 1, C_DARKBG);
  tft.fillCircle(px, THINK_DOT_Y, THINK_DOT_R, C_MUTED);

  // Bounce new active dot up
  int16_t ax = startX + active * (THINK_DOT_R * 2 + THINK_DOT_GAP);
  tft.fillCircle(ax, THINK_DOT_Y, THINK_DOT_R, C_DARKBG);
  tft.fillCircle(ax, THINK_DOT_Y - THINK_BOUNCE, THINK_DOT_R + 1, C_ORANGE);
}

// ── 6. HAPPY — sparkle star eyes with twinkle ───────────────
void drawHappyEyes() {
  tft.fillScreen(animBgColor);
  const int16_t lx = eyeLX(0), rx = eyeRX(0), ey = eyeY();
  const int16_t lcx = lx + EYE_W/2, rcx = rx + EYE_W/2;
  const int16_t cy  = eyeCY();

  // Draw sparkle stars: thick 4-point star + diagonal rays
  for (uint8_t s = 0; s < 2; s++) {
    int16_t cx = (s == 0) ? lcx : rcx;

    // Main cross (thick vertical + horizontal)
    for (int8_t t = -2; t <= 2; t++) {
      tft.drawLine(cx - 14, cy + t, cx + 14, cy + t, C_BLACK);
      tft.drawLine(cx + t, cy - 14, cx + t, cy + 14, C_BLACK);
    }
    // Diagonal rays (X shape)
    tft.drawLine(cx - 10, cy - 10, cx + 10, cy + 10, C_BLACK);
    tft.drawLine(cx + 10, cy - 10, cx - 10, cy + 10, C_BLACK);
    tft.drawLine(cx - 9,  cy - 10, cx + 9,  cy + 10, C_BLACK);
    tft.drawLine(cx + 9,  cy - 10, cx - 9,  cy + 10, C_BLACK);

    // Small sparkle dots at tips
    uint16_t sparkC = tft.color565(255, 200, 50);
    tft.fillCircle(cx - 14, cy,      2, sparkC);
    tft.fillCircle(cx + 14, cy,      2, sparkC);
    tft.fillCircle(cx,      cy - 14, 2, sparkC);
    tft.fillCircle(cx,      cy + 14, 2, sparkC);

    // Center highlight
    tft.fillCircle(cx, cy, 3, C_WHITE);
  }

  // Big smile with rosy cheeks
  uint16_t blushC = tft.color565(255, 150, 130);
  tft.fillCircle(lx - 4,  cy + 14, 7, blushC);
  tft.fillCircle(rx + EYE_W + 4, cy + 14, 7, blushC);

  // Wide curved smile
  const int16_t mx = DISP_W/2, my = eyeY() + EYE_H + 20;
  for (int8_t a = -24; a <= 24; a += 2) {
    int16_t sy = my - (a*a) / 22;
    for (int8_t th = -1; th <= 1; th++) {
      tft.drawPixel(mx + a, sy + th, C_BLACK);
    }
  }
}

// ── 7. HEART EYES — glossy heart-shaped pupils ──────────────
void drawHeartEyes() {
  tft.fillScreen(C_PINK);
  const int16_t lx = eyeLX(0), rx = eyeRX(0), ey = eyeY();

  // Eye whites
  tft.fillRoundRect(lx, ey, EYE_W, EYE_H, 6, C_WHITE);
  tft.fillRoundRect(rx, ey, EYE_W, EYE_H, 6, C_WHITE);

  // Draw glossy hearts in each eye
  for (uint8_t s = 0; s < 2; s++) {
    int16_t cx = (s == 0) ? lx + EYE_W/2 : rx + EYE_W/2;
    int16_t cy = eyeCY();

    // Larger, better proportioned heart
    uint16_t hc = C_RED;
    // Top two bumps (larger, closer)
    tft.fillCircle(cx - 5, cy - 5, 4, hc);
    tft.fillCircle(cx + 5, cy - 5, 4, hc);
    // Fill the gap between bumps
    tft.fillRect(cx - 2, cy - 6, 4, 4, hc);
    // Bottom triangle
    tft.fillTriangle(cx - 9, cy - 2, cx + 9, cy - 2, cx, cy + 8, hc);
    // Glossy highlight
    tft.fillCircle(cx - 3, cy - 6, 2, C_WHITE);
    tft.fillCircle(cx - 4, cy - 7, 1, C_WHITE);
  }

  // "love" label — white on pink, clear
  tft.setTextColor(C_WHITE); tft.setTextSize(2);
  tft.setCursor(DISP_W/2 - 28, eyeY() + EYE_H + 14);
  tft.print("love");

  // Small floating hearts in background
  for (uint8_t i = 0; i < 2; i++) {
    int16_t hx = 30 + i * 180;
    int16_t hy = 20 + i * 15;
    tft.fillCircle(hx - 2, hy - 2, 2, C_RED);
    tft.fillCircle(hx + 2, hy - 2, 2, C_RED);
    tft.fillTriangle(hx - 4, hy, hx + 4, hy, hx, hy + 4, C_RED);
  }
}

// ── 8. SURPRISED — big round eyes, raised brows ────────────
void drawSurprisedEyes() {
  tft.fillScreen(C_BLUE);
  const int16_t lcx = eyeLX(0) + EYE_W/2, rcx = eyeRX(0) + EYE_W/2;
  const int16_t cy  = eyeCY();
  const int16_t bigR = 17;

  // Big white eye circles
  tft.fillCircle(lcx, cy, bigR, C_WHITE);
  tft.fillCircle(rcx, cy, bigR, C_WHITE);
  // Eye outline for definition
  tft.drawCircle(lcx, cy, bigR, C_BLACK);
  tft.drawCircle(rcx, cy, bigR, C_BLACK);

  // Small black pupils (pinpoint = shocked)
  tft.fillCircle(lcx, cy, 4, C_BLACK);
  tft.fillCircle(rcx, cy, 4, C_BLACK);

  // Big glossy highlights
  tft.fillCircle(lcx - 4, cy - 6, 3, C_WHITE);
  tft.fillCircle(rcx - 4, cy - 6, 3, C_WHITE);

  // Raised eyebrows (thin arcs above eyes)
  for (uint8_t s = 0; s < 2; s++) {
    int16_t bx = (s == 0) ? lcx : rcx;
    for (int8_t a = -10; a <= 10; a += 3) {
      int16_t by = cy - bigR - 8 - abs(a) / 3;
      tft.drawPixel(bx + a,     by,     C_WHITE);
      tft.drawPixel(bx + a + 1, by,     C_WHITE);
      tft.drawPixel(bx + a,     by + 1, C_WHITE);
    }
  }

  // Open round mouth
  const int16_t mx = DISP_W/2, my = eyeY() + EYE_H + 24;
  tft.fillCircle(mx, my, 9, C_BLACK);
  tft.fillCircle(mx, my, 5, C_RED);
}

// ── 9. SLEEPY — heavy eyelids, floating Z's ────────────────
// Z positions (above eyes, diagonal layout)
#define SLEEPY_ZX  15    // left edge of Z zone
#define SLEEPY_ZY  4     // top of Z zone
#define SLEEPY_ZW  65    // width of Z zone
#define SLEEPY_ZH  46    // height of Z zone

void drawSleepyEyes() {
  tft.fillScreen(C_DARKBG);
  const int16_t lx = eyeLX(0), rx = eyeRX(0), ey = eyeY();

  // Eyes: mostly closed (only bottom 1/3 visible as dark slit)
  tft.fillRect(lx, ey + EYE_H*2/3, EYE_W, EYE_H/3, C_BLACK);
  tft.fillRect(rx, ey + EYE_H*2/3, EYE_W, EYE_H/3, C_BLACK);

  // Heavy eyelid (dark gray covering top, slightly droopy)
  uint16_t lidC = tft.color565(30, 32, 38);
  tft.fillRect(lx, ey, EYE_W, EYE_H*2/3, lidC);
  tft.fillRect(rx, ey, EYE_W, EYE_H*2/3, lidC);

  // Droopy eyelid line (slight downward angle at outer corners)
  for (int8_t t = 0; t < 2; t++) {
    tft.drawLine(lx - 2, ey + EYE_H*2/3 - 1 + t,
                 lx + EYE_W + 2, ey + EYE_H*2/3 + 3 + t, C_MUTED);
    tft.drawLine(rx - 2, ey + EYE_H*2/3 + 3 + t,
                 rx + EYE_W + 2, ey + EYE_H*2/3 - 1 + t, C_MUTED);
  }

  // Three Z's in a diagonal line (top-left area, above eyes)
  uint16_t zColor = tft.color565(180, 200, 220);
  tft.setTextColor(zColor);
  // Large Z (size 3, 18x24px) — top-left
  tft.setTextSize(3);
  tft.setCursor(SLEEPY_ZX, SLEEPY_ZY);
  tft.print("z");
  // Medium Z (size 2, 12x16px) — middle
  tft.setTextSize(2);
  tft.setCursor(SLEEPY_ZX + 23, SLEEPY_ZY + 20);
  tft.print("Z");
  // Small z (size 1, 6x8px) — bottom-right of group
  tft.setTextSize(1);
  tft.setCursor(SLEEPY_ZX + 40, SLEEPY_ZY + 30);
  tft.print("z");
}

// ── 10. LOADING — smooth spinning wheel ─────────────────────
void drawLoadingFrame(uint8_t dot) {
  tft.fillScreen(C_DARKBG);
  const int16_t cx = DISP_W/2, cy = DISP_H/2 - 20;

  // Draw 8 dots in a ring, with smooth brightness gradient
  for (uint8_t i = 0; i < 8; i++) {
    float angle = i * PI / 4 - PI/2;
    int16_t dx = cos(angle) * 32;
    int16_t dy = sin(angle) * 32;

    // Calculate brightness based on distance from active dot
    int8_t dist = abs((int8_t)i - (int8_t)dot);
    if (dist > 4) dist = 8 - dist;  // wrap around

    uint16_t color;
    int r;
    if (dist == 0)      { color = C_ORANGE; r = 6; }
    else if (dist == 1) { color = tft.color565(180, 60, 20); r = 5; }
    else if (dist == 2) { color = tft.color565(120, 50, 30); r = 4; }
    else                { color = C_MUTED; r = 3; }

    tft.fillCircle(cx + dx, cy + dy, r, color);
  }

  // Center: small Clawd icon (simplified — just a dot)
  tft.fillCircle(cx, cy, 4, C_ORANGE);
  tft.setTextColor(C_ORANGE); tft.setTextSize(2);
  tft.setCursor(cx - 26, cy + 52);
  tft.print("Clawd");
}

// ── 11. SAD — droopy eyes, tear, pronounced frown ───────────
void drawSadEyes() {
  tft.fillScreen(C_DARKBG);
  const int16_t lx = eyeLX(0), rx = eyeRX(0), ey = eyeY();
  const int16_t cy = eyeCY();

  // Eyes: normal black, slightly offset downward
  tft.fillRect(lx, ey + 6, EYE_W, EYE_H, C_BLACK);
  tft.fillRect(rx, ey + 6, EYE_W, EYE_H, C_BLACK);

  // Glossy highlights (moved to bottom-right to look teary)
  tft.fillCircle(lx + 22, cy + 10, 3, C_WHITE);
  tft.fillCircle(rx + 22, cy + 10, 3, C_WHITE);

  // Thick sad eyebrows (angle down toward center nose)
  for (int8_t t = 0; t < 4; t++) {
    // Left brow: outer high, inner low
    tft.drawLine(lx - 4, ey - 4 + t,
                 lx + EYE_W + 4, ey + 10 + t, C_BLUE);
    // Right brow: outer high, inner low (mirror)
    tft.drawLine(rx + EYE_W + 4, ey - 4 + t,
                 rx - 4, ey + 10 + t, C_BLUE);
  }

  // Tear drops (both sides, bigger)
  for (uint8_t s = 0; s < 2; s++) {
    int16_t tx = (s == 0) ? lx + EYE_W + 4 : rx - 4;
    tft.fillCircle(tx, cy + 12, 4, C_BLUE);
    // Teardrop point (small triangle downward)
    tft.fillTriangle(tx - 3, cy + 14, tx + 3, cy + 14,
                     tx, cy + 20, C_BLUE);
  }

  // Sad frown (downturned mouth)
  const int16_t mx = DISP_W/2, my = eyeY() + EYE_H + 28;
  for (int8_t a = -16; a <= 16; a += 2) {
    int16_t sy = my + (a*a) / 20;
    for (int8_t th = -1; th <= 1; th++) {
      tft.drawPixel(mx + a, sy + th, C_BLUE);
    }
  }
}

// ── 12. LOVE — blushing face, floating hearts ───────────────
void drawLoveFace() {
  tft.fillScreen(C_PINK);
  const int16_t lx = eyeLX(0), rx = eyeRX(0), ey = eyeY();
  const int16_t cy = eyeCY();

  // Happy squint eyes in red (cuter than black)
  uint16_t eyeC = tft.color565(200, 30, 40);
  drawChevron(lx + EYE_W/2, cy, EYE_H/2, EYE_W/2, 8, true,  eyeC);
  drawChevron(rx + EYE_W/2, cy, EYE_H/2, EYE_W/2, 8, false, eyeC);

  // Large soft blush (gradient-like using layered circles)
  uint16_t blush1 = tft.color565(255, 160, 160);
  uint16_t blush2 = tft.color565(255, 130, 130);
  for (uint8_t s = 0; s < 2; s++) {
    int16_t bx = (s == 0) ? lx - 6 : rx + EYE_W + 6;
    tft.fillCircle(bx, cy + 14, 9, blush1);
    tft.fillCircle(bx, cy + 14, 5, blush2);
  }

  // Small smile
  const int16_t mx = DISP_W/2, my = cy + EYE_H/2 + 10;
  for (int8_t a = -8; a <= 8; a += 2) {
    int16_t sy = my - (a*a) / 16;
    tft.drawPixel(mx + a, sy, eyeC);
    tft.drawPixel(mx + a, sy + 1, eyeC);
  }

  // Floating hearts — better placement
  for (uint8_t i = 0; i < 3; i++) {
    int16_t hx = 25 + i * 95;
    int16_t hy = 18 + (i % 2) * 24;
    uint16_t hc = (i == 1) ? C_RED : tft.color565(255, 80, 100);
    int s = (i == 1) ? 3 : 2;  // middle heart bigger
    tft.fillCircle(hx - s, hy - s, s, hc);
    tft.fillCircle(hx + s, hy - s, s, hc);
    tft.fillTriangle(hx - s*2, hy, hx + s*2, hy, hx, hy + s*3, hc);
  }
}

// ═════════════════════════════════════════════════════════════
//  TERMINAL (unchanged from original)
// ═════════════════════════════════════════════════════════════

void termClear() {
  for (uint8_t i = 0; i < TERM_ROWS; i++) termLines[i] = "";
  termRow = 0; termCol = 0;
}

void termDrawHeader() {
  tft.fillRect(0, 0, DISP_W, TERM_PAD_Y + 1, C_DARKBG);
  tft.setTextColor(C_ORANGE); tft.setTextSize(1);
  tft.setCursor(TERM_PAD_X, 4); tft.print("clawd@mochi terminal");
  tft.drawFastHLine(0, TERM_PAD_Y, DISP_W, C_ORANGE);
}

void termDrawPrefix(int16_t yy) {
  tft.setTextColor(C_GREEN); tft.setTextSize(1);
  tft.setCursor(TERM_PAD_X, yy + 6);
  tft.print("clawd:~$ ");
}

#define PREFIX_PX 54

void termDrawLine(uint8_t r) {
  const int16_t yy = TERM_PAD_Y + 4 + r * TERM_CHAR_H;
  tft.fillRect(0, yy, DISP_W, TERM_CHAR_H, C_DARKBG);
  if (r == termRow) termDrawPrefix(yy);
  tft.setTextColor(C_WHITE); tft.setTextSize(2);
  tft.setCursor(TERM_PAD_X + PREFIX_PX, yy + 1);
  tft.print(termLines[r]);
  if (r == termRow) {
    const int16_t cx = TERM_PAD_X + PREFIX_PX + termCol * TERM_CHAR_W;
    tft.fillRect(cx, yy + 1, TERM_CHAR_W - 2, TERM_CHAR_H - 2, C_GREEN);
  }
}

void termDrawLastChar() {
  if (termCol == 0) return;
  const int16_t yy    = TERM_PAD_Y + 4 + termRow * TERM_CHAR_H;
  const int16_t baseX = TERM_PAD_X + PREFIX_PX;
  const uint8_t prev  = termCol - 1;
  tft.fillRect(baseX + prev * TERM_CHAR_W, yy + 1, TERM_CHAR_W, TERM_CHAR_H - 1, C_DARKBG);
  tft.setTextColor(C_WHITE); tft.setTextSize(2);
  tft.setCursor(baseX + prev * TERM_CHAR_W, yy + 1);
  tft.print(termLines[termRow][prev]);
  tft.fillRect(baseX + termCol * TERM_CHAR_W, yy + 1, TERM_CHAR_W - 2, TERM_CHAR_H - 2, C_GREEN);
}

void termDrawBackspace() {
  const int16_t yy    = TERM_PAD_Y + 4 + termRow * TERM_CHAR_H;
  const int16_t baseX = TERM_PAD_X + PREFIX_PX;
  tft.fillRect(baseX + termCol * TERM_CHAR_W, yy + 1, TERM_CHAR_W * 2, TERM_CHAR_H - 1, C_DARKBG);
  tft.fillRect(baseX + termCol * TERM_CHAR_W, yy + 1, TERM_CHAR_W - 2, TERM_CHAR_H - 2, C_GREEN);
  if (termLines[termRow].length() == 0) {
    tft.fillRect(0, yy, TERM_PAD_X + PREFIX_PX, TERM_CHAR_H, C_DARKBG);
  }
}

void termFullRedraw() {
  tft.fillScreen(C_DARKBG);
  termDrawHeader();
  for (uint8_t r = 0; r < TERM_ROWS; r++) termDrawLine(r);
}

void termScroll() {
  for (uint8_t i = 0; i < TERM_ROWS - 1; i++) termLines[i] = termLines[i + 1];
  termLines[TERM_ROWS - 1] = "";
  termRow = TERM_ROWS - 1;
  termFullRedraw();
}

void termAddChar(char c) {
  if (c == '\n' || c == '\r') {
    const int16_t yy = TERM_PAD_Y + 4 + termRow * TERM_CHAR_H;
    tft.fillRect(TERM_PAD_X + PREFIX_PX + termCol * TERM_CHAR_W,
                 yy + 1, TERM_CHAR_W, TERM_CHAR_H - 1, C_DARKBG);
    termRow++; termCol = 0;
    if (termRow >= TERM_ROWS) { termScroll(); return; }
    termDrawLine(termRow);
  } else if (c == '\b' || c == 127) {
    if (termCol > 0) {
      termCol--;
      termLines[termRow].remove(termLines[termRow].length() - 1);
      termDrawBackspace();
    }
  } else if (c >= 32 && c < 127) {
    if (termCol >= TERM_COLS) {
      termRow++; termCol = 0;
      if (termRow >= TERM_ROWS) { termScroll(); return; }
    }
    if (termCol == 0) termDrawPrefix(TERM_PAD_Y + 4 + termRow * TERM_CHAR_H);
    termLines[termRow] += c;
    termCol++;
    termDrawLastChar();
  }
}

// ═════════════════════════════════════════════════════════════
//  ANIMATIONS
// ═════════════════════════════════════════════════════════════

void animNormalEyes() {
  busy = true;
  const int16_t offs[] = {-16, 16, -16, 16, 0};
  for (uint8_t i = 0; i < 5; i++) { drawNormalEyes(offs[i]); delay(speedMs(80)); }
  drawNormalEyes(0, true);  delay(speedMs(100));
  drawNormalEyes(0, false); delay(speedMs(70));
  drawNormalEyes(0, true);  delay(speedMs(70));
  drawNormalEyes(0, false);
  busy = false;
}

void animSquishEyes() {
  busy = true;
  for (uint8_t i = 0; i < 3; i++) {
    drawSquishEyes(false); delay(speedMs(160));
    drawSquishEyes(true);  delay(speedMs(100));
  }
  drawSquishEyes(false);
  busy = false;
}

void animLogoReveal() {
  busy = true;
  tft.fillScreen(animBgColor);
  for (uint16_t i = 0; i < LOGO_SEG_COUNT; i++) {
    int16_t x1 = pgm_read_word(&LOGO_SEGS[i][0]);
    int16_t y1 = pgm_read_word(&LOGO_SEGS[i][1]);
    int16_t x2 = pgm_read_word(&LOGO_SEGS[i][2]);
    int16_t y2 = pgm_read_word(&LOGO_SEGS[i][3]);
    tft.drawLine(x1, y1, x2, y2, C_WHITE);
    tft.drawLine(x1 + 1, y1, x2 + 1, y2, C_WHITE);
    if (i % 4 == 0) { server.handleClient(); delay(speedMs(8)); }
  }
  drawLogoFilled(animBgColor, C_WHITE);
  delay(1500);
  busy = false;
}

void animHappyEyes() {
  busy = true;
  uint16_t savedBg = animBgColor;
  for (uint8_t f = 0; f < 5; f++) {
    // Alternate between orange and yellow background for sparkle effect
    animBgColor = (f == 1 || f == 3) ? C_YELLOW : savedBg;
    drawHappyEyes();
    delay(speedMs(180));
  }
  animBgColor = savedBg;
  drawHappyEyes();
  busy = false;
}

// ── Loading spin state ──────────────────────────────────────
unsigned long lastLoadMs = 0;

// Loading animation now loops via loadingLoop() in main loop()
void animLoading() {
  busy = true;
  idleMode = false;
  loadingDot = 0;
  lastLoadMs = millis();
  drawLoadingFrame(0);
  busy = false;  // non-blocking: loadingLoop() handles animation
}

void loadingLoop() {
  if (currentView != VIEW_LOADING || busy || termMode) return;
  unsigned long now = millis();
  if (now - lastLoadMs > 120) {  // smooth spin
    loadingDot = (loadingDot + 1) % 8;
    drawLoadingFrame(loadingDot);
    lastLoadMs = now;
  }
}

// ── Happy twinkle animation (sparkle dots pulse) ──────────────
void happyLoop() {
  if (currentView != VIEW_HAPPY || busy || termMode) return;
  unsigned long now = millis();
  if (now - moodAnimMs > 650) {
    moodStep = (moodStep + 1) % 2;
    const int16_t lcx = eyeLX(0) + EYE_W/2, rcx = eyeRX(0) + EYE_W/2;
    const int16_t cy  = eyeCY();
    uint16_t sparkC = tft.color565(255, 200, 50);
    // Toggle sparkle dots at star tips
    for (uint8_t s = 0; s < 2; s++) {
      int16_t cx = (s == 0) ? lcx : rcx;
      if (moodStep == 1) {
        // Flash: bright sparkle burst
        tft.fillCircle(cx - 14, cy,      3, sparkC);
        tft.fillCircle(cx + 14, cy,      3, sparkC);
        tft.fillCircle(cx,      cy - 14, 3, sparkC);
        tft.fillCircle(cx,      cy + 14, 3, sparkC);
        // Extra tiny sparkles
        tft.fillCircle(cx - 10, cy - 10, 2, C_WHITE);
        tft.fillCircle(cx + 10, cy - 10, 2, C_WHITE);
      } else {
        // Normal: restore small dots
        tft.fillCircle(cx - 14, cy,      2, sparkC);
        tft.fillCircle(cx + 14, cy,      2, sparkC);
        tft.fillCircle(cx,      cy - 14, 2, sparkC);
        tft.fillCircle(cx,      cy + 14, 2, sparkC);
        tft.fillCircle(cx - 10, cy - 10, 2, animBgColor);
        tft.fillCircle(cx + 10, cy - 10, 2, animBgColor);
      }
    }
    moodAnimMs = now;
  }
}

// ── Heart pulse animation (hearts grow/shrink) ────────────────
void heartLoop() {
  if (currentView != VIEW_HEART || busy || termMode) return;
  unsigned long now = millis();
  if (now - moodAnimMs > 500) {
    moodStep = (moodStep + 1) % 3;  // 0=normal, 1=big, 2=normal
    const int16_t lcx = eyeLX(0) + EYE_W/2, rcx = eyeRX(0) + EYE_W/2;
    const int16_t cy  = eyeCY();
    int8_t delta = (moodStep == 1) ? 1 : 0;  // grow by 1px on pulse

    for (uint8_t s = 0; s < 2; s++) {
      int16_t cx = (s == 0) ? lcx : rcx;
      // Erase old heart (fill white bg over heart area)
      tft.fillRect(cx - 10, cy - 8, 20, 18, C_WHITE);
      // Redraw heart with pulse size
      int r = 4 + delta;
      tft.fillCircle(cx - 5, cy - 5, r, C_RED);
      tft.fillCircle(cx + 5, cy - 5, r, C_RED);
      tft.fillRect(cx - 2, cy - 6, 4, 4, C_RED);
      int t = 8 + delta;
      tft.fillTriangle(cx - 9, cy - 2, cx + 9, cy - 2, cx, cy + t, C_RED);
      // Glossy highlight
      tft.fillCircle(cx - 3, cy - 6, 2, C_WHITE);
    }
    moodAnimMs = now;
  }
}

// ── Sleepy Z float animation ─────────────────────────────────
void sleepyLoop() {
  if (currentView != VIEW_SLEEPY || busy || termMode) return;
  unsigned long now = millis();
  if (now - moodAnimMs > 800) {
    moodStep = (moodStep + 1) % 4;
    // Subtle float: small Y offsets, smooth loop
    int16_t offsets[4] = {0, -2, -4, -2};
    int16_t dy = offsets[moodStep];

    // Erase only the Z zone (above eyes, won't touch eyes)
    tft.fillRect(SLEEPY_ZX, SLEEPY_ZY, SLEEPY_ZW, SLEEPY_ZH, C_DARKBG);

    // Redraw Z's at offset position
    uint16_t zColor = tft.color565(180, 200, 220);
    tft.setTextColor(zColor);
    tft.setTextSize(3);
    tft.setCursor(SLEEPY_ZX, SLEEPY_ZY + dy);
    tft.print("z");
    tft.setTextSize(2);
    tft.setCursor(SLEEPY_ZX + 23, SLEEPY_ZY + 20 + dy);
    tft.print("Z");
    tft.setTextSize(1);
    tft.setCursor(SLEEPY_ZX + 40, SLEEPY_ZY + 30 + dy);
    tft.print("z");

    moodAnimMs = now;
  }
}

// ── Love hearts drift animation ──────────────────────────────
void loveLoop() {
  if (currentView != VIEW_LOVE || busy || termMode) return;
  unsigned long now = millis();
  if (now - moodAnimMs > 550) {
    moodStep = (moodStep + 1) % 6;
    int16_t dyOffsets[6] = {0, -4, -8, -12, -8, -4};

    // Erase old floating hearts
    for (uint8_t i = 0; i < 3; i++) {
      int16_t hx = 25 + i * 95;
      int16_t oldY = loveHeartY[i];
      tft.fillRect(hx - 8, oldY - 7, 16, 16, C_PINK);
    }

    // Redraw at new Y positions
    for (uint8_t i = 0; i < 3; i++) {
      int16_t hx = 25 + i * 95;
      loveHeartY[i] = loveHeartBaseY[i] + dyOffsets[(moodStep + i) % 6];
      int16_t hy = loveHeartY[i];
      uint16_t hc = (i == 1) ? C_RED : tft.color565(255, 80, 100);
      int s = (i == 1) ? 3 : 2;
      tft.fillCircle(hx - s, hy - s, s, hc);
      tft.fillCircle(hx + s, hy - s, s, hc);
      tft.fillTriangle(hx - s*2, hy, hx + s*2, hy, hx, hy + s*3, hc);
    }
    moodAnimMs = now;
  }
}

// ── Surprised eye twitch animation ────────────────────────────
void surprisedLoop() {
  if (currentView != VIEW_SURPRISED || busy || termMode) return;
  unsigned long now = millis();
  if (now - moodAnimMs > 2500) {  // Every 2.5 seconds
    moodStep = (moodStep + 1) % 2;
    const int16_t lcx = eyeLX(0) + EYE_W/2, rcx = eyeRX(0) + EYE_W/2;
    const int16_t cy  = eyeCY();
    // Twitch: pupils briefly shrink
    for (uint8_t s = 0; s < 2; s++) {
      int16_t cx = (s == 0) ? lcx : rcx;
      if (moodStep == 1) {
        tft.fillCircle(cx, cy, 4, C_BLACK);  // shrink pupil
      } else {
        tft.fillCircle(cx, cy, 5, C_BLACK);  // restore
      }
    }
    moodAnimMs = now;
  }
}

// ── Sad tear grow/shrink animation ───────────────────────────
void sadLoop() {
  if (currentView != VIEW_SAD || busy || termMode) return;
  unsigned long now = millis();
  if (now - moodAnimMs > 650) {
    moodStep = (moodStep + 1) % 3;  // 0=normal, 1=big, 2=normal
    const int16_t lx = eyeLX(0), rx = eyeRX(0), cy = eyeCY();
    // Tear grow/shrink on both sides
    int r_small = 3, r_big = 5;  // tear radius oscillates
    for (uint8_t s = 0; s < 2; s++) {
      int16_t tx = (s == 0) ? lx + EYE_W + 4 : rx - 4;
      // Erase old tear (circle + triangle tail)
      tft.fillCircle(tx, cy + 12, r_big + 1, C_DARKBG);
      tft.fillTriangle(tx - 4, cy + 13, tx + 4, cy + 13, tx, cy + 22, C_DARKBG);
      // Redraw with current size
      int r = (moodStep == 1) ? r_big : r_small;
      int tail = (moodStep == 1) ? 8 : 5;
      tft.fillCircle(tx, cy + 12, r, C_BLUE);
      tft.fillTriangle(tx - 3, cy + 14, tx + 3, cy + 14, tx, cy + 12 + tail, C_BLUE);
      // Tear highlight
      if (moodStep == 1) tft.fillCircle(tx - 1, cy + 10, 1, C_WHITE);
    }
    moodAnimMs = now;
  }
}

// ═════════════════════════════════════════════════════════════
//  IDLE LOOP — non-blocking gentle animations
// ═════════════════════════════════════════════════════════════

void idleLoop() {
  if (!idleMode || busy || termMode) return;
  if (currentView != VIEW_IDLE && currentView != VIEW_EYES_NORMAL) return;

  unsigned long now = millis();

  switch (idlePhase) {
    case 0: // Rest phase — wait for next blink
      if (now - lastIdleMs > IDLE_BLINK_MS) {
        drawNormalEyes(idleGazeX, true);   // blink
        lastIdleMs = now;
        idlePhase = 1;
      }
      break;

    case 1: // Blink frame → open eyes
      if (now - lastIdleMs > 80) {
        drawNormalEyes(idleGazeX, false);
        lastIdleMs = now;
        idlePhase = 2;
      }
      break;

    case 2: // Rest — wait before gaze shift
      if (now - lastIdleMs > IDLE_GAZE_MS) {
        lastIdleMs = now;
        idlePhase = 3;
      }
      break;

    case 3: { // Shift gaze
      // Cycle: center → left → center → right → center
      static int16_t gazeSeq[] = {0, -10, 0, 10};
      static uint8_t gazeIdx = 0;
      idleGazeX = gazeSeq[gazeIdx];
      gazeIdx = (gazeIdx + 1) % 4;
      drawNormalEyes(idleGazeX, false);
      lastIdleMs = now;
      idlePhase = 0;
      break;
    }
  }
}

// ═════════════════════════════════════════════════════════════
//  WEB PAGE (updated with mood buttons)
// ═════════════════════════════════════════════════════════════
const char INDEX_HTML[] PROGMEM = R"rawhtml(
<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width,initial-scale=1,user-scalable=no">
<title>Clawd Mochi v2</title>
<style>
*{box-sizing:border-box;margin:0;padding:0;-webkit-tap-highlight-color:transparent}
body{background:#1c1c20;font-family:'Courier New',monospace;color:#e8e4dc;
  display:flex;flex-direction:column;align-items:center;
  padding:20px 14px 60px;gap:12px;min-height:100vh}

.hdr{text-align:center;padding:2px 0 4px}
.mascot{font-size:14px;color:#c96a3e;line-height:1.3;font-weight:bold;
  font-family:'Courier New',monospace;display:block;letter-spacing:1px}
.sitename{font-size:9px;color:#5a5048;margin-top:6px;letter-spacing:3px}

.sec{width:100%;max-width:390px;font-size:10px;color:#8a8278;
  letter-spacing:2px;font-weight:bold;padding:0 2px}

/* Busy bar */
.busy{width:100%;max-width:390px;height:2px;background:#2e2a28;
  border-radius:1px;overflow:hidden;opacity:0;transition:opacity .2s}
.busy.show{opacity:1}
.busy-i{height:100%;width:30%;background:#c96a3e;border-radius:1px;
  animation:sl 1s linear infinite}
@keyframes sl{0%{margin-left:-30%}100%{margin-left:100%}}

/* Controls */
.ctrl{display:flex;gap:8px;width:100%;max-width:390px}
.cbtn{flex:1;background:#252428;border:1.5px solid #38343a;border-radius:10px;
  color:#b8b4ac;font-family:'Courier New',monospace;font-size:11px;font-weight:bold;
  padding:12px 4px;cursor:pointer;text-align:center;transition:all .12s}
.cbtn:active:not(:disabled){transform:scale(.94)}
.cbtn:disabled{opacity:.3;cursor:default}
.cbtn.on{border-color:#c96a3e;color:#c96a3e;background:#201408}
.cbtn.dim{border-color:#2e2a28;color:#4a4540}

/* View grid */
.vgrid{display:grid;grid-template-columns:1fr 1fr 1fr;gap:6px;width:100%;max-width:390px}
.vbtn{background:#252428;border:1.5px solid #38343a;border-radius:10px;
  color:#d8d4cc;font-family:'Courier New',monospace;
  padding:10px 4px 8px;cursor:pointer;text-align:center;
  transition:all .12s;user-select:none}
.vbtn:active:not(:disabled){transform:scale(.94)}
.vbtn:disabled{opacity:.3;cursor:default}
.vbtn .ic{font-size:18px;display:block;margin-bottom:2px;line-height:1;color:#c96a3e}
.vbtn .nm{font-size:10px;font-weight:bold;color:#e8e4dc}
.vbtn.active{border-color:#c96a3e;background:#201408}

/* Mood row */
.mrow{display:flex;gap:5px;width:100%;max-width:390px;flex-wrap:wrap}
.mbtn{flex:1;min-width:64px;background:#252428;border:1.5px solid #38343a;
  border-radius:8px;color:#c0bab8;font-family:'Courier New',monospace;
  font-size:9px;font-weight:bold;padding:8px 3px;cursor:pointer;
  transition:all .12s;text-align:center;white-space:nowrap}
.mbtn:active:not(:disabled){transform:scale(.92)}
.mbtn:disabled{opacity:.3;cursor:default}
.mbtn.hi{border-color:#c96a3e;color:#c96a3e}

/* Speed + Colors */
.speed-row{width:100%;max-width:390px;display:flex;align-items:center;gap:10px}
.sl{font-size:10px;color:#6a6058;white-space:nowrap;min-width:36px}
input[type=range]{flex:1;accent-color:#c96a3e;cursor:pointer;height:20px}
.sv{font-size:11px;color:#c96a3e;min-width:44px;text-align:right;font-weight:bold}

/* Terminal */
.twrap{width:100%;max-width:390px;display:none;flex-direction:column;gap:8px}
.twrap.open{display:flex}
.thdr{display:flex;justify-content:space-between;align-items:center}
.tttl{font-size:11px;color:#28b878;letter-spacing:1px;font-weight:bold}
.tx{background:#0c1e12;border:2px solid #1a4828;border-radius:9px;
  color:#28b878;font-family:'Courier New',monospace;font-size:13px;
  font-weight:bold;padding:10px 18px;cursor:pointer}
.tx:active{background:#081410}
.trow{display:flex;gap:6px}
.tin{flex:1;background:#0c1018;border:1.5px solid #1a2820;border-radius:9px;
  color:#40d880;font-family:'Courier New',monospace;font-size:15px;
  padding:11px;outline:none}
.tin::placeholder{color:#2a3828}
.tgo{background:#1a9060;border:none;border-radius:9px;color:#fff;
  font-family:'Courier New',monospace;font-size:22px;font-weight:bold;
  padding:11px 16px;cursor:pointer;min-width:52px}
.tgo:active{background:#0f6040}

/* Canvas */
.cwrap{width:100%;max-width:390px;background:#222028;border:1.5px solid #38343a;
  border-radius:12px;padding:12px;flex-direction:column;gap:10px;display:none}
.cwrap.open{display:flex}
.dacts{display:flex;gap:7px}
.db{flex:1;background:#1c1820;border:1.5px solid #38343a;border-radius:9px;
  color:#c0bab8;font-family:'Courier New',monospace;font-size:11px;
  font-weight:bold;padding:11px 4px;cursor:pointer;transition:all .12s}
.db:active{transform:scale(.95);background:#281838}
.db.hi{border-color:#c96a3e;color:#c96a3e}
canvas{width:100%;border-radius:8px;border:1.5px solid #38343a;
  touch-action:none;cursor:crosshair;display:block}

/* Toast */
.toast{position:fixed;bottom:18px;left:50%;transform:translateX(-50%);
  background:#252428;border:1.5px solid #38343a;border-radius:9px;
  font-size:12px;color:#d8d4cc;padding:7px 16px;opacity:0;
  transition:opacity .18s;pointer-events:none;white-space:nowrap;z-index:99}
.toast.show{opacity:1}
</style>
</head>
<body>

<div class="hdr">
  <span class="mascot">&#x2590;&#x259B;&#x2588;&#x2588;&#x2588;&#x259C;&#x258C;<br>&#x259C;&#x2588;&#x2588;&#x2588;&#x2588;&#x2588;&#x259B;<br>&#x2598;&#x2598;&nbsp;&#x259D;&#x259D;</span>
  <div class="sitename">CLAWD &middot; MOCHI v2 &middot; CONTROLLER</div>
</div>

<div class="busy" id="busy"><div class="busy-i"></div></div>

<div class="sec">// mood — quick expression triggers</div>
<div class="mrow">
  <button class="mbtn hi" onclick="setMood('idle')">&#x263C; idle</button>
  <button class="mbtn" onclick="setMood('thinking')">&#x231B; think</button>
  <button class="mbtn" onclick="setMood('happy')">&#x2B50; happy</button>
  <button class="mbtn" onclick="setMood('heart')">&#x2764; heart</button>
  <button class="mbtn" onclick="setMood('surprised')">&#x25CB; wow</button>
  <button class="mbtn" onclick="setMood('sleepy')">&#x1F4A4; sleepy</button>
  <button class="mbtn" onclick="setMood('loading')">&#x21BB; loading</button>
  <button class="mbtn" onclick="setMood('sad')">&#x1F622; sad</button>
  <button class="mbtn" onclick="setMood('love')">&#x1F497; blush</button>
  <button class="mbtn" onclick="startDemo()">&#9654; demo</button>
</div>

<div class="sec">// controls</div>
<div class="ctrl">
  <button class="cbtn on" id="blBtn" onclick="toggleBL()">&#9728; display on</button>
</div>

<div class="sec">// classic views</div>
<div class="vgrid">
  <button class="vbtn active" data-v="1" onclick="setView(1)">
    <span class="ic">&#9632; &#9632;</span>
    <span class="nm">Normal</span>
  </button>
  <button class="vbtn" data-v="2" onclick="setView(2)">
    <span class="ic">&gt; &lt;</span>
    <span class="nm">Squish</span>
  </button>
  <button class="vbtn" data-v="3" onclick="setView(3)">
    <span class="ic">{ }</span>
    <span class="nm">Code</span>
  </button>
  <button class="vbtn" data-v="4" onclick="toggleCanvas()">
    <span class="ic">&#11035;</span>
    <span class="nm">Canvas</span>
  </button>
</div>

<div class="sec">// speed</div>
<div class="speed-row">
  <span class="sl">slow</span>
  <input type="range" id="spd" min="1" max="3" value="1" step="1" oninput="setSpeed(this.value)">
  <span class="sv" id="spdV">slow</span>
</div>

<div class="ctrl">
  <div class="ci" style="flex:1;display:flex;flex-direction:column;gap:4px;align-items:stretch">
    <span class="cl" style="font-size:10px;color:#8a8278;letter-spacing:1px;font-weight:bold;text-align:center">BACKGROUND</span>
    <input type="color" class="cs" id="bgCol" value="#aa4818" oninput="onBgChange(this.value)" style="width:100%;height:38px;border-radius:7px;border:1.5px solid #38343a;cursor:pointer;padding:0">
  </div>
  <div class="ci" style="flex:1;display:flex;flex-direction:column;gap:4px;align-items:stretch">
    <span class="cl" style="font-size:10px;color:#8a8278;letter-spacing:1px;font-weight:bold;text-align:center">PEN COLOR</span>
    <input type="color" class="cs" id="penCol" value="#000000" style="width:100%;height:38px;border-radius:7px;border:1.5px solid #38343a;cursor:pointer;padding:0">
  </div>
</div>

<div class="sec">// terminal</div>
<div class="twrap" id="twrap">
  <div class="thdr">
    <span class="tttl">&#9658; clawd:~$</span>
    <button class="tx" onclick="closeTerm()">&#x2715; exit terminal</button>
  </div>
  <div class="trow">
    <input class="tin" id="tin" type="text" placeholder="type here..."
           autocomplete="off" autocorrect="off" autocapitalize="off" spellcheck="false">
    <button class="tgo" onclick="termEnter()">&#8629;</button>
  </div>
</div>

<div class="cwrap" id="cwrap">
  <div class="dacts">
    <button class="db hi" onclick="clearAll()">&#11035; clear</button>
    <button class="db" style="border-color:#28b878;color:#28b878" onclick="toggleCanvas()">&#10003; done</button>
  </div>
  <canvas id="cvs" width="240" height="240"></canvas>
</div>

<div class="toast" id="toast"></div>

<script>
let activeView  = 1;
let termOpen    = false;
let canvasOpen  = false;
let blOn        = true;
let isBusy      = false;
let drawing     = false;
let lastX = 0, lastY = 0;
let tt;

const spdLabels = ['','slow','normal','fast'];

function toast(msg, ok=true) {
  const el = document.getElementById('toast');
  el.textContent = msg;
  el.style.borderColor = ok ? '#28b878' : '#c96a3e';
  el.classList.add('show');
  clearTimeout(tt);
  tt = setTimeout(() => el.classList.remove('show'), 1300);
}

function setBusy(b) {
  isBusy = b;
  document.getElementById('busy').classList.toggle('show', b);
}

// ── HTTP ────────────────────────────────────────────────────────
async function req(path) {
  try { const r = await fetch(path); return r.ok; }
  catch(e) { toast('no connection', false); return false; }
}

async function waitNotBusy() {
  for (let i = 0; i < 100; i++) {
    try {
      const r = await fetch('/state');
      const j = await r.json();
      if (!j.busy) return;
    } catch(e) {}
    await new Promise(r => setTimeout(r, 150));
  }
}

// ── Mood ─────────────────────────────────────────────────────────
async function setMood(m) {
  await req('/mood?m=' + m);
  document.querySelectorAll('.mbtn').forEach(b => b.classList.remove('hi'));
  event.target.classList.add('hi');
  if (m === 'idle') { activeView = 0; }
  toast(m);
}

async function startDemo() {
  if (!await req('/demo')) return;
  document.querySelectorAll('.mbtn').forEach(b => b.classList.remove('hi'));
  event.target.classList.add('hi');
  toast('demo: all expressions');
}

// ── Background colour ───────────────────────────────────────────
async function onBgChange(hex) {
  if (canvasOpen) {
    await req('/draw/clear?bg=' + encodeURIComponent(hex));
  } else {
    await req('/redraw?bg=' + encodeURIComponent(hex));
  }
  redrawCanvas(hex);
}

// ── Speed ───────────────────────────────────────────────────────
async function setSpeed(v) {
  document.getElementById('spdV').textContent = spdLabels[v];
  await req('/speed?v=' + v);
}

// ── Views ───────────────────────────────────────────────────────
async function setView(v) {
  if (isBusy || termOpen || canvasOpen) return;
  if (v === 4) { toggleCanvas(); return; }
  const keys = ['','w','s','d'];
  if (!await req('/cmd?k=' + keys[v])) return;
  activeView = v;
  document.querySelectorAll('.vbtn').forEach(b =>
    b.classList.toggle('active', parseInt(b.dataset.v) === v));
  if (v === 3) {
    termOpen = true;
    document.getElementById('twrap').classList.add('open');
    document.querySelectorAll('.vbtn,.mbtn').forEach(b => b.disabled = true);
    document.getElementById('tin').focus();
    toast('terminal open');
    return;
  }
  setBusy(true);
  await waitNotBusy();
  setBusy(false);
}

// ── Backlight ───────────────────────────────────────────────────
async function toggleBL() {
  blOn = !blOn;
  await req('/backlight?on=' + (blOn ? 1 : 0));
  const b = document.getElementById('blBtn');
  b.textContent = blOn ? '☀ display on' : '○ display off';
  b.classList.toggle('on', blOn);
  b.classList.toggle('dim', !blOn);
}

// ── Canvas toggle ──────────────────────────────────────────────
async function toggleCanvas() {
  canvasOpen = !canvasOpen;
  document.getElementById('cwrap').classList.toggle('open', canvasOpen);
  document.querySelectorAll('.vbtn').forEach(btn =>
    btn.classList.toggle('active', canvasOpen && parseInt(btn.dataset.v) === 4));
  await req('/canvas?on=' + (canvasOpen ? 1 : 0));
  if (canvasOpen) {
    const bg = document.getElementById('bgCol').value;
    redrawCanvas(bg);
    await req('/draw/clear?bg=' + encodeURIComponent(bg));
    document.querySelectorAll('.vbtn,.mbtn').forEach(b => b.disabled = true);
    toast('canvas active');
  } else {
    setBusy(false);
    toast('canvas off');
  }
}

// ── Terminal ────────────────────────────────────────────────────
const tin = document.getElementById('tin');
let lastVal = '';
tin.addEventListener('input', async () => {
  const cur = tin.value, prev = lastVal;
  if (cur.length > prev.length) {
    await req('/char?c=' + encodeURIComponent(cur[cur.length - 1]));
  } else if (cur.length < prev.length) {
    await req('/char?c=%08');
  }
  lastVal = cur;
});
async function termEnter() {
  await req('/char?c=%0A');
  tin.value = ''; lastVal = ''; tin.focus();
}
tin.addEventListener('keydown', e => {
  if (e.key === 'Enter') { e.preventDefault(); termEnter(); }
});
async function closeTerm() {
  await req('/cmd?k=q');
  termOpen = false;
  document.getElementById('twrap').classList.remove('open');
  document.querySelectorAll('.vbtn,.mbtn').forEach(b => b.disabled = false);
  setBusy(false);
  toast('terminal closed');
}

// ── Canvas drawing ──────────────────────────────────────────────
const cvs = document.getElementById('cvs');
const ctx = cvs.getContext('2d');
let strokePts = [];

function getPos(e) {
  const r = cvs.getBoundingClientRect();
  const sx = cvs.width / r.width, sy = cvs.height / r.height;
  const s = e.touches ? e.touches[0] : e;
  return { x: (s.clientX - r.left) * sx, y: (s.clientY - r.top) * sy };
}

function redrawCanvas(hex) {
  ctx.fillStyle = hex;
  ctx.fillRect(0, 0, cvs.width, cvs.height);
}

function startDraw(e) {
  e.preventDefault();
  drawing = true;
  strokePts = [];
  const p = getPos(e); lastX = p.x; lastY = p.y;
  strokePts.push({ x: Math.round(p.x), y: Math.round(p.y) });
  ctx.beginPath(); ctx.arc(p.x, p.y, 2, 0, Math.PI * 2);
  ctx.fillStyle = document.getElementById('penCol').value; ctx.fill();
}
function moveDraw(e) {
  if (!drawing) return; e.preventDefault();
  const p = getPos(e);
  ctx.beginPath(); ctx.moveTo(lastX, lastY); ctx.lineTo(p.x, p.y);
  ctx.strokeStyle = document.getElementById('penCol').value;
  ctx.lineWidth = 4; ctx.lineCap = 'round'; ctx.stroke();
  strokePts.push({ x: Math.round(p.x), y: Math.round(p.y) });
  lastX = p.x; lastY = p.y;
}
async function endDraw(e) {
  if (!drawing) return; drawing = false;
  if (!canvasOpen || strokePts.length < 1) return;
  const pen = document.getElementById('penCol').value.replace('#', '');
  const pts = strokePts.map(p => p.x + ',' + p.y).join(';');
  await req('/draw/stroke?pen=' + pen + '&pts=' + encodeURIComponent(pts));
  strokePts = [];
}

cvs.addEventListener('mousedown',  startDraw);
cvs.addEventListener('mousemove',  moveDraw);
cvs.addEventListener('mouseup',    endDraw);
cvs.addEventListener('mouseleave', endDraw);
cvs.addEventListener('touchstart', startDraw, {passive:false});
cvs.addEventListener('touchmove',  moveDraw,  {passive:false});
cvs.addEventListener('touchend',   endDraw);

async function clearAll() {
  const bg = document.getElementById('bgCol').value;
  redrawCanvas(bg);
  await req('/draw/clear?bg=' + encodeURIComponent(bg));
  toast('cleared');
}

// Init
(async () => {
  try {
    const r = await fetch('/state');
    const j = await r.json();
    const spd = j.speed || 1;
    document.getElementById('spd').value = spd;
    document.getElementById('spdV').textContent = spdLabels[spd];
    if (j.bl === false) {
      blOn = false;
      const b = document.getElementById('blBtn');
      b.textContent = '○ display off';
      b.classList.remove('on'); b.classList.add('dim');
    }
  } catch(e) {}
  document.getElementById('bgCol').value = '#aa4818';
  redrawCanvas('#aa4818');
})();
</script>
</body>
</html>
)rawhtml";

// ═════════════════════════════════════════════════════════════
//  WEB ROUTES
// ═════════════════════════════════════════════════════════════

void routeRoot() {
  server.sendHeader("Cache-Control", "no-store, no-cache, must-revalidate");
  server.sendHeader("Pragma", "no-cache");
  server.send_P(200, "text/html", INDEX_HTML);
}

void routeCmd() {
  if (!server.hasArg("k") || server.arg("k").isEmpty()) {
    server.send(400, "application/json", "{\"e\":1}"); return;
  }
  const char c = server.arg("k")[0];

  if (termMode) {
    if (c == 'q') { termMode = false; drawCodeView(); }
    server.send(200, "application/json", "{\"ok\":1}"); return;
  }

  server.send(200, "application/json", "{\"ok\":1}");
  demoMode = false;  // 手动操作 → 打断轮播
  idleMode = false;  // Explicit view selected, disable idle
  switch (c) {
    case 'w': currentView = VIEW_EYES_NORMAL; animNormalEyes(); break;
    case 's': currentView = VIEW_EYES_SQUISH; animSquishEyes(); break;
    case 'd':
      currentView = VIEW_CODE; drawCodeView();
      termMode = true; termClear(); termFullRedraw(); break;
    case 'a':
      currentView = VIEW_EYES_NORMAL;
      animLogoReveal();
      break;
  }
}

// ── applyMood — shared by /mood and the demo sequence ───────
void applyMood(const String& mood) {
  // Reset state for new mood
  busy = false;
  termMode = false;

  if (mood == "idle") {
    currentView = VIEW_IDLE;
    idleMode = true;
    idlePhase = 0;
    idleGazeX = 0;
    drawNormalEyes(0, false);

  } else if (mood == "thinking") {
    currentView = VIEW_THINKING;
    idleMode = false;
    busy = false;
    thinkActiveDot = 0;
    lastThinkMs = millis();
    drawThinkingEyes();
    drawThinkingDots(0);

  } else if (mood == "happy") {
    currentView = VIEW_HAPPY;
    idleMode = false;
    moodAnimMs = millis(); moodStep = 0;
    animHappyEyes();

  } else if (mood == "heart") {
    currentView = VIEW_HEART;
    idleMode = false;
    moodAnimMs = millis(); moodStep = 0;
    drawHeartEyes();

  } else if (mood == "surprised") {
    currentView = VIEW_SURPRISED;
    idleMode = false;
    moodAnimMs = millis(); moodStep = 0;
    drawSurprisedEyes();

  } else if (mood == "sleepy") {
    currentView = VIEW_SLEEPY;
    idleMode = false;
    moodAnimMs = millis(); moodStep = 0;
    drawSleepyEyes();

  } else if (mood == "loading") {
    currentView = VIEW_LOADING;
    idleMode = false;
    animLoading();

  } else if (mood == "sad") {
    currentView = VIEW_SAD;
    idleMode = false;
    moodAnimMs = millis(); moodStep = 0;
    drawSadEyes();

  } else if (mood == "love") {
    currentView = VIEW_LOVE;
    idleMode = false;
    moodAnimMs = millis(); moodStep = 0;
    // Reset floating heart positions
    for (uint8_t i = 0; i < 3; i++) loveHeartY[i] = loveHeartBaseY[i];
    drawLoveFace();

  } else if (mood == "normal") {
    currentView = VIEW_EYES_NORMAL;
    idleMode = false;
    animNormalEyes();

  } else if (mood == "squish") {
    currentView = VIEW_EYES_SQUISH;
    idleMode = false;
    animSquishEyes();
  }
}

// ── /mood?m=idle|thinking|happy|heart|surprised|sleepy|loading|sad|love|normal|squish ──
void routeMood() {
  if (!server.hasArg("m")) {
    server.send(400, "application/json", "{\"e\":1}"); return;
  }
  server.send(200, "application/json", "{\"ok\":1}");
  demoMode = false;               // 手动切表情 → 打断轮播
  applyMood(server.arg("m"));
}

// ── /demo — auto-play all expressions once, then back to idle ──
void routeDemo() {
  demoMode = true;
  demoStep = 0;
  lastDemoMs = 0;
  busy = false;
  termMode = false;
  server.send(200, "application/json", "{\"ok\":1}");
}

void demoLoop() {
  if (!demoMode) return;
  unsigned long now = millis();
  if (demoStep > 0 && (now - lastDemoMs) < DEMO_STEP_MS) return;
  if (demoStep >= DEMO_LEN) { demoMode = false; return; }
  applyMood(DEMO_SEQ[demoStep]);
  lastDemoMs = now;
  demoStep++;
}

void routeChar() {
  if (!termMode) { server.send(200, "application/json", "{\"ok\":1}"); return; }
  const String val = server.arg("c");
  if (val.length() > 0) termAddChar(val[0]);
  server.send(200, "application/json", "{\"ok\":1}");
}

void routeSpeed() {
  if (server.hasArg("v")) animSpeed = constrain(server.arg("v").toInt(), 1, 3);
  server.send(200, "application/json", "{\"ok\":1}");
}

void routeRedraw() {
  demoMode = false;  // 手动操作 → 打断轮播
  if (server.hasArg("bg")) {
    animBgColor = hexToRgb565(server.arg("bg"));
    drawBgColor = animBgColor;
  }
  switch (currentView) {
    case VIEW_IDLE:        drawNormalEyes(idleGazeX, false); break;
    case VIEW_EYES_NORMAL: drawNormalEyes(); break;
    case VIEW_EYES_SQUISH: drawSquishEyes(); break;
    case VIEW_CODE:        drawCodeView();   break;
    case VIEW_DRAW:        tft.fillScreen(drawBgColor); break;
    case VIEW_THINKING:    drawThinkingEyes(); break;
    case VIEW_HAPPY:       drawHappyEyes(); break;
    case VIEW_HEART:       drawHeartEyes(); break;
    case VIEW_SURPRISED:   drawSurprisedEyes(); break;
    case VIEW_SLEEPY:      drawSleepyEyes(); break;
    case VIEW_LOADING:     drawLoadingFrame(0); break;
    case VIEW_SAD:         drawSadEyes(); break;
    case VIEW_LOVE:        drawLoveFace(); break;
  }
  server.send(200, "application/json", "{\"ok\":1}");
}

void routeCanvas() {
  demoMode = false;  // 手动操作 → 打断轮播
  const bool on = server.hasArg("on") && server.arg("on") == "1";
  if (on) { currentView = VIEW_DRAW; tft.fillScreen(drawBgColor); }
  server.send(200, "application/json", "{\"ok\":1}");
}

void routeDrawClear() {
  demoMode = false;  // 手动操作 → 打断轮播
  const String bg = server.hasArg("bg") ? server.arg("bg") : "#aa4818";
  drawBgColor = hexToRgb565(bg);
  animBgColor = drawBgColor;
  currentView = VIEW_DRAW; termMode = false;
  tft.fillScreen(drawBgColor);
  server.send(200, "application/json", "{\"ok\":1}");
}

void routeDrawStroke() {
  demoMode = false;  // 手动操作 → 打断轮播
  if (!server.hasArg("pts") || !server.hasArg("pen")) {
    server.send(200, "application/json", "{\"ok\":1}"); return;
  }
  const uint16_t color = hexToRgb565(server.arg("pen"));
  const String   data  = server.arg("pts");
  currentView = VIEW_DRAW;

  struct Pt { int16_t x, y; };
  Pt prev = {-1, -1};
  int start = 0;
  while (start < (int)data.length()) {
    int semi = data.indexOf(';', start);
    if (semi == -1) semi = data.length();
    String entry = data.substring(start, semi);
    const int comma = entry.indexOf(',');
    if (comma > 0) {
      const int16_t x = entry.substring(0, comma).toInt();
      const int16_t y = entry.substring(comma + 1).toInt();
      if (prev.x >= 0) {
        tft.drawLine(prev.x, prev.y, x, y, color);
        tft.drawLine(prev.x + 1, prev.y, x + 1, y, color);
        tft.drawLine(prev.x, prev.y + 1, x, y + 1, color);
      } else {
        tft.fillCircle(x, y, 2, color);
      }
      prev = {x, y};
    }
    start = semi + 1;
  }
  server.send(200, "application/json", "{\"ok\":1}");
}

void routeBacklight() {
  setBacklight(server.hasArg("on") && server.arg("on") == "1");
  server.send(200, "application/json", "{\"ok\":1}");
}

String rgb565ToHex(uint16_t c) {
  uint8_t r = ((c >> 11) & 0x1F) << 3;
  uint8_t g = ((c >> 5)  & 0x3F) << 2;
  uint8_t b = (c & 0x1F) << 3;
  char buf[8];
  snprintf(buf, sizeof(buf), "#%02x%02x%02x", r, g, b);
  return String(buf);
}

void routeState() {
  String j = "{\"view\":"; j += currentView;
  j += ",\"busy\":";   j += busy        ? "true" : "false";
  j += ",\"term\":";   j += termMode    ? "true" : "false";
  j += ",\"bl\":";     j += backlightOn ? "true" : "false";
  j += ",\"speed\":";  j += animSpeed;
  j += "}";
  server.send(200, "application/json", j);
}

void routeNotFound() { server.send(404, "text/plain", "not found"); }

// ═════════════════════════════════════════════════════════════
//  SETUP
// ═════════════════════════════════════════════════════════════

void setup() {
  Serial.begin(115200);

  pinMode(TFT_BLK, OUTPUT);
  setBacklight(true);

  SPI.begin(8, -1, 10, TFT_CS);
  tft.init(240, 240);
  tft.setSPISpeed(40000000);
  tft.setRotation(1);
  initColours();

  // ── Boot splash ────────────────────────────────────────────
  tft.fillScreen(animBgColor);
  tft.setTextColor(C_WHITE); tft.setTextSize(3);
  tft.setCursor(DISP_W / 2 - 54, DISP_H / 2 - 22); tft.print("Clawd");
  tft.setCursor(DISP_W / 2 - 54, DISP_H / 2 + 14); tft.print("Mochi");
  tft.setTextColor(C_MUTED); tft.setTextSize(1);
  tft.setCursor(DISP_W/2 - 16, DISP_H/2 + 40); tft.print("v2");
  delay(1200);

  // ── Logo reveal ────────────────────────────────────────────
  animLogoReveal();

  // ── Start WiFi AP ───────────────────────────────────────────
  // ── WiFi: AP + STA 双模 ────────────────────────────────────
  WiFi.mode(WIFI_AP_STA);               // 同时开热点和连家里WiFi
  WiFi.softAP(AP_SSID, AP_PASS);        // 热点：手机直连

  // 连接家里 WiFi（电脑同网控制用）
  if (strcmp(STA_SSID, "your-wifi-name") != 0) {
    WiFi.config(staticIP, gateway, subnet, dns);  // 固定 IP，不会变
    WiFi.begin(STA_SSID, STA_PASS);
    int tries = 0;
    while (WiFi.status() != WL_CONNECTED && tries < 40) {
      delay(500); tries++;
    }
    if (WiFi.status() == WL_CONNECTED) {
      staIP = WiFi.localIP().toString();
    }
  }

  // ── WiFi info screen ────────────────────────────────────────
  tft.fillScreen(C_DARKBG);
  tft.fillRect(0, 0, DISP_W, 4, C_ORANGE);
  tft.setTextColor(C_WHITE);  tft.setTextSize(2);
  tft.setCursor(12, 16);  tft.print("WiFi: ClaWD-Mochi");
  tft.setTextColor(C_MUTED);  tft.setTextSize(1);
  tft.setCursor(12, 44);  tft.print("password: clawd1234");

  tft.setTextColor(C_WHITE); tft.setTextSize(1);
  tft.setCursor(12, 64); tft.print("AP:  192.168.4.1");
  if (staIP.length() > 0) {
    tft.setTextColor(C_GREEN);
    tft.setCursor(12, 82); tft.print("LAN: " + staIP);
  } else {
    tft.setTextColor(C_MUTED);
    tft.setCursor(12, 82); tft.print("(no home WiFi)");
  }
  tft.setTextColor(C_MUTED);  tft.setTextSize(1);
  tft.setCursor(12, 108); tft.print("moods: idle thinking happy");
  tft.setCursor(12, 124); tft.print("heart surprised sleepy");
  tft.setCursor(12, 140); tft.print("loading sad love");
  tft.setCursor(12, 168); tft.print("curl /mood?m=<name>");

  // ── Register routes ────────────────────────────────────────
  server.on("/",            HTTP_GET, routeRoot);
  server.on("/cmd",         HTTP_GET, routeCmd);
  server.on("/mood",        HTTP_GET, routeMood);
  server.on("/char",        HTTP_GET, routeChar);
  server.on("/speed",       HTTP_GET, routeSpeed);
  server.on("/redraw",      HTTP_GET, routeRedraw);
  server.on("/canvas",      HTTP_GET, routeCanvas);
  server.on("/draw/clear",  HTTP_GET, routeDrawClear);
  server.on("/draw/stroke", HTTP_GET, routeDrawStroke);
  server.on("/backlight",   HTTP_GET, routeBacklight);
  server.on("/state",       HTTP_GET, routeState);
  server.on("/demo",        HTTP_GET, routeDemo);
  server.onNotFound(routeNotFound);
  server.begin();

  // Enter idle mode after showing info
  delay(2000);
  idleMode = true;
  currentView = VIEW_IDLE;
  drawNormalEyes(0, false);
  lastIdleMs = millis();
}

// ═════════════════════════════════════════════════════════════
//  LOOP
// ═════════════════════════════════════════════════════════════

// ── Thinking dot animation (called from loop) ──────────────
void thinkingLoop() {
  if (currentView != VIEW_THINKING || busy || termMode) return;
  unsigned long now = millis();
  if (now - lastThinkMs > 350) {  // 350ms per dot step
    uint8_t prev = thinkActiveDot;
    thinkActiveDot = (thinkActiveDot + 1) % THINK_DOT_COUNT;
    updateThinkingDots(prev, thinkActiveDot);
    lastThinkMs = now;
  }
}

void loop() {
  server.handleClient();
  demoLoop();
  idleLoop();
  thinkingLoop();
  loadingLoop();
  happyLoop();
  heartLoop();
  sleepyLoop();
  loveLoop();
  surprisedLoop();
  sadLoop();
}
