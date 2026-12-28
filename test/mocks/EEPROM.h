#pragma once
#include "Arduino.h"
// Like the real one, saving erases everything after the size that was asked for
struct MockEEPROM {
  uint8_t data[4096];
  uint8_t buffer[4096];
  size_t size = 0;
  bool dirty = false;
  void begin(size_t bytes){ size = (bytes + 3) & ~3; memcpy(buffer, data, size); dirty = false; }
  uint8_t read(size_t i){ return i < size ? buffer[i] : 0; }
  void write(size_t i, uint8_t v){ if(i < size && buffer[i] != v){ buffer[i] = v; dirty = true; } }
  void commit(){
    if(!dirty) return;
    memset(data, 0xFF, sizeof(data));
    memcpy(data, buffer, size);
    dirty = false;
  }
};
extern MockEEPROM EEPROM;
