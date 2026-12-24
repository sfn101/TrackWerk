#define main main_first
#include "looks.cpp"
#undef main
#include <cstring>
Pal Q[7]={
{"milk",0xFFE8E2EC,0xFFD6CEDD,0xFF2B2533,0xFF625A6E,0xFFA79EB3,{0xFFF29CA3,0xFFF5B982,0xFFEFD27A,0xFF9FD3A8,0xFF86CFD0,0xFF93B4EE,0xFFBBA2EA,0xFFE9A0CF},true},
{"slate",0xFF262B36,0xFF1C2029,0xFFF4F2EC,0xFFB9BECb,0xFF5F677A,{0xFF62D9BB,0xFF7FA9FF,0xFFF7D774,0xFFF58BB0,0xFFC8B4FF,0xFFFFA46E,0xFF8FD8F2,0xFFC5DE84},false},
{"lagoon",0xFF2C6E72,0xFFF3EBDC,0xFF20292B,0xFF59605C,0xFFAFA796,{0xFF7CCBB4,0xFF8DB3EE,0xFFEDC962,0xFFEF94AC,0xFFBAA5EB,0xFFF2A372,0xFF7FC5DD,0xFFB4CB70},true},
{"berry",0xFF5A3A62,0xFF2A2033,0xFFF9F0F4,0xFFCDB9D0,0xFF6E5C78,{0xFFFF9EB5,0xFFFFBF86,0xFFFFE08A,0xFFA5E3B4,0xFF86DDE0,0xFF93B8FF,0xFFC3A6FF,0xFFF3A8E6},false},
{"dusk",0xFF12132B,0xFF6B3357,0xFFFFF4E8,0xFFDCC5DC,0xFF8B7299,{0xFFFF9C8F,0xFFFFC27A,0xFFFFE394,0xFF9FE0B5,0xFF80DAE2,0xFF8FB6FF,0xFFC2A8FF,0xFFF7A6DA},false},
{"reef",0xFF0A1B2C,0xFF1E5F63,0xFFF1FBF6,0xFFB4D3D2,0xFF5E8A92,{0xFF72E0C0,0xFF7FB2FF,0xFFFFDC7E,0xFFFF98AE,0xFFCBB6FF,0xFFFFAE7C,0xFF98DEF7,0xFFD0E58C},false},
P[1]};
u sh(u k,float f){return f>0?mix(k,0xFFFFFFFF,f):mix(k,0xFF000000,-f);}
struct X:D{int ox,sx;bool left;X(Canvas&c,const Pal&p,bool l):D{c,p},ox(l?104:0),sx(l?0:536),left(l){}
 void px(int x,int y,u k){r(x,y,1,1,k);}
 void vg(int x,int y,int w,int h,u a,u b){for(int i=0;i<h;++i)r(x,y+i,w,1,mix(a,b,float(i)/std::max(1,h-1)));}
 void bar(int x,int y,int w,int h,u k,bool vert=false){int n=vert?w:h;for(int i=0;i<n;++i){float s=std::sin(3.14159f*(i+.5f)/n);u q=sh(k,s>.8f?(s-.8f)*2.2f:(s-.8f)*.95f);if(vert)r(x+i,y,1,h,q);else r(x,y+i,w,1,q);}}
 void disc(int cx,int cy,int R,u k){for(int y=-R;y<=R;++y){int w=int(std::sqrt(double(R*R-y*y)));r(cx-w,cy+y,2*w+1,1,k);}}};
