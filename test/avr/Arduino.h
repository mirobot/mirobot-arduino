// Just enough of the older boards to run their motors on this computer
#pragma once
#include <stdint.h>
#include <stdlib.h>
typedef uint8_t byte;
typedef bool boolean;
#define B0001 1
#define B0010 2
#define B0100 4
#define B1000 8
extern volatile uint8_t PORTB, PORTC, PORTD, DDRB, DDRC, DDRD, TCCR1A, TCCR1B, TIMSK1, SREG;
extern volatile uint16_t TCNT1, OCR1A;
enum { WGM12 = 3, CS10 = 0, OCIE1A = 1 };
#define clockCyclesPerMicrosecond() 16
#define cli()
#define sei()
#define ISR(name) void name()
