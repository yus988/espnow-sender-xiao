#include <Arduino.h>
#include <U8g2lib.h>
#include <Wire.h>
#include "espnow_manager.h"

#define BUTTON_0_PIN  1  // GPIO1 (ボタン0)

// U8g2オブジェクトの作成（SSD1306 128x64, I2C, リセットピンなし）
U8G2_SSD1306_128X64_NONAME_F_HW_I2C u8g2(U8G2_R0, /* reset=*/ U8X8_PIN_NONE);

bool displayInitialized = false;

void setup() {
  Serial.begin(115200);
  delay(500);
  
  Serial.println("\n=== ESP-NOW Sender (XIAO ESP32C6) ===");
  Serial.println("Send comma-separated data via Serial");
  Serial.println("Format: category,wearer_id,device_pos,data_id,sub_id,L_Vol,R_Vol,playtype");
  Serial.println("Example: 0,0,0,1,0,100,100,0");
  Serial.println("Press button 0 to send test data\n");

  // ボタンの初期化
  pinMode(BUTTON_0_PIN, INPUT_PULLUP);

  // I2Cの初期化（デフォルトピンを使用）
  Wire.begin();
  delay(100);

  // U8g2ディスプレイの初期化
  u8g2.begin();
  displayInitialized = true;

  // ディスプレイに初期メッセージを表示
  u8g2.clearBuffer();
  u8g2.setFont(u8g2_font_ncenB10_tr);
  u8g2.drawStr(0, 15, "ESP-NOW");
  u8g2.drawStr(0, 30, "Sender");
  u8g2.drawStr(0, 45, "Ready");
  u8g2.sendBuffer();

  // ESP-NOWの初期化
  espnowManager::initEspNow();
  
  Serial.println("System ready!");
}

void loop() {
  // シリアルからデータを受信してESP-NOWで送信
  espnowManager::sendSerialViaESPNOW();

  // ボタン0の状態を読み取り
  static bool lastButtonState = HIGH;
  bool currentButtonState = digitalRead(BUTTON_0_PIN);
  
  // ボタンが押された瞬間を検出
  if (currentButtonState == LOW && lastButtonState == HIGH) {
    Serial.println("\nButton 0 pressed - sending test data");
    
    // テストデータを送信
    espnowManager::sendTestData();
    
    // ディスプレイに送信確認を表示
    if (displayInitialized) {
      u8g2.clearBuffer();
      u8g2.setFont(u8g2_font_ncenB10_tr);
      u8g2.drawStr(0, 15, "Test");
      u8g2.drawStr(0, 30, "Sent!");
      u8g2.sendBuffer();
      
      delay(500);
      
      // 元のメッセージに戻す
      u8g2.clearBuffer();
      u8g2.setFont(u8g2_font_ncenB10_tr);
      u8g2.drawStr(0, 15, "ESP-NOW");
      u8g2.drawStr(0, 30, "Sender");
      u8g2.drawStr(0, 45, "Ready");
      u8g2.sendBuffer();
    }
    
    delay(10); // デバウンス処理
  }
  
  lastButtonState = currentButtonState;
  delay(1);
}
