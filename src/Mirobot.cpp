#include "Mirobot.h"
#ifdef ESP8266
#include "lib/DrawingStore.h"
#include "lib/WebCache.h"
#endif

#ifdef ESP8266
Marceau<34> marcel;
#else
Marceau<26> marcel;
#endif

Mirobot *Mirobot::mainInstance;

#ifdef AVR
// Set up the steppers
HotStepper rightMotor(&PORTB, 0b00011101);
HotStepper leftMotor(&PORTD, 0b11110000);
#endif //AVR

#ifdef ESP8266
static Ticker tick;
// Set up the steppers
ShiftStepper rightMotor(0);
ShiftStepper leftMotor(1);
#endif //ESP8266

Mirobot::Mirobot(){
  mainInstance = this;
  blocking = true;
  paused = false;
  nextADCRead = 0;
  beepComplete = 0;
  initCmds();
}

void Mirobot::begin(unsigned char v){
  version(v);
  
#ifdef AVR
  // Initialise the steppers
  HotStepper::begin();
  // Set up the collision sensor inputs and state
  pinMode(LEFT_COLLIDE_SENSOR, INPUT_PULLUP);
  pinMode(RIGHT_COLLIDE_SENSOR, INPUT_PULLUP);
  // Set up the status LED
  pinMode(STATUS_LED_PIN, OUTPUT);
#endif //AVR

#ifdef ESP8266
  // Set up the status LED pin
  pinMode(STATUS_LED_PIN, OUTPUT);
  // Set up the ADC on I2C
  Wire.begin(I2C_DATA, I2C_CLOCK);
  // Initialise the steppers
  ShiftStepper::setup(SHIFT_REG_DATA, SHIFT_REG_CLOCK, SHIFT_REG_LATCH);
  // Set up the line follower LED enable pin and turn it off
  pinMode(LINE_LED_ENABLE, OUTPUT);
  digitalWrite(LINE_LED_ENABLE, HIGH);
  // Set up the EEPROM
  EEPROM.begin(sizeof(MarceauSettings) + sizeof(settings)+4);
#endif //ESP8266

  // Set up the pen arm servo
  pinMode(SERVO_PIN, OUTPUT);
  _collideStatus = NORMAL;
  // Initialise the pen arm into the up position
  setPenState(UP);
  // Start the serial
  if(serialEnabled) beginSerial();
  // Start the WiFi
#ifdef ESP8266
  if(wifiEnabled) beginWifi();
#endif
  // Pull the settings out of memory
  initSettings();
#ifdef ESP8266
  // Our settings are stored after Marceau's own
  marcel.reserveDeviceSettings(sizeof(settings) + 2);
#endif
  // Start marceau processing commands
  marcel.begin();
}

void Mirobot::begin(){
  begin(3);
}

void Mirobot::enableSerial(){
  // Enable serial processing
  serialEnabled = true;
}

void Mirobot::beginSerial(){
  // Use non-blocking mode to process serial
  blocking = false;
  // Set up Serial
  if(hwVersion == 1){
    Serial.begin(57600);
  }else if(hwVersion == 2){
    Serial.begin(57600);
  }else if(hwVersion == 3){
    Serial.begin(230400);
  }
  marcel.enableSerial(Serial);
  //Send out a boot message
  StaticJsonBuffer<60> outBuffer;
  JsonObject& outMsg = outBuffer.createObject();
  outMsg["msg"] = versionStr;
  marcel.notify("boot", outMsg);
}

#ifdef ESP8266
void Mirobot::generateAPName(char * name){
  uint8_t mac[6];
  WiFi.softAPmacAddress(mac);
  sprintf(name, "Mirobot-%02X%02X", mac[4], mac[5]);
}

void Mirobot::enableWifi(){
  // Enable WiFi
  wifiEnabled = true;
}

void Mirobot::beginWifi(){
  static char defaultAPName[13]; // "Mirobot-XXXX" and the terminator
  generateAPName(defaultAPName);
  marcel.setDefaultAPName(defaultAPName);
  marcel.setHostname("local.mirobot.io");
  beginDrawingStore();
  beginWebCache();
  marcel.enableWifi();
}

void Mirobot::sendDiscovery(){
  if(nextDiscovery < millis()){
    if(marcel.wifi.online){
      send_discovery_request((uint32_t)WiFi.localIP(), marcel.settings.ap_ssid, "Mirobot-v3");
      nextDiscovery = millis() + 30000;
    }else{
      nextDiscovery = millis() + 1000;
    }
  }
}
#endif //ESP8266

