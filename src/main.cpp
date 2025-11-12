#include <Arduino.h>
#include <Wire.h>
#include "espnow_manager.h"

#ifndef USE_DISPLAY_UPDATE
#define USE_DISPLAY_UPDATE 1
#endif

#ifndef AUTO_TEST_DEBUG
#define AUTO_TEST_DEBUG 0
#endif

#if USE_DISPLAY_UPDATE && !defined(REPEATER)
#include <U8g2lib.h>
#endif

#define BUTTON_0_PIN  1  // GPIO1 (ボタン0)
#define STATUS_LED_PIN 15  // 拡張ボードのユーザーLED（Lチカ）

#if USE_DISPLAY_UPDATE && !defined(REPEATER)
// U8g2オブジェクトの作成（SSD1306 128x64, I2C, リセットピンなし）
U8G2_SSD1306_128X64_NONAME_F_HW_I2C u8g2(U8G2_R0, /* reset=*/ U8X8_PIN_NONE);

bool displayInitialized = false;
int lastDisplayedSendTimes = -1;
uint8_t lastDisplayedData[8] = {0};
unsigned long lastDisplayUpdate = 0;
const unsigned long DISPLAY_UPDATE_INTERVAL = 100;  // ディスプレイ更新間隔（ms）

void showReadyScreen() {
  if (!displayInitialized) return;
  u8g2.clearBuffer();
  u8g2.setFont(u8g2_font_ncenB10_tr);
  u8g2.drawStr(0, 15, "ESP-NOW");
  u8g2.drawStr(0, 30, "Sender");
  u8g2.drawStr(0, 45, "Ready");
  u8g2.sendBuffer();
}

// ディスプレイに送信情報を表示（送信後に呼び出す）
void updateDisplayAfterSend() {
  if (!displayInitialized) return;
  
  int currentSendTimes = espnowManager::getSendTimes();
  uint8_t currentData[8];
  espnowManager::getLastSentData(currentData);
  
  // 送信回数またはデータが変わった場合のみ更新
  bool needUpdate = (currentSendTimes != lastDisplayedSendTimes);
  if (!needUpdate) {
    for (int i = 0; i < 8; i++) {
      if (currentData[i] != lastDisplayedData[i]) {
        needUpdate = true;
        break;
      }
    }
  }
  
  if (needUpdate && (millis() - lastDisplayUpdate > DISPLAY_UPDATE_INTERVAL)) {
    u8g2.clearBuffer();
    u8g2.setFont(u8g2_font_ncenB08_tr);
    
    // 送信回数を表示
    char countStr[20];
    snprintf(countStr, sizeof(countStr), "Count: %d", currentSendTimes);
    u8g2.drawStr(0, 10, countStr);
    
    // 送信データを表示（2行に分けて）
    char dataStr1[30];
    char dataStr2[30];
    snprintf(dataStr1, sizeof(dataStr1), "%d,%d,%d,%d", 
             currentData[0], currentData[1], currentData[2], currentData[3]);
    snprintf(dataStr2, sizeof(dataStr2), "%d,%d,%d,%d", 
             currentData[4], currentData[5], currentData[6], currentData[7]);
    
    u8g2.drawStr(0, 25, dataStr1);
    u8g2.drawStr(0, 40, dataStr2);
    
    u8g2.sendBuffer();
    
    lastDisplayedSendTimes = currentSendTimes;
    memcpy(lastDisplayedData, currentData, 8);
    lastDisplayUpdate = millis();
  }
}
#elif !defined(REPEATER)
int lastDisplayedSendTimes = -1;
unsigned long ledOffDeadline = 0;

inline void showReadyScreen() {}

void updateDisplayAfterSend() {
  int currentSendTimes = espnowManager::getSendTimes();
  if (currentSendTimes != lastDisplayedSendTimes) {
    lastDisplayedSendTimes = currentSendTimes;
    digitalWrite(STATUS_LED_PIN, HIGH);
    ledOffDeadline = millis() + 50;  // 50msだけ点灯
  }

  if (ledOffDeadline != 0 && millis() >= ledOffDeadline) {
    digitalWrite(STATUS_LED_PIN, LOW);
    ledOffDeadline = 0;
  }
}
#endif

void setup() {
  Serial.begin(115200);
  delay(500);

#ifdef REPEATER
  Serial.println("\n=== ESP-NOW Repeater (XIAO ESP32C6) ===");
  Serial.println("Forwarding packets with position=99 to position=50");

  espnowManager::initRepeaterMode();
  espnowManager::initEspNow();

  Serial.println("Repeater ready!");
#else
  Serial.println("\n=== ESP-NOW Sender (XIAO ESP32C6) ===");
  Serial.println("Send comma-separated data via Serial");
  Serial.println("Format: category,wearer_id,device_pos,data_id,sub_id,L_Vol,R_Vol,playtype");
  Serial.println("Example: 0,0,0,1,0,100,100,0");
  Serial.println("Press button 0 to send test data\n");

  // ボタンの初期化
  pinMode(BUTTON_0_PIN, INPUT_PULLUP);

#if USE_DISPLAY_UPDATE
  // I2Cの初期化（デフォルトピンを使用）
  Wire.begin();
  delay(100);

  // U8g2ディスプレイの初期化
  u8g2.begin();
  displayInitialized = true;

  // ディスプレイ初期画面
  showReadyScreen();
#else
  pinMode(STATUS_LED_PIN, OUTPUT);
  digitalWrite(STATUS_LED_PIN, LOW);
#endif

  // ESP-NOWの初期化
  espnowManager::initEspNow();
  
  Serial.println("System ready!");
#endif
}

void loop() {
#ifdef REPEATER
  delay(1);
  return;
#else
  // シリアルからデータを受信してESP-NOWで送信
  espnowManager::sendSerialViaESPNOW();

  // テストシーケンスモードの更新
  espnowManager::testSequenceTick();

#if AUTO_TEST_DEBUG
  // デバッグモードでの自動送信
  espnowManager::autoTestSendTick();
#endif
  
  // 送信後にディスプレイを更新（送信があった場合）
  updateDisplayAfterSend();

  // ボタン0の状態を読み取り
  static bool lastButtonState = HIGH;
  bool currentButtonState = digitalRead(BUTTON_0_PIN);
  
  // ボタンが押された瞬間を検出
  if (currentButtonState == LOW && lastButtonState == HIGH) {
    // テストデータを送信
    espnowManager::sendTestData();
    
    // 送信後にディスプレイを更新
    updateDisplayAfterSend();
    
    delay(10); // デバウンス処理
  }
  
  lastButtonState = currentButtonState;
  delay(1);  // 最小遅延
#endif
}
