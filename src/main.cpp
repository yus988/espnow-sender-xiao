#include <Arduino.h>
#include <U8g2lib.h>
#include <Wire.h>

#define BUTTON_0_PIN  1  // GPIO1 (ボタン0)

// U8g2オブジェクトの作成（SSD1306 128x64, I2C, リセットピンなし）
U8G2_SSD1306_128X64_NONAME_F_HW_I2C u8g2(U8G2_R0, /* reset=*/ U8X8_PIN_NONE);

bool displayInitialized = false;

// I2Cスキャン関数
void scanI2C() {
  Serial.println("\n=== I2C Scanner ===");
  Serial.println("Scanning I2C bus...");
  
  byte error, address;
  int nDevices = 0;

  for (address = 1; address < 127; address++) {
    Wire.beginTransmission(address);
    error = Wire.endTransmission();

    if (error == 0) {
      Serial.print("I2C device found at address 0x");
      if (address < 16) Serial.print("0");
      Serial.print(address, HEX);
      Serial.println(" !");
      nDevices++;
    }
  }
  
  if (nDevices == 0) {
    Serial.println("No I2C devices found!");
  } else {
    Serial.print("Found ");
    Serial.print(nDevices);
    Serial.println(" device(s)");
  }
  Serial.println("===================\n");
}

void setup() {
  Serial.begin(115200);
  delay(500);
  
  Serial.println("\nApp started. Press button for debug info.");

  // ボタンの初期化
  pinMode(BUTTON_0_PIN, INPUT_PULLUP);

  // I2Cの初期化（デフォルトピンを使用）
  Wire.begin();
  delay(100);
  
  Serial.println("I2C initialized with default pins");

  // U8g2ディスプレイの初期化
  Serial.println("Initializing U8g2 display...");
  u8g2.begin();
  displayInitialized = true;
  
  Serial.println("Display initialized successfully");

  // ディスプレイのテスト表示
  u8g2.clearBuffer();
  u8g2.setFont(u8g2_font_ncenB14_tr);
  u8g2.drawStr(0, 20, "hello");
  u8g2.drawStr(0, 40, "world");
  u8g2.sendBuffer();
  
  Serial.println("Display: hello world");
}

void loop() {
  // ボタン0の状態を読み取り
  if (digitalRead(BUTTON_0_PIN) == LOW) {
    // ボタンが押された - デバッグ情報を表示
    Serial.println("\n\n=== DEBUG INFO ===");
    Serial.println("Using default I2C pins (board-specific)");
    Serial.print("Button Pin: GPIO");
    Serial.println(BUTTON_0_PIN);
    Serial.print("Display initialized: ");
    Serial.println(displayInitialized ? "YES" : "NO");
    Serial.print("Uptime: ");
    Serial.print(millis() / 1000);
    Serial.println(" seconds");
    
    // I2Cスキャンを実行
    scanI2C();
    
    Serial.println("===================\n");
    
    if (displayInitialized) {
      // ディスプレイをクリアして"btn 0 pressed"を表示
      u8g2.clearBuffer();
      u8g2.setFont(u8g2_font_ncenB14_tr);
      u8g2.drawStr(0, 20, "btn 0");
      u8g2.drawStr(0, 40, "pressed");
      u8g2.sendBuffer();
      Serial.println("Display: btn 0 pressed");
    }
    
    // デバウンス処理
    delay(200);
    
    // ボタンが離されるまで待機
    while (digitalRead(BUTTON_0_PIN) == LOW) {
      delay(10);
    }
    
    Serial.println("Button released");
    
    if (displayInitialized) {
      // 元のメッセージに戻す
      u8g2.clearBuffer();
      u8g2.setFont(u8g2_font_ncenB14_tr);
      u8g2.drawStr(0, 20, "hello");
      u8g2.drawStr(0, 40, "world");
      u8g2.sendBuffer();
      Serial.println("Display: hello world");
    }
    
    delay(200); // デバウンス処理
  }
  
  delay(50);
}
