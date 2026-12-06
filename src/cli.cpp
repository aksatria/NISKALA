#include "cli.h"
#include "state_machine.h"
#include "ui_helpers.h"
#include "attack_engine.h"
#include "web_remote.h"
#include "bt_spam.h"
#include "ble_scan.h"
#include "cloud.h"
#include "recon.h"
#include "macro.h"
#include "telemetry.h"
#include "wifi_state.h"
#include "allowlist.h"
#include "client_monitor.h"
#include "ui_screens.h"
#include "config_store.h"
#include "wardriving.h"
#include "wigle_upload.h"
#include "target_store.h"
#include "pmkid.h"
#include "script_runner.h"
extern String g_lang;
#include "packet_monitor.h"
#include <LittleFS.h>

static String cliBuf = "";
int hexNibble(char c) {
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'a' && c <= 'f') return c - 'a' + 10;
  if (c >= 'A' && c <= 'F') return c - 'A' + 10;
  return -1;
}

int hexToBytes(const char* hex, uint8_t* out, int maxLen) {
  int len = strlen(hex);
  if (len <= 0 || (len % 2) != 0) return -1;
  int n = len / 2;
  if (n > maxLen) n = maxLen;
  for (int i = 0; i < n; i++) {
    int hi = hexNibble(hex[i * 2]);
    int lo = hexNibble(hex[i * 2 + 1]);
    if (hi < 0 || lo < 0) return -1;
    out[i] = (uint8_t)((hi << 4) | lo);
  }
  return n;
}

bool macFromString(const char* s, uint8_t mac[6]) {
  char tmp[13];
  int j = 0;
  for (int i = 0; s[i] && j < 12; i++) {
    if (s[i] == ':' || s[i] == '-' || s[i] == ' ') continue;
    tmp[j++] = s[i];
  }
  if (j != 12) return false;
  tmp[12] = 0;
  for (int i = 0; i < 6; i++) {
    int hi = hexNibble(tmp[i * 2]);
    int lo = hexNibble(tmp[i * 2 + 1]);
    if (hi < 0 || lo < 0) return false;
    mac[i] = (uint8_t)((hi << 4) | lo);
  }
  return true;
}

bool apWifiAdd(String ssid, String pass);
String apWifiFindPassword(String ssid);
void apWifiList();
bool apWifiDelete(int idx);

void cliPrintHelp() {
  if (g_lang == "en") {
    Serial.println("NISKALA CLI");
    Serial.println("  help | status | log | scan | stop");
    Serial.println("  web [stop]   start/stop Web Remote");
    Serial.println("  beacon | probe | karma | global | blespam | blescan");
    Serial.println("  deauth <AA:BB:CC:DD:EE:FF>");
    Serial.println("  ble-raw <hex> | ble-ibeacon [m n] | ble-eddy");
    Serial.println("  config get | config set <ssid|pass|url|tpl> <value>");
    Serial.println("  apwifi add <SSID> <PASS> | list | del <idx>");
    Serial.println("  preset aggressive|normal|stealth");
    Serial.println("  target add <name> <MAC> [ch] | list | del <idx> | deauth <idx|name>");
    Serial.println("  pmkid <AA:BB:CC:DD:EE:FF> | stop | export   PMKID capture + hashcat export");
    Serial.println("  eapol <AA:BB:CC:DD:EE:FF> | stop   EAPOL capture + pcap export");
    Serial.println("  script \"<action>:<ms>,<action>:<ms>\"  (beacon|global|probe|karma|blespam|eapol|pmkid)");
    Serial.println("  pm [clear]   show/clear deauth detection log (packet monitor)");
    Serial.println("  lang id | lang en");
  Serial.println("  wardriving [stop]   mulai/hentikan Wardriving Web Remote");
  Serial.println("  wigle <file.csv>    upload CSV tersimpan ke WiGLE.net");
    Serial.println("  files               list saved CSV/PCAP/hash files");
    Serial.println("  reboot");
    return;
  }
  Serial.println("NISKALA CLI");
  Serial.println("  help | status | log | scan | stop");
  Serial.println("  web [stop]   mulai atau hentikan Web Remote");
  Serial.println("  beacon | probe | karma | global | blespam | blescan");
  Serial.println("  deauth <AA:BB:CC:DD:EE:FF>");
  Serial.println("  ble-raw <hex> | ble-ibeacon [m n] | ble-eddy");
  Serial.println("  config get | config set <ssid|pass|url|tpl> <nilai>");
  Serial.println("  apwifi add <SSID> <PASS> | list | del <idx>");
  Serial.println("  preset aggressive|normal|stealth");
  Serial.println("  target add <name> <MAC> [ch] | list | del <idx> | deauth <idx|name>");
  Serial.println("  pmkid <AA:BB:CC:DD:EE:FF> | stop | export   tangkap PMKID + export hashcat");
  Serial.println("  eapol <AA:BB:CC:DD:EE:FF> | stop   tangkap EAPOL + export pcap");
  Serial.println("  script \"<aksi>:<ms>,<aksi>:<ms>\"  (beacon|global|probe|karma|blespam|eapol|pmkid)");
  Serial.println("  pm [clear]   tampilkan/hapus log deteksi deauth (packet monitor)");
  Serial.println("  lang id | lang en");
  Serial.println("  wardriving [stop]   mulai/hentikan Wardriving Web Remote");
  Serial.println("  wigle <file.csv>    upload CSV tersimpan ke WiGLE.net");
  Serial.println("  files               daftar file CSV/PCAP/hash tersimpan di LittleFS");
  Serial.println("  reboot");
}

