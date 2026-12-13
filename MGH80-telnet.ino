
/*
 * 
 *    Telnet to serial bridge for MGH80 and other serial interfaced SBC's
 *    
 *    By Mark Phillips, NI2O. (C) 12/2026
 *    
 *    Released under GNU Level 3 license
 *    
 */
#include <ESP8266WiFi.h>
#include <SoftwareSerial.h>
#include <ArduinoOTA.h>

// ---- Configuration ----
const char*    WIFI_SSID       = "WiFi-SSID";
const char*    WIFI_PASS       = "WiFi-Password";
const char*    HOSTNAME        = "MGH80-SBC";
const uint32_t SERIAL_BAUD     = 9600;                    // MGH80 link (hardware UART0, GPIO13/15 - D7/8)
const uint32_t USB_BAUD        = 9600;                    // USB side (SoftwareSerial, GPIO3/GPIO1)
const uint16_t TELNET_PORT     = 23;
const uint32_t IDLE_TIMEOUT_MS = 5UL * 60UL * 1000UL;     // 5 minutes with no user data
const uint8_t  RESET_PIN       = 14;                      // D5 -> transistor gate/base (active HIGH)
const uint16_t RESET_PULSE_MS  = 250;
// -----------------------

WiFiServer     server(TELNET_PORT);
WiFiClient     client;
SoftwareSerial usb(3, 1);                                 // RX = GPIO3, TX = GPIO1 (USB chip)
uint8_t        buf[64];
uint32_t       lastActivity  = 0;
bool           sessionActive = false;

enum { ST_DATA, ST_IAC, ST_OPT, ST_SB, ST_SB_IAC } tstate = ST_DATA;

const char* BANNER_TITLE = "MGH80 SBC 7.3728MHz";
const char* BANNER_OWNER = "Mark Phillips, NI2O"; 

void sendBanner(Stream &out) {
  out.print("\r\n");
  out.print("===============================================\r\n");
  out.print("  Welcome to the ");   out.print(BANNER_TITLE);  out.print("\r\n");
  out.print("  Operated by ");      out.print(BANNER_OWNER);  out.print("\r\n");
  out.print("  https://ni2o.ampr.org/MGH80"); out.print("\r\n");
  out.print("===============================================\r\n");
  out.print("  Host   : ");         out.print(HOSTNAME);      out.print("\r\n");
  out.print("  Serial : ");         out.print(SERIAL_BAUD);   out.print(" baud\r\n");
  out.print("  Idle   : ");         out.print(IDLE_TIMEOUT_MS / 60000UL);
  out.print(" min timeout\r\n");
  out.print("  Menu   : Press 'M'\r\n");
  out.print("  Note   : The SBC is reset when you disconnect\r\n");
  out.print("===============================================\r\n\r\n");
}

void resetSBC() {
  digitalWrite(RESET_PIN, HIGH);
  delay(RESET_PULSE_MS);
  digitalWrite(RESET_PIN, LOW);
}

bool telnetFilter(uint8_t b) {
  switch (tstate) {
    case ST_DATA:
      if (b == 255) { tstate = ST_IAC; return false; }
      return true;
    case ST_IAC:
      if (b == 255) { tstate = ST_DATA; return true; }
      if (b == 250) { tstate = ST_SB; return false; }
      if (b >= 251 && b <= 254) { tstate = ST_OPT; return false; }
      tstate = ST_DATA; return false;
    case ST_OPT:    tstate = ST_DATA; return false;
    case ST_SB:     if (b == 255) tstate = ST_SB_IAC; return false;
    case ST_SB_IAC: tstate = (b == 240) ? ST_DATA : ST_SB; return false;
  }
  return false;
}

void endSession() {
  if (client) client.stop();
  if (sessionActive) {
    sessionActive = false;
    delay(1000);
    resetSBC();
  }
}


void setup() {
  pinMode(RESET_PIN, OUTPUT);
  digitalWrite(RESET_PIN, LOW);

  Serial.setRxBufferSize(1024);          // absorb MGH output while USB bit-bangs bytes out
  Serial.begin(SERIAL_BAUD);
  Serial.swap();                         // UART0 -> GPIO13 (RX, D7) / GPIO15 (TX, D8)

  usb.begin(USB_BAUD);                   // USB serial via SoftwareSerial on GPIO3/GPIO1
  sendBanner(usb);

  WiFi.mode(WIFI_STA);
  WiFi.hostname(HOSTNAME);
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  while (WiFi.status() != WL_CONNECTED) delay(250);

  server.begin();
  server.setNoDelay(true);

  ArduinoOTA.setHostname(HOSTNAME);
  ArduinoOTA.setPassword("12345678");
  ArduinoOTA.begin();
}

void loop() {
  ArduinoOTA.handle();

  if (WiFi.status() != WL_CONNECTED) {
    endSession();
    WiFi.reconnect();
    delay(1000);
    return;
  }

  if (server.hasClient()) {
    WiFiClient incoming = server.accept();
    if (client && client.connected()) {
      incoming.println("Busy: another session is active.");
      incoming.stop();
    } else {
      client = incoming;
      client.setNoDelay(true);
      tstate        = ST_DATA;
      lastActivity  = millis();
      sessionActive = true;
      const uint8_t neg[] = {255,251,1, 255,251,3, 255,253,3};
      client.write(neg, sizeof(neg));
      sendBanner(client);
    }
   }

  bool live = client && client.connected();

  // Telnet -> MGH80 (only real data counts as activity)
  if (live) {
    int n = client.available();
    while (n-- > 0) {
      int c = client.read();
      if (c < 0) break;
      if (telnetFilter((uint8_t)c)) {
        Serial.write((uint8_t)c);
        lastActivity = millis();
      }
    }
  }

  // USB -> MGH80 (also counts as activity)
  while (usb.available()) {
    Serial.write((uint8_t)usb.read());
    lastActivity = millis();
  }

  // MGH80 -> telnet (if connected) and USB (always)
  size_t len = 0;
  while (Serial.available() && len < sizeof(buf)) buf[len++] = Serial.read();
  if (len) {
    if (live) client.write(buf, len);
    usb.write(buf, len);
  }

  if (live) {
    if (millis() - lastActivity >= IDLE_TIMEOUT_MS) {
      client.print("\r\n*** Idle timeout: session closed, resetting SBC ***\r\n");
      client.flush();
      endSession();
    }
  } else {
    endSession();
  }
}
