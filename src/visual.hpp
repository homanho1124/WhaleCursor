#pragma once
#include "motion.hpp"
namespace whale {
enum class ArtPose {Idle,RunA,RunB,TapL,TapR,Drag,Scroll,Happy,Volume,Dizzy,Open,Sleep,Wake,RunMid};
constexpr int directionCount=9, poseCount=14;
struct Visual {int sprite=4;double angle=0,scaleX=1,scaleY=1,dx=0,dy=0;};
inline int direction(double yaw,bool neutral){
 if(neutral)return 4;
 // yaw follows the desktop's down-positive 8 compass directions:
 // S, SE, E, NE, N, NW, W, SW.
 constexpr int grid[8]={7,8,5,2,1,0,3,6};
 int n=int(std::lround(yaw/(PI/4)));n=(n%8+8)%8;return grid[n];
}
inline Visual visual(const State& s,double now,int w,int h){
 Visual v;ArtPose a=ArtPose::Idle;double t=std::max(0.,now-s.since);
 bool isRun=s.anim==Anim::Left||s.anim==Anim::Right||s.anim==Anim::Run;
 bool neutral=!s.moving&&((s.anim==Anim::Idle&&s.idle>1.2)||(s.anim==Anim::Wait&&s.idle>5.0)||(s.anim!=Anim::Idle&&s.actionNeutral&&now<s.reactUntil));
 int dir=direction(s.yaw,neutral);
 double cycle=!s.moving&&isRun?std::fmod(t*2.,1.):s.phase-std::floor(s.phase),body=std::min(1.,s.travel/500.);
 auto wave=[&](double f){return std::sin(f*2*PI);};
 if(isRun){a=cycle<.28?ArtPose::RunA:cycle<.50?ArtPose::RunMid:cycle<.78?ArtPose::RunB:ArtPose::RunMid;v.dy=-h*.05*std::abs(wave(cycle));v.angle=.06*std::sin(s.yaw)*body;v.scaleY=1-.02*std::abs(wave(cycle));}
 else if(s.anim==Anim::Jump||s.anim==Anim::Wave){double q=std::clamp(t/.42,0.,1.);a=q>.14&&q<.80?(s.anim==Anim::Jump?ArtPose::TapL:ArtPose::TapR):ArtPose::Idle;
  double b=std::sin(q*PI);v.dy=h*.025*b;v.scaleY=1-.035*b;v.angle=.035*std::sin(s.yaw)*b;}
 else if(s.anim==Anim::Drag){a=ArtPose::Drag;v.angle=.085*std::sin(s.yaw);v.dx=w*.018*std::sin(s.phase*PI*2);v.scaleY=.98;v.scaleX=1.02;}
 else if(s.anim==Anim::Review){a=ArtPose::Scroll;v.angle=std::clamp(s.rollVel*.052,-.65,.65)+.19*std::sin(s.rollPhase);v.dy=-h*.07*std::abs(std::sin(s.rollPhase));}
 else if(s.anim==Anim::Happy){a=ArtPose::Happy;v.dy=-h*.06*std::abs(wave(t*3));v.angle=.06*wave(t*2.5);v.scaleY=1+.025*wave(t*3);}
 else if(s.anim==Anim::Volume){a=ArtPose::Volume;v.scaleY=1+.045*std::sin(std::clamp(t/1.1,0.,1.)*PI);v.dy=-h*.025*std::sin(t*PI);}
 else if(s.anim==Anim::Dizzy){a=ArtPose::Dizzy;v.angle=.09*wave(t*4);v.dx=w*.035*wave(t*3)*(1-std::clamp(t/1.55,0.,1.));}
 else if(s.anim==Anim::Open){a=ArtPose::Open;v.dy=-h*.032*std::abs(wave(t*2));v.angle=.035*wave(t*2);}
 else if(s.anim==Anim::Wait){a=ArtPose::Sleep;v.scaleY=1+.015*wave(t*.5);v.dy=-h*.008*wave(t*.5);}
 else if(s.anim==Anim::Wake){a=ArtPose::Wake;v.dy=-h*.045*std::sin(std::clamp(t/.42,0.,1.)*PI);v.scaleY=1+.04*std::sin(std::clamp(t/.42,0.,1.)*PI);}
 else {v.scaleY=1+.008*wave(t*.65);v.dy=-h*.005*wave(t*.65);}
 v.sprite=int(a)*directionCount+dir;return v;
}
}
