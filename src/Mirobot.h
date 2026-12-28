#ifndef Mirobot_h
#define Mirobot_h

#include "Arduino.h"
#include <Marceau.h>
#include <EEPROM.h>
#include <stddef.h>
#include "lib/StepTracker.h"

#ifdef AVR
#include "lib/HotStepper.h"
#endif

#ifdef ESP8266
#include "lib/ShiftStepper.h"
#include "lib/Discovery.h"
#include "lib/WS2812B.h"
#include <Wire.h>
#include <ESP8266httpUpdate.h>
#endif

// The steppers have a gear ratio of 1:63.7 and have 32 steps per turn. 32 x 63.7 = 2038.4
#define STEPS_PER_TURN    2038.0f

#define CIRCUMFERENCE_MM_V1  251.3f
#define WHEEL_DISTANCE_V1    126.0f
#define PENUP_DELAY_V1 1200
#define PENDOWN_DELAY_V1 2000

#define CIRCUMFERENCE_MM_V2  256.0f
#define WHEEL_DISTANCE_V2    120.0f
#define PENUP_DELAY_V2 2000
#define PENDOWN_DELAY_V2 1100

#define STEPS_PER_MM_V1      STEPS_PER_TURN / CIRCUMFERENCE_MM_V1
#define STEPS_PER_DEGREE_V1  ((WHEEL_DISTANCE_V1 * 3.1416) / 360) * STEPS_PER_MM_V1
#define STEPS_PER_MM_V2      STEPS_PER_TURN / CIRCUMFERENCE_MM_V2
#define STEPS_PER_DEGREE_V2  ((WHEEL_DISTANCE_V2 * 3.1416) / 360) * STEPS_PER_MM_V2


#define MIROBOT_SUB_VERSION "1.2"

#define EEPROM_OFFSET 0
#define MAGIC_BYTE_1 0xF0
#define MAGIC_BYTE_2 0x0D
#define MIROBOT_SETTINGS_VERSION 3
// Where the settings were when Marceau was older than 0.1.0 and had smaller settings of its own
#define OLD_SETTINGS_OFFSET 222

#define NOTE_C4  262

#define SERVO_PULSES 15

// Marceau has its own version of this
#undef SLACK_CAL_DEFAULT
#define SLACK_CAL_DEFAULT 14
#define SLACK_CAL_MAX 49
// How long to wait between the rocks of the slack calibration, in ms
#define SLACK_CAL_PAUSE 500
#define BALANCE_CAL_MAX 0.1f
// Percentages of the normal speed
#define SPEED_DEFAULT 100
#define SPEED_MIN 25
#define SPEED_MAX 100
#define MAX_STEPS 1e7f       // more than 1 km
#define BEEP_DEFAULT 500     // ms, if the length is left out
#define BEEP_MAX 3600000     // ms

#ifdef AVR
  #define SERVO_PIN 3

  #define SPEAKER_PIN 9

  #define STATUS_LED_PIN 13

  #define LEFT_LINE_SENSOR  A0
  #define RIGHT_LINE_SENSOR A1

  #define LEFT_COLLIDE_SENSOR  A3
  #define RIGHT_COLLIDE_SENSOR A2
#endif

#ifdef ESP8266
  #define SERVO_PIN 4

  #define SHIFT_REG_DATA  12
  #define SHIFT_REG_CLOCK 13
  #define SHIFT_REG_LATCH 14

  #define SPEAKER_PIN 5

  #define LINE_LED_ENABLE 16

  #define STATUS_LED_PIN 15

  #define PCF8591_ADDRESS B1001000
  #define I2C_DATA  0u
  #define I2C_CLOCK 2u
#endif

typedef enum {UP, DOWN} penState_t;
typedef enum {NONE=0, RIGHT, LEFT, BOTH} collideState_t;
typedef enum {NORMAL, RIGHT_REVERSE, RIGHT_TURN, LEFT_REVERSE, LEFT_TURN} collideStatus_t;

struct MirobotSettings {
  uint8_t      settingsVersion;
  unsigned int slackCalibration; // for the right motor
  float        moveCalibration;
  float        turnCalibration;
#ifdef ESP8266
  bool         discovery;
#endif
  // Added in version 3. Only ever add to the end so that older settings can still be read
  unsigned int leftSlackCalibration;
  float        wheelBalance;     // 0.01 gives the right wheel 1% more steps and the left 1% less
  unsigned int speed;
};

