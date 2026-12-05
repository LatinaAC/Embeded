#include "SPI.h"
#include "Adafruit_GFX.h"
#include "Adafruit_ILI9341.h"
#include <U8g2_for_Adafruit_GFX.h>

// Set the legs of the TFT screen.
#define TFT_DC 15
#define TFT_CS 5
Adafruit_ILI9341 tft = Adafruit_ILI9341(TFT_CS, TFT_DC);

U8G2_FOR_ADAFRUIT_GFX u8g2_for_adafruit_gfx;

const int W = 240;   // screen width  (portrait)
const int H = 320;   // screen height (portrait)

// Valorant-style colors (set in setup with tft.color565)
uint16_t V_RED, V_DARKRED, V_DARK, V_WHITE, V_GREY, V_CYAN, V_GREEN;

// Crosshair position
const int CX = 120;
const int CY = 215;

// ---------- helpers ----------

// Draw text centered horizontally using a U8g2 font (y = text baseline)
void drawCentered(const char* text, int y, const uint8_t* font, uint16_t color, int xOffset = 0) {
  u8g2_for_adafruit_gfx.setFont(font);
  u8g2_for_adafruit_gfx.setForegroundColor(color);
  int w = u8g2_for_adafruit_gfx.getUTF8Width(text);
  u8g2_for_adafruit_gfx.setCursor((W - w) / 2 + xOffset, y);
  u8g2_for_adafruit_gfx.print(text);
}

// Filled slanted stripe from the top edge to the left edge
void slash(int x1, int x2, int y1, int y2, uint16_t color) {
  tft.fillTriangle(x1, 0, x2, 0, 0, y2, color);
  tft.fillTriangle(x1, 0, 0, y2, 0, y1, color);
}

// Same stripe, mirrored into the bottom-right corner
void slashBottom(int x1, int x2, int y1, int y2, uint16_t color) {
  tft.fillTriangle(W - x1, H, W - x2, H, W, H - y2, color);
  tft.fillTriangle(W - x1, H, W, H - y2, W, H - y1, color);
}

// Corner brackets (like a targeting frame)
void bracket(int x, int y, int w, int h, int len, uint16_t color) {
  tft.drawFastHLine(x, y, len, color);          tft.drawFastVLine(x, y, len, color);
  tft.drawFastHLine(x + w - len, y, len, color); tft.drawFastVLine(x + w - 1, y, len, color);
  tft.drawFastHLine(x, y + h - 1, len, color);   tft.drawFastVLine(x, y + h - len, len, color);
  tft.drawFastHLine(x + w - len, y + h - 1, len, color); tft.drawFastVLine(x + w - 1, y + h - len, len, color);
}

// Crosshair: 4 lines with a gap and a center dot (2 px thick)
void drawCrosshair(uint16_t color) {
  int gap = 4, len = 8;
  tft.fillRect(CX - gap - len, CY - 1, len, 2, color);   // left
  tft.fillRect(CX + gap,       CY - 1, len, 2, color);   // right
  tft.fillRect(CX - 1, CY - gap - len, 2, len, color);   // top
  tft.fillRect(CX - 1, CY + gap,       2, len, color);   // bottom
  tft.fillRect(CX - 1, CY - 1, 2, 2, color);             // dot
}

// ---------- screens ----------

void drawBackground() {
  tft.fillScreen(V_DARK);

  // red angular shapes in the corners
  tft.fillTriangle(0, 0, 90, 0, 0, 60, V_RED);
  slash(100, 112, 67, 75, V_DARKRED);
  tft.fillTriangle(W, H, W - 90, H, W, H - 60, V_RED);
  slashBottom(100, 112, 67, 75, V_DARKRED);

  // small HUD text, top right
  u8g2_for_adafruit_gfx.setFont(u8g2_font_6x10_tr);
  u8g2_for_adafruit_gfx.setForegroundColor(V_GREY);
  u8g2_for_adafruit_gfx.setCursor(W - 72, 16);
  u8g2_for_adafruit_gfx.print("SPI // ESP32");

  // targeting frame around the title
  bracket(16, 96, W - 32, 96, 14, V_WHITE);
}

void drawTitle() {
  // shadow first, then the main text on top
  drawCentered("VALORANT", 142, u8g2_font_logisoso32_tr, V_DARKRED, 3);
  drawCentered("VALORANT", 139, u8g2_font_logisoso32_tr, V_WHITE);

  // red underline with a diamond in the middle
  tft.fillRect(40, 152, W - 80, 3, V_RED);
  tft.fillTriangle(CX, 147, CX - 6, 153, CX + 6, 153, V_RED);
  tft.fillTriangle(CX, 159, CX - 6, 153, CX + 6, 153, V_RED);

  drawCentered("LOCK IN, AGENT", 178, u8g2_font_helvB10_tr, V_RED);
}

void loadingBar() {
  int x = 40, y = 266, w = W - 80, h = 10;

  drawCentered("LOADING", 258, u8g2_font_6x10_tr, V_GREY);
  tft.drawRect(x, y, w, h, V_GREY);

  for (int i = 0; i <= w - 4; i += 4) {
    tft.fillRect(x + 2, y + 2, i, h - 4, V_RED);
    delay(25);
  }

  // replace "LOADING" with "MATCH FOUND"
  tft.fillRect(x, 246, w, 16, V_DARK);
  drawCentered("MATCH FOUND", 258, u8g2_font_helvB08_tr, V_GREEN);
}

// ---------- main ----------

void setup() {
  Serial.begin(115200);

  while (!Serial) {
      ; // wait for serial port to connect. Needed for Leonardo native USB port only
  }

  tft.begin();
  tft.setRotation(0);   // portrait 240 x 320

  u8g2_for_adafruit_gfx.begin(tft);
  u8g2_for_adafruit_gfx.setFontMode(1);   // transparent text background

  V_RED     = tft.color565(255, 70, 85);
  V_DARKRED = tft.color565(120, 20, 30);
  V_DARK    = tft.color565(15, 25, 35);
  V_WHITE   = tft.color565(236, 232, 225);
  V_GREY    = tft.color565(130, 140, 150);
  V_CYAN    = tft.color565(0, 255, 230);
  V_GREEN   = tft.color565(60, 230, 140);

  drawBackground();
  drawTitle();
  drawCrosshair(V_CYAN);
  loadingBar();

  // bottom line (kept from the activity: shows SPI is working)
  u8g2_for_adafruit_gfx.setFont(u8g2_font_6x10_tr);
  u8g2_for_adafruit_gfx.setForegroundColor(V_GREEN);
  u8g2_for_adafruit_gfx.setCursor(12, 302);
  u8g2_for_adafruit_gfx.print("Test on SPI comm!");

  Serial.println("VALORANT screen ready - SPI communication OK");
  delay(2000);
}

void loop() {
  // blink the crosshair between cyan and red
  static unsigned long last = 0;
  static bool on = true;

  if (millis() - last >= 500) {
    last = millis();
    on = !on;
    drawCrosshair(on ? V_CYAN : V_RED);
  }
}