static bool validCalibration(float amount){
  return fabsf(amount) > 0.5f && fabsf(amount) < 1.5f;
}

// Load settings that were saved by a particular version. Returns false if there aren't any or they're bad
boolean Mirobot::loadSettings(uint16_t offset, uint8_t version){
  if(EEPROM.read(offset) != MAGIC_BYTE_1 || EEPROM.read(offset + 1) != MAGIC_BYTE_2 || EEPROM.read(offset + 2) != version) return false;
  unsigned int len = sizeof(settings);
  if(version == 2) len = offsetof(MirobotSettings, leftSlackCalibration);
  for (unsigned int t=0; t<len; t++){
    *((char*)&settings + t) = EEPROM.read(offset + 2 + t);
  }
  if(version == 2){
    // Keep the existing calibration and fill in the settings which have been added since
    settings.leftSlackCalibration = settings.slackCalibration;
    settings.wheelBalance = 0;
    settings.speed = SPEED_DEFAULT;
  }
  settings.settingsVersion = MIROBOT_SETTINGS_VERSION;
  // Sanity check the values to make sure they look correct
  return settings.slackCalibration <= SLACK_CAL_MAX &&
    settings.leftSlackCalibration <= SLACK_CAL_MAX &&
    validCalibration(settings.moveCalibration) &&
    validCalibration(settings.turnCalibration) &&
    fabsf(settings.wheelBalance) <= BALANCE_CAL_MAX &&
    settings.speed >= SPEED_MIN && settings.speed <= SPEED_MAX;
}

void Mirobot::initSettings(){
  uint16_t eepromOffset = sizeof(MarceauSettings) + 2;
#ifdef ESP8266
  EEPROM.begin(sizeof(MarceauSettings) + sizeof(settings)+4);
#endif
  if(loadSettings(eepromOffset, MIROBOT_SETTINGS_VERSION)) return;
  if(loadSettings(eepromOffset, 2)) return saveSettings();
#ifdef ESP8266
  // This has to happen before Marceau starts because its settings now cover the old location
  if(loadSettings(OLD_SETTINGS_OFFSET, 2)) return saveSettings();
#endif
  // Either this is the first boot or the settings are bad so let's reset them
  settings.settingsVersion = MIROBOT_SETTINGS_VERSION;
  defaultCalibration();
  settings.speed = SPEED_DEFAULT;
#ifdef ESP8266
  settings.discovery = true;
#endif //ESP8266
  saveSettings();
}

void Mirobot::saveSettings(){
#ifdef ESP8266
  EEPROM.begin(sizeof(MarceauSettings) + sizeof(settings)+4);
#endif //ESP8266
  uint16_t eepromOffset = sizeof(MarceauSettings) + 2;
  EEPROM.write(eepromOffset, MAGIC_BYTE_1);
  EEPROM.write(eepromOffset + 1, MAGIC_BYTE_2);
  for (unsigned int t=0; t<sizeof(settings); t++){
    EEPROM.write(eepromOffset + 2 + t, *((char*)&settings + t));
  }
#ifdef ESP8266
  EEPROM.commit();
#endif //ESP8266
}

