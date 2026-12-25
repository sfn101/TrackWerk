#include "ui/canvas.h"
#include "ui/demo_font_style.h"
#include <cstdio>
#include <fstream>
#include <string>
#include <vector>
#include <cmath>
using namespace pt::ui;
inline void bmp(const std::string& p, const Canvas& c){
 const int w=DESIGN_W,h=DESIGN_H,st=(w*3+3)&~3; std::vector<uint8_t> o(54+size_t(st)*h);
 auto put=[&](size_t a,uint32_t v,int n){for(int i=0;i<n;++i)o[a+i]=uint8_t(v>>(8*i));};
 o[0]='B';o[1]='M';put(2,uint32_t(o.size()),4);put(10,54,4);put(14,40,4);put(18,w,4);put(22,h,4);put(26,1,2);put(28,24,2);
 for(int y=0;y<h;++y)for(int x=0;x<w;++x)put(54+size_t(y)*st+x*3,c.pixels()[size_t(h-1-y)*w+x]&0xffffff,3);
 std::ofstream(p,std::ios::binary).write((const char*)o.data(),o.size());}
