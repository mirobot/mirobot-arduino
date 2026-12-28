#ifndef __HotStepper_h__
#define __HotStepper_h__

#include "Arduino.h"

#define FORWARD 1
#define BACKWARD 0

#define PULSE_PER_3MS 100

class HotStepper {
  public:
    HotStepper(volatile uint8_t* port, byte offset);
    static void begin();
    void instanceSetup();
    void turn(long steps, byte direction);
    void turn(long steps, byte direction, long periods);
    boolean ready();
    long remaining();
    void release();
    static void triggerTop();
    void pause();
    void resume();
    void stop();
    boolean checkReady();
  private:
    static HotStepper *firstInstance;
    HotStepper *nextInstance;
    void addNext(HotStepper *ref);
    boolean _paused;
    volatile uint8_t* _port;
    byte _pinmask;
    volatile long _remaining;
    long _steps;
    long _periods;
    long _progress;
    static void disableInterrupts();
    static void enableInterrupts();
    byte _dir;
    byte _position;
    byte nextStep();
    void setStep(byte);
    void setNextStep();
    void trigger();
    byte pad(byte, byte);
    int counter;
};

#endif
