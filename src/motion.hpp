#pragma once
#include <algorithm>
#include <cmath>
namespace whale {
constexpr double PI=3.14159265358979323846;
struct Vec {double x=0,y=0;Vec operator+(Vec b)const{return{x+b.x,y+b.y};}Vec operator-(Vec b)const{return{x-b.x,y-b.y};}Vec operator*(double s)const{return{x*s,y*s};}};
inline double len(Vec a){return std::hypot(a.x,a.y);}
inline double dot(Vec a,Vec b){return a.x*b.x+a.y*b.y;}
inline double smoothstep(double a,double b,double x){double q=std::clamp((x-a)/(b-a),0.,1.);return q*q*(3-2*q);}
inline double wrap(double x){return std::remainder(x,2*PI);}
struct Rect {double l,t,r,b;};
enum class Anim {Idle=0,Left=1,Right=2,Jump=3,Wave=4,Wait=5,Dizzy=6,Review=7,Run=8,Drag=9,Happy=10,Volume=11,Open=12,Wake=13};
enum class Mode {Follow,Park,Wander,Chase};
struct Input {Vec cursor;Rect area;double now,dt;int width,height,gap;bool left,right;Mode mode;bool clickL=false,clickR=false;double scroll=0;bool volumeChanged=false,appOpened=false;};
struct State {
 Vec pos{},center{},vel{},trail{},smoothCursor{},lastCursor{},wanderTarget{};
 Anim anim=Anim::Idle,reaction=Anim::Idle;
 double since=0,lastMove=0,reactUntil=0,nextWander=0,shakeTime=0,chaseTime=0,phase=0,travel=0,yaw=-.75,wanted=-.75,turnRate=0,brake=0,idle=0;
 bool lastLeft=false,lastRight=false,initialized=false,moving=false,dragging=false,actionNeutral=false;
 Vec pressAt{};double gentleEnergy=0,hardEnergy=0,lastGesture=-10,rollPhase=0,rollVel=0;
 int lastDir=0,shakeCount=0;
 Rect oldArea{0,0,0,0};
 static Vec bound(Vec p,const Rect& a,int w,int h){
  return{std::clamp(p.x,a.l+w*.5,std::max(a.l+w*.5,a.r-w*.5)),std::clamp(p.y,a.t+h*.5,std::max(a.t+h*.5,a.b-h*.5))};
 }
 static Vec anchor(const Input& i,double angle){
  // Target the CHARACTER CENTER behind the direction heading, not a fixed corner.
  // Project along an ellipse so the cursor remains clear of the tall human sprite.
  double rx=i.width*.38+i.gap,ry=i.height*.43+i.gap;
  return bound({i.cursor.x-std::sin(angle)*rx,i.cursor.y-std::cos(angle)*ry},i.area,i.width,i.height);
 }
 void reset(const Input& i){
  yaw=wanted=-.75;center=anchor(i,yaw);pos={center.x-i.width*.5,center.y-i.height*.5};
  trail=smoothCursor=lastCursor=i.cursor;wanderTarget=center;lastMove=i.now;since=i.now;nextWander=i.now+5;
  reaction=Anim::Idle;reactUntil=0;lastLeft=i.left;lastRight=i.right;shakeCount=0;lastDir=0;phase=0;travel=0;vel={};chaseTime=0;idle=0;brake=0;moving=false;initialized=true;anim=Anim::Idle;oldArea=i.area;
 }
 void trigger(Anim a,double now,double dur){actionNeutral=!moving&&travel<12;reaction=a;reactUntil=now+dur;since=now;anim=a;}
 void steer(double angle,double dt){
  double delta=wrap(angle-yaw);
  // Prefer the front route for wide reversals when both endpoints face front.
  if(std::abs(delta)>2.2&&std::cos(angle)>.15&&std::cos(yaw+delta*.5)<.1)delta+=delta>0?-2*PI:2*PI;
  double step=std::clamp(delta*(1-std::exp(-18*dt)),-15*dt,15*dt);
  yaw=wrap(yaw+step);turnRate+=(step/dt-turnRate)*(1-std::exp(-20*dt));
 }
 void tick(const Input& i){
  if(!initialized){reset(i);return;}
  double dt=std::clamp(i.dt,.001,.05);Vec previous=center,mouseDelta=i.cursor-lastCursor;double mouseDist=len(mouseDelta),mouseSpeed=mouseDist/dt;lastCursor=i.cursor;bool wasSleeping=anim==Anim::Wait;
  double spriteScale=std::max(.6,i.width/120.);
  bool tracking=i.mode==Mode::Follow||i.mode==Mode::Chase;
  bool nearPet=len(i.cursor-center)<std::max(140.,double(i.width+i.gap));
  bool leftClick=i.clickL||(i.left&&!lastLeft);bool rightClick=i.clickR||(i.right&&!lastRight);
  lastLeft=i.left;lastRight=i.right;
  if(mouseDist>.7||leftClick||rightClick||std::abs(i.scroll)>.01||i.volumeChanged||i.appOpened)lastMove=i.now;
  idle=i.now-lastMove;
  if(leftClick){pressAt=i.cursor;dragging=false;}
  if(!i.left)dragging=false;else if(len(i.cursor-pressAt)>6)dragging=true;
  // Distinguish gentle stroking from hard shaking by several reversals,
  // mouse speed and a decay/cooldown; a single turn never triggers either.
  gentleEnergy=std::max(0.,gentleEnergy-dt*1.1);hardEnergy=std::max(0.,hardEnergy-dt*2.4);
  if(i.now-shakeTime>.8){lastDir=0;}
  int dir=mouseDelta.x>4?1:mouseDelta.x<-4?-1:0;
  if(dir&&tracking&&!i.left){
   if(lastDir&&dir!=lastDir){if(mouseSpeed>1500)hardEnergy+=1.0;else if(mouseSpeed>150&&mouseSpeed<1050&&nearPet)gentleEnergy+=.8;}
   lastDir=dir;shakeTime=i.now;
  }
  if((tracking||nearPet)&&hardEnergy>=3.4&&i.now-lastGesture>2){trigger(Anim::Dizzy,i.now,1.55);gentleEnergy=hardEnergy=0;lastGesture=i.now;}
  else if((tracking||nearPet)&&gentleEnergy>=2.4&&i.now-lastGesture>2){trigger(Anim::Happy,i.now,1.25);gentleEnergy=hardEnergy=0;lastGesture=i.now;}
  else if((tracking||nearPet)&&leftClick)trigger(Anim::Jump,i.now,.42);
  else if((tracking||nearPet)&&rightClick)trigger(Anim::Wave,i.now,.42);
  else if((tracking||nearPet)&&std::abs(i.scroll)>.01){if(reaction!=Anim::Review||i.now>=reactUntil)trigger(Anim::Review,i.now,.55);else reactUntil=i.now+.55;rollVel=std::clamp(rollVel+i.scroll*8.,-14.,14.);}
  else if(i.volumeChanged)trigger(Anim::Volume,i.now,1.1);
  else if(i.appOpened)trigger(Anim::Open,i.now,.85);
  else if(wasSleeping&&mouseDist>5)trigger(Anim::Wake,i.now,.42);
  rollPhase+=rollVel*dt;rollVel*=std::exp(-dt*4.3);
  if(i.mode==Mode::Follow){
   // Directional leash like Cat Cursor, with Rust ChasePaw-style angular damping.
   // Track pointer path using a small trailing point rather than its raw noisy direction.
   Vec delta=i.cursor-trail;double d=len(delta),leash=12*spriteScale;
   if(d>leash){trail=i.cursor-delta*(leash/d);wanted=std::atan2(delta.x,delta.y/.62);}
   else if(idle>.35&&!i.left)wanted=yaw>=0?.75:-.75;
   if(!(reaction==Anim::Dizzy&&i.now<reactUntil))steer(wanted,dt);
   Vec target=anchor(i,yaw),error=target-center;
   double gain=1-std::exp(-(i.left?22.:11.)*dt);
   if(reaction==Anim::Dizzy&&i.now<reactUntil)gain*=std::max(0.,1.-90/std::max(len(error),1.));
   center=center+error*gain;
   // Never teleport on a fast cursor move. Only rebase when a different monitor
   // makes the old display invalid, to avoid a disappearing off-screen window.
   bool changed=i.area.l!=oldArea.l||i.area.t!=oldArea.t||i.area.r!=oldArea.r||i.area.b!=oldArea.b;
   if(changed)center=bound(center,i.area,i.width,i.height);
   vel=(center-previous)*(1/dt);
  }else if(i.mode==Mode::Chase){
   // Port of the MIT Paopao Controller's pursuit loop (2026 0dusk0):
   // filtered target, stop radius, acceleration, braking on sharp reversal,
   // turbo acceleration and velocity-based facing; adapted for pixel coordinates.
   double filter=16+36*smoothstep(45,320,mouseSpeed/spriteScale);
   smoothCursor=smoothCursor+(i.cursor-smoothCursor)*(1-std::exp(-filter*dt));
   Vec to=smoothCursor-center;double dist=len(to),radius=std::max(i.width*.48+double(i.gap),36*spriteScale),excess=std::max(0.,dist-radius);
   if(excess>2.5*spriteScale&&dist>0.001){
    Vec unit=to*(1/dist);double speed=len(vel),dirDot=speed>1e-3?dot(vel,unit)/speed:1.;
    if(speed>340*spriteScale&&dirDot<-.25&&excess>24*spriteScale){
     chaseTime=std::max(0.,chaseTime-dt*4);vel=vel+(unit*(80*spriteScale)-vel)*(1-std::exp(-dt*12));brake=std::max(brake,.65);
    }else{
     chaseTime=std::min(3.5,chaseTime+dt);
     double turbo=1+1.85*smoothstep(.32,1.35,chaseTime)*smoothstep(95*spriteScale,290*spriteScale,excess);
     double desired=std::clamp(excess*3.8*turbo,32*spriteScale,1150*spriteScale);
     vel=vel+(unit*desired-vel)*(1-std::exp(-dt*11.5));
    }
    center=center+vel*dt;
    if(len(vel)>12*spriteScale)steer(std::atan2(vel.x,vel.y/.62),dt);
   }else{
    chaseTime=std::max(0.,chaseTime-dt*3.5);vel=vel*std::exp(-dt*14);
    if(len(vel)>18)center=center+vel*dt;
    if(idle>.35)steer(yaw>=0?.75:-.75,dt);
    else if(dist>1&&mouseDist>1.5)steer(std::atan2(to.x,to.y/.62),dt);
   }
  }else if(i.mode==Mode::Wander){
   if(i.now>=nextWander){const double mx=(i.area.l+i.area.r)*.5,my=(i.area.t+i.area.b)*.5;
    wanderTarget=bound({mx+(i.area.r-i.area.l)*.38*std::sin(i.now*1.61),my+(i.area.b-i.area.t)*.38*std::cos(i.now*1.13)},i.area,i.width,i.height);
    nextWander=i.now+8+(std::sin(i.now)+1)*3;
   }
   if(nearPet){Vec away=center-i.cursor;double l=len(away);wanderTarget=bound(center+(l>1?away*(200/l):Vec{150,80}),i.area,i.width,i.height);}
   Vec err=wanderTarget-center;double d=len(err);vel=vel+((d>.5?err*(std::min(d*2.5,210.)/d):Vec{})-vel)*(1-std::exp(-8*dt));
   center=center+vel*dt;if(len(vel)>10)steer(std::atan2(vel.x,vel.y/.62),dt);
  }else{vel={};if(nearPet&&len(i.cursor-center)>1)steer(std::atan2(i.cursor.x-center.x,(i.cursor.y-center.y)/.62),dt);}
  oldArea=i.area;center=bound(center,i.area,i.width,i.height);
  Vec movement=center-previous;double actual=len(movement)/dt;
  travel+=(actual-travel)*(1-std::exp(-9*dt));brake*=std::exp(-dt*5.5);
  moving=travel>15*spriteScale;
  // Gait is coupled to how fast the PET travels, not the speed of the mouse.
  if(moving)phase+=dt*std::clamp(travel/(90*spriteScale),1.25,3.5);
  pos={center.x-i.width*.5,center.y-i.height*.5};
  Anim next=Anim::Idle;
  if(reaction==Anim::Dizzy&&i.now<reactUntil)next=reaction;
  else if(dragging&&(tracking||nearPet))next=Anim::Drag;
  else if(i.now<reactUntil)next=reaction;
  else if(moving){
   if(std::abs(std::sin(yaw))>.30)next=std::sin(yaw)<0?Anim::Left:Anim::Right;
   else next=Anim::Run;
  }else if(idle>4.4)next=Anim::Wait;
  if(next!=anim){anim=next;since=i.now;}
 }
 int frame(double now,int count) const{
  if(anim==Anim::Left||anim==Anim::Right||anim==Anim::Run)return int(std::floor(phase*count))%count;
  auto n=std::max(0,int((now-since)*(anim==Anim::Idle?4.5:anim==Anim::Wait?1.4:anim==Anim::Dizzy?7.:anim==Anim::Wave?7.:anim==Anim::Review?10.:9.)));
  if(anim==Anim::Jump||anim==Anim::Wave||anim==Anim::Dizzy||anim==Anim::Review)return std::min(n,count-1);
  return n%count;
 }
};
}
