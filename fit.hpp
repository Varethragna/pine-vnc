// No remote resize request. Both painting and input use the same transform.
#pragma once
#include <algorithm>
#include <cmath>
struct Fit {
 int w,h; double x,y,scale;
 Fit(int w_,int h_,int vw,int vh,bool fit):w(w_),h(h_){
   scale=fit?std::min({1.,double(vw)/w,double(vh)/h}):1.;
   x=std::max(0.,std::floor((vw-w*scale)/2));
   y=std::max(0.,std::floor((vh-h*scale)/2));
 }
 bool point(double px,double py,int &a,int &b,bool drag) const {
  if(scale<=0)return false;
  if(!drag && (px<x || py<y || px>=x+w*scale || py>=y+h*scale)) return false;
  a=std::clamp(int((px-x)/scale),0,w-1); b=std::clamp(int((py-y)/scale),0,h-1); return true;
 }
};