static void _version(ArduinoJson::JsonObject &inJson, ArduinoJson::JsonObject &outJson);
static void _pause(ArduinoJson::JsonObject &inJson, ArduinoJson::JsonObject &outJson);
static void _resume(ArduinoJson::JsonObject &inJson, ArduinoJson::JsonObject &outJson);
static void _stop(ArduinoJson::JsonObject &inJson, ArduinoJson::JsonObject &outJson);
static void _collideState(ArduinoJson::JsonObject &inJson, ArduinoJson::JsonObject &outJson);
static void _collideNotify(ArduinoJson::JsonObject &inJson, ArduinoJson::JsonObject &outJson);
static void _followState(ArduinoJson::JsonObject &inJson, ArduinoJson::JsonObject &outJson);
static void _followNotify(ArduinoJson::JsonObject &inJson, ArduinoJson::JsonObject &outJson);
static void _slackCalibration(ArduinoJson::JsonObject &inJson, ArduinoJson::JsonObject &outJson);
static void _moveCalibration(ArduinoJson::JsonObject &inJson, ArduinoJson::JsonObject &outJson);
static void _turnCalibration(ArduinoJson::JsonObject &inJson, ArduinoJson::JsonObject &outJson);
static void _calibrateMove(ArduinoJson::JsonObject &inJson, ArduinoJson::JsonObject &outJson);
static void _calibrateTurn(ArduinoJson::JsonObject &inJson, ArduinoJson::JsonObject &outJson);
static void _forward(ArduinoJson::JsonObject &inJson, ArduinoJson::JsonObject &outJson);
static void _back(ArduinoJson::JsonObject &inJson, ArduinoJson::JsonObject &outJson);
static void _right(ArduinoJson::JsonObject &inJson, ArduinoJson::JsonObject &outJson);
static void _left(ArduinoJson::JsonObject &inJson, ArduinoJson::JsonObject &outJson);
static void _penup(ArduinoJson::JsonObject &inJson, ArduinoJson::JsonObject &outJson);
static void _pendown(ArduinoJson::JsonObject &inJson, ArduinoJson::JsonObject &outJson);
static void _follow(ArduinoJson::JsonObject &inJson, ArduinoJson::JsonObject &outJson);
static void _collide(ArduinoJson::JsonObject &inJson, ArduinoJson::JsonObject &outJson);
static void _beep(ArduinoJson::JsonObject &inJson, ArduinoJson::JsonObject &outJson);
static void _calibrateSlack(ArduinoJson::JsonObject &inJson, ArduinoJson::JsonObject &outJson);
static void _calibrateRightSlack(ArduinoJson::JsonObject &inJson, ArduinoJson::JsonObject &outJson);
static void _calibrateLeftSlack(ArduinoJson::JsonObject &inJson, ArduinoJson::JsonObject &outJson);
static void _leftSlackCalibration(ArduinoJson::JsonObject &inJson, ArduinoJson::JsonObject &outJson);
static void _wheelBalance(ArduinoJson::JsonObject &inJson, ArduinoJson::JsonObject &outJson);
static void _calibrateBalance(ArduinoJson::JsonObject &inJson, ArduinoJson::JsonObject &outJson);
static void _resetCalibration(ArduinoJson::JsonObject &inJson, ArduinoJson::JsonObject &outJson);
static void _arc(ArduinoJson::JsonObject &inJson, ArduinoJson::JsonObject &outJson);
#ifdef ESP8266
static void _speed(ArduinoJson::JsonObject &inJson, ArduinoJson::JsonObject &outJson);
static void _setSpeed(ArduinoJson::JsonObject &inJson, ArduinoJson::JsonObject &outJson);
static void _updateFirmware(ArduinoJson::JsonObject &inJson, ArduinoJson::JsonObject &outJson);
static void _updateUI(ArduinoJson::JsonObject &inJson, ArduinoJson::JsonObject &outJson);
#endif //ESP8266

class Mirobot {
  public:
    Mirobot();
    void begin();
    void begin(unsigned char);
    void enableSerial();
    void forward(float distance);
    void back(float distance);
    void right(float angle);
    void left(float angle);
    void penup();
    void pendown();
    void pause();
    void resume();
    void stop();
    void follow();
    int  followState();
    void collide();
    collideState_t collideState();
    void beep(int);
    void arc(float, float);
    boolean ready();
    void loop();
    void calibrateSlack(int);
    void calibrateRightSlack(int);
    void calibrateLeftSlack(int);
    void calibrateBalance(float);
    void calibrateMove(float);
    void calibrateTurn(float);
    void resetCalibration();
    static Mirobot getMeArmInstance();
#ifdef ESP8266
    void enableWifi();
    void setSpeed(int);
    void updateFirmware();
    void updateHandler();
    void updateUI();
    boolean _updateFWflag = false;
    boolean _updateUIflag = false;
#endif
    static Mirobot * mainInstance;
    char hwVersion;
    char versionStr[9];
    MirobotSettings settings;
    boolean blocking;
    boolean collideNotify;
    boolean followNotify;
  private:
    void wait();
    void followHandler();
    void collideHandler();
    void ledHandler();
    void servoHandler();
    void autoHandler();
    void readSensors();
    void sensorNotifier();
    void checkState();
    void initSettings();
    void defaultCalibration();
    void saveSettings();
    boolean loadSettings(uint16_t offset, uint8_t version);
    void checkReady();
    void version(char);
    void initCmds();
    void beginSerial();
#ifdef ESP8266
    void generateAPName(char * name);
    void beginWifi();
    void sendDiscovery();
#endif
    char lastCollideState;
    int lastFollowState;
    collideStatus_t _collideStatus;
    unsigned long lastLedChange;
    Mirobot& self() { return *this; }
    penState_t penState;
    void setPenState(penState_t);
    void moveMotors(float, float);
    void turnMotors(long, long);
    void movementHandler();
    boolean movementComplete();
    void calibrateHandler();
    void endSlackCalibration();
    unsigned long next_servo_pulse;
    unsigned long next_led_pulse = 0;
    unsigned char servo_pulses_left;
    boolean paused;
    boolean following;
    boolean colliding;
    float steps_per_mm;
    float steps_per_degree;
    int penup_delay;
    int pendown_delay;
    float wheel_distance;
    long beepComplete;
    boolean calibratingRightSlack = false;
    boolean calibratingLeftSlack = false;
    long rightRocked = 0;
    long leftRocked = 0;
    unsigned long lastRock = 0;
    // The move to do once the slack in the gears has been taken up
    boolean movePending = false;
    long pendingRight;
    long pendingLeft;
    StepTracker rightTracker;
    StepTracker leftTracker;
    long nextADCRead;
    bool serialEnabled = false;
    boolean leftCollide;
    boolean rightCollide;
    uint8_t leftLineSensor;
    uint8_t rightLineSensor;
    boolean wifiEnabled = false;
    long nextDiscovery = 0;
    uint32_t lastLEDColour;
};

#endif
