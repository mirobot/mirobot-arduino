#ifndef __ShiftStepper_h__
#define __ShiftStepper_h__
#include "Arduino.h"

#define FORWARD 1
#define BACKWARD 0

#define BASE_INTERRUPT_US 50
#define DEFAULT_STEP_PERIOD 3000
#define UCOUNTER_DEFAULT DEFAULT_STEP_PERIOD/BASE_INTERRUPT_US
// Moves start at half of the normal speed and speed up over this many steps, so that the motors don't slip
#define RAMP_STEPS 8
// Keep the motors powered for this long after a move. The next one normally starts before then, so the
// gears don't get a chance to spring back in between
#define HOLD_US 200000
#define HOLD_COUNTER (HOLD_US / BASE_INTERRUPT_US)
#define RAMP_START_COUNTER (2 * (UCOUNTER_DEFAULT))

class ShiftStepper {
  public:
    ShiftStepper(int);
    static void setup(int, int, int);
    void instanceSetup();
    void turn(long steps, byte direction);
    void turn(long steps, byte direction, long periods);
    boolean ready();
    long remaining();
    static void triggerTop();
    static void release();
    static void releaseSoon();
    static void setSpeed(int percent);
    void pause();
    void resume();
    void stop();
  private:
    static ShiftStepper *firstInstance;
    ShiftStepper *nextInstance;
    void addNext(ShiftStepper *ref);
    boolean _paused;
    volatile long _remaining;
    long _steps;
    long _periods;
    long _progress;
    byte _dir;
    byte nextStep();
    void setStep(byte);
    void setNextStep();
    boolean trigger();
    byte currentStep;
    static int data_pin;
    static int clock_pin;
    static int latch_pin;
    int microCounter;
    static int speedCounter;
    int _counter;
    int _rampCounter;
    volatile int _ramp;
    static volatile int holdCounter;
    int motor_offset;
    static uint8_t lastBits;
    static uint8_t currentBits;
    void updateBits(uint8_t bits);
    static void writeRegister(uint8_t bits);
    static void sendBits();
    static void releaseAll();
    static void startTimer();
    static void stopTimer();
};

#endif
