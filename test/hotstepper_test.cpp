// Tests the motors of Mirobot v1 and v2. Use test/run.sh to build and run it
#include <stdio.h>
#include "../src/lib/HotStepper.h"

volatile uint8_t PORTB, PORTC, PORTD, DDRB, DDRC, DDRD, TCCR1A, TCCR1B, TIMSK1, SREG;
volatile uint16_t TCNT1, OCR1A;
HotStepper rightMotor(&PORTB, 0x0F);
HotStepper leftMotor(&PORTD, 0xF0);

int failures = 0;
void check(bool ok, const char *what){
  if(!ok) failures++;
  printf("%s %s\n", ok ? "ok  " : "FAIL", what);
}

// Follows the coils, the same way that the motor does
struct Rotor {
  long position = 0;
  int phase = 0;
  bool skipped = false;
  void follow(int coils){
    if(!coils) return;
    int next = coils == 1 ? 0 : coils == 2 ? 1 : coils == 4 ? 2 : coils == 8 ? 3 : -1;
    int change = (next - phase) & 3;
    if(next < 0 || change == 2) skipped = true;
    if(change == 1) position++;
    if(change == 3) position--;
    phase = next;
  }
} right, left;

long rightDone, leftDone; // when each of them finished
void run(long ticks = 100000000){
  rightDone = leftDone = 0;
  for(long t = 1; t <= ticks && TCCR1B; t++){
    long r = right.position, l = left.position;
    HotStepper::triggerTop();
    right.follow(PORTB & 0x0F);
    left.follow(PORTD >> 4);
    if(right.position != r) rightDone = t;
    if(left.position != l) leftDone = t;
  }
}

int main(){
  HotStepper::begin();
  // The timer reaches 100 every 3ms, which is one step
  rightMotor.turn(1000, FORWARD, 1000);
  leftMotor.turn(-250, FORWARD, 1000);
  run();
  check(right.position == 1000 && left.position == -250, "both wheels go the right distance");
  check(labs(rightDone - leftDone) <= 100, "and finish together");
  check(rightDone == 100000, "at a step every 3ms");
  check(!PORTB && !PORTD && !TCCR1B, "and then turn off");

  right.position = left.position = 0;
  long wanted = 0;
  for(int i = 0; i < 200; i++){
    int steps = (i * 7) % 23 - 9;
    wanted += steps;
    rightMotor.turn(steps, FORWARD, 30);
    leftMotor.turn(steps, BACKWARD, 30);
    run();
  }
  check(right.position == wanted && left.position == -wanted, "lots of short moves add up");
  check(!right.skipped && !left.skipped, "without skipping");

  right.position = 0;
  rightMotor.turn(100, FORWARD);
  run(5000);
  rightMotor.pause();
  run(5000);
  check(right.position == 50 && !rightMotor.ready(), "pause holds");
  rightMotor.resume();
  run();
  check(right.position == 100 && rightMotor.ready(), "resume finishes the move");
  rightMotor.turn(0, FORWARD, 0);
  check(rightMotor.ready() && !TCCR1B, "nothing to do is finished straight away");

  printf(failures ? "\n%d FAILED\n" : "\nAll passed\n", failures);
  return failures ? 1 : 0;
}
