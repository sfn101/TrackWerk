// PHRASE in the final 16-track song: five effects, six themes, square and wide. Every text is measured:
// two texts closer than 4 px, or a text off the screen, is reported and fails the run.
#include "thirteen_lib.cpp"
struct Box{int x,y,w,h;string s;};
struct E:X{std::vector<Box> b;int bad=0;const char*nm;E(Canvas&c,const Pal&p,const char*n):X(c,p,false),nm(n){}
 void add(const string&s,int x,int y,int w,int h){if(x<2||y<2||x+w>DESIGN_W-2||y+h>478){++bad;printf("%s: off screen '%s' %d,%d w%d\n",nm,s.c_str(),x,y,w);}
  for(auto&o:b)if(x<o.x+o.w+4&&o.x<x+w+4&&y<o.y+o.h&&o.y<y+h){++bad;printf("%s: '%s' %d,%d touches '%s' %d,%d\n",nm,s.c_str(),x,y,o.s.c_str(),o.x,o.y);}
  b.push_back({x,y,w,h,s});}
 void g(const string&s,int x,int y,u k,int z=3){add(s,x,y,gw(s,z),5*z);D::g(s,x,y,k,z);}
 void l(const string&s,int x,int y,u k,int z=12){add(s,x,y,lw(s,z),z);D::l(s,x,y,k,z);}
 void lc(const string&s,int x,int w,int y,u k,int z=12){l(s,x+(w-lw(s,z))/2,y,k,z);}
 void lr(const string&s,int x,int y,u k,int z=12){l(s,x-lw(s,z),y,k,z);}
 void m(const string&s,int x,int y,u k){add(s,x,y,12*int(s.size()),18);D::m(s,x,y,k);}
};
const char*N16[16]={"KICK","BASS","LEAD","CHORD","PAD","BELL","HATS","NOISE","SNARE","CLAP","TOM","STAB","ARP","PLUCK","CHOIR","RIDE"};
const char*P16[16]={"C-3","E-2","G#4","-","D-3","A-3","-","F-1","D-3","-","A#2","D#4","G-5","-","C-4","F#5"};
bool on(int t){return P16[t][0]!='-';}
string S(int i){return std::to_string(i);}
F2 fx(int r,int k){F2 e[5]={{ph[r].f,ph[r].fv},f2[r],f3[r],f4[r],f5[r]};return e[k];}
bool W(){return DESIGN_W==854;}
void strip(E&d,double o,double dx,int T,int cur=4){static const int pit[16]={0,0,3,0,7,0,10,0,12,0,0,7,5,0,3,3};u k=d.tk(T);std::vector<Pt>p;double lx=-1,ly=0;auto Y=[&](int r){return std::round(36.-pit[r]*24/12.);};
 for(int r=0;r<16;++r)if(ph[r].n){double x=o+r*dx,y=Y(r);if(lx>=0){double h=std::min(std::abs(y-ly)/2,(x-lx)/2),m=(x+lx)/2;p.push_back({m-h,ly});p.push_back({m+h,y});}p.push_back({x,y});lx=x;ly=y;}
 track(d,p,3,k);for(int r=0;r<16;++r)if(ph[r].n){double x=o+r*dx,y=Y(r);if(ph[r].v>=0)st2(d,x,y,k,r==cur);else track(d,{{x,y-5},{x,y+5}},3,k);}}
// the other seven tracks of this group of eight
template<class H,class C>void others(int x0,int cw,H h,C n,int cnt=7){int i=0;for(int t=0;t<8&&i<cnt;++t)if(t!=T){int x=x0+cw*i++;h(t,x);for(int r=0;r<16;++r)n(t,r,x,nt(t,r));}}

