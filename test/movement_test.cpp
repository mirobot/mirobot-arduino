// Runs the real firmware against a simulated robot. Use test/run.sh to build and run it
#include "robot.h"

int failures = 0;
void check(bool ok, const char *what, double value = NAN){
  if(!ok) failures++;
  printf("%s %s", ok ? "ok  " : "FAIL", what);
  if(!std::isnan(value)) printf(" (%.3f)", value);
  printf("\n");
}
void near(double value, double wanted, double tolerance, const char *what){
  check(fabs(value - wanted) <= tolerance, what, value);
}

// Get the gears to a known state, the same way the apps do
void settle(Robot &r){
  r.run("back", 10);
  r.run("forward", 10);
  r.reposition();
}

// Finding the robot on the home network isn't tested here
void send_discovery_request(uint32_t, const char *, const char *){}

const int SETTINGS = sizeof(MarceauSettings) + 2;

int main(){
  memset(EEPROM.data, 0xFF, sizeof(EEPROM.data));
  Robot r;
  r.right.slack = r.left.slack = 0;

  r.run("calibrateSlack", 0);
  r.run("stop");

  // Rounding
  r.run("forward", 100);
  near(r.y, 100, 0.2, "100mm in one move");
  r.reposition();
  for(int i = 0; i < 100; i++) r.run("forward", 1);
  near(r.y, 100, 0.2, "100mm in 1mm moves");
  r.reposition();
  for(int i = 0; i < 90; i++) r.run("right", 1);
  near(r.angle, 90, 0.2, "90 degrees in 1 degree turns");
  r.reposition();
  for(int i = 0; i < 360; i++){ r.run("forward", 1); r.run("right", 10); }
  near(r.angle, 3600, 0.3, "ten laps of a circle");
  near(hypot(r.x, r.y), 0, 0.5, "ten laps end at the start");

  // Slack. The motors have different amounts
  r.right.slack = 14;
  r.left.slack = 20;
  settle(r);
  for(int i = 0; i < 4; i++){ r.run("forward", 100); r.run("right", 90); }
  check(hypot(r.x, r.y) + fabs(r.angle - 360) > 0.8, "without correction the slack shows");
  r.run("calibrateRightSlack", 14);
  r.run("calibrateLeftSlack", 20);
  r.run("stop");
  settle(r);
  double worst = 0;
  for(int i = 0; i < 60; i++){
    r.run("forward", 20);
    r.run(i % 2 ? "left" : "right", 35);
    r.run("back", 5);
    r.run("forward", 5);
    if(i % 2) worst = max(worst, fabs(r.angle));
  }
  near(worst, 0, 0.3, "angle stays right when turning both ways");
  near(r.y, 600 + 600 * cos(35 * M_PI / 180), 1, "distance stays right when turning both ways");
  near(r.x, 600 * sin(35 * M_PI / 180), 1.5, "sideways position stays right when turning both ways");
  check(!r.right.lostSync && !r.left.lostSync, "motors never skip");

  // Calibrating the slack
  double before = r.right.wheel, other = r.left.wheel;
  r.run("calibrateRightSlack", 14);
  double furthest = 0;
  for(int i = 0; i < 12000; i++){ r.loop(); furthest = max(furthest, fabs(r.right.wheel - before)); }
  near(furthest, 0, 0, "rocking by the slack doesn't move the wheel");
  {
    // It needs to stop between rocks, otherwise you can't tell whether the wheel moved
    long rotor = r.right.rotor;
    double still = 0, shortest = 1e9;
    int rocks = 0;
    for(int i = 0; i < 25000; i++){
      r.loop();
      if(r.right.rotor == rotor){ still += 0.2; continue; }
      if(still > 100){ if(rocks++) shortest = fmin(shortest, still); }
      rotor = r.right.rotor;
      still = 0;
    }
    check(rocks >= 7 && rocks <= 11, "rocks about twice a second", rocks);
    check(shortest >= 490, "with a pause after each one", shortest);
  }
  for(int i = 0; i < 60; i++){ // change it at different points while it's rocking
    r.run("calibrateRightSlack", i % 15);
    for(int j = 0; j < 1370; j++){ r.loop(); furthest = max(furthest, fabs(r.right.wheel - before)); }
  }
  near(furthest, 0, 0, "neither does changing the amount");
  r.run("calibrateRightSlack", 18);
  for(int i = 0; i < 12000; i++){ r.loop(); furthest = max(furthest, fabs(r.right.wheel - before)); }
  near(furthest, 4, 0, "rocking by more than the slack does");
  near(r.left.wheel, other, 0, "the other wheel stays still");
  near(r.get("slackCalibration"), 18, 0, "the slack is saved while rocking");
  r.run("stop");
  r.loop(100);
  double stopped = r.right.rotor;
  r.loop(12000);
  near(r.right.rotor, stopped, 0, "stop ends the rocking");
  check(mockCoils == 0 && !mockTimerOn, "motors are turned off afterwards");
  r.run("calibrateRightSlack", 14);
  r.run("stop");

  // Staying powered between moves, so that the gears don't spring back
  {
    bool held = true;
    r.run("right", 10);
    for(int i = 0; i < 20; i++){
      for(int j = 0; j < 500; j++){ r.loop(); if(!(mockCoils >> 4) || !(mockCoils & B1111)) held = false; } // 100ms
      r.run("right", 10);
    }
    check(held, "the motors stay powered between moves");
    r.loop(1250); // 250ms
    check(!mockCoils && !mockTimerOn, "and turn off after the last one");
    r.run("right", 10);
    JsonObject in, out;
    mockCmds().at("pendown").fn(in, out);
    r.loop(25); // 5ms
    check(!mockCoils && !mockTimerOn, "and before the pen moves");
    r.loop(2000);
    r.run("penup");
    check(!r.right.lostSync && !r.left.lostSync, "without skipping");
  }

  // Speeding up at the start of a move, and the speed setting
  {
    r.right.slack = r.left.slack = 0;
    r.run("calibrateSlack", 0);
    r.run("stop");
    // The time between the first, second and last pairs of steps, in ms
    double gaps[3], apart, travelled;
    auto timeMove = [&](const char *cmd, const char *arg){
      settle(r);
      JsonObject in, out;
      in["arg"] = arg;
      std::vector<unsigned long> times;
      long rotor = r.right.rotor, startR = rotor, startL = r.left.rotor;
      apart = 0;
      mockCmds()[cmd].fn(in, out);
      mockBusy = true;
      while(mockBusy){
        r.loop();
        if(r.right.rotor != rotor){ rotor = r.right.rotor; times.push_back(mockMicros); }
        apart = fmax(apart, labs(labs(r.right.rotor - startR) - labs(r.left.rotor - startL)));
      }
      r.loop(50);
      size_t n = times.size();
      gaps[0] = (times[1] - times[0]) / 1000.0;
      gaps[1] = (times[5] - times[4]) / 1000.0;
      gaps[2] = (times[n - 1] - times[n - 21]) / 20000.0;
      travelled = r.y;
    };
    timeMove("forward", "50");
    check(gaps[0] > 5.5 && gaps[0] < 6.5, "starts at half speed", gaps[0]);
    check(gaps[1] < gaps[0] && gaps[1] > gaps[2], "and speeds up", gaps[1]);
    near(gaps[2], 3, 0.05, "to full speed");
    check(apart <= 1, "with both wheels together", apart);
    near(travelled, 50, 0.2, "and goes the right distance");
    near(r.get("speed"), 100, 0, "normal speed to begin with");
    r.run("setSpeed", "50");
    timeMove("forward", "50");
    near(gaps[2], 6, 0.05, "half speed");
    near(travelled, 50, 0.2, "goes the same distance");
    r.run("setSpeed", "75");
    timeMove("forward", "50");
    near(gaps[2], 4, 0.05, "three quarter speed");
    for(const char *bad : {"0", "24", "101", "-50", "nan", ""}) r.run("setSpeed", bad);
    near(r.get("speed"), 75, 0, "speeds that don't make sense are ignored");
    r.run("resetCalibration");
    near(r.get("speed"), 75, 0, "resetting the calibration keeps the speed");
    r.run("setSpeed", "100");
    r.right.slack = 14;
    r.left.slack = 20;
    r.run("calibrateRightSlack", 14);
    r.run("calibrateLeftSlack", 20);
    r.run("stop");
  }

  // Wheel balance
  r.rightSize = 0.995;
  r.leftSize = 1.005;
  settle(r);
  r.run("forward", 300);
  check(fabs(r.x) > 3, "different sized wheels curve", r.x);
  r.run("calibrateBalance", "0.005");
  settle(r);
  r.run("forward", 300);
  near(r.x, 0, 0.3, "wheel balance straightens it");
  near(r.y, 300, 0.5, "wheel balance keeps the distance");
  r.rightSize = r.leftSize = 1;
  r.run("calibrateBalance", "0");

  // Arcs
  settle(r);
  check(r.arc(90, 100), "arc finishes");
  near(r.angle, 90, 0.5, "arc angle");
  near(r.x, 100, 1, "arc x");
  near(r.y, 100, 1, "arc y");
  settle(r);
  check(r.arc(90, -100), "arc to the left finishes");
  near(r.angle, -90, 0.5, "left arc angle");
  near(r.x, -100, 1, "left arc x");
  near(r.y, 100, 1, "left arc y");
  // The wheels are further apart than they should be, and the calibration makes up for it
  r.track = WHEEL_DISTANCE_V2 * 1.03;
  r.run("calibrateTurn", "1.03");
  for(int radius : {100, 10}){
    r.arc(10, radius); // take up the slack
    r.reposition();
    r.arc(270, radius);
    near(r.angle, 270, 0.6, "arcs use the turn calibration");
    near(r.x, radius, 1, "calibrated arc x");
    near(r.y, -radius, 1, "calibrated arc y");
  }
  r.track = WHEEL_DISTANCE_V2;
  r.run("calibrateTurn", "1");

  // Decimals and bad values
  settle(r);
  r.run("forward", "88.9");
  near(r.y, 88.9, 0.2, "decimal distance");
  settle(r);
  for(int i = 0; i < 16; i++) r.run("right", "22.5");
  near(r.angle, 360, 0.3, "decimal angles");
  settle(r);
  r.run("forward", 20);
  r.run("forward", "-20");
  near(r.y, 0, 0.3, "negative distances go backwards");
  JsonObject none, ignored;
  for(const char *cmd : {"forward", "back", "left", "right", "beep", "calibrateMove", "collideNotify", "followNotify"}){
    r.reposition();
    mockCmds()[cmd].fn(none, ignored);
    r.loop(2000);
    near(r.y, 0, 0.1, (std::string("missing argument does nothing for ") + cmd).c_str());
  }

  // Beeping
  settle(r);
  r.run("beep", 100);
  check(r.run("forward", 50), "can move after a beep");
  near(r.y, 50, 0.5, "distance after a beep");

  // Beeps
  for(const char *length : {"0", "-1", "nan"}){
    check(r.run("beep", length) && !mockToneTimer, "a beep without a length doesn't carry on forever");
  }
  {
    JsonObject noArg, out;
    mockCmds()["beep"].fn(noArg, out);
    r.loop(10);
    check(mockToneTimer && !r.firmware.ready(), "beeps if the length is left out");
    r.loop(3000);
    check(r.firmware.ready(), "and finishes");
  }
  for(const char *length : {"20000", "1e30"}){
    JsonObject arg, out;
    arg["arg"] = length;
    mockCmds()["beep"].fn(arg, out);
    r.loop(50);
    r.run("stop");
    r.loop(5);
    check(!mockToneTimer && r.firmware.ready(), "stop ends a beep");
  }

  // Other commands end the slack calibration
  for(const char *cmd : {"penup", "pendown", "forward", "right", "beep"}){
    r.run("calibrateRightSlack", 5);
    r.loop(3777);
    check(r.run(cmd, 20), "commands finish during the slack calibration");
    r.loop(1250); // the motors are held for a while after a move
    bool moving = mockTimerOn || mockCoils;
    for(int i = 0; i < 4000; i++){ r.loop(); if(mockTimerOn || mockCoils) moving = true; }
    check(!moving, "and the calibration ends");
  }
  // Starting it during a move
  {
    JsonObject arg, out;
    arg["arg"] = "20";
    mockCmds()["forward"].fn(arg, out);
    mockBusy = true;
    r.loop(100);
    r.run("calibrateLeftSlack", 5);
    for(int i = 0; mockBusy && i < 50000; i++) r.loop();
    check(!mockBusy, "a move finishes if the slack calibration is started part way through");
    bool rocked = false;
    for(int i = 0; i < 5000; i++){ r.loop(); if(mockTimerOn) rocked = true; }
    check(rocked, "and then the calibration starts");
    r.run("stop");
  }
  r.run("calibrateRightSlack", 14);
  r.run("calibrateLeftSlack", 20);
  r.run("stop");

  // Distances that don't make sense
  for(const char *distance : {"1e30", "-inf", "nan"}){
    JsonObject arg, out;
    arg["arg"] = distance;
    mockCmds()["forward"].fn(arg, out);
    r.loop(50);
    r.run("stop");
    r.loop(200);
    settle(r);
    r.run("forward", 50);
    near(r.y, 50, 0.5, "moves properly after a distance that doesn't make sense");
  }

  // Pause and stop
  JsonObject in, out;
  in["arg"] = "50";
  settle(r);
  r.run("right", 5);
  r.reposition();
  mockCmds()["forward"].fn(in, out);
  r.loop(100); // while the slack is being taken up
  r.run("pause");
  r.loop(2000);
  double paused = r.y;
  r.loop(2000);
  near(r.y, paused, 0, "pause holds");
  r.run("resume");
  r.loop(10000);
  near(r.y, 50, 0.5, "resume finishes the move");
  mockCmds()["back"].fn(in, out);
  r.loop(100);
  r.run("stop");
  r.loop(100);
  paused = r.y;
  r.loop(5000);
  near(r.y, paused, 0, "stop while taking up the slack cancels the move");
  check(r.firmware.ready(), "ready after stopping");

  mockCmds()["forward"].fn(in, out);
  r.loop(500);
  r.run("pause");
  r.run("stop");
  settle(r);
  check(r.run("forward", 30), "can move after pausing and then stopping");
  near(r.y, 30, 0.3, "and goes the right distance");

  // Following a line. The robot turns towards the side with the higher reading
  auto begin = [&](const char *cmd){ mockCmds()[cmd].fn(in, out); mockBusy = true; };
  auto sensors = [&](int leftLine, int rightLine, int leftBump, int rightBump){
    int values[4] = {leftLine, rightLine, leftBump, rightBump};
    memcpy(Wire.sensors, values, sizeof(values));
  };
  settle(r);
  begin("follow");
  r.loop(5000);
  check(r.y > 10 && fabs(r.angle) < 1, "follow drives forwards on the line", r.y);
  sensors(200, 50, 0, 0);
  r.loop(5000);
  check(r.angle < -5, "follow steers left", r.angle);
  double angle = r.angle;
  sensors(50, 200, 0, 0);
  r.loop(5000);
  check(r.angle > angle + 5, "follow steers right", r.angle - angle);
  check(mockBusy, "follow keeps going until it's stopped");
  near(r.get("followState"), -150, 0, "followState is up to date");
  r.run("stop");
  r.loop(500);
  check(!mockBusy, "stop finishes follow");

  // Bumping into things
  sensors(100, 100, 0, 0);
  r.loop(2000);
  settle(r);
  begin("collide");
  r.loop(10000);
  double wall = r.y;
  check(wall > 20, "collide drives forwards", wall);
  sensors(100, 100, 255, 0);
  r.loop(1000);
  sensors(100, 100, 0, 0);
  bool finished = false;
  for(int i = 0; i < 60000; i++){ r.loop(); if(!mockBusy) finished = true; }
  near(r.angle, 90, 1, "collide turns away from a bump");
  check(r.x > 20, "and carries on", r.x);
  check(!finished, "collide keeps going until it's stopped");
  sensors(100, 100, 255, 0);
  r.loop(1000);
  sensors(100, 100, 0, 0);
  r.run("stop");
  r.loop(500);
  check(!mockBusy, "stop finishes collide");
  settle(r);
  begin("collide");
  r.loop(10000);
  check(r.y > 20 && fabs(r.angle) < 1, "collide starts afresh after stopping in the middle of a bump", r.y);
  r.run("stop");
  settle(r);

  // Settings
  r.run("calibrateMove", "1.02345");
  r.run("calibrateTurn", "0.98765");
  near(r.get("moveCalibration"), 1.02345, 0.00001, "calibration is reported accurately");
  r.run("calibrateMove", "0");
  r.run("calibrateMove", "");
  r.run("calibrateBalance", "5");
  near(r.get("moveCalibration"), 1.02345, 0.00001, "bad calibration is ignored");
  r.run("setSpeed", "80");
  { Robot again; near(again.get("turnCalibration"), 0.98765, 0.00001, "settings survive a restart"); near(again.get("leftSlackCalibration"), 20, 0, "left slack survives a restart");near(again.get("speed"), 80, 0, "the speed survives a restart"); }

  // Settings from before there was a slack setting for each motor, the wheel balance and the speed
  struct Version2 {
    uint8_t settingsVersion; unsigned int slackCalibration; float moveCalibration; float turnCalibration; bool discovery;
  } old = {2, 9, 1.01f, 0.97f, true};
  static_assert(sizeof(Version2) == offsetof(MirobotSettings, leftSlackCalibration), "old settings layout has changed");
  // With the old version of Marceau the settings were in a different place
  for(int offset : {SETTINGS, OLD_SETTINGS_OFFSET}){
    memset(EEPROM.data, 0xFF, sizeof(EEPROM.data));
    EEPROM.data[offset] = MAGIC_BYTE_1;
    EEPROM.data[offset + 1] = MAGIC_BYTE_2;
    memcpy(EEPROM.data + offset + 2, &old, sizeof(old));
    {
      Robot upgraded;
      near(upgraded.get("moveCalibration"), 1.01, 0.00001, "upgrade keeps the distance calibration");
      near(upgraded.get("turnCalibration"), 0.97, 0.00001, "upgrade keeps the turn calibration");
      near(upgraded.get("slackCalibration"), 9, 0, "upgrade keeps the slack");
      near(upgraded.get("leftSlackCalibration"), 9, 0, "and uses it for both motors");
      near(upgraded.get("wheelBalance"), 0, 0, "upgrade starts with no balance");
      near(upgraded.get("speed"), 100, 0, "and at normal speed");
      near(EEPROM.data[SETTINGS + 2], MIROBOT_SETTINGS_VERSION, 0, "upgrade is saved");
    }
    Robot restarted;
    near(restarted.get("moveCalibration"), 1.01, 0.00001, "and is still there after a restart");
  }

  printf(failures ? "\n%d FAILED\n" : "\nAll passed\n", failures);
  return failures ? 1 : 0;
}
