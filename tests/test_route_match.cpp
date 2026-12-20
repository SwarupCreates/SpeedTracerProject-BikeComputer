#include "../firmware/src/route_match.h"
#include <cassert>
#include <cstdio>
struct Point {double lat,lon;};
constexpr double meter=1./111320.;
int main(){
  Point route[]={{0,0},{0,0},{0,200*meter},{100*meter,200*meter}};
  RouteMatch m;
  m.reset(route,4);
  auto fix=[&](int x,int y,int sec,float acc=5){
    return m.update(route,y*meter,x*meter,acc,5,sec*1000);
  };
  for(int x=0;x<=160;x+=5)assert(fix(x,14,x/5));
  assert(std::fabs(m.progress.fraction-.8f)<.001f);
  assert(fix(157,14,33) && m.progress.meters>=159.99f);
  assert(!fix(160,60,34) && !m.diverted(34000));
  assert(fix(170,14,35));
  assert(fix(195,1,40));
  assert(fix(201,8,42) && m.progress.segment==2);
  for(int t=43;t<=52;t++)assert(!fix(250,8,t,19));
  assert(!m.diverted(52000));
  for(int t=53;t<=58;t++)assert(!fix(250,8,t));
  assert(m.diverted(58000));
  assert(fix(202,30,59) && !m.diverted(59000));
  Point loop[]={{0,0},{0,100*meter},{100*meter,100*meter},{0,0}};
  m.reset(loop,4);
  assert(m.update(loop,0,0,5,3,0));
  assert(m.update(loop,2*meter,2*meter,5,3,500));
  assert(m.progress.segment==0);
  puts("PASS: duplicate points, long segment, parallel path, jitter, turn, poor accuracy, diversion, rejoin, loop");
}