void Line16(E&d,int page){const Pal&p=d.p;int w=DESIGN_W;d.r(0,0,w,480,p.bg);const int y0=78;d.g("PHRASE 1A",24,20,p.ink);d.g("T3",196,20,d.tt(T));
 d.g("120",w-78,20,p.ink);d.g("BPM",w-78,42,p.soft,2);for(int t=0;t<16;++t){int y=y0+t*21;d.g(S(t+1),w-78,y,d.tt(t),2);d.g(on(t)?P16[t]:"---",w-46,y,on(t)?p.ink:p.dim,2);}
 for(int i=0;i<5;++i){bool a=i==2;d.g(string(1,"SCPIM"[i]),w-106+i*20,440,a?p.ink:p.dim);if(a)d.r(w-106+i*20,459,15,3,d.tk(T));}
 int nx=56,vx=122,ix=168,fx0=218,pi=W()?104:86;d.g("NOTE",nx,54,p.soft,2);d.g("VOL",vx,54,p.soft,2);d.g("IN",ix,54,p.soft,2);int f0=page==1?3:0,n=page<0?5:page?2:3;
 for(int k=0;k<n;++k)d.g("FX"+S(f0+k+1),fx0+k*pi,54,p.soft,2);
 if(page>=0){d.g(page?"2/2":"1/2",490,54,p.ink,2);if(page){for(int j=0;j<7;++j)d.r(474+j,59-j,1,2*j+1,p.ink);}else for(int j=0;j<7;++j)d.r(532-j,59-j,1,2*j+1,p.ink);}
 for(int r=0;r<16;++r){int y=y0+r*22;St&q=ph[r];bool c=r==4,v=q.n&&q.v>=0;d.g(hx(r).substr(1),24,y,r%4?p.dim:p.soft);if(c)d.r(nx-4,y-4,57,23,d.tk(T));d.g(q.n?q.n:"---",nx,y,c?INK:q.n?p.ink:p.dim);
  d.g(v?hx(q.v):"--",vx,y,v?p.soft:p.dim);d.g(v?"05":"--",ix,y,v?p.soft:p.dim);
  for(int k=0;k<n;++k){F2 e=fx(r,f0+k);int x=fx0+k*pi;if(e.f){d.g(e.f,x,y+4,d.tt(T),2);d.g(hx(e.v),x+40,y,p.ink);}else d.g("---",x,y+4,p.dim,2);}}}

void Tiles16(E&d){const Pal&p=d.p;int w=DESIGN_W,rx=w-107;d.r(0,0,w,480,p.bg);d.l("Phrase 1A",8,12,p.ink,18);d.l("Track 3   Lead",8+d.lw("Phrase 1A",18)+14,17,p.soft);
 for(int t=0;t<16;++t){int y=12+t*23;bool o=on(t);d.r(rx,y,105,21,o?d.tk(t):p.pan);u k=o?INK:p.soft;d.l(S(t+1),rx+5,y+4,k);d.l(N16[t],rx+27,y+4,k);d.lr(P16[t],rx+101,y+4,k);}
 for(int i=0;i<5;++i){d.r(rx+i*19,390,16,24,i==2?p.ink:p.pan);d.lc(SC[i],rx+i*19,16,395,i==2?p.bg:p.soft);}d.l("120 BPM",rx,426,p.ink,18);
 int nx=32,vx=84,ix=124,f0=160,pi=72;const char*h[3]={"Note","Vol","Inst"};int hx0[3]={nx,vx,ix};for(int i=0;i<3;++i)d.l(h[i],hx0[i]+4,46,p.soft);for(int k=0;k<5;++k)d.l("FX"+S(k+1),f0+k*pi+4,46,p.soft);
 for(int r=0;r<16;++r){int y=64+r*24;St&q=ph[r];bool c=r==4,v=q.n&&q.v>=0;d.lc(hx(r).substr(1),6,22,y+4,r%4?p.soft:p.ink);
  d.r(nx,y,49,21,c?p.ink:v?d.tk(T):p.pan);if(q.n)d.m(q.n,nx+6,y,c?p.bg:v?INK:p.ink);d.r(vx,y,37,21,p.pan);if(v){d.r(vx,y,37*q.v/127,21,mix(d.tk(T),p.pan,.45f));d.m(hx(q.v),vx+6,y,p.ink);}d.r(ix,y,33,21,p.pan);if(v)d.m("05",ix+4,y,p.ink);
  for(int k=0;k<5;++k){int x=f0+k*pi;d.r(x,y,69,21,p.pan);F2 e=fx(r,k);if(e.f){d.r(x,y,37,21,d.tk(5));d.lc(e.f,x,37,y+4,INK);d.m(hx(e.v),x+43,y,p.ink);}}}
 if(W())others(534,29,[&](int t,int x){d.lc(S(t+1),x,27,46,p.soft);},[&](int t,int r,int x,const char*n){int y=64+r*24;d.r(x,y,27,21,n?mix(d.tk(t),p.pan,.45f):p.pan);if(n)d.lc(n,x,27,y+4,p.ink);});
 d.l("A edit     B back     Select help",8,459,p.soft);}

