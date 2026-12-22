// Pine VNC | GPL-2.0-or-later
#include "fit.hpp"
#include <cassert>
#include <cstdio>
int main(){
 int a,b;
 Fit small(1600,900,760,436,true);
 assert(small.point(380,218,a,b,false)&&a==800&&b==450);
 assert(!small.point(380,0,a,b,false));
 assert(small.point(900,-5,a,b,true)&&a==1599&&b==0);
 for(auto w:{800,1366,1920,2560,3840,7680})for(auto h:{720,1080,1440,2160}){
  for(auto vw:{539,760,960,1440,1920,4096})for(auto vh:{384,600,768,1080,2160}){
   Fit f(w,h,vw,vh,true);
   assert(f.scale<=1&&f.scale>0);
   assert(f.scale*w<=vw+1e-6&&f.scale*h<=vh+1e-6);
   for(int x=0;x<w;x+=71)for(int y=0;y<h;y+=67){
    assert(f.point(f.x+(x+.5)*f.scale,f.y+(y+.5)*f.scale,a,b,false));
    assert(a==x&&b==y);
   }
   Fit raw(w,h,vw,vh,false);assert(raw.scale==1);
   assert(raw.point(raw.x+12,raw.y+23,a,b,false)&&a==12&&b==23);
  }
 }
 puts("Local scaling, black bars, drag limits and 1:1 mapping passed.");
}
