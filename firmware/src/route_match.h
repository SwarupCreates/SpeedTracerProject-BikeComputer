#pragma once
#include <cmath>
#include <cstdint>

// Local metric projection. Only display/navigation consume this state.
struct RouteMatch {
  struct Fix { int segment=0; float fraction=0, meters=0, error=1e9f; };
  Fix progress;
  float cumulative[512]{}, east=0;
  int count=0, misses=0;
  uint32_t firstMiss=0,lastMiss=0,lastGood=0;
  bool matched=false;
  template<class P> void reset(const P* pts,int n){
    count=n<=512?n:0;
    progress=Fix{};
    matched=false;
    misses=0;
    if(count<2)return;
    east=111320.f*std::cos(pts[0].lat*.01745329252f);
    for(int i=1;i<count;i++){
      float x=(pts[i].lon-pts[i-1].lon)*east,y=(pts[i].lat-pts[i-1].lat)*111320.f;
      cumulative[i]=cumulative[i-1]+std::sqrt(x*x+y*y);
    }
  }
  template<class P> Fix closest(const P* pts,double lat,double lon,float low,float high) const {
    Fix best;
    for(int i=0;i+1<count && cumulative[i]<=high;i++){
      float len=cumulative[i+1]-cumulative[i];
      if(len<.05f || cumulative[i+1]<low)continue;
      float x=(lon-pts[i].lon)*east,y=(lat-pts[i].lat)*111320.f;
      float dx=(pts[i+1].lon-pts[i].lon)*east,dy=(pts[i+1].lat-pts[i].lat)*111320.f;
      float t=fminf(1,fmaxf(0,(x*dx+y*dy)/(dx*dx+dy*dy)));
      float along=cumulative[i]+t*len;
      if(along<low || along>high)continue;
      x-=dx*t;y-=dy*t;
      float err=std::sqrt(x*x+y*y);
      if(err<best.error-.25f)best={i,t,along,err};
    }
    return best;
  }
  template<class P> bool update(const P* pts,double lat,double lon,float accuracy,float speed,uint32_t now){
    float reach=matched?fminf(400,40+fmaxf(4,speed+3)*((now-lastGood)*.001f)):1e9f;
    Fix candidate=closest(pts,lat,lon,progress.meters-22,progress.meters+reach);
    float corridor=fminf(32,16+accuracy);
    if(candidate.error<=corridor){
      if(candidate.meters>=progress.meters)progress=candidate;
      misses=0;matched=true;lastGood=now;
      return true;
    }
    if(candidate.error>corridor+5 && accuracy<=15){
      if(!misses || now-lastMiss>3500){firstMiss=now;misses=0;}
      if(!misses || now-lastMiss>=450){lastMiss=now;misses++;}
    }else misses=0;
    return false;
  }
  bool diverted(uint32_t now)const{return misses>=4 && now-firstMiss>=5000 && now-lastMiss<1500;}
};

