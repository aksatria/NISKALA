#ifndef NISKALA_PCAP_WRITER_H
#define NISKALA_PCAP_WRITER_H

#include <Arduino.h>
#include <FS.h>
#include <LittleFS.h>
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

// Minimal PCAP writer (DLT_IEEE802_11_RADIO / radiotap) untuk menyimpan
// frame 802.11 hasil tangkapan ke LittleFS. File yang dihasilkan bisa dibuka
// di Wireshark dan diproses lebih lanjut (aircrack-ng / hcxpcapngtool).
class PcapWriter {
public:
  bool begin(const char* path);
  void writeFrame(const uint8_t* frame, uint16_t len, int8_t rssi, uint8_t channel);
  void flush();
  void close();

  bool isOpen() const { return _open; }
  uint32_t bytesWritten() const { return _bytes; }
  uint32_t packetsWritten() const { return _packets; }
  void setMaxBytes(uint32_t maxBytes) { _maxBytes = maxBytes; }

private:
  fs::File _file;
  SemaphoreHandle_t _mutex = NULL;
  bool _open = false;
  uint32_t _bytes = 0;
  uint32_t _packets = 0;
  uint32_t _maxBytes = 0; // 0 = tanpa batas

  void _lock() { if (_mutex) xSemaphoreTake(_mutex, portMAX_DELAY); }
  void _unlock() { if (_mutex) xSemaphoreGive(_mutex); }
};

#endif
