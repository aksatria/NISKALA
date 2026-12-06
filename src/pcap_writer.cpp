#include "pcap_writer.h"

static uint16_t channelToFreq(uint8_t ch) {
  if (ch == 14) return 2484;
  if (ch >= 1 && ch <= 13) return 2407 + (uint16_t)ch * 5;
  return 2412;
}

bool PcapWriter::begin(const char* path) {
  close();
  if (!LittleFS.begin(true)) return false;
  if (LittleFS.exists(path)) LittleFS.remove(path);

  if (_mutex == NULL) _mutex = xSemaphoreCreateMutex();

  _lock();
  _file = LittleFS.open(path, "w");
  if (!_file) {
    _unlock();
    return false;
  }

  _open = true;
  _bytes = 0;
  _packets = 0;

  // PCAP global header (24 byte), little-endian, linktype = 127 (radiotap).
  uint8_t hdr[24];
  hdr[0] = 0xD4; hdr[1] = 0xC3; hdr[2] = 0xB2; hdr[3] = 0xA1; // magic 0xa1b2c3d4 LE
  hdr[4] = 2; hdr[5] = 0;   // version major
  hdr[6] = 4; hdr[7] = 0;   // version minor
  hdr[8] = 0; hdr[9] = 0; hdr[10] = 0; hdr[11] = 0;   // thiszone
  hdr[12] = 0; hdr[13] = 0; hdr[14] = 0; hdr[15] = 0; // sigfigs
  hdr[16] = 0xFF; hdr[17] = 0xFF; hdr[18] = 0x00; hdr[19] = 0x00; // snaplen 65535
  hdr[20] = 0x7F; hdr[21] = 0x00; hdr[22] = 0x00; hdr[23] = 0x00; // network 127

  _file.write(hdr, 24);
  _bytes += 24;
  _file.flush();
  _unlock();
  return true;
}

void PcapWriter::writeFrame(const uint8_t* frame, uint16_t len, int8_t rssi, uint8_t channel) {
  if (!_open || len == 0) return;

  // Radiotap header: flags(1) + channel(4) + signal(1) -> present 0x2a, len 14.
  uint8_t rt[14];
  rt[0] = 0;       // version
  rt[1] = 0;       // pad
  rt[2] = 14;      // length
  rt[3] = 0;
  rt[4] = 0x2A;    // present bits 1,3,5 (LE)
  rt[5] = 0x00;
  rt[6] = 0x00;
  rt[7] = 0x00;
  rt[8] = 0x00;    // flags: no FCS, no bad FCS
  uint16_t freq = channelToFreq(channel);
  rt[9] = freq & 0xFF;
  rt[10] = (freq >> 8) & 0xFF;
  rt[11] = 0x00;   // channel flags
  rt[12] = 0x00;
  rt[13] = (uint8_t)(int8_t)rssi; // antenna signal

  uint32_t incl = 14u + (uint32_t)len;
  if (_maxBytes && (_bytes + 16u + incl) > _maxBytes) return; // jaga kuota flash

  uint32_t us = micros();
  uint32_t ts_sec = us / 1000000UL;
  uint32_t ts_usec = us % 1000000UL;

  uint8_t ph[16];
  ph[0] = ts_sec & 0xFF; ph[1] = (ts_sec >> 8) & 0xFF; ph[2] = (ts_sec >> 16) & 0xFF; ph[3] = (ts_sec >> 24) & 0xFF;
  ph[4] = ts_usec & 0xFF; ph[5] = (ts_usec >> 8) & 0xFF; ph[6] = (ts_usec >> 16) & 0xFF; ph[7] = (ts_usec >> 24) & 0xFF;
  ph[8] = incl & 0xFF; ph[9] = (incl >> 8) & 0xFF; ph[10] = (incl >> 16) & 0xFF; ph[11] = (incl >> 24) & 0xFF;
  ph[12] = ph[8]; ph[13] = ph[9]; ph[14] = ph[10]; ph[15] = ph[11];

  _lock();
  _file.write(ph, 16);
  _file.write(rt, 14);
  _file.write(frame, len);
  _bytes += 16u + incl;
  _packets++;
  _unlock();
}

void PcapWriter::flush() {
  _lock();
  if (_open) _file.flush();
  _unlock();
}

void PcapWriter::close() {
  _lock();
  if (_open) {
    _file.flush();
    _file.close();
    _open = false;
  }
  _unlock();
}
