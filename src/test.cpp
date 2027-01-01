#include "visual.hpp"
#include <cassert>
#include <iostream>
#include <set>
using namespace whale;
int main(){
 State s;Input i{{200,300},{0,0,1920,1080},100,1./60,120,125,12,false,false,Mode::Follow};
 s.tick(i);std::set<int> directions;
 for(int k=0;k<8;k++)directions.insert(direction(k*PI/4,false));directions.insert(direction(0,true));assert(directions.size()==9);
 for(int a=0;a<14;a++)for(int k=0;k<8;k++){s.idle=0;s.anim=Anim(a);s.yaw=k*PI/4;s.since=100;auto v=visual(s,100.2,120,125);assert(v.sprite>=0&&v.sprite<126);}
 auto step=[&](int n){for(int j=0;j<n;j++){i.now+=i.dt;s.tick(i);}};
 i.cursor.x+=500;step(1);assert(s.moving&&s.center.x<i.cursor.x);step(90);assert(!s.moving);
 i.clickL=true;step(1);assert(s.anim==Anim::Jump);i.clickL=false;step(40);
 i.clickR=true;step(1);assert(s.anim==Anim::Wave);i.clickR=false;step(40);
 i.left=true;i.clickL=true;step(1);i.clickL=false;i.cursor.x+=70;step(1);assert(s.anim==Anim::Drag);i.left=false;step(40);
 i.scroll=1.;step(1);assert(s.anim==Anim::Review);i.scroll=0;step(45);
 i.volumeChanged=true;step(1);assert(s.anim==Anim::Volume);i.volumeChanged=false;step(80);
 i.appOpened=true;step(1);assert(s.anim==Anim::Open);i.appOpened=false;step(300);assert(s.anim==Anim::Wait);
 i.cursor.x+=60;step(1);assert(s.anim==Anim::Wake);step(60);
 // Alternating mild motion near the follower versus fast flicks.
 i.cursor={700,500};step(120);
 for(int k=0;k<6;k++){i.cursor.x+=k%2?-9:9;step(1);}
 assert(s.anim==Anim::Happy);step(150);
 for(int k=0;k<7;k++){i.cursor.x+=k%2?-70:70;step(1);}
 assert(s.anim==Anim::Dizzy);
 std::cout<<"Nine-direction selector, tether motion, all input actions, drag and sleep/wake passed\n";
}
