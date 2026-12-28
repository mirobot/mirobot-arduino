#pragma once
struct MockWire {
  void begin(unsigned, unsigned){}
  void beginTransmission(int){}
  void write(int){}
  void endTransmission(){}
  void requestFrom(int, int){}
  // A padding byte, then the left line, right line, left collide and right collide sensors
  int sensors[4] = {100, 100, 0, 0};
  int next = 0;
  int read(){ int i = next++ % 5; return i ? sensors[i - 1] : 0; }
};
extern MockWire Wire;
