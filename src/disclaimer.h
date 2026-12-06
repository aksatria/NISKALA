#ifndef DISCLAIMER_H
#define DISCLAIMER_H

#include <Arduino.h>
#include "tft_compat.h"

inline void drawDisclaimerScreen(TFT_eSPI &tft, const char* fwVersion) {
  (void)fwVersion;
  tft.fillScreen(TFT_BLACK);

  tft.fillRect(0, 0, 240, 30, TFT_RED);
  tft.setTextDatum(MC_DATUM);
  tft.setTextFont(4);
  tft.setTextColor(TFT_WHITE, TFT_RED);
  tft.drawString("PERINGATAN", 120, 15);
  tft.setTextDatum(TL_DATUM);

  tft.setTextFont(2);
  tft.setTextColor(TFT_YELLOW, TFT_BLACK);
  tft.setCursor(8, 36);
  tft.println("Alat ini HANYA untuk");
  tft.setCursor(8, 51);
  tft.println("edukasi & audit keamanan.");

  tft.setTextColor(TFT_GREEN, TFT_BLACK);
  tft.setCursor(8, 70);
  tft.println("Gunakan pada jaringan");
  tft.setCursor(8, 85);
  tft.println("MILIK SENDIRI atau yang");
  tft.setCursor(8, 100);
  tft.println("Anda punya IZIN.");

  tft.drawFastHLine(0, 116, 240, TFT_DARKGREY);
  tft.fillRect(0, 117, 240, 18, TFT_MAROON);
  tft.setTextDatum(MC_DATUM);
  tft.setTextFont(2);
  tft.setTextColor(TFT_WHITE, TFT_MAROON);
  tft.drawString("TEKAN = LANJUT", 120, 126);
  tft.setTextDatum(TL_DATUM);
}

inline void drawLegalDetailScreen(TFT_eSPI &tft) {
  tft.fillScreen(TFT_BLACK);

  tft.fillRect(0, 0, 240, 30, TFT_ORANGE);
  tft.setTextDatum(MC_DATUM);
  tft.setTextFont(4);
  tft.setTextColor(TFT_BLACK, TFT_ORANGE);
  tft.drawString("DILARANG", 120, 15);
  tft.setTextDatum(TL_DATUM);

  tft.setTextFont(2);
  tft.setTextColor(TFT_RED, TFT_BLACK);
  tft.setCursor(8, 36);
  tft.println("Menyerang WiFi milik");
  tft.setCursor(8, 51);
  tft.println("orang lain tanpa izin");
  tft.setCursor(8, 66);
  tft.println("pemilik.");

  tft.setTextColor(TFT_YELLOW, TFT_BLACK);
  tft.setCursor(8, 88);
  tft.println("Pelanggaran dapat");
  tft.setCursor(8, 103);
  tft.println("diproses secara hukum.");

  tft.drawFastHLine(0, 116, 240, TFT_DARKGREY);
  tft.fillRect(0, 117, 240, 18, TFT_MAROON);
  tft.setTextDatum(MC_DATUM);
  tft.setTextFont(2);
  tft.setTextColor(TFT_WHITE, TFT_MAROON);
  tft.drawString("TEKAN = KONFIRMASI", 120, 126);
  tft.setTextDatum(TL_DATUM);
}

inline void drawConfirmationScreen(TFT_eSPI &tft) {
  tft.fillScreen(TFT_BLACK);

  tft.fillRect(0, 0, 240, 30, TFT_DARKGREEN);
  tft.setTextDatum(MC_DATUM);
  tft.setTextFont(4);
  tft.setTextColor(TFT_WHITE, TFT_DARKGREEN);
  tft.drawString("SETUJU?", 120, 15);
  tft.setTextDatum(TL_DATUM);

  tft.setTextFont(2);
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  tft.setCursor(8, 40);
  tft.println("Saya berwenang atas");
  tft.setCursor(8, 58);
  tft.println("target ini dan siap");
  tft.setCursor(8, 76);
  tft.println("bertanggung jawab.");

  tft.setTextColor(TFT_GREEN, TFT_BLACK);
  tft.setCursor(8, 100);
  tft.println("Etika > Skill");

  tft.drawFastHLine(0, 116, 240, TFT_DARKGREY);
  tft.fillRect(0, 117, 240, 18, TFT_DARKGREEN);
  tft.setTextDatum(MC_DATUM);
  tft.setTextFont(2);
  tft.setTextColor(TFT_WHITE, TFT_DARKGREEN);
  tft.drawString("ATAS=BATAL BAWAH=YA", 120, 126);
  tft.setTextDatum(TL_DATUM);
}

#endif