void Mirobot::initCmds(){
  //                  Command name        Handler function   Returns immediately?
  marcel.addCmd("version",          _version,          true);
  marcel.addCmd("pause",            _pause,            true);
  marcel.addCmd("resume",           _resume,           true);
  marcel.addCmd("stop",             _stop,             true);
  marcel.addCmd("collideState",     _collideState,     true);
  marcel.addCmd("collideNotify",    _collideNotify,    true);
  marcel.addCmd("followState",      _followState,      true);
  marcel.addCmd("followNotify",     _followNotify,     true);
  marcel.addCmd("slackCalibration", _slackCalibration, true);
  marcel.addCmd("moveCalibration",  _moveCalibration,  true);
  marcel.addCmd("turnCalibration",  _turnCalibration,  true);
  marcel.addCmd("calibrateMove",    _calibrateMove,    true);
  marcel.addCmd("calibrateTurn",    _calibrateTurn,    true);
  marcel.addCmd("forward",          _forward,          false);
  marcel.addCmd("back",             _back,             false);
  marcel.addCmd("right",            _right,            false);
  marcel.addCmd("left",             _left,             false);
  marcel.addCmd("penup",            _penup,            false);
  marcel.addCmd("pendown",          _pendown,          false);
  marcel.addCmd("follow",           _follow,           false);
  marcel.addCmd("collide",          _collide,          false);
  marcel.addCmd("beep",             _beep,             false);
  marcel.addCmd("calibrateSlack",   _calibrateSlack,   true);
  marcel.addCmd("arc",              _arc,              false);
#ifdef ESP8266
  // The older boards don't have enough memory for any more commands
  marcel.addCmd("speed",                _speed,                true);
  marcel.addCmd("setSpeed",             _setSpeed,             true);
  marcel.addCmd("calibrateRightSlack",  _calibrateRightSlack,  true);
  marcel.addCmd("calibrateLeftSlack",   _calibrateLeftSlack,   true);
  marcel.addCmd("leftSlackCalibration", _leftSlackCalibration, true);
  marcel.addCmd("wheelBalance",         _wheelBalance,         true);
  marcel.addCmd("calibrateBalance",     _calibrateBalance,     true);
  marcel.addCmd("resetCalibration",     _resetCalibration,     true);
  marcel.addCmd("updateFirmware",   _updateFirmware,   true);
  marcel.addCmd("updateUI",         _updateUI,         true);
#endif //ESP8266
}

// Keep to something that can be counted in steps, in case the distance isn't a sensible number
static float limitSteps(float steps){
  if(steps != steps) return 0; // not a number
  return constrain(steps, -MAX_STEPS, MAX_STEPS);
}

// Move both of the motors. Positive steps are FORWARD and negative are BACKWARD
void Mirobot::moveMotors(float right, float left){
  endSlackCalibration();
  right = limitSteps(right);
  left = limitSteps(left);
  pendingRight = rightTracker.wholeSteps(right * settings.moveCalibration * (1 + settings.wheelBalance));
  pendingLeft = leftTracker.wholeSteps(left * settings.moveCalibration * (1 - settings.wheelBalance));
  // Take up the slack in any motors that are changing direction first. The movementHandler
  // starts the real move when that's finished.
  turnMotors(
    rightTracker.slackSteps(pendingRight, settings.slackCalibration),
    leftTracker.slackSteps(pendingLeft, settings.leftSlackCalibration)
  );
  movePending = true;
  movementHandler();
  wait();
}

// Turn the motors so that they both start and finish at the same time
void Mirobot::turnMotors(long right, long left){
  long periods = max(labs(right), labs(left));
  // tone() keeps hold of the timer that the motors use, even after the beep has finished
  noTone(SPEAKER_PIN);
#ifdef ESP8266
  ShiftStepper::setSpeed(settings.speed);
#endif
  rightMotor.turn(right, FORWARD, periods);
  leftMotor.turn(left, FORWARD, periods);
}

void Mirobot::movementHandler(){
  if(movePending && !paused && rightMotor.ready() && leftMotor.ready()){
    movePending = false;
    turnMotors(pendingRight, pendingLeft);
  }
}

boolean Mirobot::movementComplete(){
  return !movePending && rightMotor.ready() && leftMotor.ready();
}

void Mirobot::forward(float distance){
  moveMotors(distance * steps_per_mm, -distance * steps_per_mm);
}

void Mirobot::back(float distance){
  moveMotors(-distance * steps_per_mm, distance * steps_per_mm);
}

void Mirobot::left(float angle){
  float steps = angle * steps_per_degree * settings.turnCalibration;
  moveMotors(steps, steps);
}

void Mirobot::right(float angle){
  left(-angle);
}

void Mirobot::penup(){
  endSlackCalibration();
  setPenState(UP);
  wait();
}

void Mirobot::pendown(){
  endSlackCalibration();
  setPenState(DOWN);
  wait();
}

void Mirobot::pause(){
  rightMotor.pause();
  leftMotor.pause();
  paused = true;
}

void Mirobot::resume(){
  rightMotor.resume();
  leftMotor.resume();
  paused = false;
}

void Mirobot::stop(){
  rightMotor.stop();
  leftMotor.stop();
  // Otherwise the next move would never start
  resume();
  following = false;
  colliding = false;
  endSlackCalibration();
  movePending = false;
  _collideStatus = NORMAL;
  rightTracker.clearRemainder();
  leftTracker.clearRemainder();
  if(beepComplete){
    noTone(SPEAKER_PIN);
    beepComplete = 0;
  }
}

