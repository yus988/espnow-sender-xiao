#ifndef ESPNOW_MANAGER_H
#define ESPNOW_MANAGER_H

namespace espnowManager {
void initEspNow(void);
void sendSerialViaESPNOW(void);
void sendTestData(void);
int getSendTimes(void);
void getLastSentData(uint8_t* data);
}  // namespace espnowManager

#endif

