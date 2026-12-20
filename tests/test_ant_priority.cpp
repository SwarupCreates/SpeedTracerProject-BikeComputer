#include <cassert>
#include "../firmware/src/ant_priority.h"

int main() {
  assert(AntPriority::needsBle(0,false,4,true,false)); // HeartBLE with ANT cadence
  assert(!AntPriority::needsBle(2,true,4,true,false)); // suppress redundant BLE
  assert(AntPriority::needsBle(2,true,0,true,false)); // lost cadence
  assert(!AntPriority::needsBle(2,true,0,true,true)); // skip cadence on foot
  assert(AntPriority::needsBle(0,true,0,true,true)); // fallback HR on foot
  AntPriority p;
  assert(!p.update(0,0,0,false,false)); // BLE only
  assert(p.update(1,4,0,false,false));  // saved cadence
  assert(p.update(4000,4,0,false,false));
  assert(!p.update(4001,4,0,false,false)); // fallback
  assert(!p.update(8000,4,0,false,false)); // no retry loop
  assert(p.update(8100,4,0,true,false)); // start cycling
  assert(!p.update(8200,4,4,true,false));
  assert(!p.update(9000,4,0,true,false)); // lost signal, keep BLE eligible
  assert(!p.update(9100,4,0,true,true)); // running
  assert(p.update(9200,5,4,true,true)); // HR still gets priority
  assert(!p.update(9300,5,1,true,true));
  assert(p.update(9400,5,1,true,false)); // cycling needs both
  assert(!p.update(9500,5,5,true,false));
  assert(!p.update(9600,0,0,true,false)); // disabled
  assert(p.update(0xffffff00U,1,0,true,false));
  assert(p.update(3743,1,0,true,false));
  assert(!p.update(3744,1,0,true,false));
}