void Mirobot::follow(){
  following = true;
}

int Mirobot::followState(){
  readSensors();
  return leftLineSensor - rightLineSensor;
}

void Mirobot::collide(){
  _collideStatus = NORMAL;
  colliding = true;
}

collideState_t Mirobot::collideState(){
  readSensors();
  if(leftCollide && rightCollide){
    return BOTH;
  }else if(leftCollide){
    return LEFT;
  }else if(rightCollide){
    return RIGHT;
  }else{
    return NONE;
  }
}

void Mirobot::beep(int duration){
  endSlackCalibration();
  // tone() would carry on forever if this was 0
  if(duration <= 0) return;
#ifdef ESP8266
  // tone() takes over the timer, so the motors wouldn't be able to turn themselves off
  ShiftStepper::release();
#endif
  tone(SPEAKER_PIN, NOTE_C4, duration);
  beepComplete = millis() + duration;
}

void Mirobot::arc(float angle, float radius){
  // Drawing an arc means drawing three concentric circular arcs with two wheels and a pen at the centre
  // So we need to work out the length of the outer, wheel arcs and then move them by that amount in the same time
  // To calculate the distance we can work out:
  //   circumference = 2 * pi * radius
  //   distance = circumference * (angle / 360)
  // combined:
  //   distance = 2 * pi * radius * (angle / 360)
  //   distance = 2 * 3.141593 * radius * (angle / 360)
  //   distance = 6.283185 * radius * (angle / 360)
  //   distance = 0.017453 * radius * angle
  float right_distance, left_distance;

  // extract the sign of the direction (+1 / -1) which will give us the correct distance to turn the steppers
  // This can't be a char because they're unsigned on the ESP8266
  int dir = (radius > 0) - (radius < 0);

  // work out the distances each wheel has to move
  // The turn calibration corrects the distance between the wheels, the same as it does for left and right
  float half_width = wheel_distance / 2.0 * settings.turnCalibration;
  right_distance = 0.0174533 * (radius - half_width) * angle * dir;
  left_distance = 0.0174533 * (radius + half_width) * angle * dir;

  moveMotors(right_distance * steps_per_mm, -left_distance * steps_per_mm);
}

boolean Mirobot::ready(){
  return (movementComplete() && !servo_pulses_left && beepComplete < millis());
}

void Mirobot::wait(){
  if(blocking){
    while(!ready()){
      movementHandler();
      if(servo_pulses_left){
        servoHandler();
      }
    }
  }
}

void Mirobot::setPenState(penState_t state){
  penState = state;
#ifdef ESP8266
  // The batteries might not manage the servo and both of the motors at once
  ShiftStepper::releaseSoon();
#endif
  servo_pulses_left = SERVO_PULSES;
  next_servo_pulse = 0;
}

void Mirobot::followHandler(){
  readSensors();
  if(movementComplete()){
    int diff = leftLineSensor - rightLineSensor;
    if(diff > 5){
      if(hwVersion == 1){
        right(1);
      }else{
        left(1);
      }
    }else if(diff < -5){
      if(hwVersion == 1){
        left(1);
      }else{
        right(1);
      }
    }else{
      forward(5);
    }
  }
}

void Mirobot::collideHandler(){
  readSensors();
  if(_collideStatus == NORMAL){
    if(leftCollide){
      _collideStatus = LEFT_REVERSE;
      back(50);
    }else if(rightCollide){
      _collideStatus = RIGHT_REVERSE;
      back(50);
    }else{
      if(movementComplete()){
        forward(1000);
      }
    }
  }else if(movementComplete()){
    switch(_collideStatus){
      case LEFT_REVERSE :
        _collideStatus = LEFT_TURN;
        right(90);
        break;
      case RIGHT_REVERSE :
        _collideStatus = RIGHT_TURN;
        left(90);
        break;
      case LEFT_TURN :
      case RIGHT_TURN :
        _collideStatus = NORMAL;
      case NORMAL :
        break;
    }
  }
}