void processCliCommand(String line) {
  line.trim();
  if (line.length() == 0) return;

  int sp = line.indexOf(' ');
  String cmd = (sp > 0) ? line.substring(0, sp) : line;
  String arg = (sp > 0) ? line.substring(sp + 1) : "";
  cmd.toLowerCase();

  if (cmd == "help") { cliPrintHelp(); }
  else if (cmd == "status") {
    Serial.println(buildSystemStatusLine());
  }
  else if (cmd == "log" || cmd == "events") {
    Serial.println(dumpEventLog());
  }
  else if (cmd == "scan") {
    esp_wifi_set_promiscuous(false);
    radioSetMode(RADIO_STA);
    WiFi.scanDelete();
    delay(30);
    int n = WiFi.scanNetworks(false, true);
    // Scan bisa gagal (-1/-2) bila radio masih dipakai modul lain; coba ulang.
    for (int retry = 0; n < 0 && retry < 3; retry++) {
      delay(200);
      WiFi.scanDelete();
      n = WiFi.scanNetworks(false, true);
    }
    Serial.printf("[SCAN] %d AP\n", n);
    for (int i = 0; i < n && i < 20; i++) {
      Serial.printf("  %2d  ch=%2d  rssi=%4d  %s  %s\n", i,
        WiFi.channel(i), WiFi.RSSI(i), WiFi.BSSIDstr(i).c_str(), WiFi.SSID(i).c_str());
    }
    WiFi.scanDelete();
  }
  else if (cmd == "stop") {
    if (isWebRemoteRunning) {
      stopAttacksKeepWebRemote();
      stopWebRemote();
    } else {
      stopAllAttacks();
    }
    currentState = MAIN_MENU;
    drawMainMenu();
    Serial.println("[CLI] Semua modul berhenti");
  }
  else if (cmd == "web" || cmd == "remote") {
    arg.trim();
    arg.toLowerCase();
    if (arg == "stop") {
      if (isWebRemoteRunning) {
        stopAttacksKeepWebRemote();
        stopWebRemote();
      } else {
        stopAllAttacks();
      }
      currentState = MAIN_MENU;
      drawMainMenu();
      Serial.println("[CLI] Web Remote berhenti");
    } else if (isWebRemoteRunning) {
      currentState = WEB_REMOTE;
      drawWebRemoteScreen();
      Serial.println("[CLI] Web Remote sudah aktif di http://192.168.4.1/rc");
    } else {
      stopAllAttacks();
      currentState = WEB_REMOTE;
      startWebRemote();
      Serial.println("[CLI] Web Remote aktif di http://192.168.4.1/rc");
      logEvent("CLI web remote ON");
    }
  }
  else if (cmd == "beacon") {
    stopAllAttacks();
    currentState = BEACON_SPAM; startBeaconSpam(); drawBeaconSpam(0);
    Serial.println("[CLI] Beacon spam ON");
    logEvent("CLI beacon ON");
  }
  else if (cmd == "probe") {
    stopAllAttacks();
    currentState = PROBE_SNIFF; startProbeSniffer(); drawProbeSniff(0);
    Serial.println("[CLI] Probe sniff ON");
    logEvent("CLI probe ON");
  }
  else if (cmd == "karma") {
    stopAllAttacks();
    currentState = KARMA_SCAN; startKarmaScan(); drawKarmaScan(0);
    Serial.println("[CLI] Karma ON");
    logEvent("CLI karma ON");
  }
  else if (cmd == "global") {
    stopAllAttacks();
    currentState = GLOBAL_DEAUTH; startGlobalDeauth(); drawGlobalDeauth(0);
    Serial.println("[CLI] Global deauth ON");
    logEvent("CLI global deauth ON");
  }
  else if (cmd == "blespam") {
    stopAllAttacks();
    btStopFixed();
    currentState = BT_SPAM; startBTSpam(); drawBTSpam(0);
    Serial.println("[CLI] BLE spam ON");
    logEvent("CLI blespam ON");
  }
  else if (cmd == "blescan") {
    stopAllAttacks();
    currentState = BLE_SCAN; startBLEScan();
    Serial.println("[CLI] BLE scan ON");
    logEvent("CLI blescan ON");
  }
  else if (cmd == "deauth") {
    uint8_t mac[6];
    if (!macFromString(arg.c_str(), mac)) {
      Serial.println("[CLI] MAC tidak valid. Contoh: deauth AA:BB:CC:DD:EE:FF");
      return;
    }
    memcpy(g_targetBSSID, mac, 6);
    g_targetChannel = 1;
    targetSSID = "CLI_Target";
    radioSetMode(RADIO_STA);
    int n = WiFi.scanNetworks(false, true);
    for (int i = 0; i < n; i++) {
      if (memcmp(WiFi.BSSID(i), mac, 6) == 0) {
        g_targetChannel = WiFi.channel(i);
        targetSSID = WiFi.SSID(i);
        break;
      }
    }
    WiFi.scanDelete();
    stopAllAttacks();
    currentState = DEAUTH_MENU;
    startDeauthEngine();
    drawDeauthMenu();
    Serial.printf("[CLI] Deauth target %02X:%02X:%02X:%02X:%02X:%02X ch=%d\n",
      mac[0], mac[1], mac[2], mac[3], mac[4], mac[5], g_targetChannel);
    logEvent("CLI deauth %s", targetSSID.c_str());
  }
  else if (cmd == "pmkid") {
    arg.trim();
    arg.toLowerCase();
    if (arg == "stop") {
      if (isPmkidRunning) {
        stopPmkidCapture();
        currentState = MAIN_MENU;
        drawMainMenu();
        Serial.println("[PMKID] Capture berhenti");
      } else {
        Serial.println("[PMKID] Tidak berjalan");
      }
      return;
    }
    if (arg == "export") {
      Serial.println(buildPmkidHashcat16800());
      Serial.println(buildPmkidHashcat22000());
      return;
    }
    uint8_t mac[6];
    if (!macFromString(arg.c_str(), mac)) {
      Serial.println("[PMKID] MAC tidak valid. Contoh: pmkid AA:BB:CC:DD:EE:FF | stop | export");
      return;
    }
    memcpy(g_targetBSSID, mac, 6);
    g_targetChannel = 1;
    targetSSID = "CLI_PMKID";
    esp_wifi_set_promiscuous(false);
    radioSetMode(RADIO_STA);
    WiFi.scanDelete();
    delay(30);
    int n = WiFi.scanNetworks(false, true);
    for (int retry = 0; n < 0 && retry < 3; retry++) {
      delay(200);
      WiFi.scanDelete();
      n = WiFi.scanNetworks(false, true);
    }
    for (int i = 0; i < n; i++) {
      if (memcmp(WiFi.BSSID(i), mac, 6) == 0) {
        g_targetChannel = WiFi.channel(i);
        targetSSID = WiFi.SSID(i);
        break;
      }
    }
    WiFi.scanDelete();
    stopAllAttacks();
    currentState = PMKID_CAPTURE_RUNNING;
    startPmkidCapture();
    Serial.printf("[PMKID] Target %02X:%02X:%02X:%02X:%02X:%02X ch=%d\n",
      mac[0], mac[1], mac[2], mac[3], mac[4], mac[5], g_targetChannel);
    logEvent("CLI pmkid %s", targetSSID.c_str());
  }
  else if (cmd == "eapol") {
    arg.trim();
    arg.toLowerCase();
    if (arg == "stop") {
      if (isEapolRunning) {
        stopEapolCapture();
        currentState = MAIN_MENU;
        drawMainMenu();
        Serial.println("[EAPOL] Capture berhenti");
      } else {
        Serial.println("[EAPOL] Tidak berjalan");
      }
      return;
    }
    uint8_t mac[6];
    if (!macFromString(arg.c_str(), mac)) {
      Serial.println("[EAPOL] MAC tidak valid. Contoh: eapol AA:BB:CC:DD:EE:FF | stop");
      return;
    }
    memcpy(g_targetBSSID, mac, 6);
    g_targetChannel = 1;
    targetSSID = "CLI_EAPOL";
    esp_wifi_set_promiscuous(false);
    radioSetMode(RADIO_STA);
    WiFi.scanDelete();
    delay(30);
    int n = WiFi.scanNetworks(false, true);
    for (int retry = 0; n < 0 && retry < 3; retry++) {
      delay(200);
      WiFi.scanDelete();
      n = WiFi.scanNetworks(false, true);
    }
    for (int i = 0; i < n; i++) {
      if (memcmp(WiFi.BSSID(i), mac, 6) == 0) {
        g_targetChannel = WiFi.channel(i);
        targetSSID = WiFi.SSID(i);
        break;
      }
    }
    WiFi.scanDelete();
    stopAllAttacks();
    currentState = EAPOL_CAPTURE_RUNNING;
    startEapolCapture();
    Serial.printf("[EAPOL] Target %02X:%02X:%02X:%02X:%02X:%02X ch=%d\n",
      mac[0], mac[1], mac[2], mac[3], mac[4], mac[5], g_targetChannel);
    logEvent("CLI eapol %s", targetSSID.c_str());
  }
  else if (cmd == "client") {
    uint8_t mac[6];
    if (!macFromString(arg.c_str(), mac)) {
      Serial.println("[CLI] MAC tidak valid. Contoh: client AA:BB:CC:DD:EE:FF");
      return;
    }
    memcpy(g_targetBSSID, mac, 6);
    g_targetChannel = 1;
    targetSSID = "CLI_Client";
    radioSetMode(RADIO_STA);
    int n = WiFi.scanNetworks(false, true);
    for (int i = 0; i < n; i++) {
      if (memcmp(WiFi.BSSID(i), mac, 6) == 0) {
        g_targetChannel = WiFi.channel(i);
        targetSSID = WiFi.SSID(i);
        break;
      }
    }
    WiFi.scanDelete();
    stopAllAttacks();
    currentState = CLIENT_MONITOR_RUNNING;
    startClientMonitor();
    drawClientMonitor();
    Serial.printf("[CLI] Client monitor %02X:%02X:%02X:%02X:%02X:%02X ch=%d\\n",
      mac[0], mac[1], mac[2], mac[3], mac[4], mac[5], g_targetChannel);
  }
  else if (cmd == "ble-raw") {
    uint8_t buf[31];
    int n = hexToBytes(arg.c_str(), buf, 31);
    if (n <= 0) { Serial.println("[CLI] hex tidak valid / kosong"); return; }
    stopAllAttacks();
    radioSetMode(RADIO_OFF);
    if (btStartFixed(buf, n)) {
      isBTSpamRunning = true;
      currentState = BT_SPAM;
      drawBTSpam(0);
      Serial.printf("[CLI] BLE raw advertise %d bytes\n", n);
    } else {
      Serial.println("[CLI] Gagal mulai BLE raw");
    }
  }
  else if (cmd == "ble-ibeacon") {
    int sp2 = arg.indexOf(' ');
    int major = 1;
    int minor = 2;
    if (sp2 > 0) {
      major = arg.substring(0, sp2).toInt();
      minor = arg.substring(sp2 + 1).toInt();
    } else if (arg.length() > 0) {
      major = arg.toInt();
    }
    stopAllAttacks();
    radioSetMode(RADIO_OFF);
    if (btStartIBeacon(IBEACON_DEFAULT_UUID, (uint16_t)major, (uint16_t)minor, -59)) {
      isBTSpamRunning = true;
      currentState = BT_SPAM;
      drawBTSpam(0);
      Serial.printf("[CLI] iBeacon major=%d minor=%d\n", major, minor);
    } else {
      Serial.println("[CLI] Gagal mulai iBeacon");
    }
  }
  else if (cmd == "ble-eddy") {
    stopAllAttacks();
    radioSetMode(RADIO_OFF);
    if (btStartEddystone(EDDYSTONE_NS, EDDYSTONE_INST, -59)) {
      isBTSpamRunning = true;
      currentState = BT_SPAM;
      drawBTSpam(0);
      Serial.println("[CLI] Eddystone-UID ON");
    } else {
      Serial.println("[CLI] Gagal mulai Eddystone");
    }
  }
  else if (cmd == "config") {
    if (arg.length() == 0 || arg == "get") {
      Serial.printf("SSID : %s\n", cfg_wifi_ssid.c_str());
      Serial.printf("PASS : %s\n", cfg_wifi_pass.c_str());
      Serial.printf("URL  : %s\n", cfg_server_url.c_str());
      Serial.printf("TPL  : %s\n", cfg_template_url.c_str());
      Serial.printf("burst deauth=%d auth=%d hop=%d beacon=%d reason=%d\n",
        cfg_deauth_burst, cfg_auth_burst, cfg_hop_interval_ms, cfg_beacon_hop_ms, cfg_deauth_reason);
    } else {
      int s1 = arg.indexOf(' ');
      if (s1 > 0) {
        String k = arg.substring(0, s1);
        String v = arg.substring(s1 + 1);
        k.toLowerCase();
        if (k == "ssid") cfg_wifi_ssid = v;
        else if (k == "pass") cfg_wifi_pass = v;
        else if (k == "url") cfg_server_url = v;
        else if (k == "tpl") cfg_template_url = v;
        else { Serial.println("[CLI] key tidak dikenal"); return; }
        saveConfig();
        Serial.printf("[CLI] %s = %s (tersimpan)\n", k.c_str(), v.c_str());
      } else {
        Serial.println("[CLI] Gunakan: config set <ssid|pass|url|tpl> <nilai>");
      }
    }
  }
  else if (cmd == "preset") {
    arg.trim();
    if (applyAttackPreset(arg)) {
      Serial.printf("[PRESET] %s diterapkan: deauth=%d auth=%d hop=%d beacon=%d reason=%d\n",
        arg.c_str(), cfg_deauth_burst, cfg_auth_burst, cfg_hop_interval_ms, cfg_beacon_hop_ms, cfg_deauth_reason);
      logEvent("preset %s", arg.c_str());
    } else {
      Serial.println("[PRESET] Pilihan tidak dikenal. Gunakan: aggressive | normal | stealth");
    }
  }
  else if (cmd == "wigle") {
    arg.trim();
    if (arg.length() == 0) { Serial.println("[WIGLE] Gunakan: wigle <file.csv>"); return; }
    String path = (arg[0] == '/') ? arg : "/" + arg;
    Serial.printf("[WIGLE] Menghubungkan WiFi %s...\n", cfg_wifi_ssid.c_str());
    WiFi.mode(WIFI_AP_STA);
    WiFi.begin(cfg_wifi_ssid.c_str(), cfg_wifi_pass.c_str());
    unsigned long t = millis();
    while (WiFi.status() != WL_CONNECTED && millis() - t < 15000) delay(100);
    if (WiFi.status() != WL_CONNECTED) {
      Serial.println("[WIGLE] Gagal konek WiFi (periksa config ssid/pass)");
      return;
    }
    bool ok = wigleUploadFile(path);
    Serial.println(ok ? "[WIGLE] Upload sukses" : "[WIGLE] Upload gagal");
  }
  else if (cmd == "files" || cmd == "ls") {
    auto dir = LittleFS.open("/");
    int count = 0;
    if (dir) {
      auto f = dir.openNextFile();
      while (f) {
        String name = String(f.name());
        if (name.startsWith("/")) name = name.substring(1);
        if (name.endsWith(".csv") || name.endsWith(".pcap") ||
            name.endsWith(".16800") || name.endsWith(".22000")) {
          Serial.printf("  %s  (%u bytes)\n", name.c_str(), (unsigned)f.size());
          count++;
        }
        f = dir.openNextFile();
      }
    }
    if (count == 0) Serial.println("[FILES] Tidak ada file capture (CSV/PCAP/hash).");
  }
  else if (cmd == "wardriving") {
    arg.trim(); arg.toLowerCase();
    if (arg == "stop") {
      wardrivingStop();
      Serial.println("[WARD] Wardriving berhenti");
    } else {
      if (!isWardrivingRunning) {
        stopAllAttacks();
        stopWebRemote();
      }
      wardrivingStart();
      Serial.println("[WARD] Wardriving aktif di http://192.168.4.1/");
    }
  }
  else if (cmd == "lang") {
    arg.trim();
    arg.toLowerCase();
    if (arg == "id" || arg == "en") {
      g_lang = arg;
      Serial.printf("[LANG] Bahasa: %s\n", g_lang.c_str());
    } else {
      Serial.println("[LANG] Gunakan: lang id | lang en");
    }
  }
  else if (cmd == "script") {
    runAttackScript(arg);
  }
  else if (cmd == "target") {
    arg.trim();
    int s = arg.indexOf(' ');
    String sub = (s > 0) ? arg.substring(0, s) : arg;
    String rest = (s > 0) ? arg.substring(s + 1) : "";
    sub.toLowerCase();

    if (sub == "list") {
      targetList();
    } else if (sub == "add") {
      rest.trim();
      int s1 = rest.indexOf(' ');
      if (s1 <= 0) { Serial.println("[TARGET] Gunakan: target add <name> <MAC> [ch]"); return; }
      String name = rest.substring(0, s1);
      String rest2 = rest.substring(s1 + 1);
      rest2.trim();
      int s2 = rest2.indexOf(' ');
      String macStr = (s2 > 0) ? rest2.substring(0, s2) : rest2;
      String chStr = (s2 > 0) ? rest2.substring(s2 + 1) : "";
      uint8_t mac[6];
      if (!macFromString(macStr.c_str(), mac)) { Serial.println("[TARGET] MAC tidak valid"); return; }
      uint8_t ch = (chStr.length() > 0) ? (uint8_t)chStr.toInt() : 1;
      if (targetAdd(name.c_str(), mac, ch)) {
        Serial.printf("[TARGET] Tersimpan: %s ch=%d\n", name.c_str(), ch);
        logEvent("target add %s", name.c_str());
      } else {
        Serial.println("[TARGET] Gagal simpan (penuh/argumen kosong)");
      }
    } else if (sub == "del" || sub == "delete") {
      if (targetDelete(rest.toInt())) Serial.println("[TARGET] Dihapus");
      else Serial.println("[TARGET] Index tidak valid");
    } else if (sub == "deauth" || sub == "attack") {
      rest.trim();
      SavedTarget t;
      bool found = false;
      if (rest.length() > 0 && (rest[0] >= '0' && rest[0] <= '9')) {
        targetStoreLoad();
        int idx = rest.toInt();
        if (idx >= 0 && idx < g_savedTargetCount) { t = g_savedTargets[idx]; found = true; }
      } else {
        found = targetFindByName(rest.c_str(), &t);
      }
      if (!found) { Serial.println("[TARGET] Target tidak ditemukan"); return; }
      memcpy(g_targetBSSID, t.mac, 6);
      g_targetChannel = t.channel;
      targetSSID = String(t.name);
      stopAllAttacks();
      currentState = DEAUTH_MENU;
      startDeauthEngine();
      drawDeauthMenu();
      Serial.printf("[TARGET] Deauth %s ch=%d\n", t.name, t.channel);
      logEvent("target deauth %s", t.name);
    } else {
      Serial.println("[TARGET] Gunakan: add <name> <MAC> [ch] | list | del <idx> | deauth <idx|name>");
    }
  }
  else if (cmd == "allow") {
    arg.trim();
    int s = arg.indexOf(' ');
    String sub = (s > 0) ? arg.substring(0, s) : arg;
    String rest = (s > 0) ? arg.substring(s + 1) : "";
    sub.toLowerCase();
    if (sub == "add" || sub == "set") {
      uint8_t mac[6];
      if (macFromString(rest.c_str(), mac)) {
        if (allowlistAdd(mac)) Serial.println("[ALLOW] Ditambahkan");
        else Serial.println("[ALLOW] Gagal/penuh");
      } else {
        Serial.println("[ALLOW] MAC tidak valid");
      }
    } else if (sub == "list") {
      allowlistPrint();
    } else if (sub == "del" || sub == "delete") {
      if (allowlistDelete(rest.toInt())) Serial.println("[ALLOW] Dihapus");
      else Serial.println("[ALLOW] Index tidak valid");
    } else {
      Serial.println("[ALLOW] allow add <MAC> | list | del <idx>");
    }
  }
  else if (cmd == "apwifi") {
    arg.trim();
    int s = arg.indexOf(' ');
    String sub = (s > 0) ? arg.substring(0, s) : arg;
    String rest = (s > 0) ? arg.substring(s + 1) : "";
    sub.toLowerCase();
    if (sub == "add" || sub == "set") {
      rest.trim();
      int s2 = rest.indexOf(' ');
      if (s2 > 0) {
        String ssid = rest.substring(0, s2);
        String pass = rest.substring(s2 + 1);
        pass.trim();
        if (apWifiAdd(ssid, pass)) Serial.printf("[APWIFI] Tersimpan: %s\n", ssid.c_str());
        else Serial.println("[APWIFI] Gagal simpan (penuh/argumen kosong).");
      } else {
        Serial.println("[APWIFI] Gunakan: apwifi add <SSID> <PASS>");
      }
    } else if (sub == "list") {
      apWifiList();
    } else if (sub == "del" || sub == "delete") {
      int idx = rest.toInt();
      if (apWifiDelete(idx)) Serial.printf("[APWIFI] Index %d dihapus\n", idx);
      else Serial.println("[APWIFI] Index tidak valid");
    } else {
      Serial.println("[APWIFI] Gunakan: add <SSID> <PASS> | list | del <index>");
    }
  }
  else if (cmd == "sync" || cmd == "cloudsync") {
    Serial.println("[CLI] Mulai Cloud Sync...");
    startCloudSync();
  }
  else if (cmd == "pm" || cmd == "packetmonitor") {
    arg.trim();
    arg.toLowerCase();
    if (arg == "clear") {
      packetMonitorClear();
      Serial.println("[PM] Log deauth/disassoc dibersihkan");
    } else {
      Serial.println(packetMonitorJson());
    }
  }
  else if (cmd == "export") {
    Serial.println(buildSyncJson());
  }
  else if (cmd == "reboot") {
    Serial.println("[CLI] Reboot...");
    delay(200);
    ESP.restart();
  }
  else {
    Serial.printf("[CLI] Perintah tidak dikenal: %s (ketik help)\n", line.c_str());
  }
}

void handleSerialCLI() {
  while (Serial.available()) {
    char c = Serial.read();
    if (c == '\n' || c == '\r') {
      if (cliBuf.length() > 0) {
        processCliCommand(cliBuf);
        cliBuf = "";
      }
    } else {
      if (cliBuf.length() < 127) cliBuf += c;
    }
  }
}

// ------------------------------------------------------------------
// Client Monitor (lihat klien/station terhubung ke AP target)
// ------------------------------------------------------------------
