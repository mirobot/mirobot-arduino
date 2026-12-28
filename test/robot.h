/*
  A simulated Mirobot v3, for running the real firmware against.

  It watches the coils of the two stepper motors, moves the rotors to match, passes that on through
  gears which have some slack in them, and works out where the wheels have taken the robot.
*/
#pragma once
#include "../src/Mirobot.h"

unsigned long mockMicros = 0;
void (*mockTimer)() = NULL;
bool mockTimerOn = false, mockToneTimer = false;
uint8_t mockPins[17];
uint8_t mockShift = 0, mockCoils = 0;
bool mockBusy = false;
int mockWifiResets = 0;
void (*mockDelay)(unsigned long) = NULL;
MockSerial Serial;
MockEEPROM EEPROM;
MockWire Wire;
MockUpdate ESPhttpUpdate;
MockWiFi WiFi;
std::map<std::string, MockCmd> &mockCmds(){ static std::map<std::string, MockCmd> cmds; return cmds; }

// These have their own test
void beginDrawingStore(){}
void beginWebCache(){}

struct Motor {
  long rotor = 0;      // position in steps
  double wheel = 0;    // position after the gears, in steps
  double slack = 0;
  int held = 0, phase = -1;
  bool lostSync = false;

  double tick(int bits){
    int next = bits == B0001 ? 0 : bits == B0010 ? 1 : bits == B0100 ? 2 : bits == B1000 ? 3 : -1;
    held = next == phase ? held + 1 : 0;
    phase = next;
    double before = wheel;
    // The rotor needs the coil to be on for a while (1ms here) before it gets there
    if(phase >= 0 && held == 20){
      int diff = ((phase - rotor) % 4 + 4) % 4;
      if(diff == 2) lostSync = true; // it could go either way
      if(diff == 1) rotor++;
      if(diff == 3) rotor--;
    }
    if(rotor - wheel > slack) wheel = rotor - slack;
    if(rotor < wheel) wheel = rotor;
    return wheel - before;
  }
};

struct Robot {
  Mirobot firmware;
  Motor right, left;
  double x = 0, y = 0, angle = 0;         // mm and degrees. Starts facing up the page, y is up
  double rightSize = 1, leftSize = 1;     // relative wheel sizes
  double track = WHEEL_DISTANCE_V2;

  Robot(){
    firmware.enableSerial();
    firmware.begin();
  }

  void loop(int count = 1){
    while(count--){
      firmware.loop();
      for(int i = 0; i < 4; i++){
        mockMicros += BASE_INTERRUPT_US;
        if(mockTimerOn && !mockToneTimer) mockTimer();
        // FORWARD on the right and BACKWARD on the left go forwards
        double r = right.tick(mockCoils & B1111) * CIRCUMFERENCE_MM_V2 / STEPS_PER_TURN * rightSize;
        double l = -left.tick(mockCoils >> 4) * CIRCUMFERENCE_MM_V2 / STEPS_PER_TURN * leftSize;
        angle += (l - r) / track * 180 / M_PI;
        x += sin(angle * M_PI / 180) * (l + r) / 2;
        y += cos(angle * M_PI / 180) * (l + r) / 2;
      }
    }
  }

  // Send a command and wait for it to finish. Returns false if it never does
  bool run(const char *cmd, const char *arg = ""){
    JsonObject in, out;
    in["arg"] = arg;
    return start(cmd, in, out);
  }
  bool run(const char *cmd, int arg){ return run(cmd, std::to_string(arg).c_str()); }
  bool arc(double a, double radius){
    JsonObject in, out;
    in["arg"].list.resize(2);
    in["arg"].list[0] = a;
    in["arg"].list[1] = radius;
    return start("arc", in, out);
  }
  double get(const char *cmd){
    JsonObject in, out;
    mockCmds().at(cmd).fn(in, out);
    return atof(out["msg"].text.c_str());
  }

  // Put it back at the start, without changing the state of the motors and gears
  void reposition(){ x = y = angle = 0; }

  private:
  bool start(const char *cmd, JsonObject &in, JsonObject &out){
    if(!mockCmds().count(cmd)){ printf("No such command: %s\n", cmd); exit(1); }
    MockCmd c = mockCmds()[cmd];
    c.fn(in, out);
    if(c.immediate) return true;
    mockBusy = true;
    for(long i = 0; mockBusy; i++){
      loop();
      if(i > 500000) return false;
    }
    loop(50); // 10ms for the next command to arrive
    return true;
  }
};
