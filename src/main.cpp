#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
#define OLED_RESET    -1
// XIAO拡張ボードではデフォルトのI2Cピンを使用
// I2C_SDAとI2C_SCLはコメントアウト（デフォルトピンを使用）
// #define I2C_SDA       4  // GPIO4 (SDA) - デフォルトピンを使用する場合は不要
// #define I2C_SCL       5  // GPIO5 (SCL) - デフォルトピンを使用する場合は不要
#define BUTTON_0_PIN  1  // GPIO1 (ボタン0)

Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, OLED_RESET);

bool displayInitialized = false;
uint8_t displayAddress = 0;

// I2Cスキャン関数（ディスプレイオブジェクトを破壊しない）
void scanI2C() {
  Serial.println("\n=== I2C Scanner ===");
  Serial.println("Scanning I2C bus (without reinitializing Wire)...");
  
  byte error, address;
  int nDevices = 0;

  // 既存のWireオブジェクトを使用してスキャン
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
    Serial.println("(Note: Display is initialized at 0x3C but may not respond to scan)");
    Serial.println("This is normal - display.begin() uses different communication method.");
  } else {
    Serial.print("Found ");
    Serial.print(nDevices);
    Serial.println(" device(s)");
  }
  Serial.println("===================\n");
}

void setup() {
  Serial.begin(115200);
  delay(500); // シリアルポートの初期化待機
  
  // 最小限の起動メッセージのみ
  Serial.println("\nApp started. Press button for debug info.");

  // ボタンの初期化
  pinMode(BUTTON_0_PIN, INPUT_PULLUP);

  // I2Cの初期化（デフォルトピンを使用）
  Wire.begin(); // 引数なしでデフォルトピンを使用
  delay(100);
  
  Serial.println("I2C initialized with default pins");

  // SSD1306ディスプレイの初期化（サイレントモード）
  bool displayFound = false;
  
  // 0x3Cと0x3Dの両方を試す
  for (uint8_t addr = 0x3C; addr <= 0x3D; addr++) {
    if (display.begin(SSD1306_SWITCHCAPVCC, addr)) {
      displayFound = true;
      displayInitialized = true;
      displayAddress = addr;
      break;
    }
    delay(50);
  }

  if (displayFound) {
    // ディスプレイのテスト表示
    display.clearDisplay();
    display.display();
    delay(100);
    
    // 全画面を白にしてテスト（ディスプレイが動作しているか確認）
    display.fillRect(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, SSD1306_WHITE);
    display.display();
    delay(1000); // 1秒間表示
    
    // クリアしてから"hello world"を表示
    display.clearDisplay();
    display.setTextSize(2); // 大きな文字サイズ
    display.setTextColor(SSD1306_WHITE);
    display.setCursor(0, 20);
    display.println(F("hello"));
    display.setCursor(0, 40);
    display.println(F("world"));
    display.display();
    
    Serial.println("Display test completed - white screen should have appeared for 1 second");
  } else {
    Serial.println("Display initialization failed!");
  }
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
    if (displayInitialized) {
      Serial.print("Display address: 0x");
      Serial.println(displayAddress, HEX);
    }
    Serial.print("Uptime: ");
    Serial.print(millis() / 1000);
    Serial.println(" seconds");
    
    // I2Cスキャンを実行
    scanI2C();
    
    Serial.println("===================\n");
    
    if (displayInitialized) {
      // ディスプレイをクリアして"btn 0 pressed"を表示
      display.clearDisplay();
      display.setTextSize(2); // 大きな文字サイズ
      display.setTextColor(SSD1306_WHITE);
      display.setCursor(0, 20);
      display.println(F("btn 0"));
      display.setCursor(0, 40);
      display.println(F("pressed"));
      display.display();
    }
    
    // デバウンス処理
    delay(200);
    
    // ボタンが離されるまで待機
    while (digitalRead(BUTTON_0_PIN) == LOW) {
      delay(10);
    }
    
    if (displayInitialized) {
      // 元のメッセージに戻す
      display.clearDisplay();
      display.setTextSize(2); // 大きな文字サイズ
      display.setTextColor(SSD1306_WHITE);
      display.setCursor(0, 20);
      display.println(F("hello"));
      display.setCursor(0, 40);
      display.println(F("world"));
      display.display();
    }
    
    delay(200); // デバウンス処理
  }
  
  delay(50); // ループの待機時間
}