void Field16(E&d){const Pal&p=d.p;int w=DESIGN_W;u f=d.tk(T);d.r(0,0,w,480,p.bg);d.r(0,0,128,480,f);d.g("3",12,14,INK,9);d.l("Phrase",64,18,INK,18);d.l("1A",64,40,INK,18);
 for(int t=0;t<16;++t){int y=80+t*20;bool a=t==T;if(a)d.r(0,y-1,128,20,INK);u k=a?f:INK;d.l(S(t+1),10,y+3,k);d.l(N16[t],32,y+3,k);d.lr(P16[t],120,y+3,k);}
 for(int i=0;i<5;++i){if(i==2)d.r(8+i*23,412,21,24,INK);d.lc(SC[i],8+i*23,21,417,i==2?f:INK);}d.l("120 BPM",10,450,INK);
 int nx=170,vx=222,ix=256,f0=296,pi=69;const char*h[3]={"Note","Vol","Inst"};int hh[3]={nx,vx,ix};for(int i=0;i<3;++i)d.l(h[i],hh[i],25,p.soft);for(int k=0;k<5;++k)d.l("FX"+S(k+1),f0+k*pi,25,p.soft);
 for(int r=0;r<16;++r){int y=52+r*25;St&q=ph[r];bool c=r==4,v=q.n&&q.v>=0;if(r%4==0)d.r(140,y-3,w-152,1,p.pan);d.m(hx(r).substr(1),142,y,r%4?p.dim:p.ink);if(c)d.r(nx-6,y-2,48,24,d.tk(T));if(q.n)d.m(q.n,nx,y,c?INK:p.ink);else d.r(nx+4,y+10,5,2,p.dim);
  if(v){d.m(hx(q.v),vx,y,p.soft);d.m("05",ix,y,p.soft);}for(int k=0;k<5;++k){int x=f0+k*pi;F2 e=fx(r,k);if(e.f){d.l(e.f,x,y+4,d.tt(T));d.m(hx(e.v),x+33,y,p.ink);}else d.r(x+8,y+10,5,2,p.dim);}}
 if(W())others(652,28,[&](int t,int x){d.r(x,18,22,3,d.tk(t));d.lc(S(t+1),x,22,25,p.soft);},[&](int,int r,int x,const char*n){int y=52+r*25;if(n)d.lc(n,x,22,y+4,p.soft);else d.r(x+8,y+10,5,2,p.dim);});}

void Pocket16(E&d){const Pal&p0=d.p;int w=DESIGN_W,sx=w-106;u B=p0.t[T],I=mix(B,0xFF10131A,.9f),S1=mix(B,I,.68f),G=mix(B,I,.13f),dm=mix(B,I,.35f),pan=mix(I,0xFFFFFFFF,.1f);d.r(0,0,w,480,I);rr(d,8,12,518,396,9,B);
 rr(d,16,17,502,48,6,I);d.g("G-3",28,24,B,7);int bx=44+d.gw("G-3",7);d.l("Note, step 4",bx,22,B,18);d.l("Track 3  LEAD",bx,45,B);d.lr("PHRASE 1A",508,22,B,18);d.lr("120 BPM",508,45,B);
 int nx=52,vx=102,ix=136,f0=174,pi=69;d.l("Note",nx,69,S1);d.l("Vol",vx,69,S1);d.l("Inst",ix,69,S1);for(int k=0;k<5;++k)d.l("FX"+S(k+1),f0+k*pi,69,S1);
 for(int r=0;r<16;++r){int y=84+r*20;St&q=ph[r];bool c=r==4,v=q.n&&q.v>=0;if(r%4==0)d.r(16,y-1,502,20,G);d.lc(hx(r).substr(1),18,22,y+3,r%4?S1:I);if(c)rr(d,nx-6,y-1,48,20,4,I);if(q.n)d.m(q.n,nx,y,c?B:I);else d.r(nx+14,y+8,8,2,dm);
  if(v){d.m(hx(q.v),vx,y,I);d.m("05",ix,y,S1);}for(int k=0;k<5;++k){int x=f0+k*pi;F2 e=fx(r,k);if(e.f){d.l(e.f,x,y+3,I);d.m(hx(e.v),x+34,y,I);}else d.r(x+8,y+8,8,2,dm);}}
 for(int r=0;r<16;++r)lamp(d,24+r*32+(r/4)*2,431,8,r==8?0xFFFFFFFF:B,(ph[r].n&&ph[r].v>=0)||r==8);
 for(int t=0;t<16;++t){int y=18+t*23;bool o=on(t);if(t==T)rr(d,sx+1,y-11,103,22,6,pan);d.disc(sx+13,y,9,o?d.tk(t):pan);d.lc(S(t+1),sx+2,23,y-6,o?INK:p0.soft);d.l(N16[t],sx+28,y-6,o?p0.ink:p0.soft);d.lr(P16[t],sx+101,y-6,p0.soft);}
 for(int i=0;i<5;++i){if(i==2)rr(d,sx+5+i*19,398,18,24,4,p0.ink);d.lc(SC[i],sx+5+i*19,18,404,i==2?I:p0.soft);}d.l("Playing",sx+8,460,p0.soft);d.l("A edit     B back     Select help",14,460,p0.soft);
 if(W()){rr(d,532,12,210,396,9,B);d.l("Other tracks",542,24,I,18);d.l("view only",542,47,S1);for(int r=0;r<16;r+=4)d.r(536,83+r*20,202,20,G);others(536,29,[&](int t,int x){d.lc(S(t+1),x,28,69,I);},[&](int,int r,int x,const char*n){int y=84+r*20;if(n)d.lc(n,x,28,y+3,mix(B,I,.75f));else d.r(x+10,y+8,8,2,dm);});}}

