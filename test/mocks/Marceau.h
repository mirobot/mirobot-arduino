// Stands in for the Marceau library, so that tests can call the commands directly
#pragma once
#include "Arduino.h"
#include "EEPROM.h"
#include <map>
#include <string>
#include <vector>

namespace ArduinoJson {
  struct JsonArray {};
  struct JsonVariant {
    std::string text;
    bool missing = true;
    std::vector<JsonVariant> list;
    const char *asString(){ return missing ? NULL : text.c_str(); }
    operator const char *(){ return asString(); }
    template<class T> bool is(){ return !list.empty(); }
    template<class T> T as(){ return (T)atof(text.c_str()); }
    size_t size(){ return list.size(); }
    JsonVariant &operator[](int i){ return list[i]; }
    void operator=(const char *v){ text = v; missing = false; }
    void operator=(double v){ text = std::to_string(v); missing = false; }
  };
  struct JsonObject {
    std::map<std::string, JsonVariant> values;
    JsonVariant &operator[](const char *key){ return values[key]; }
    void set(const char *key, double v, int decimals){
      char text[40];
      snprintf(text, sizeof(text), "%.*f", decimals, v);
      values[key] = text;
    }
  };
  template<int N> struct StaticJsonBuffer {
    JsonObject object;
    JsonObject &createObject(){ return object; }
  };
}
using namespace ArduinoJson;

#define SLACK_CAL_DEFAULT 14 // as the real one does
struct MarceauSettings { char data[356]; };
typedef void (*Fn)(JsonObject &, JsonObject &);

struct MockCmd { Fn fn; bool immediate; };
extern std::map<std::string, MockCmd> &mockCmds();
extern bool mockBusy;
extern int mockWifiResets;

template<int N> struct Marceau {
  struct { bool online = false; } wifi;
  struct { char ap_pass[65] = ""; char ap_ssid[33] = ""; } settings;
  void addCmd(const char *name, Fn fn, bool immediate){
    if(!mockCmds().count(name) && mockCmds().size() >= N){ printf("Too many commands for Marceau<%d>\n", N); exit(1); }
    mockCmds()[name] = {fn, immediate};
  }
  void cmdComplete(){ mockBusy = false; }
  int reserved = 0;
  void reserveDeviceSettings(uint16_t bytes){ reserved = bytes; }
  // Like the real one, this resets its own settings if they're from an older version
  void begin(){
    EEPROM.begin(2 + sizeof(MarceauSettings) + reserved);
    if(EEPROM.read(2) == 22) return;
    for(size_t i = 0; i < sizeof(MarceauSettings) + 2; i++) EEPROM.write(i, i == 2 ? 22 : 0);
    EEPROM.commit();
  }
  void loop(){}
  void resetSettings(){ mockWifiResets++; }
  void enableSerial(MockSerial &){}
  void enableWifi(){}
  void setHostname(const char *){}
  void setDefaultAPName(const char *){}
  void notify(const char *, JsonObject &){}
};
