#include <Arduino.h>
#include <WiFi.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include <lvgl.h>
#include <TFT_eSPI.h>
#include <XPT2046_Touchscreen.h>
#include "ui.h"

const char* ssid = "ssid";
const char* password = "password";
const char* Gemini_Token = "your api key";
const char* Gemini_Max_Tokens = "100";
String res = "";

#define XPT2046_IRQ 36   // T_IRQ
#define XPT2046_MOSI 32  // T_DIN
#define XPT2046_MISO 39  // T_OUT
#define XPT2046_CLK 25   // T_CLK
#define XPT2046_CS 33    // T_CS

int wait_time = 0;
String resp_text = "";

bool change_action = 0;

SPIClass touchscreenSPI = SPIClass(VSPI);
XPT2046_Touchscreen touchscreen(XPT2046_CS, XPT2046_IRQ);

#define SCREEN_WIDTH 240
#define SCREEN_HEIGHT 320

int x, y, z;

#define DRAW_BUF_SIZE (SCREEN_WIDTH * SCREEN_HEIGHT / 10 * (LV_COLOR_DEPTH / 8))
uint32_t draw_buf[DRAW_BUF_SIZE / 4];

// Forward declaration
void send_get(String qinput);

void log_print(lv_log_level_t level, const char * buf) {
  LV_UNUSED(level);
}

void touchscreen_read(lv_indev_t * indev, lv_indev_data_t * data) {
  if(touchscreen.tirqTouched() && touchscreen.touched()) {
    TS_Point p = touchscreen.getPoint();
    // Map for Portrait (240x320). Calibration might need adjustment.
    // Assuming XPT2046 rotation 0 aligns roughly with screen rotation 0
    x = map(p.x, 200, 3700, 1, SCREEN_WIDTH);
    y = map(p.y, 240, 3800, 1, SCREEN_HEIGHT);
    z = p.z;
    data->state = LV_INDEV_STATE_PRESSED;
    data->point.x = x;
    data->point.y = y;
  }
  else {
    data->state = LV_INDEV_STATE_RELEASED;
  }
}

// UI Callback for sending message
void on_ui_send(const char* text) {
  send_get(String(text));
  if (resp_text.length() > 0) {
    ui_add_message_bot(resp_text.c_str());
  } else {
    ui_add_message_bot("Error: No response.");
  }
}

void setup() {
  /// GUI PART
  lv_init();

  touchscreenSPI.begin(XPT2046_CLK, XPT2046_MISO, XPT2046_MOSI, XPT2046_CS);
  touchscreen.begin(touchscreenSPI);
  touchscreen.setRotation(0); // Portrait

  lv_display_t * disp;
  disp = lv_tft_espi_create(SCREEN_WIDTH, SCREEN_HEIGHT, draw_buf, sizeof(draw_buf));
    
  lv_indev_t * indev = lv_indev_create();
  lv_indev_set_type(indev, LV_INDEV_TYPE_POINTER);
  lv_indev_set_read_cb(indev, touchscreen_read);

  /// GEMINI PART
  WiFi.mode(WIFI_STA);
  WiFi.disconnect();

  WiFi.begin(ssid, password);
  // Ideally, we should show a loading screen or allow UI to init first.
  // For now, blocking wait is fine as per original code.
  while (WiFi.status() != WL_CONNECTED) {
    delay(10);
  }

  // Initialize New UI
  ui_init();
  ui_set_send_cb(on_ui_send);
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void send_get(String qinput){
  resp_text = "";
 
  res = qinput;
  int len = res.length();
  res = "\"" + res + "\"";

  HTTPClient https;

  if (https.begin("https://generativelanguage.googleapis.com/v1beta/models/gemini-1.5-flash:generateContent?key=" + (String)Gemini_Token)) {  // HTTPS

    https.addHeader("Content-Type", "application/json");
    String payload = String("{\"contents\": [{\"parts\":[{\"text\":" + res + "}]}],\"generationConfig\": {\"maxOutputTokens\": " + (String)Gemini_Max_Tokens + "}}");

    int httpCode = https.POST(payload);

    if (httpCode == HTTP_CODE_OK || httpCode == HTTP_CODE_MOVED_PERMANENTLY) {
      String payload = https.getString();

      DynamicJsonDocument doc(1024);


      deserializeJson(doc, payload);
      String Answer = doc["candidates"][0]["content"]["parts"][0]["text"];

      Answer.trim();
      String filteredAnswer = "";
      for (size_t i = 0; i < Answer.length(); i++) {
        char c = Answer[i];
        if (isalnum(c) || isspace(c)) {
          filteredAnswer += c;
        } else {
          filteredAnswer += ' ';
        }
      }
      Answer = filteredAnswer;

      resp_text = Answer;
    } else {
      resp_text = "Error: " + String(httpCode);
    }
    https.end();
  } else {
    resp_text = "Error: HTTPS init failed";
  }
  res = "";
}

void loop(){
  lv_task_handler();
  lv_tick_inc(5);
  delay(5);
}