void Desk16(E&d){const Pal&p=d.p;int w=DESIGN_W;d.r(0,0,w,480,p.bg);for(int y=6;y<480;y+=12)for(int x=6+(y/12%2)*6;x<w;x+=12)d.r(x,y,2,2,sh(p.bg,.09f));u tb=sh(p.bg,-.32f),lt=0xFFF6F1EA;d.vg(0,0,112,480,sh(tb,.14f),tb);d.r(111,0,1,480,sh(tb,.35f));
 bev(d,5,5,101,26,p.pan);d.lc("120 BPM",5,101,9,p.ink,18);for(int t=0;t<16;++t){int y=35+t*23;bool o=on(t);u f=o?d.tk(t):mix(d.tk(t),tb,.62f);bev(d,5,y,101,21,t==T?sh(f,-.12f):f,t==T);u k=o?INK:lt;d.l(S(t+1),9,y+4,k);d.l(N16[t],28,y+4,k);d.lr(P16[t],101,y+4,k);}
 for(int i=0;i<5;++i){bev(d,5+i*21,408,18,24,i==2?p.pan:sh(tb,.16f),i==2);d.lc(SC[i],5+i*21,18,413,i==2?p.ink:lt);}d.l("A edit  B back",8,440,lt);d.l("Select help",8,457,lt);
 auto Win=[&](int x,int y,int ww,int hh,const string&t,bool a){win(d,x,y,ww,hh,"",d.tk(T),a);d.b.erase(d.b.end()-1);d.l(t,x+10,y+6,INK);};
 u alt=mix(p.pan,p.ink,.06f);const int X0=118,WW=508;Win(X0,10,WW,456,"Phrase 1A - Track 3 - Glass Lead",true);int xs[9]={144,198,236,274,343,412,481,550,619};const char*h[8]={"Note","Vol","Inst","FX1","FX2","FX3","FX4","FX5"};for(int i=0;i<8;++i){bev(d,xs[i],38,xs[i+1]-xs[i]-1,20,sh(p.pan,-.07f));d.l(h[i],xs[i]+6,41,p.ink);}
 for(int r=0;r<16;++r){int y=60+r*25;St&q=ph[r];bool c=r==4,v=q.n&&q.v>=0;if(r%4==0)d.r(X0+4,y,WW-8,24,alt);d.lc(hx(r).substr(1),X0+4,20,y+5,r%4?p.soft:p.ink);if(c)bev(d,xs[0],y,53,24,p.ink,true);if(q.n)d.m(q.n,xs[0]+10,y+2,c?p.pan:p.ink);else d.r(xs[0]+25,y+11,6,2,p.dim);
  if(v){if(!c)d.r(xs[0]+2,y+5,5,14,d.tk(T));d.m(hx(q.v),xs[1]+6,y+2,p.ink);d.m("05",xs[2]+6,y+2,p.soft);}
  for(int k=0;k<5;++k){int x=xs[3+k];F2 e=fx(r,k);if(e.f){bev(d,x+1,y+2,36,20,sh(p.pan,-.05f));d.lc(e.f,x+1,36,y+5,p.ink);d.m(hx(e.v),x+41,y+2,p.ink);}else d.r(x+16,y+11,6,2,p.dim);}}
 if(W()){Win(634,10,212,456,"Other tracks - view only",false);for(int r=0;r<16;r+=4)d.r(637,60+r*25,206,24,alt);others(639,29,[&](int t,int x){bev(d,x,38,28,20,d.tk(t));d.lc(S(t+1),x,28,41,INK);},[&](int,int r,int x,const char*n){int y=60+r*25;if(n)d.lc(n,x,28,y+5,p.soft);else d.r(x+11,y+11,6,2,p.dim);});}}