int vol(int t){return 60+lev[t]/3+t*3;}  // of 120
const char*SC[5]={"S","C","P","I","M"};int at(int s){return s==3?4:s==0?0:s+1;}
//───────────────────────────── D  KEYS: caps, knobs and holes
void cap(X&d,int x,int y,int w,int h,u k,u back,int lip=4){d.r(x+1,y,w-2,h,sh(k,-.33f));d.r(x,y+1,w,h-2,sh(k,-.33f));d.r(x,y+1,w,h-lip-1,k);d.r(x+1,y,w-2,h-lip,k);d.r(x+2,y,w-4,1,sh(k,.5f));}
void hole(X&d,int x,int y,int w,int h){d.r(x,y,w,h,d.p.pan);d.r(x,y,w,2,sh(d.p.pan,-.16f));d.r(x,y+h-1,w,1,sh(d.p.bg,d.p.light?.5f:.12f));}
void Keys(X&d,int s){const Pal&p=d.p;int o=d.ox;u B=p.bg;d.r(0,0,640,480,B);
 const char*ti[4]={"Song","Phrase 1A","Glass Lead","Mixer"},*su[4]={"Sunset Drive","Track 3   Lead","Instrument 05   Track 3","Sunset Drive"};
 d.l(ti[s],o+12,14,p.ink,18);d.l(su[s],o+26+d.lw(ti[s],18),19,p.soft);
 for(int t=0;t<8;++t){int y=48+t*41;bool on=lev[t];if(on)cap(d,d.sx+6,y,92,37,d.tk(t),B,5);else hole(d,d.sx+6,y,92,37);d.l(std::to_string(t+1),d.sx+15,y+8,on?INK:p.soft,18);d.lr(on?play[t]:"-",d.sx+90,y+8,on?INK:p.soft,18);}
 for(int i=0;i<5;++i){bool a=i==at(s);if(a)cap(d,d.sx+6+i*19,384,16,26,p.ink,B,3);else hole(d,d.sx+6+i*19,384,16,26);d.lc(SC[i],d.sx+6+i*19,16,389,a?B:p.soft);}
 d.l("120 BPM",d.sx+8,424,p.ink,18);d.l("A edit     B back     Select help",o+12,460,p.soft);
 if(s==0)for(int r=0;r<16;++r){int y=48+r*25;d.lc(hx(r),o+6,26,y+4,r%4?p.soft:p.ink);for(int t=0;t<8;++t){int v=song(r,t),x=o+38+t*61;bool cur=r==4&&t==T;
   if(v<0)hole(d,x,y,57,22);else{cap(d,x,y+(cur?2:0),57,cur?20:22,cur?p.ink:d.tk(t),B,cur?1:4);d.m(hx(v),x+16,y+(cur?2:-1),cur?B:INK);}} if(r==2)d.r(o+33,y,4,20,p.ink);}
 if(s==1){int xs[4]={38,140,216,290},ws[4]={96,70,68,236};const char*h[4]={"Note","Volume","Inst","Effect"};for(int i=0;i<4;++i)d.l(h[i],o+xs[i]+6,45,p.soft);
  for(int r=0;r<16;++r){int y=63+r*24;St&q=ph[r];bool cur=r==4,on=q.n&&q.v>=0;d.lc(hx(r).substr(1),o+6,26,y+4,r%4?p.soft:p.ink);
   if(q.n)cap(d,o+xs[0],y+(cur?2:0),ws[0],cur?19:21,cur?p.ink:on?d.tk(T):p.soft,B,cur?1:4);else hole(d,o+xs[0],y,ws[0],21);if(q.n)d.m(q.n,o+xs[0]+30,y+(cur?1:-1),cur?B:on?INK:p.bg);
   hole(d,o+xs[1],y,ws[1],21);if(on)d.m(hx(q.v),o+xs[1]+22,y,p.ink);hole(d,o+xs[2],y,ws[2],21);if(on)d.m("05",o+xs[2]+22,y,p.ink);
   hole(d,o+xs[3],y,ws[3],21);if(q.f){cap(d,o+xs[3],y,56,21,p.light?0xFFFBF8FD:sh(p.bg,.22f),B,4);d.lc(q.f,o+xs[3],56,y+2,p.ink);d.m(hx(q.fv),o+xs[3]+68,y,p.ink);}}}
 if(s==2){u scr=p.light?0xFF2B2533:0xFF12151B;d.r(o+12,48,514,118,scr);d.r(o+12,48,514,3,sh(scr,-.4f));int py=-1;for(int x=0;x<494;++x){int y=156-int(env(x/494.)*92);if(py>=0)for(int k=0;k<3;++k)d.c.line(o+22+x-1,py+k,o+22+x,y+k,d.tk(T));py=y;}
  for(int i=0;i<8;++i){int cx=o+12+64+(i%4)*129,cy=228+(i/4)*140;bool cur=i==0;const int R=36;double a0=2.36,sw=4.71;
   for(int k=0;k<=60;++k){double a=a0+sw*k/60;bool on=k<=60*iv[i].v/255;d.r(cx+int(std::cos(a)*(R+9))-1,cy+int(std::sin(a)*(R+9))-1,4,4,on?d.tt(T):p.pan);}
   u f=cur?d.tk(T):p.light?0xFFFBF8FD:sh(p.bg,.16f);d.disc(cx,cy+5,R,sh(p.bg,-.28f));d.disc(cx,cy,R,sh(f,-.18f));d.disc(cx,cy-1,R-2,f);
   double a=a0+sw*iv[i].v/255;u ptr=cur?INK:p.ink;for(int k=14;k<R-5;++k)d.r(cx+int(std::cos(a)*k)-1,cy+int(std::sin(a)*k)-1,4,4,ptr);
   int w=d.lw(iv[i].n)+30;d.l(iv[i].n,cx-w/2,cy+53,p.soft);d.m(hx(iv[i].v),cx-w/2+w-24,cy+50,p.ink);}}
 if(s==3){for(int t=0;t<8;++t){int x=o+12+t*65,H=300,h=(H-34)*vol(t)/120;d.lc(tn[t],x,59,46,p.soft);hole(d,x+22,64,12,H);d.r(x+22,64+H-h-10,12,h+10,d.tk(t));
   for(int k=0;k<14;++k){bool on=lev[t]*14/100>13-k;d.r(x+44,66+k*21,8,17,on?d.tt(t):p.pan);}
   int cy=64+H-h-30;cap(d,x+6,cy,44,28,p.light?0xFFFBF8FD:sh(p.bg,.25f),B,6);d.r(x+10,cy+9,36,4,d.tk(t));bool cur=t==T;if(cur)cap(d,x+4,376,48,24,p.ink,B,2);else hole(d,x+4,376,48,24);d.m(hx(0x60+t*7),x+16,376,cur?B:p.ink);}
  const char*n[4]={"Reverb","Delay","Limit","Master"};int v[4]={0x48,0x30,0x82,0xB5};for(int i=0;i<4;++i){int x=o+12+i*130;hole(d,x,412,124,32);d.l(n[i],x+10,421,p.soft);d.m(hx(v[i]),x+90,417,p.ink);}}
}
//───────────────────────────── E  DESKTOP: little windows, the sidebar is the taskbar
void bev(X&d,int x,int y,int w,int h,u f,bool in=false){u a=sh(f,.55f),b=sh(f,-.38f);if(in)std::swap(a,b);d.r(x,y,w,h,f);d.r(x,y,w,1,a);d.r(x,y,1,h,a);d.r(x,y+h-1,w,1,b);d.r(x+w-1,y,1,h,b);}
void win(X&d,int x,int y,int w,int h,const string&t,u k,bool act=true){const Pal&p=d.p;d.r(x+4,y+4,w,h,sh(p.bg,-.3f));bev(d,x,y,w,h,p.pan);u q=act?k:mix(k,p.pan,.55f);d.vg(x+3,y+3,w-6,20,sh(q,.32f),sh(q,-.08f));
 d.l(t,x+10,y+6,act||p.light?INK:p.ink);for(int i=0;i<2;++i){int bx=x+w-20-i*17;bev(d,bx,y+6,14,14,sh(q,.2f));if(i==0){d.c.line(bx+4,y+10,bx+9,y+15,INK);d.c.line(bx+9,y+10,bx+4,y+15,INK);}else d.r(bx+4,y+15,6,2,INK);}}
