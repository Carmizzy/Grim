#include <chrono>
#include <cstdio>
#include <fstream>
#include "engine/core/engine.h"
#include "games/platformer/reaper_scene.h"
int main(int, char** argv){
  auto t0=std::chrono::steady_clock::now();
  eng::Engine e; e.push(std::make_unique<ReaperScene>(argv[1], argv[2]));
  eng::Input in; e.frame(1.0f/60,in);
  auto t1=std::chrono::steady_clock::now();
  long rss=0; std::ifstream f("/proc/self/status"); std::string l; while(std::getline(f,l)) if(l.rfind("VmHWM",0)==0) std::printf("%s\n",l.c_str());
  std::printf("scene load+first frame: %.2f s\n", std::chrono::duration<double>(t1-t0).count());
}