void Mirobot::ledHandler(){
  long t = millis();
  uint32_t newLEDColour;
#ifdef AVR
  digitalWrite(STATUS_LED_PIN, (!((t / 100) % 10) || !(((t / 100) - 2) % 10)));
#endif //AVR
#ifdef ESP8266
  if(next_led_pulse < t){
    next_led_pulse = t + 50;

    // On for 300ms every 2000 ms
    if(!((t % 2000) / 300)){
      newLEDColour = marcel.wifi.online ? 0x002200 : 0x000022;
    }else{
      newLEDColour = 0x000000;
    }
    if(newLEDColour != lastLEDColour){
      lastLEDColour = newLEDColour;
      setRGB(newLEDColour, STATUS_LED_PIN);
    }
  }
#endif //ESP8266
}

void Mirobot::servoHandler(){
  if(servo_pulses_left){
    if(micros() >= next_servo_pulse){
      servo_pulses_left--;
      digitalWrite(SERVO_PIN, HIGH);
      if(penState == UP){
        next_servo_pulse = micros() + (12000 - penup_delay);
        delayMicroseconds(penup_delay);
      }else{
        next_servo_pulse = micros() + (12000 - pendown_delay);
        delayMicroseconds(pendown_delay);
      }
      digitalWrite(SERVO_PIN, LOW);
    } 
  }
}

void Mirobot::autoHandler(){
  if(following){
    followHandler();
  }else if(colliding){
    collideHandler();
  }
}

#ifdef AVR
void Mirobot::readSensors(){
  leftCollide = !digitalRead(LEFT_COLLIDE_SENSOR);
  rightCollide = !digitalRead(RIGHT_COLLIDE_SENSOR);
  leftLineSensor = analogRead(LEFT_LINE_SENSOR);
  rightLineSensor = analogRead(RIGHT_LINE_SENSOR);
}
#endif //AVR

#ifdef ESP8266
void Mirobot::readSensors(){
  uint8_t temp[4];
  if(millis() >= nextADCRead){
    nextADCRead = millis() + 50;
    digitalWrite(LINE_LED_ENABLE, LOW);

    // Fetch the data from the ADC
    Wire.beginTransmission(PCF8591_ADDRESS); // wake up PCF8591
    Wire.write(0x44); // control byte - read ADC0 and increment counter
    Wire.endTransmission();
    Wire.requestFrom(PCF8591_ADDRESS, 5);
    Wire.read(); // Padding bytes to allow conversion to complete
    temp[0] = Wire.read();
    temp[1] = Wire.read();
    temp[2] = Wire.read();
    temp[3] = Wire.read();

    // Sanity check to make sure I2C data hasn't gone out of sync
    if((temp[2] == 0 || temp[2] == 255) && (temp[3] == 0 || temp[3] == 255)){
      leftLineSensor = temp[0];
      rightLineSensor = temp[1];

      leftCollide = !!temp[2];
      rightCollide = !!temp[3];
    }
    digitalWrite(LINE_LED_ENABLE, HIGH);
  }
}
#endif //ESP8266

void Mirobot::sensorNotifier(){
  StaticJsonBuffer<60> outBuffer;
  JsonObject& outMsg = outBuffer.createObject();
  if(collideNotify){
    collideState_t currentCollideState = collideState();
    if(currentCollideState != lastCollideState){
      lastCollideState = currentCollideState;
      switch(currentCollideState){
        case BOTH:
          outMsg["msg"] = "both";
          marcel.notify("collide", outMsg);
          break;
        case LEFT:
          outMsg["msg"] = "left";
          marcel.notify("collide", outMsg);
          break;
        case RIGHT:
          outMsg["msg"] = "right";
          marcel.notify("collide", outMsg);
          break;
      }
    }
  }
  if(followNotify){
    readSensors();
    int currentFollowState = leftLineSensor - rightLineSensor;
    if(currentFollowState != lastFollowState){
      outMsg["msg"] = currentFollowState;
      marcel.notify("follow", outMsg);
    }
    lastFollowState = currentFollowState;
  }
}

// This allows for runtime configuration of which hardware is used
void Mirobot::version(char v){
  hwVersion = v;
  sprintf(versionStr, "%d.%s", hwVersion, MIROBOT_SUB_VERSION);
  if(v == 1){
    steps_per_mm = STEPS_PER_MM_V1;
    steps_per_degree = STEPS_PER_DEGREE_V1;
    penup_delay = PENUP_DELAY_V1;
    pendown_delay = PENDOWN_DELAY_V1;
    wheel_distance = WHEEL_DISTANCE_V1;
  }else{
    steps_per_mm = STEPS_PER_MM_V2;
    steps_per_degree = STEPS_PER_DEGREE_V2;
    penup_delay = PENUP_DELAY_V2;
    pendown_delay = PENDOWN_DELAY_V2;
    wheel_distance = WHEEL_DISTANCE_V2;
  }
}