void Desk(X&d,int s){const Pal&p=d.p;int o=d.ox;d.r(0,0,640,480,p.bg);for(int y=6;y<480;y+=12)for(int x=6+(y/12%2)*6;x<640;x+=12)d.r(x,y,2,2,sh(p.bg,.09f));
 u tb=sh(p.bg,-.32f);d.vg(d.sx,0,104,480,sh(tb,.14f),tb);d.r(d.left?103:536,0,1,480,sh(tb,.35f));
 bev(d,d.sx+6,6,92,30,p.pan);d.l("120 BPM",d.sx+16,12,p.ink,18);
 for(int t=0;t<8;++t){int y=44+t*42;bool on=(s==1||s==2)&&t==T;u f=lev[t]?d.tk(t):mix(d.tk(t),tb,.62f);bev(d,d.sx+6,y,92,38,on?sh(f,-.12f):f,on);u q=lev[t]?INK:0xFFF6F1EA;d.l(std::to_string(t+1)+"  "+tn[t],d.sx+13,y+5,q);d.l(lev[t]?play[t]:"-",d.sx+27,y+20,q);
  if(lev[t])for(int k=0;k<6;++k)d.r(d.sx+60+k*5,y+23,4,8,k<lev[t]*6/90?INK:mix(f,INK,.2f));}
 for(int i=0;i<5;++i){bool a=i==at(s);bev(d,d.sx+6+i*19,386,17,26,a?p.pan:sh(tb,.16f),a);d.lc(SC[i],d.sx+6+i*19,17,391,a?p.ink:0xFFF6F1EA);}
 d.l("A edit  B back",d.sx+10,430,0xFFF6F1EA);d.l("Select help",d.sx+10,448,0xFFF6F1EA);
 u alt=mix(p.pan,p.ink,.06f);
 if(s==0){win(d,o+10,10,514,456,"Song - Sunset Drive",d.tk(T));for(int t=0;t<8;++t){bev(d,o+52+t*58,38,57,20,d.tk(t));d.lc(std::to_string(t+1),o+52+t*58,57,41,INK);}
  for(int r=0;r<16;++r){int y=60+r*25;bool pl=r==2;if(r%4==0)d.r(o+16,y,500,24,alt);if(pl){d.r(o+16,y,34,24,p.ink);}d.lc(hx(r),o+16,34,y+5,pl?p.pan:r%4?p.soft:p.ink);
   for(int t=0;t<8;++t){int v=song(r,t),x=o+52+t*58;bool cur=r==4&&t==T;if(cur){bev(d,x,y,57,24,p.ink,true);}if(v>=0){d.m(hx(v),x+16,y+2,cur?p.pan:p.ink);if(!cur)d.r(x+5,y+5,5,14,d.tk(t));}else d.r(x+25,y+11,6,2,p.dim);}}}
 if(s==1){win(d,o+392,52,132,190,"Step 4",d.tk(T),false);win(d,o+10,10,374,456,"Phrase 1A - Track 3",d.tk(T));const char*h[4]={"Note","Vol","In","Effect"};int xs[4]={48,122,174,226},ws[4]={73,51,51,146};for(int i=0;i<4;++i){bev(d,o+xs[i],38,ws[i],20,sh(p.pan,p.light?-.07f:.12f));d.l(h[i],o+xs[i]+8,41,p.ink);}
  for(int r=0;r<16;++r){int y=60+r*25;St&q=ph[r];bool cur=r==4,on=q.n&&q.v>=0;if(r%4==0)d.r(o+16,y,360,24,alt);d.lc(hx(r).substr(1),o+16,30,y+5,r%4?p.soft:p.ink);
   if(cur)bev(d,o+48,y,73,24,p.ink,true);if(q.n)d.m(q.n,o+66,y+2,cur?p.pan:p.ink);else d.r(o+81,y+11,6,2,p.dim);if(on){if(!cur)d.r(o+53,y+5,5,14,d.tk(T));d.m(hx(q.v),o+136,y+2,p.ink);d.m("05",o+188,y+2,p.soft);}
   if(q.f){bev(d,o+230,y+2,48,20,sh(p.pan,p.light?-.05f:.16f));d.lc(q.f,o+230,48,y+5,p.ink);d.m(hx(q.fv),o+292,y+2,p.ink);}}
  const char*n[4]={"Note","Volume","Inst","Length"},*v[4]={"G-3","7F","05","2"};for(int i=0;i<4;++i){int y=86+i*30;d.l(n[i],o+401,y+5,p.soft);bev(d,o+454,y,62,24,sh(p.pan,p.light?.5f:-.3f),true);d.lc(v[i],o+454,62,y+2,p.ink,18);}
  d.l("Glass Lead",o+401,214,p.ink);win(d,o+396,258,128,208,"Scope",d.tk(T),false);d.r(o+402,286,116,174,sh(p.bg,-.62f));int py=-1;for(int x=0;x<112;++x){int y=372+int(wav(x/38.)*62);if(py>=0){d.c.line(o+404+x-1,py,o+404+x,y,d.tk(T));d.c.line(o+404+x-1,py+1,o+404+x,y+1,d.tk(T));}py=y;}}
 if(s==2){win(d,o+10,10,514,150,"Shape",d.tk(T),false);d.r(o+16,36,502,118,sh(p.bg,-.62f));for(int x=0;x<494;++x){int h=int(env(x/494.)*100);for(int k=0;k<h;k+=2)d.r(o+20+x,150-k,1,1,(x+k/2)%2?d.tk(T):sh(d.tk(T),-.5f));d.r(o+20+x,149-h,1,3,sh(d.tk(T),.3f));}
  win(d,o+10,172,514,294,"Glass Lead - Instrument 05",d.tk(T));for(int i=0;i<8;++i){int y=202+i*32;bool cur=i==0;d.l(iv[i].n,o+26,y+7,cur?p.ink:p.soft);bev(d,o+116,y+11,320,6,sh(p.pan,-.12f),true);int w=310*iv[i].v/255;d.r(o+117,y+12,w,4,d.tk(T));bev(d,o+112+w,y+2,14,24,cur?d.tk(T):sh(p.pan,p.light?.4f:.3f));
   bev(d,o+452,y+1,56,26,cur?p.ink:sh(p.pan,p.light?.5f:-.3f),true);d.m(hx(iv[i].v),o+468,y+4,cur?p.pan:p.ink);}}
 if(s==3){win(d,o+10,10,514,372,"Mixer - 8 tracks",d.tk(T));for(int t=0;t<8;++t){int x=o+20+t*62;d.lc(tn[t],x,56,42,p.ink);bev(d,x+6,62,24,270,sh(p.pan,p.light?-.1f:-.35f),true);int n=22*vol(t)/120;for(int k=0;k<n;++k)d.vg(x+8,320-k*12,20,10,sh(d.tk(t),.25f),sh(d.tk(t),-.1f));
   bev(d,x+36,62,12,270,sh(p.pan,p.light?-.1f:-.35f),true);if(lev[t])d.r(x+38,330-266*lev[t]/100,8,266*lev[t]/100,p.soft);bool cur=t==T;bev(d,x+2,342,50,28,cur?p.ink:sh(p.pan,p.light?.5f:-.3f),true);d.m(hx(0x60+t*7),x+15,346,cur?p.pan:p.ink);}
  win(d,o+10,392,514,74,"Master",p.light?0xFFC9BFAE:0xFF9C88A8,false);const char*n[4]={"Reverb","Delay","Limit","Master"};int v[4]={0x48,0x30,0x82,0xB5};for(int i=0;i<4;++i){int x=o+24+i*125;d.l(n[i],x,433,p.soft);bev(d,x+52,426,54,28,sh(p.pan,p.light?.5f:-.3f),true);d.m(hx(v[i]),x+67,430,p.ink);}}
}
//───────────────────────────── F  HORIZON: dithered dusk, raster bars, tubes on water
void sky(X&d,int y0,int y1,u a,u b,int steps){static const int by[4][4]={{0,8,2,10},{12,4,14,6},{3,11,1,9},{15,7,13,5}};
 for(int y=y0;y<y1;++y){float f=float(y-y0)/(y1-y0)*steps;int n=int(f);int fr=int((f-n)*16);u q0=mix(a,b,float(n)/steps),q1=mix(a,b,float(n+1)/steps);d.r(0,y,640,1,q0);for(int x=0;x<640;++x)if(by[y&3][x&3]<fr)d.px(x,y,q1);}}
