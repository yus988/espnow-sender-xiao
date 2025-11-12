#include <Arduino.h>
#include <WiFi.h>
#include <esp_now.h>
#include <esp_wifi.h>
#include <string.h>

#ifndef AUTO_TEST_DEBUG
#define AUTO_TEST_DEBUG 0
#endif

namespace espnowManager {

// データ要素数: [category, wearer_id, device_pos, data_id, sub_id, L_Vol, R_Vol, playtype]
#define ELEMENTS_NUM 8
#define DATA_SIZE sizeof(uint8_t[ELEMENTS_NUM])

// ========== 設定値（ここで変更可能） ==========
// // テストデータ（ボタン押下時に送信される値）
const uint8_t TEST_DATA[ELEMENTS_NUM] = {0, 99, 99, 0, 0, 100, 100, 0};
// const uint8_t TEST_DATA[ELEMENTS_NUM] = {1, 99, 99, 13, 0, 100, 100, 0};

// [category, wearer_id, device_pos, data_id, sub_id, L_Vol, R_Vol, playtype]

// WiFi設定
const int WIFI_CHANNEL = 1;  // ESP-NOWのWiFiチャネル
const bool USE_EXTERNAL_ANTENNA = true;  // 外部アンテナを使用する場合はtrue
const int ANTENNA_SELECT_PIN = 14;  // XIAO ESP32C6のアンテナ選択ピン（GPIO14）
const wifi_country_t WIFI_COUNTRY = {
    .cc = "JP",
    .schan = 1,
    .nchan = 13,
    .max_tx_power = 20,
    .policy = WIFI_COUNTRY_POLICY_MANUAL};

// ブロードキャストアドレス設定
const uint8_t BROADCAST_ADDR[6] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};
// ============================================

esp_now_peer_info_t slave;
int sendTimes = 0;
uint8_t lastSentData[ELEMENTS_NUM] = {0};

#if defined(TEST_SEQUENCE_MODE)
static const uint8_t TEST_SEQUENCE_DATA[][ELEMENTS_NUM] = {
    {0, 99, 99, 0, 4, 100, 100, 0},
    {0, 99, 99, 1, 6, 100, 100, 0},
    {0, 99, 99, 2, 3, 100, 100, 0},
    {0, 99, 99, 3, 3, 100, 100, 0},
    {0, 99, 99, 4, 0, 100, 100, 0},
    {0, 99, 99, 5, 0, 100, 100, 0},
};
static const size_t TEST_SEQUENCE_LENGTH = sizeof(TEST_SEQUENCE_DATA) / sizeof(TEST_SEQUENCE_DATA[0]);

static bool testSequenceModeActive = false;
static size_t testSequenceIndex = 0;
static unsigned long lastTestSequenceMillis = 0;
#endif

static void logSendResult(const char* label, const uint8_t* data, esp_err_t result) {
  if (result == ESP_OK) {
    Serial.printf("%s[%d]: %d,%d,%d,%d,%d,%d,%d,%d\n", label, sendTimes,
                  data[0], data[1], data[2], data[3],
                  data[4], data[5], data[6], data[7]);
  } else {
    Serial.printf("%s failed: %d\n", label, result);
  }
}

static void sendPayload(const uint8_t* data, const char* label) {
  memcpy(lastSentData, data, ELEMENTS_NUM);
  esp_err_t result = esp_now_send(slave.peer_addr, data, ELEMENTS_NUM);

  if (result == ESP_OK) {
    sendTimes++;
  }

  if (label != nullptr) {
    logSendResult(label, data, result);
  }
}

// 送信コールバック（最小限の処理で遅延を削減）
void OnDataSent(const uint8_t* mac_addr, esp_now_send_status_t status) {
  // コールバック内での処理を最小限に（遅延削減のため）
  (void)mac_addr;
  (void)status;
}

#ifdef REPEATER
// 中継器モード用の受信ハンドラ
void OnDataRecv(const esp_now_recv_info_t* recv_info, const uint8_t* incomingData, int len) {
  (void)recv_info;

  if (len < ELEMENTS_NUM) {
    Serial.printf("[Repeater] RX dropped: invalid length (%d)\n", len);
    return;
  }

  uint8_t relayData[ELEMENTS_NUM];
  memcpy(relayData, incomingData, ELEMENTS_NUM);

  Serial.print("[Repeater] RX data: ");
  for (int i = 0; i < ELEMENTS_NUM; i++) {
    Serial.print(relayData[i]);
    if (i < ELEMENTS_NUM - 1) {
      Serial.print(",");
    }
  }
  Serial.println();

  if (relayData[2] == 99) {
    relayData[2] = 50;
    esp_err_t result = esp_now_send(slave.peer_addr, relayData, ELEMENTS_NUM);
    if (result == ESP_OK) {
      sendTimes++;
      memcpy(lastSentData, relayData, ELEMENTS_NUM);
      Serial.print("[Repeater] TX forwarded: ");
      for (int i = 0; i < ELEMENTS_NUM; i++) {
        Serial.print(relayData[i]);
        if (i < ELEMENTS_NUM - 1) {
          Serial.print(",");
        }
      }
      Serial.println();
    } else {
      Serial.printf("Relay failed: %d\n", result);
    }
  } else {
    Serial.printf("[Repeater] RX skipped: position=%d\n", relayData[2]);
  }
}
#else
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
#endif

