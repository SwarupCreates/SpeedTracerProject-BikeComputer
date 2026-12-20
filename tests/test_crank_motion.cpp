#include <initializer_list>
#include "../firmware/src/crank_motion.h"
#include <cassert>
#include <cstdio>
int main(){
  for(int hz : {10,25,40,60}){
    CrankMotion c;
    auto run=[&](int seconds,float target){
      for(int i=0;i<seconds*hz;++i)c.advance(target,1.f/hz);
    };
    run(1,90);
    assert(c.rpm>80 && c.rpm<90);
    run(4,90);
    float start=c.angle;
    run(1,90);
    assert(std::fabs(std::fmod(c.angle-start+360.f,360.f)-180)<.05);
    run(3,60);
    assert(std::fabs(c.rpm-60)<.1);
    run(1,0);
    assert(c.rpm>8 && c.rpm<10);
    run(3,0);
    assert(c.rpm==0);
    float stopped=c.angle;
    run(2,0);
    assert(c.angle==stopped);
    std::printf("%d fps passed\n",hz);
  }
}

