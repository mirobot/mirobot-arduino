#ifdef ESP8266
#include "Arduino.h"
#include "ShiftStepper.h"

ShiftStepper *ShiftStepper::firstInstance;
int ShiftStepper::data_pin;
int ShiftStepper::clock_pin;
int ShiftStepper::latch_pin;
uint8_t ShiftStepper::lastBits;
uint8_t ShiftStepper::currentBits;
volatile int ShiftStepper::holdCounter;
int ShiftStepper::speedCounter = UCOUNTER_DEFAULT;

ShiftStepper::ShiftStepper(int offset) {
  _remaining = 0;
  _paused = false;
  motor_offset = offset;
  currentStep = 0;
  _ramp = 0;
  microCounter = UCOUNTER_DEFAULT;
  if(firstInstance){
    firstInstance->addNext(this);
  }else{
    firstInstance = this;
  }
}

void ShiftStepper::setup(int _data_pin, int _clock_pin, int _latch_pin){
  data_pin  = _data_pin;
  clock_pin = _clock_pin;
  latch_pin = _latch_pin;
  pinMode(data_pin,  OUTPUT);
  pinMode(clock_pin, OUTPUT);
  pinMode(latch_pin, OUTPUT);
  pinMode(5, OUTPUT);
  digitalWrite(data_pin,  LOW);
  digitalWrite(clock_pin, LOW);
  digitalWrite(latch_pin, LOW);
  lastBits = 0;
  currentBits = 0;
  releaseAll();
  if(firstInstance){
    firstInstance->instanceSetup();
  }
}

void ShiftStepper::instanceSetup(){
  currentStep = 0;
  if(nextInstance){
    nextInstance->instanceSetup();
  }
}

void ShiftStepper::addNext(ShiftStepper *ref){
  if(nextInstance){
    nextInstance->addNext(ref);
  }else{
    nextInstance = ref;
  }
}

void ShiftStepper::pause(){
  _paused = true;
}

void ShiftStepper::resume(){
  if(_paused) _ramp = RAMP_STEPS; // it's starting from a standstill again
  _paused = false;
}

void ShiftStepper::stop(){
  _remaining = 0;
}

// A percentage of the normal speed. It's used from the next move
void ShiftStepper::setSpeed(int percent){
  speedCounter = (UCOUNTER_DEFAULT) * 100 / percent;
}

void ShiftStepper::turn(long steps, byte direction){
  turn(steps, direction, steps);
}

// Spread the steps evenly over a number of step periods. This lets motors which need to go
// different distances start and finish at the same time.
void ShiftStepper::turn(long steps, byte direction, long periods){
  if(steps < 0){
    steps = -steps;
    direction = !direction;
  }
  if(periods < 0) periods = -periods;
  if(periods < steps) periods = steps;
  _remaining = 0; // so that the interrupt leaves the other values alone while we change them
  _dir = direction;
  _steps = steps;
  _periods = periods;
  _progress = 0;
  // The ramp goes by the step periods instead of the steps, so that the motors stay together
  _counter = speedCounter;
  _rampCounter = _counter < RAMP_START_COUNTER ? (RAMP_START_COUNTER - _counter) / RAMP_STEPS : 0;
  _ramp = RAMP_STEPS;
  microCounter = UCOUNTER_DEFAULT;
  _remaining = steps;
  if(steps > 0) startTimer();
}

boolean ShiftStepper::ready(){
  return (_remaining == 0);
}

long ShiftStepper::remaining(){
  return _remaining;
}

byte IRAM_ATTR ShiftStepper::nextStep(){
  switch(currentStep){
    case B0000:
    case B0001:
      return (_dir == FORWARD ? B0010 : B1000);
    case B0010:
      return (_dir == FORWARD ? B0100 : B0001);
    case B0100:
      return (_dir == FORWARD ? B1000 : B0010);
    case B1000:
      return (_dir == FORWARD ? B0001 : B0100);
    default:
      return B0000;
  }
}

void IRAM_ATTR ShiftStepper::setNextStep(){
  if(_remaining > 0 && !_paused && !--microCounter){
    microCounter = _counter + _ramp * _rampCounter;
    if(_ramp > 0) _ramp--;
    _progress += _steps;
    if(_progress >= _periods){
      _progress -= _periods;
      _remaining--;
      updateBits(nextStep());
    }
  }
}

// Returns whether any of the motors still have steps to do
boolean IRAM_ATTR ShiftStepper::trigger(){
  setNextStep();
  boolean busy = _remaining > 0;
  if(nextInstance && nextInstance->trigger()) busy = true;
  return busy;
}

void IRAM_ATTR ShiftStepper::updateBits(uint8_t bits){
  currentStep = bits;
  bits &= B1111;
  bits <<= (motor_offset*4);
  currentBits &= ~(B1111 << (motor_offset *4));
  currentBits |= bits;
}

// This is used instead of shiftOut because that isn't in RAM. Interrupts can't run code from the
// flash while the settings are being saved to it.
void IRAM_ATTR ShiftStepper::writeRegister(uint8_t bits){
  for(uint8_t mask = 0x80; mask; mask >>= 1){
    digitalWrite(data_pin, bits & mask ? HIGH : LOW);
    digitalWrite(clock_pin, HIGH);
    digitalWrite(clock_pin, LOW);
  }
  digitalWrite(latch_pin, HIGH);
  digitalWrite(data_pin,  LOW);
  digitalWrite(clock_pin, LOW);
  digitalWrite(latch_pin, LOW);
}

void IRAM_ATTR ShiftStepper::sendBits(){
  if(currentBits != lastBits){
    lastBits = currentBits;
    writeRegister(currentBits);
  }
}
// Turn off the coils to save battery. The motors remember which coil they stopped at so that the
// next move carries on from the right place.
void IRAM_ATTR ShiftStepper::releaseAll(){
  lastBits = 0;
  writeRegister(0);
}

void IRAM_ATTR ShiftStepper::triggerTop(){
  if(firstInstance && firstInstance->trigger()){
    holdCounter = HOLD_COUNTER;
  }else if(!--holdCounter){
    // Every motor has finished and had time to reach its last step
    releaseAll();
    stopTimer();
    return;
  }
  sendBits();
}

// Don't keep holding the motors, but still give them time to reach their last step
void ShiftStepper::releaseSoon(){
  if(holdCounter > UCOUNTER_DEFAULT) holdCounter = UCOUNTER_DEFAULT;
}

// Stop everything straight away, so that something else can use the timer
void ShiftStepper::release(){
  stopTimer();
  releaseAll();
}

void ShiftStepper::startTimer(){
  holdCounter = HOLD_COUNTER;
  // Initialise the timers
  timer1_disable();
  timer1_isr_init();
  timer1_attachInterrupt(ShiftStepper::triggerTop);
  timer1_enable(TIM_DIV1, TIM_EDGE, TIM_LOOP);
  timer1_write(clockCyclesPerMicrosecond() * BASE_INTERRUPT_US);
}

void IRAM_ATTR ShiftStepper::stopTimer(){
  timer1_disable();
}


#endif
