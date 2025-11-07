#include <Arduino.h>
#include <WiFi.h>
#include <esp_now.h>
#include <esp_wifi.h>
#include <string.h>

namespace espnowManager {

// データ要素数: [category, wearer_id, device_pos, data_id, sub_id, L_Vol, R_Vol, playtype]
#define ELEMENTS_NUM 8
#define DATA_SIZE sizeof(uint8_t[ELEMENTS_NUM])

// ========== 設定値（ここで変更可能） ==========
// // テストデータ（ボタン押下時に送信される値）
// const uint8_t TEST_DATA[ELEMENTS_NUM] = {0, 99, 99, 0, 0, 100, 100, 0};
const uint8_t TEST_DATA[ELEMENTS_NUM] = {1, 99, 99, 13, 0, 100, 100, 0};

// [category, wearer_id, device_pos, data_id, sub_id, L_Vol, R_Vol, playtype]

// WiFi設定
const int WIFI_CHANNEL = 1;  // ESP-NOWのWiFiチャネル
const bool USE_EXTERNAL_ANTENNA = true;  // 外部アンテナを使用する場合はtrue
const int ANTENNA_SELECT_PIN = 14;  // XIAO ESP32C6のアンテナ選択ピン（GPIO14）

// ブロードキャストアドレス設定
const uint8_t BROADCAST_ADDR[6] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};
// ============================================

esp_now_peer_info_t slave;
int sendTimes = 0;
uint8_t lastSentData[ELEMENTS_NUM] = {0};

// 送信コールバック（最小限の処理で遅延を削減）
void OnDataSent(const uint8_t* mac_addr, esp_now_send_status_t status) {
  // コールバック内での処理を最小限に（遅延削減のため）
  (void)mac_addr;
  (void)status;
}

// 受信コールバック
// ESP32C6ではesp_now_recv_info_tが必要
void OnDataRecv(const esp_now_recv_info_t* recv_info, const uint8_t* incomingData, int len) {
  (void)recv_info;  // 未使用変数の警告を回避
  Serial.print("Received: ");
  for (int i = 0; i < len && i < ELEMENTS_NUM; i++) {
    Serial.print(incomingData[i]);
    if (i < len - 1) Serial.print(",");
  }
  Serial.println();
}

void initEspNow() {
  WiFi.mode(WIFI_STA);
  WiFi.setSleep(false);
  WiFi.disconnect();
  esp_wifi_set_ps(WIFI_PS_NONE);  // Wi-Fiスリープ無効化
  
  // 外部アンテナを有効化（XIAO用変換ケーブル付ロッドアンテナ使用時）
  // XIAO ESP32C6ではGPIO14でアンテナを選択
  // GPIO14 = LOW: 内部アンテナ, GPIO14 = HIGH: 外部アンテナ
  if (USE_EXTERNAL_ANTENNA) {
    pinMode(ANTENNA_SELECT_PIN, OUTPUT);
    digitalWrite(ANTENNA_SELECT_PIN, HIGH);  // 外部アンテナを有効化
    Serial.println("External antenna enabled (GPIO14 = HIGH)");
  } else {
    pinMode(ANTENNA_SELECT_PIN, OUTPUT);
    digitalWrite(ANTENNA_SELECT_PIN, LOW);  // 内部アンテナを有効化
    Serial.println("Internal antenna enabled (GPIO14 = LOW)");
  }
  
  // WiFi送信強度を最大に設定（安定性向上）
  // ESP32C6ではWiFi.setTxPower()を使用（最大値は19.5dBm）
  WiFi.setTxPower(WIFI_POWER_19_5dBm);
  Serial.println("WiFi TX power set to maximum (19.5dBm)");

  if (esp_now_init() == ESP_OK) {
    Serial.println("ESPNow Init Success");
  } else {
    Serial.println("ESPNow Init Failed");
    ESP.restart();
  }

  // ブロードキャストアドレスに設定
  memset(&slave, 0, sizeof(slave));
  memcpy(slave.peer_addr, BROADCAST_ADDR, 6);
  
  esp_wifi_set_channel(WIFI_CHANNEL, WIFI_SECOND_CHAN_NONE);
  slave.channel = WIFI_CHANNEL;
  slave.encrypt = false;
  
  esp_err_t addStatus = esp_now_add_peer(&slave);
  if (addStatus == ESP_OK) {
    Serial.println("Peer added (broadcast)");
  } else {
    Serial.println("Peer add failed");
  }
  
  esp_now_register_send_cb(OnDataSent);
  esp_now_register_recv_cb(OnDataRecv);
  
  Serial.println("ESP-NOW initialized");
}

