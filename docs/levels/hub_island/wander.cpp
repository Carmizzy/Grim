#include <cstdio>
#include <cmath>
#include <memory>
#include "engine/core/engine.h"
#include "games/platformer/reaper_scene.h"
using namespace eng;
int main(int,char**argv){
    Engine e; auto o=std::make_unique<ReaperScene>(argv[1],""); ReaperScene* g=o.get(); e.push(std::move(o));
    Input in; const float f=1.0f/60.0f;
    for(int i=0;i<90;i++) e.frame(f,in);
    g->player.teleport(Vec3(21.5f,1.9f,19.3f)); g->player.facing=229*3.14159265f/180;
    for(int i=0;i<90;i++) e.frame(f,in);
    bool ok=true; int hit=-1;
    for(int i=0;i<60*20;++i){ float a=i*0.004f; in.moveX=std::sin(a*3.0f); in.moveY=std::cos(a*2.0f); e.frame(f,in);
      float y; if(g->levelFile()!="deaths_bungalow.txt"&&hit<0) hit=i;
      if(!g->world.ground.floorAt(g->player.pos.x,g->player.pos.z,y)||g->player.pos.y-g->player.half.y<y-0.05f||g->world.ground.blockedAt(g->player.pos.x,g->player.pos.z)) ok=false; }
    std::printf("wander from dock spawn: stays-on-floor=%d level=%s portal-fired-at-frame=%d end=(%.1f,%.1f)\n",ok,g->levelFile().c_str(),hit,g->player.pos.x,g->player.pos.z);
}
