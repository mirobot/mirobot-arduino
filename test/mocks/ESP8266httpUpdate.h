#pragma once
#define HTTP_UPDATE_OK 1
struct WiFiClient {};
struct MockUpdate {
  void rebootOnUpdate(bool){}
  int update(WiFiClient &, const char *, const char *){ return HTTP_UPDATE_OK; }
  int updateFS(WiFiClient &, const char *, const char *){ return HTTP_UPDATE_OK; }
  const char *getLastErrorString(){ return ""; }
};
extern MockUpdate ESPhttpUpdate;
struct Ticker {};
struct MockWiFi { unsigned int localIP(){ return 0; } void softAPmacAddress(uint8_t *mac){ memset(mac, 0, 6); } };
extern MockWiFi WiFi;