// シリアルからカンマ区切りデータを受信してESP-NOWで送信（最適化版）
void sendSerialViaESPNOW(void) {
  static char buffer[64];
  static uint8_t data[ELEMENTS_NUM];
  static uint8_t bufferIndex = 0;

  while (Serial.available() > 0) {
    char c = Serial.read();

    if (c == '\n' || c == '\r' || bufferIndex >= sizeof(buffer) - 1) {
      if (bufferIndex > 0) {
        buffer[bufferIndex] = '\0';

        // 高速パース処理（最適化）
        uint8_t dataIndex = 0;
        uint8_t value = 0;
        bool parsing = true;

        for (uint8_t i = 0; i <= bufferIndex && parsing; i++) {
          if (buffer[i] == ',' || buffer[i] == '\0') {
            if (dataIndex < ELEMENTS_NUM) {
              data[dataIndex++] = value;
            }
            value = 0;
            if (dataIndex >= ELEMENTS_NUM || buffer[i] == '\0') {
              parsing = false;
            }
          } else if (buffer[i] >= '0' && buffer[i] <= '9') {
            value = value * 10 + (buffer[i] - '0');
          }
        }

        // 8個のデータが揃ったら即座に送信（遅延最小化）
        if (dataIndex == ELEMENTS_NUM) {
          // 送信前にデータをコピー（ディスプレイ表示用）
          memcpy(lastSentData, data, ELEMENTS_NUM);
          
          // 即座にESP-NOW送信（Serial.printは送信後に実行）
          esp_err_t result = esp_now_send(slave.peer_addr, data, sizeof(data));
          
          if (result == ESP_OK) {
            sendTimes++;
            // 送信成功後、シリアル出力（遅延に影響しない）
            Serial.printf("Sent[%d]: %d,%d,%d,%d,%d,%d,%d,%d\n", 
                         sendTimes, data[0], data[1], data[2], data[3], 
                         data[4], data[5], data[6], data[7]);
          } else {
            Serial.printf("Send failed: %d\n", result);
          }
        } else {
          Serial.printf("Invalid format. Expected 8 values, got %d\n", dataIndex);
        }

        bufferIndex = 0;
      }
    } else if ((c >= '0' && c <= '9') || c == ',') {
      buffer[bufferIndex++] = c;
    }
  }
}

// テスト用データを送信（ボタン押下時）
void sendTestData(void) {
  // 送信前にデータをコピー（ディスプレイ表示用）
  memcpy(lastSentData, TEST_DATA, ELEMENTS_NUM);
  
  // 即座にESP-NOW送信
  esp_err_t result = esp_now_send(slave.peer_addr, TEST_DATA, sizeof(TEST_DATA));
  
  if (result == ESP_OK) {
    sendTimes++;
    // 送信成功後、シリアル出力
    Serial.printf("Test sent[%d]: %d,%d,%d,%d,%d,%d,%d,%d\n", 
                 sendTimes, TEST_DATA[0], TEST_DATA[1], TEST_DATA[2], TEST_DATA[3],
                 TEST_DATA[4], TEST_DATA[5], TEST_DATA[6], TEST_DATA[7]);
  } else {
    Serial.printf("Test send failed: %d\n", result);
  }
}

// 送信回数を取得
int getSendTimes(void) {
  return sendTimes;
}

// 最後に送信したデータを取得
void getLastSentData(uint8_t* data) {
  memcpy(data, lastSentData, ELEMENTS_NUM);
}

}  // namespace espnowManager