void gt(X&d,const string&s,int x,int y,u a,u b,int z){u key=0xFF010203;d.g(s,x+2,y+2,sh(d.p.bg,-.5f),z);d.g(s,x,y,key,z);auto*q=const_cast<u*>(d.c.pixels());for(int j=y;j<y+5*z+2;++j)for(int i=x;i<std::min(640,x+d.gw(s,z)+4);++i)if((q[j*DESIGN_W+i]&0xffffff)==0x010203)q[j*DESIGN_W+i]=mix(a,b,float(j-y)/(5*z));}
void Hor(X&d,int s){const Pal&p=d.p;int o=d.ox;bool sea=s==3;u hz=p.pan;sky(d,0,sea?352:480,p.bg,s==1||s==0?mix(p.bg,hz,.62f):hz,sea?14:18);if(sea){sky(d,352,480,mix(hz,p.bg,.45f),p.bg,8);d.r(0,352,640,1,sh(hz,.35f));}
 auto gs=[&](const string&t,int x,int y,u k){d.g(t,x+2,y+2,sh(p.bg,-.45f));d.g(t,x,y,k);};
 const char*ti[4]={"SONG","PHRASE 1A","GLASS LEAD","MIXER"},*su[4]={"Sunset Drive","Track 3   Lead","Instrument 05   Track 3","Sunset Drive"};u tc=s==1||s==2?d.tk(T):p.t[1];gt(d,ti[s],o+16,14,sh(tc,.55f),tc,5);d.l(su[s],o+30+d.gw(ti[s],5),25,p.soft);
 d.l("120 BPM",d.sx+8,14,p.ink,18);for(int t=0;t<8;++t){int y=52+t*40;int h=lev[t]?8+lev[t]*20/100:2;d.l(std::to_string(t+1)+"  "+tn[t],d.sx+8,y-1,p.ink);d.lr(lev[t]?play[t]:"-",d.sx+96,y-1,p.ink);if(lev[t])d.bar(d.sx+8,y+16+(18-h)/2+(h>18?0:0),88,std::min(h,18),d.tk(t));else d.r(d.sx+8,y+24,88,1,p.dim);}
 for(int i=0;i<5;++i){bool a=i==at(s);if(a)d.bar(d.sx+5+i*19,388,17,24,tc);d.lc(SC[i],d.sx+5+i*19,17,392,a?INK:p.soft);}d.l("A edit     B back     Select help",o+16,460,p.soft);
 if(s==0){for(int t=0;t<8;++t)d.bar(o+58+t*59,48,46,6,d.tk(t));d.bar(o+10,62+4*24-3,520,24,mix(d.tk(T),p.bg,.45f));d.r(o+10,62+2*24+1,4,16,p.ink);
  for(int r=0;r<16;++r){int y=62+r*24;gs(hx(r),o+18,y,r%4?p.soft:p.ink);for(int t=0;t<8;++t){int v=song(r,t),x=o+63+t*59;bool cur=r==4&&t==T;if(cur)d.bar(x-6,y-6,48,30,d.tk(T));if(v<0)d.r(x+13,y+7,8,2,p.dim);else if(cur)d.g(hx(v),x,y,INK);else gs(hx(v),x,y,r==4?p.ink:d.tk(t));}}}
 if(s==1){const char*h[4]={"Note","Vol","Inst","Effect"};int xs[4]={68,176,250,330};for(int i=0;i<4;++i)d.l(h[i],o+xs[i],45,p.soft);d.bar(o+10,64+4*24-3,520,24,mix(d.tk(T),p.bg,.45f));
  for(int r=0;r<16;++r){int y=64+r*24;St&q=ph[r];bool cur=r==4,on=q.n&&q.v>=0;gs(hx(r).substr(1),o+22,y,r%4?p.soft:p.ink);if(cur)d.bar(o+60,y-6,66,30,d.tk(T));if(!q.n)d.r(o+88,y+7,8,2,p.dim);else if(cur)d.g(q.n,o+68,y,INK);else gs(q.n,o+68,y,d.tk(T));if(on){gs(hx(q.v),o+176,y,p.ink);gs("05",o+250,y,p.soft);}if(q.f){gs(q.f,o+330,y,p.ink);gs(hx(q.fv),o+396,y,p.soft);}}}
 if(s==2){for(int L=2;L>=0;--L){u k=L==0?d.tk(T):mix(d.tk(T),p.bg,L==1?.5f:.72f);for(int x=0;x<510;++x){double e=env(std::min(1.,(x/510.)*(1-L*.07)));int h=int(e*(100+L*12))+(L?int(6*std::sin(x*.03*L)):0);h=std::max(0,std::min(h,132));if(h)d.vg(o+14+x,186-h,1,h,L==0?sh(k,.25f):k,mix(k,p.bg,L==0?.45f:.25f));}}
  for(int i=0;i<8;++i){int y=204+i*31;bool cur=i==0;d.l(iv[i].n,o+16,y+5,cur?p.ink:p.soft);d.r(o+104,y+11,350,2,p.dim);d.bar(o+104,y+(cur?1:5),350*iv[i].v/255,cur?22:14,cur?d.tk(T):mix(d.tk(T),p.bg,.35f));if(cur)d.bar(o+470,y-3,48,30,d.tk(T));if(cur)d.g(hx(iv[i].v),o+476,y+4,INK);else gs(hx(iv[i].v),o+476,y+4,p.ink);}}
 if(s==3){for(int t=0;t<8;++t){int x=o+18+t*64,h=272*vol(t)/120;d.bar(x+4,352-h,40,h,d.tk(t),true);if(lev[t]){int l=h*lev[t]/100;d.r(x+22,352-l,4,l,INK);}for(int k=0;k<34;++k)if(k%4!=3)for(int i=0;i<40;++i){float q=std::sin(3.14159f*(i+.5f)/40);u z=sh(d.tk(t),(q-.8f)*.95f);d.px(x+4+i+int(2*std::sin(k*.7)),354+k,mix(z,mix(hz,p.bg,.45f),.45f+k*.016f));}
   d.lc(tn[t],x,48,352-h-17,p.ink);bool cur=t==T;if(cur){d.bar(x,390,48,30,d.tk(t));d.g(hx(0x60+t*7),x+7,396,INK);}else gs(hx(0x60+t*7),x+7,396,p.ink);}
  const char*n[4]={"Reverb 48","Delay 30","Limit 82","Master B5"};for(int i=0;i<4;++i)d.l(n[i],o+20+i*128,434,p.soft);}
}
//───────────────────────────── the theme picker, six real screens in small
void thumb(D&d,const std::vector<u>&im,int x,int y,int w,int h){float f=640.f/w;for(int j=0;j<h;++j)for(int i=0;i<w;++i){int R=0,G=0,Bb=0,n=0;for(int b=int(j*f);b<int((j+1)*f)&&b<480;++b)for(int a=int(i*f);a<int((i+1)*f);++a){u q=im[b*DESIGN_W+a];R+=q>>16&255;G+=q>>8&255;Bb+=q&255;++n;}if(n)d.r(x+i,y+j,1,1,0xFF000000|(R/n)<<16|(G/n)<<8|(Bb/n));}}
int main_second(int,char**a){string o=string(a[1])+"/";Canvas c;void(*F[3])(X&,int)={Keys,Desk,Hor};const char*fn[3]={"KEYS","DESKTOP","HORIZON"};const bool L[3]={false,true,false};const char*sn[4]={"song","phrase","inst","mixer"};
 for(int f=0;f<3;++f)for(int k=0;k<3;++k){const Pal&p=k==2?::P[1]:Q[f*2+k];for(int s=0;s<4;++s){c.reset_clip();X d(c,p,L[f]);F[f](d,s);bmp(o+fn[f]+"-"+std::to_string(k)+"-"+sn[s]+".bmp",c);}}
 for(int l=0;l<2;++l){X d(c,Q[0],l);Keys(d,1);bmp(o+"side-"+std::to_string(l)+".bmp",c);}
 std::vector<std::vector<u>> im;auto grab=[&]{im.emplace_back(c.pixels(),c.pixels()+size_t(DESIGN_W)*DESIGN_H);};
 void(*G[3])(D&,int)={A,B,C};for(int f=0;f<3;++f){D d{c,::P[f]};G[f](d,0);grab();}for(int f=0;f<3;++f){X d(c,Q[f*2],L[f]);F[f](d,0);grab();}
 const char*nm[6]={"Line","Tiles","Field","Keys","Desktop","Horizon"};const Pal&p=::P[1];D d{c,p};d.r(0,0,640,480,p.bg);d.l("Theme",12,10,p.ink,18);d.l("Tiles",76,15,p.soft);
 for(int i=0;i<6;++i){int x=12+(i%3)*208,y=38+(i/3)*158;bool on=i==1;d.r(x,y,200,152,on?p.ink:p.pan);thumb(d,im[i],x+4,y+4,192,122);d.l(nm[i],x+8,y+130,on?p.bg:p.ink,18);if(on)d.lr("in use",x+192,y+133,p.bg);}
 const char*n[4]={"Palette","Font","Sidebar","Colours"},*v[4]={"CLAY","ATKINSON HYPERLEGIBLE","RIGHT","EDIT ONE BY ONE"},*q[4]={"2 of 58","comes with CLAY","","random, save, load"};
 for(int i=0;i<4;++i){int y=358+i*25;d.r(12,y,616,22,p.pan);d.l(n[i],22,y+4,p.soft);d.l(v[i],120,y+4,p.ink);d.l(q[i],320,y+4,p.soft);}for(int t=0;t<8;++t)d.r(460+t*21,361,18,16,p.t[t]);
 d.l("D-pad choose     A keep     B undo     Select help",12,462,p.soft);bmp(o+"picker.bmp",c);}
