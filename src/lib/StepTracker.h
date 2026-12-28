#ifndef __StepTracker_h__
#define __StepTracker_h__
#include <math.h>

/*
  Keeps track of one motor between moves. Steps are positive for FORWARD and negative for BACKWARD.
*/
class StepTracker {
  public:
    // The motor can only do whole steps, so carry what's left over to the next move.
    // Otherwise drawings made from lots of small moves get gradually further out.
    long wholeSteps(float steps){
      steps += remainder;
      long whole = lroundf(steps);
      remainder = steps - whole;
      return whole;
    }

    // The extra steps needed to take up the slack in the gears before moving
    long slackSteps(long steps, unsigned int slack){
      if(steps == 0) return 0;
      int newDirection = steps > 0 ? 1 : -1;
      bool changed = direction != 0 && newDirection != direction;
      direction = newDirection;
      return changed ? newDirection * (long)slack : 0;
    }

    void clearRemainder(){ remainder = 0; }

    // The way the motor last turned. 0 if it hasn't moved yet, so we don't know where the slack is
    int direction = 0;

  private:
    float remainder = 0;
};

#endif