void Transit16(E&d){const Pal&p=d.p;int w=DESIGN_W,sx=w-106;d.r(0,0,w,480,p.bg);u k=d.tk(T);ad(d,26,24,12,k);d.lc("3",15,22,18,INK);d.l("Phrase 1A",46,16,p.ink,18);d.l("Lead",60+d.lw("Phrase 1A",18),21,p.soft);
 for(int t=0;t<16;++t){int y=20+t*22;bool o=on(t);ad(d,sx+12,y,9,o?d.tk(t):mix(d.tk(t),p.bg,.45f));d.lc(S(t+1),sx+1,23,y-6,INK);d.l(N16[t],sx+27,y-6,o?p.ink:p.soft);d.lr(P16[t],sx+101,y-6,p.soft);}
 d.r(sx+10,389,80,3,p.dim);for(int i=0;i<5;++i){int x=sx+10+i*20;bool a=i==2;ad(d,x,390,a?9:5,a?p.ink:p.dim);if(!a)ad(d,x,390,3,p.bg);d.lc(SC[i],x-8,17,a?384:404,a?p.bg:p.soft);}d.l("120 BPM",sx+6,430,p.ink,18);d.l("A edit     B back     Select help",16,460,p.soft);
 int nx=52,vx=106,ix=140,f0=180,pi=69;const char*h[3]={"Note","Vol","Inst"};int hh[3]={nx,vx,ix};for(int i=0;i<3;++i)d.l(h[i],hh[i],54,p.soft);for(int q=0;q<5;++q)d.l("FX"+S(q+1),f0+q*pi,54,p.soft);
 int right=W()?738:516;for(int r=4;r<16;r+=4)d.r(16,82+r*24-12,right-16,1,p.dim);track(d,{{34,82},{34,442}},4,k);
 for(int r=0;r<16;++r){int y=82+r*24;St&q=ph[r];bool c=r==4,v=q.n&&q.v>=0;d.lc(hx(r).substr(1),6,18,y-6,r%4?p.soft:p.ink);if(v){ad(d,34,y,c?6:4.5,k);ad(d,34,y,c?4:2.5,c?p.ink:p.bg);}else if(q.n)d.r(28,y-1,13,4,k);if(c)rr(d,nx-6,y-10,48,20,9,p.ink);
  if(q.n)d.m(q.n,nx,y-9,c?p.bg:p.ink);else d.r(nx+16,y-1,3,3,p.dim);if(v){d.m(hx(q.v),vx,y-9,p.ink);d.m("05",ix,y-9,p.soft);}for(int j=0;j<5;++j){int x=f0+j*pi;F2 e=fx(r,j);if(e.f){d.l(e.f,x,y-6,p.ink);d.m(hx(e.v),x+33,y-9,p.ink);}else d.r(x+11,y-1,3,3,p.dim);}}
 if(W()){others(550,30,[&](int t,int x){track(d,{{double(x),66.},{double(x),448.}},2,mix(d.tk(t),p.bg,.35f));ad(d,x,57,9,d.tk(t));d.lc(S(t+1),x-10,21,51,INK);},[&](int,int r,int x,const char*n){int y=82+r*24;if(n){d.r(x-13,y-8,27,16,p.bg);d.lc(n,x-13,27,y-6,p.soft);}});strip(d,f0+4,(730.-f0-4)/15,T);}
 else strip(d,f0+4,(510.-f0-4)/15,T);}

int main14(int,char**a){string o=string(a[1])+"/";int bad=0;Pal pop=Z[0];
 for(int wide=0;wide<2;++wide){set_design_width(wide);string q=wide?"WF":"SF";auto go=[&](const char*n,const Pal&p,auto f){Canvas c;E d(c,p,n);f(d);bmp(o+q+n+".bmp",c);printf("%s%s: %d texts, %d problems\n",q.c_str(),n,int(d.b.size()),d.bad);bad+=d.bad;};
  if(wide)go("0",::P[0],[](E&d){Line16(d,-1);});else{go("0",::P[0],[](E&d){Line16(d,0);});go("0b",::P[0],[](E&d){Line16(d,1);});}
  go("1",::P[1],Tiles16);go("2",::P[2],Field16);go("3",pop,Pocket16);go("4",Q[2],Desk16);go("5",Z[1],Transit16);}
 return bad?1:0;}