// The slack calibration rocks the motors backwards and forwards by the amount of slack until it is
// told to stop. The wheels only move if the amount is more than the slack in the gears.
void Mirobot::calibrateSlack(int amount){
  calibrateRightSlack(amount);
  calibrateLeftSlack(amount);
  calibratingRightSlack = true;
}

void Mirobot::calibrateRightSlack(int amount){
  settings.slackCalibration = constrain(amount, 0, SLACK_CAL_MAX);
  saveSettings();
  calibratingRightSlack = true;
  calibratingLeftSlack = false;
}

void Mirobot::calibrateLeftSlack(int amount){
  settings.leftSlackCalibration = constrain(amount, 0, SLACK_CAL_MAX);
  saveSettings();
  calibratingLeftSlack = true;
  calibratingRightSlack = false;
}

// Bad values are ignored because they would make all of the settings be reset on the next boot
void Mirobot::calibrateMove(float amount){
  if(!validCalibration(amount)) return;
  settings.moveCalibration = amount;
  saveSettings();
}

void Mirobot::calibrateTurn(float amount){
  if(!validCalibration(amount)) return;
  settings.turnCalibration = amount;
  saveSettings();
}

void Mirobot::calibrateBalance(float amount){
  if(!(fabsf(amount) <= BALANCE_CAL_MAX)) return;
  settings.wheelBalance = amount;
  saveSettings();
}

#ifdef ESP8266
void Mirobot::setSpeed(int percent){
  if(percent < SPEED_MIN || percent > SPEED_MAX) return;
  settings.speed = percent;
  saveSettings();
}
#endif //ESP8266

void Mirobot::defaultCalibration(){
  settings.slackCalibration = SLACK_CAL_DEFAULT;
  settings.leftSlackCalibration = SLACK_CAL_DEFAULT;
  settings.wheelBalance = 0;
  settings.moveCalibration = 1.0f;
  settings.turnCalibration = 1.0f;
}

void Mirobot::resetCalibration(){
  defaultCalibration();
  saveSettings();
}

// Rock out and back again. Going back by the distance that we went out keeps the resting point the
// same when the amount is changed part way through, otherwise that would nudge the wheel.
static long nextRock(long &rocked, StepTracker &tracker, unsigned int slack){
  long steps = rocked ? -rocked : (tracker.direction > 0 ? -1 : 1) * (long)slack;
  rocked = rocked ? 0 : steps;
  if(steps) tracker.direction = steps > 0 ? 1 : -1;
  return steps;
}

void Mirobot::calibrateHandler(){
  if((!calibratingRightSlack && !calibratingLeftSlack) || paused) return;
  if(!ready()){
    lastRock = millis();
    return;
  }
  // Without a pause it reverses so quickly that it just shakes, and you can't tell if the wheel moves
  if(millis() - lastRock < SLACK_CAL_PAUSE) return;
  turnMotors(
    calibratingRightSlack ? nextRock(rightRocked, rightTracker, settings.slackCalibration) : 0,
    calibratingLeftSlack ? nextRock(leftRocked, leftTracker, settings.leftSlackCalibration) : 0
  );
}

// It would carry on until it was told to stop, so any other command would never be able to finish
void Mirobot::endSlackCalibration(){
  if(!calibratingRightSlack && !calibratingLeftSlack) return;
  calibratingRightSlack = false;
  calibratingLeftSlack = false;
  rightRocked = leftRocked = 0;
  rightMotor.stop();
  leftMotor.stop();
}

void Mirobot::checkReady(){
  // Following and colliding carry on until they're told to stop, even if they're between moves
  if(ready() && !following && !colliding){
    marcel.cmdComplete();
  }
}

#ifdef ESP8266
// v4 because the UI image is now LittleFS: robots still on SPIFFS firmware must keep getting the v3 files
void Mirobot::updateFirmware(){
  if(marcel.wifi.online){
    WiFiClient client;
    ESPhttpUpdate.rebootOnUpdate(true);
    if(ESPhttpUpdate.update(client, "http://downloads.mearm.com/Mirobot/WiFi/v4/firmware-latest.bin", "") != HTTP_UPDATE_OK){
      Serial.println(ESPhttpUpdate.getLastErrorString());
    }
  }
}

