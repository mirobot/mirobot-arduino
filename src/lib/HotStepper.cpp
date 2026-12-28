#ifdef AVR

#include "Arduino.h"
#include "HotStepper.h"

HotStepper *HotStepper::firstInstance;

HotStepper::HotStepper(volatile uint8_t* port, byte pinmask) {
  _port = port;
  _pinmask = pinmask;
  _remaining = 0;
  _paused = false;
  _position = B0001;
  counter = PULSE_PER_3MS;
  release();
  if(firstInstance){
    firstInstance->addNext(this);
  }else{
    firstInstance = this;
  }
}

void HotStepper::addNext(HotStepper *ref){
  if(nextInstance){
    nextInstance->addNext(ref);
  }else{
    nextInstance = ref;
  }
}

void HotStepper::instanceSetup(){
  if(_port == &PORTB){
    DDRB |= _pinmask;
  }else if(_port == &PORTC){
    DDRC |= _pinmask;
  }else if(_port == &PORTD){
    DDRD |= _pinmask;
  }
  if(nextInstance){
    nextInstance->instanceSetup();
  }
}

void HotStepper::begin(){
  if(firstInstance){
    firstInstance->instanceSetup();
  }
  disableInterrupts();
}

void HotStepper::pause(){
  _paused = true;
}

void HotStepper::resume(){
  _paused = false;
}

void HotStepper::stop(){
  _remaining = 0;
}

void HotStepper::turn(long steps, byte direction){
  turn(steps, direction, steps);
}

// Spread the steps evenly over a number of step periods. This lets motors which need to go
// different distances start and finish at the same time.
void HotStepper::turn(long steps, byte direction, long periods){
  if(steps < 0){
    steps = -steps;
    direction = !direction;
  }
  if(periods < 0) periods = -periods;
  if(periods < steps) periods = steps;
  cli(); // so that the interrupt doesn't see some of the old values
  _dir = direction;
  _steps = steps;
  _periods = periods;
  _progress = 0;
  counter = PULSE_PER_3MS;
  _remaining = steps;
  sei();
  if(steps > 0) enableInterrupts();
}

boolean HotStepper::ready(){
  return remaining() == 0;
}

long HotStepper::remaining(){
  // It takes several instructions to read this, so it could change half way through
  uint8_t oldSREG = SREG;
  cli();
  long steps = _remaining;
  SREG = oldSREG;
  return steps;
}

byte HotStepper::nextStep(){
  // The pins are all off between moves, so carry on from where the motor was left. Starting from the
  // same place every time makes it skip
  switch(_position){
    case B0010:
      return (_dir == FORWARD ? B0100 : B0001);
    case B0100:
      return (_dir == FORWARD ? B1000 : B0010);
    case B1000:
      return (_dir == FORWARD ? B0001 : B0100);
    default:
      return (_dir == FORWARD ? B0010 : B1000);
  }
}

void HotStepper::setNextStep(){
  if(_remaining > 0 && !_paused){
    _progress += _steps;
    if(_progress >= _periods){
      _progress -= _periods;
      _remaining--;
      _position = nextStep();
      setStep(_position);
    }
  }else{
    release();
  }
}

void HotStepper::setStep(byte state){
  byte nextState = (byte)*_port;
  nextState &= ~_pinmask;
  nextState |= pad(state, _pinmask);
  *_port = nextState;
}

byte HotStepper::pad(byte input, byte mask){
  byte output = 0;
  for(char i=0; i<8; i++){
    if((mask & 1)){
      //We should use this pin
      if(input &1){
        output |= 0b10000000;
      }else{
        output &= 0b01111111;
      }
      input >>= 1;
    }
    if(i<7){
      output >>= 1;
      mask >>= 1;
    }
  }
  return output;
}

void HotStepper::release(){
  setStep(0);
  if(firstInstance && firstInstance->checkReady()){
    disableInterrupts();
  }
}

boolean HotStepper::checkReady(){
  if(nextInstance){
    return ready() && nextInstance->checkReady();
  }else{
    return ready();
  }
}

void HotStepper::enableInterrupts(){
  if(TCCR1A == 0 && TCCR1B == 0){
    // initialize Timer1 for a 3ms duty cycle
    cli();        // disable global interrupts
    TCNT1  = 0;   // initialize counter value to 0
    // set compare match register to desired timer count:
    OCR1A = ((48000 / PULSE_PER_3MS)-1) / (16/clockCyclesPerMicrosecond());
    // turn on CTC mode:
    TCCR1B |= (1 << WGM12);
    // Set CS10 bit for no prescaler:
    TCCR1B |= (1 << CS10);
    // enable timer compare interrupt:
    TIMSK1 |= (1 << OCIE1A);
    sei();        // enable global interrupts
  }
}

void HotStepper::disableInterrupts(){
  cli();        // disable global interrupts
  TCCR1A = 0;   // set entire TCCR1A register to 0
  TCCR1B = 0;   // same for TCCR1B
  sei();        // enable global interrupts
}

void HotStepper::trigger(){
  if(!--counter){
    counter = PULSE_PER_3MS;
    setNextStep();
  }
  if(nextInstance){
    nextInstance->trigger();
  }
}

void HotStepper::triggerTop(){
  if(firstInstance){
    firstInstance->trigger();
  }
}

ISR(TIMER1_COMPA_vect)
{
  HotStepper::triggerTop();
}

#endif //#ifdef AVR
