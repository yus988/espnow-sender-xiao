#ifndef ESPNOW_MANAGER_H
#define ESPNOW_MANAGER_H

namespace espnowManager {
void initEspNow(void);
void sendSerialViaESPNOW(void);
void sendTestData(void);
int getSendTimes(void);
void getLastSentData(uint8_t* data);
void autoTestSendTick(void);
void testSequenceTick(void);

#ifdef REPEATER
void initRepeaterMode(void);
#endif
}  // namespace espnowManager

#endif

