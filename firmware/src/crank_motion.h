#pragma once
#include <cmath>

struct CrankMotion {
  float rpm=0, angle=-39;
  void advance(float target,float seconds) {
    if (!(target>0)) target=0;
    // Integrate the exponential response exactly so frame rate cannot change RPM.
    float tau=target>rpm ? .36f : .10f;
    float delta=(target-rpm)*(1.f-std::exp(-seconds/tau));
    angle=std::fmod(angle+6.f*(target*seconds-tau*delta)+360.f,360.f);
    rpm+=delta;
    if (target==0 && rpm<.25f) rpm=0;
  }
};