void initEspNow() {
  WiFi.mode(WIFI_STA);
  WiFi.setSleep(false);
  WiFi.disconnect();
  esp_wifi_set_ps(WIFI_PS_NONE);  // Wi-Fiスリープ無効化
  
  esp_wifi_set_country(&WIFI_COUNTRY);

  // 長距離通信向けに低速レートを有効化
#if defined(WIFI_PROTOCOL_LR)
  esp_err_t protoSta = esp_wifi_set_protocol(WIFI_IF_STA, WIFI_PROTOCOL_11B | WIFI_PROTOCOL_LR);
  if (protoSta == ESP_OK) {
    Serial.println("LR protocol enabled on STA");
  } else {
    Serial.printf("Failed to enable LR protocol: %d\n", protoSta);
  }
  esp_wifi_set_protocol(WIFI_IF_AP, WIFI_PROTOCOL_11B | WIFI_PROTOCOL_LR);
#endif

#if defined(WIFI_PHY_RATE_1M_L)
  esp_err_t rateSta = esp_wifi_config_espnow_rate(WIFI_IF_STA, WIFI_PHY_RATE_1M_L);
  if (rateSta == ESP_OK) {
    Serial.println("ESP-NOW rate set to 1M long-range (STA)");
  } else {
    Serial.printf("Failed to set ESP-NOW rate (STA): %d\n", rateSta);
  }
  esp_wifi_config_espnow_rate(WIFI_IF_AP, WIFI_PHY_RATE_1M_L);
#endif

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

#ifdef REPEATER
void initRepeaterMode(void) {
  WiFi.mode(WIFI_STA);
  WiFi.setSleep(false);
  WiFi.disconnect();
  esp_wifi_set_ps(WIFI_PS_NONE);
  esp_wifi_set_country(&WIFI_COUNTRY);

#if defined(WIFI_PROTOCOL_LR)
  esp_wifi_set_protocol(WIFI_IF_STA, WIFI_PROTOCOL_11B | WIFI_PROTOCOL_LR);
  esp_wifi_set_protocol(WIFI_IF_AP, WIFI_PROTOCOL_11B | WIFI_PROTOCOL_LR);
#endif

#if defined(WIFI_PHY_RATE_1M_L)
  esp_wifi_config_espnow_rate(WIFI_IF_STA, WIFI_PHY_RATE_1M_L);
  esp_wifi_config_espnow_rate(WIFI_IF_AP, WIFI_PHY_RATE_1M_L);
#endif

  pinMode(ANTENNA_SELECT_PIN, OUTPUT);
  digitalWrite(ANTENNA_SELECT_PIN, USE_EXTERNAL_ANTENNA ? HIGH : LOW);

  WiFi.setTxPower(WIFI_POWER_19_5dBm);

  Serial.println("Repeater pre-initialization complete (low-latency mode)");
}
#endif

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
#if defined(TEST_SEQUENCE_MODE)
  if (!testSequenceModeActive) {
    Serial.println("Test sequence mode: start");
    testSequenceModeActive = true;
    testSequenceIndex = 0;
    lastTestSequenceMillis = 0;

    sendPayload(TEST_SEQUENCE_DATA[testSequenceIndex], "Sequence sent");
    testSequenceIndex = (testSequenceIndex + 1) % TEST_SEQUENCE_LENGTH;
    lastTestSequenceMillis = millis();
  } else {
    Serial.println("Test sequence mode: stop");
    testSequenceModeActive = false;
  }
#else
  sendPayload(TEST_DATA, "Test sent");
#endif
}

// 送信回数を取得
int getSendTimes(void) {
  return sendTimes;
}

// 最後に送信したデータを取得
void getLastSentData(uint8_t* data) {
  memcpy(data, lastSentData, ELEMENTS_NUM);
}

#if AUTO_TEST_DEBUG
static unsigned long lastAutoSendMillis = 0;

void autoTestSendTick(void) {
  unsigned long now = millis();
  if (lastAutoSendMillis == 0) {
    lastAutoSendMillis = now;
  }

  if (now - lastAutoSendMillis >= 1000) {
    lastAutoSendMillis = now;
    sendTestData();
  }
}
#else
void autoTestSendTick(void) {}
#endif

#if defined(TEST_SEQUENCE_MODE)
void testSequenceTick(void) {
  if (!testSequenceModeActive) {
    return;
  }

  unsigned long now = millis();
  if (lastTestSequenceMillis == 0 || now - lastTestSequenceMillis >= 1000) {
    sendPayload(TEST_SEQUENCE_DATA[testSequenceIndex], "Sequence sent");
    testSequenceIndex = (testSequenceIndex + 1) % TEST_SEQUENCE_LENGTH;
    lastTestSequenceMillis = now;
  }
}
#else
void testSequenceTick(void) {}
#endif

}  // namespace espnowManager

