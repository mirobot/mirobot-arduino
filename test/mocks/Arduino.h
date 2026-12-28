// Just enough of the Arduino environment to run the firmware on a computer
#pragma once
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cmath>
#include <cstddef>
#include <algorithm>
#include <functional>
#include <map>
#include <string>
#include <vector>

// The same pins as Mirobot.h
#define SHIFT_REG_DATA  12
#define SHIFT_REG_CLOCK 13
#define SHIFT_REG_LATCH 14

typedef uint8_t byte;
typedef bool boolean;
#define HIGH 1
#define LOW 0
#define OUTPUT 1
#define MSBFIRST 1
#define IRAM_ATTR
#define PROGMEM
#define abs(x) ((x)>0?(x):-(x))
#define max(a,b) ((a)>(b)?(a):(b))
#define constrain(x,a,b) ((x)<(a)?(a):((x)>(b)?(b):(x)))
#define B0000 0
#define B0001 1
#define B0010 2
#define B0100 4
#define B1000 8
#define B1111 15
#define B1001000 72

extern unsigned long mockMicros;
extern void (*mockTimer)();
extern bool mockTimerOn;
extern bool mockToneTimer;
extern uint8_t mockShift, mockCoils, mockPins[17];

inline unsigned long micros(){ return mockMicros; }
inline unsigned long millis(){ return mockMicros / 1000; }
extern void (*mockDelay)(unsigned long);
inline void delay(unsigned long ms){ if(mockDelay) mockDelay(ms); }
inline void delayMicroseconds(unsigned int){}
inline void pinMode(int, int){}
// The shift register that drives the motors. Bits go in when the clock goes high
inline void digitalWrite(int pin, int value){
  if(pin == SHIFT_REG_CLOCK && value && !mockPins[pin]) mockShift = mockShift << 1 | mockPins[SHIFT_REG_DATA];
  if(pin == SHIFT_REG_LATCH && value && !mockPins[pin]) mockCoils = mockShift;
  mockPins[pin] = value;
}
// Like the real one, this keeps the timer until noTone is called
inline void tone(int, int, unsigned long){ mockToneTimer = true; }
inline void noTone(int){ mockToneTimer = false; }

#define TIM_DIV1 0
#define TIM_EDGE 0
#define TIM_LOOP 1
#define clockCyclesPerMicrosecond() 80
inline void timer1_disable(){ mockTimerOn = false; }
inline void timer1_isr_init(){}
inline void timer1_attachInterrupt(void (*fn)()){ mockTimer = fn; }
inline void timer1_enable(int, int, int){ mockTimerOn = true; }
inline void timer1_write(uint32_t){}

struct MockSerial {
  void begin(long){}
  template<class T> void print(T){}
  template<class T> void println(T){}
};
extern MockSerial Serial;
