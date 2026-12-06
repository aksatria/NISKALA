#ifndef NISKALA_PMKID_H
#define NISKALA_PMKID_H

#include <Arduino.h>
#include <esp_wifi.h>

#define PMKID_MAX 8

struct PmkidEntry {
  uint8_t apMac[6];
  uint8_t clientMac[6];
  uint8_t pmkid[16];
  char ssid[33];
  uint8_t channel;
  bool valid;
};

extern bool isPmkidRunning;
extern unsigned long pmkidStartTime;
extern volatile int pmkidM1;
extern volatile int pmkidM2;
extern volatile int pmkidM3;
extern volatile int pmkidM4;
extern volatile int pmkidFull;
extern volatile int pmkidPacketCount;
extern volatile int pmkidFoundCount;
extern volatile int pmkidAssocSent;
extern PmkidEntry g_pmkidEntries[PMKID_MAX];

void startPmkidCapture();
void stopPmkidCapture();
void pmkidCaptureTick();
void drawPmkidCapture(int frame);
String buildPmkidJson();
String buildPmkidHashcat16800();
String buildPmkidHashcat22000();
bool pmkidExportToFile(const char* path16800, const char* path22000);

#endif