void Mirobot::updateUI(){
  if(marcel.wifi.online){
    WiFiClient client;
    ESPhttpUpdate.rebootOnUpdate(false);
    if(ESPhttpUpdate.updateFS(client, "http://downloads.mearm.com/Mirobot/WiFi/v4/ui-latest.bin", "") != HTTP_UPDATE_OK){
      Serial.println(ESPhttpUpdate.getLastErrorString());
    }
  }
}

void Mirobot::updateHandler(){
  if(_updateFWflag){
    _updateFWflag = false;
    updateFirmware();
  }
  if(_updateUIflag){
    _updateUIflag = false;
    updateUI();
  }
}
#endif //ESP8266

void Mirobot::loop(){
  marcel.loop();
  ledHandler();
  servoHandler();
  movementHandler();
  autoHandler();
  sensorNotifier();
#ifdef ESP8266
  if(wifiEnabled){
    sendDiscovery();
    updateHandler();
  }
#endif
  checkReady();
  // This is after checkReady so that the last command can finish before it starts
  calibrateHandler();
}

/*******************************************************
/*
/* Function callback handlers
/*
*******************************************************/

// The argument is missing if the app sent something that isn't a number
static float numberArg(ArduinoJson::JsonObject &inJson){
  const char *arg = inJson["arg"].asString();
  return arg ? atof(arg) : 0;
}

static boolean booleanArg(ArduinoJson::JsonObject &inJson){
  const char *arg = inJson["arg"].asString();
  return !arg || strcmp(arg, "false");
}

static void _version(ArduinoJson::JsonObject &inJson, ArduinoJson::JsonObject &outJson){
  outJson["msg"] = Mirobot::mainInstance->versionStr;
}

static void _pause(ArduinoJson::JsonObject &inJson, ArduinoJson::JsonObject &outJson){
  Mirobot::mainInstance->pause();
}

static void _resume(ArduinoJson::JsonObject &inJson, ArduinoJson::JsonObject &outJson){
  Mirobot::mainInstance->resume();
}

static void _stop(ArduinoJson::JsonObject &inJson, ArduinoJson::JsonObject &outJson){
  Mirobot::mainInstance->stop();
}

static void _collideState(ArduinoJson::JsonObject &inJson, ArduinoJson::JsonObject &outJson){
  switch(Mirobot::mainInstance->collideState()){
    case NONE:
      outJson["msg"] = "none";
      break;
    case LEFT:
      outJson["msg"] = "left";
      break;
    case RIGHT:
      outJson["msg"] = "right";
      break;
    case BOTH:
      outJson["msg"] = "both";
      break;
  }
}

static void _collideNotify(ArduinoJson::JsonObject &inJson, ArduinoJson::JsonObject &outJson){
  Mirobot::mainInstance->collideNotify = booleanArg(inJson);
}

static void _followState(ArduinoJson::JsonObject &inJson, ArduinoJson::JsonObject &outJson){
  outJson["msg"] = Mirobot::mainInstance->followState();
}

static void _followNotify(ArduinoJson::JsonObject &inJson, ArduinoJson::JsonObject &outJson){
  Mirobot::mainInstance->followNotify = booleanArg(inJson);
}

static void _slackCalibration(ArduinoJson::JsonObject &inJson, ArduinoJson::JsonObject &outJson){
  outJson["msg"] = Mirobot::mainInstance->settings.slackCalibration;
}

static void _moveCalibration(ArduinoJson::JsonObject &inJson, ArduinoJson::JsonObject &outJson){
  outJson.set("msg", Mirobot::mainInstance->settings.moveCalibration, 5); // the default is only 2 decimal places
}

static void _turnCalibration(ArduinoJson::JsonObject &inJson, ArduinoJson::JsonObject &outJson){
  outJson.set("msg", Mirobot::mainInstance->settings.turnCalibration, 5);
}

static void _calibrateMove(ArduinoJson::JsonObject &inJson, ArduinoJson::JsonObject &outJson){
  Mirobot::mainInstance->calibrateMove(numberArg(inJson));
}

static void _calibrateTurn(ArduinoJson::JsonObject &inJson, ArduinoJson::JsonObject &outJson){
  Mirobot::mainInstance->calibrateTurn(numberArg(inJson));
}

