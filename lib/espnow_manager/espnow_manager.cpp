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
// テストデータ（ボタン押下時に送信される値）
const uint8_t TEST_DATA[ELEMENTS_NUM] = {0, 99, 99, 0, 0, 100, 100, 0};
// [category, wearer_id, device_pos, data_id, sub_id, L_Vol, R_Vol, playtype]

// WiFi設定
const int WIFI_CHANNEL = 1;  // ESP-NOWのWiFiチャネル

// ブロードキャストアドレス設定
const uint8_t BROADCAST_ADDR[6] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};
// ============================================

esp_now_peer_info_t slave;
int sendTimes = 0;

// 送信コールバック
void OnDataSent(const uint8_t* mac_addr, esp_now_send_status_t status) {
  if (status == ESP_NOW_SEND_SUCCESS) {
    Serial.println("ESP-NOW send success");
  } else {
    Serial.println("ESP-NOW send failed");
  }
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

// シリアルからカンマ区切りデータを受信してESP-NOWで送信
void sendSerialViaESPNOW(void) {
  static char buffer[64];
  static uint8_t data[ELEMENTS_NUM];
  static uint8_t bufferIndex = 0;

  while (Serial.available() > 0) {
    char c = Serial.read();

    if (c == '\n' || c == '\r' || bufferIndex >= sizeof(buffer) - 1) {
      if (bufferIndex > 0) {
        buffer[bufferIndex] = '\0';

        // カンマ区切りの8個の数値を解析
        uint8_t dataIndex = 0;
        uint8_t value = 0;

        for (uint8_t i = 0; i <= bufferIndex; i++) {
          if (buffer[i] == ',' || buffer[i] == '\0') {
            if (dataIndex < ELEMENTS_NUM) {
              data[dataIndex++] = value;
            }
            value = 0;
            if (dataIndex >= ELEMENTS_NUM) break;
          } else if (buffer[i] >= '0' && buffer[i] <= '9') {
            value = value * 10 + (buffer[i] - '0');
          }
        }

        // 8個のデータが揃ったら送信
        if (dataIndex == ELEMENTS_NUM) {
          Serial.print("Sending: ");
          for (int i = 0; i < ELEMENTS_NUM; i++) {
            Serial.print(data[i]);
            if (i < ELEMENTS_NUM - 1) Serial.print(",");
          }
          Serial.println();

          esp_err_t result = esp_now_send(slave.peer_addr, data, sizeof(data));
          if (result == ESP_OK) {
            sendTimes++;
            Serial.printf("Sent successfully (total: %d)\n", sendTimes);
          } else {
            Serial.printf("Send failed: %d\n", result);
          }
        } else {
          Serial.printf("Invalid data format. Expected 8 values, got %d\n", dataIndex);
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
  Serial.print("Sending test data: ");
  for (int i = 0; i < ELEMENTS_NUM; i++) {
    Serial.print(TEST_DATA[i]);
    if (i < ELEMENTS_NUM - 1) Serial.print(",");
  }
  Serial.println();

  esp_err_t result = esp_now_send(slave.peer_addr, TEST_DATA, sizeof(TEST_DATA));
  if (result == ESP_OK) {
    sendTimes++;
    Serial.printf("Test data sent successfully (total: %d)\n", sendTimes);
  } else {
    Serial.printf("Test data send failed: %d\n", result);
  }
}

}  // namespace espnowManager