static void _resetCalibration(ArduinoJson::JsonObject &inJson, ArduinoJson::JsonObject &outJson){
  Mirobot::mainInstance->resetCalibration();
}

static void _forward(ArduinoJson::JsonObject &inJson, ArduinoJson::JsonObject &outJson){
  Mirobot::mainInstance->forward(numberArg(inJson));
}

static void _back(ArduinoJson::JsonObject &inJson, ArduinoJson::JsonObject &outJson){
  Mirobot::mainInstance->back(numberArg(inJson));
}

static void _right(ArduinoJson::JsonObject &inJson, ArduinoJson::JsonObject &outJson){
  Mirobot::mainInstance->right(numberArg(inJson));
}

static void _left(ArduinoJson::JsonObject &inJson, ArduinoJson::JsonObject &outJson){
  Mirobot::mainInstance->left(numberArg(inJson));
}

static void _penup(ArduinoJson::JsonObject &inJson, ArduinoJson::JsonObject &outJson){
  Mirobot::mainInstance->penup();
}

static void _pendown(ArduinoJson::JsonObject &inJson, ArduinoJson::JsonObject &outJson){
  Mirobot::mainInstance->pendown();
}

static void _follow(ArduinoJson::JsonObject &inJson, ArduinoJson::JsonObject &outJson){
  Mirobot::mainInstance->follow();
}

static void _collide(ArduinoJson::JsonObject &inJson, ArduinoJson::JsonObject &outJson){
  Mirobot::mainInstance->collide();
}

static void _beep(ArduinoJson::JsonObject &inJson, ArduinoJson::JsonObject &outJson){
  const char *arg = inJson["arg"].asString();
  float duration = arg ? atof(arg) : BEEP_DEFAULT;
  Mirobot::mainInstance->beep(duration > 0 ? constrain(duration, 1, BEEP_MAX) : 0);
}

#ifdef ESP8266
static void _speed(ArduinoJson::JsonObject &inJson, ArduinoJson::JsonObject &outJson){
  outJson["msg"] = Mirobot::mainInstance->settings.speed;
}

static void _setSpeed(ArduinoJson::JsonObject &inJson, ArduinoJson::JsonObject &outJson){
  Mirobot::mainInstance->setSpeed(numberArg(inJson));
}
#endif //ESP8266

static void _calibrateSlack(ArduinoJson::JsonObject &inJson, ArduinoJson::JsonObject &outJson){
  Mirobot::mainInstance->calibrateSlack(numberArg(inJson));
}

static void _calibrateRightSlack(ArduinoJson::JsonObject &inJson, ArduinoJson::JsonObject &outJson){
  Mirobot::mainInstance->calibrateRightSlack(numberArg(inJson));
}

static void _calibrateLeftSlack(ArduinoJson::JsonObject &inJson, ArduinoJson::JsonObject &outJson){
  Mirobot::mainInstance->calibrateLeftSlack(numberArg(inJson));
}

static void _leftSlackCalibration(ArduinoJson::JsonObject &inJson, ArduinoJson::JsonObject &outJson){
  outJson["msg"] = Mirobot::mainInstance->settings.leftSlackCalibration;
}

static void _wheelBalance(ArduinoJson::JsonObject &inJson, ArduinoJson::JsonObject &outJson){
  outJson.set("msg", Mirobot::mainInstance->settings.wheelBalance, 5);
}

static void _calibrateBalance(ArduinoJson::JsonObject &inJson, ArduinoJson::JsonObject &outJson){
  Mirobot::mainInstance->calibrateBalance(numberArg(inJson));
}

static void _arc(ArduinoJson::JsonObject &inJson, ArduinoJson::JsonObject &outJson){
  if(inJson["arg"].is<JsonArray&>() && inJson["arg"].size() == 2){
    Mirobot::mainInstance->arc(inJson["arg"][0].as<float>(), inJson["arg"][1].as<float>());
  }
}

#ifdef ESP8266
static void _updateFirmware(ArduinoJson::JsonObject &inJson, ArduinoJson::JsonObject &outJson){
  Mirobot::mainInstance->_updateFWflag = true;
}
static void _updateUI(ArduinoJson::JsonObject &inJson, ArduinoJson::JsonObject &outJson){
  Mirobot::mainInstance->_updateUIflag = true;
}
#endif //ESP8266