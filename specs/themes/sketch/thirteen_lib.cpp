#include <vector>
#include "more_lib.cpp"
const Pal Z[2]={{"pop",0xFF22252B,0xFF2D3139,0xFFF6F3EC,0xFFBFC3CB,0xFF6B7280,{0xFF7FD9C0,0xFF93B5FF,0xFFF5D77E,0xFFF79DB8,0xFFCBB8FF,0xFFFFB183,0xFF9ADCF3,0xFFCDE291},false},
{"city",0xFFFAF8F4,0xFFECE8E0,0xFF1D2230,0xFF5A6072,0xFFB9B6AE,{0xFFE8788A,0xFFF09A5B,0xFFE3B938,0xFF4FB592,0xFF45AFC4,0xFF6690E6,0xFF9A7FDC,0xFFD673B4},true}};
void rr(D&d,int x,int y,int w,int h,int q,u k){for(int j=0;j<h;++j){int e=std::max(q-j,q-(h-1-j));double z=e>0?q-std::sqrt(std::max(0.,double(q*q)-(e-.5)*(e-.5))):0;int i=int(z+.5);d.r(x+i,y+j,w-2*i,1,k);}}
void lamp(X&d,int x,int y,int R,u k,bool on){if(on)d.disc(x,y,R+3,mix(k,d.p.bg,.72f));d.disc(x,y,R,on?k:d.p.pan);}
//──────── POCKET: one backlit screen, its light is the track you are on
struct F2{const char*f;int v;};
F2 f2[16]={{0,0},{0,0},{"VOL",0x60},{0,0},{0,0},{0,0},{0,0},{0,0},{"CUT",0x90},{0,0},{0,0},{0,0},{"ARP",0x47},{0,0},{0,0},{0,0}},f4[16]={{0,0},{0,0},{0,0},{0,0},{"PAN",0x30},{0,0},{0,0},{0,0},{0,0},{0,0},{"PAN",0xC0},{0,0},{0,0},{0,0},{0,0},{0,0}},f5[16]={{"REV",0x28},{0,0},{0,0},{0,0},{0,0},{0,0},{0,0},{0,0},{"REV",0x50},{0,0},{0,0},{0,0},{0,0},{0,0},{"DEL",0x03},{0,0}},f3[16]={{0,0},{0,0},{0,0},{0,0},{"SLD",0x10},{0,0},{0,0},{0,0},{"VOL",0x50},{0,0},{0,0},{0,0},{0,0},{0,0},{"CUT",0x08},{0,0}};
int N5=0;
void Pocket(X&d0,int s,int T,bool flip=false){Pal lp=d0.p;u B0=s==3?mix(lp.t[T],0xFFFFFFFF,.25f):lp.t[T],I0=mix(B0,0xFF10131A,.9f);
 lp.bg=flip?B0:I0;if(flip){lp.ink=I0;lp.soft=mix(B0,I0,.72f);lp.pan=mix(B0,I0,.16f);}else lp.pan=mix(I0,0xFFFFFFFF,.1f);
 X d(d0.c,lp,d0.left);const Pal&p=d.p;int o=d.ox;d.r(0,0,640,480,p.bg);
 u B=flip?I0:B0,I=flip?B0:I0,S=mix(B,I,flip?.72f:.68f),G=mix(B,I,.13f);
 rr(d,o+12,12,512,396,9,B);
 // header: the value under the cursor, big
 const char*ti[4]={"SONG","PHRASE 1A","GLASS LEAD","MIXER"},*big[4]={"0A","G-3","9A","6E"},*wh[4]={"Chain, row 04","Note, step 4","Cutoff","Lead volume"};
 rr(d,o+20,17,496,48,6,I);d.g(big[s],o+32,24,B,7);int bx=o+48+d.gw(big[s],7);d.l(wh[s],bx,22,B,18);d.l(string("Track ")+std::to_string(T+1)+"  "+tn[T],bx,45,B);d.lr(ti[s],o+504,22,B,18);d.lr("120 BPM",o+504,45,B);
 if(s==0)for(int t=0;t<8;++t){int x=o+54+t*58;rr(d,x,67,50,14,4,I);d.lc(std::to_string(t+1),x,50,68,flip?B:d.tk(t));}
 if(s==1){const char*h[8]={"Note",N5?"Vol":"Volume","Inst","FX1","FX2","FX3","FX4","FX5"};int xs3[8]={68,128,202,246,338,430,0,0},xs5[8]={68,122,152,186,252,318,384,450};int*xs=N5?xs5:xs3;for(int i=0;i<(N5?8:6);++i)d.l(h[i],o+xs[i],69,S);}
 if(s==0)for(int r=0;r<16;++r){int y=84+r*20;d.lc(hx(r),o+20,28,y+3,r%4?S:I);if(r==2)d.r(o+16,y+2,4,14,I);for(int t=0;t<8;++t){int v=song(r,t),x=o+54+t*58;bool c=r==4&&t==T;if(c)rr(d,x,y-1,50,20,4,I);if(v<0)d.r(x+21,y+8,8,2,mix(B,I,.35f));else d.m(hx(v),x+13,y,c?B:I);if(t==T&&!c)d.r(x+2,y+3,3,12,S);}}
 if(s==1)for(int r=0;r<16;++r){int y=84+r*20;St&q=ph[r];bool c=r==4,on=q.n&&q.v>=0;if(r%4==0)d.r(o+20,y-1,496,20,G);d.lc(hx(r).substr(1),o+20,28,y+3,r%4?S:I);if(c)rr(d,o+54,y-1,64,20,4,I);if(q.n)d.m(q.n,o+68,y,c?B:I);else d.r(o+82,y+8,8,2,mix(B,I,.35f));
   if(on&&N5){d.m(hx(q.v),o+122,y,I);d.m("05",o+152,y,S);}else if(on){for(int k=0;k<4;++k)d.r(o+128+k*7,y+4,5,10,k<=q.v/32?I:mix(B,I,.2f));d.m(hx(q.v),o+162,y,I);d.m("05",o+204,y,S);}
   F2 e[5]={{q.f,q.fv},f2[r],f3[r],f4[r],f5[r]};for(int k=0;k<(N5?5:3);++k){int x=N5?o+186+k*66:o+246+k*92;if(e[k].f){d.l(e[k].f,x,y+3,I);d.m(hx(e[k].v),x+(N5?32:42),y,I);}else d.r(x+10,y+8,8,2,mix(B,I,.35f));}}
 if(s==2){for(int k=0;k<62;++k){int n=int(env(k/62.)*11+.5);for(int j=0;j<11;++j)d.r(o+20+k*8,174-j*8,6,6,j<n?I:G);}
  for(int i=0;i<8;++i){int y=192+i*26;bool c=i==0;d.l(iv[i].n,o+24,y+5,I);for(int k=0;k<32;++k)d.r(o+110+k*10,y+(c?1:4),8,c?20:13,k<iv[i].v/8?I:mix(B,I,.16f));if(c)rr(d,o+448,y-1,50,24,4,I);d.m(hx(iv[i].v),o+461,y+2,c?B:I);}}
 if(s==3){for(int t=0;t<8;++t){int x=o+24+t*62;u k=d.tk(t);for(int j=0;j<16;++j)d.r(x,328-j*15,34,12,j<vol(t)*16/120?I:mix(B,I,.14f));for(int j=0;j<30;++j)d.r(x+39,334-j*8,8,6,j<lev[t]*30/100?S:mix(B,I,.14f));d.lc(tn[t],x-4,56,348,I);bool c=t==T;if(c)rr(d,x-2,366,50,24,4,I);d.m(hx(0x60+t*7),x+11,369,c?B:I);(void)k;}}
 // 16 step lamps, as on a groovebox: where the notes are, where it plays
 for(int r=0;r<16;++r){int x=o+26+r*32+(r/4)*2;bool on=ph[r].n&&ph[r].v>=0;if(flip)d.disc(x,431,8,r==8?0xFFFFFFFF:on?I0:lp.pan);else lamp(d,x,431,8,r==8?0xFFFFFFFF:B0,on||r==8);}
 d.l("A edit     B back     Select help",o+14,460,p.soft);
 for(int t=0;t<8;++t){int y=30+t*46;bool on=lev[t];if(t==T)rr(d,d.sx+2,y-20,98,42,8,p.pan);if(flip){d.disc(d.sx+18,y,12,on?I0:lp.pan);if(on)d.disc(d.sx+18,y,8,d.tk(t));}else lamp(d,d.sx+18,y,9,d.tk(t),on);d.l(tn[t],d.sx+36,y-14,on?p.ink:p.soft);d.l(on?play[t]:"-",d.sx+36,y+1,p.soft);d.lr(std::to_string(t+1),d.sx+98,y-14,p.soft);}
 for(int i=0;i<5;++i){bool a=i==at(s);if(a)rr(d,d.sx+3+i*19,398,18,24,4,p.ink);d.lc(SC[i],d.sx+3+i*19,18,404,a?p.bg:p.soft);}d.l("Playing",d.sx+8,460,p.soft);
}
//──────── TRANSIT: tracks are lines on a city map, notes are stops
void seg(D&d,int x0,int y0,int x1,int y1,int w,u k){int n=std::max(std::abs(x1-x0),std::abs(y1-y0));for(int i=0;i<=n;++i){int x=x0+(x1-x0)*i/std::max(1,n),y=y0+(y1-y0)*i/std::max(1,n);d.r(x-w/2,y-(x0!=x1?1:0),w,x0!=x1?3:1,k);}}
void px(D&d,int x,int y,double a,u k){if(a<=0||x<0||y<0||x>=DESIGN_W||y>=480)return;auto*q=const_cast<u*>(d.c.pixels());u&v=q[y*DESIGN_W+x];v=a>=1?k:mix(v|0xFF000000,k,float(a));}
void ad(D&d,double x,double y,double R,u k){for(int j=int(y-R-1);j<=y+R+1;++j)for(int i=int(x-R-1);i<=x+R+1;++i)px(d,i,j,R+.5-std::hypot(i-x,j-y),k);}
struct Pt{double x,y;};
void track(D&d,const std::vector<Pt>&p,double w,u k){double X0=1e9,X1=-1e9,Y0=1e9,Y1=-1e9;for(auto&q:p){X0=std::min(X0,q.x);X1=std::max(X1,q.x);Y0=std::min(Y0,q.y);Y1=std::max(Y1,q.y);}
 for(int j=int(Y0-w-1);j<=Y1+w+1;++j)for(int i=int(X0-w-1);i<=X1+w+1;++i){double m=1e9;for(size_t n=1;n<p.size();++n){double ax=p[n-1].x,ay=p[n-1].y,bx=p[n].x-ax,by=p[n].y-ay,l=bx*bx+by*by,t=l?std::max(0.,std::min(1.,((i-ax)*bx+(j-ay)*by)/l)):0;m=std::min(m,std::hypot(i-ax-t*bx,j-ay-t*by));}px(d,i,j,w/2+.5-m,k);}}
bool dots=false;
void st2(X&d,double x,double y,u k,bool cur=false){if(cur){ad(d,x,y,5.5,k);ad(d,x,y,3.5,d.p.ink);}else if(dots)ad(d,x,y,3.5,k);else{ad(d,x,y,4,k);ad(d,x,y,2,d.p.bg);}}
void stop(X&d,int x,int y,int R,u k,bool big=false){ad(d,x,y,R,big?d.p.ink:k);ad(d,x,y,R-3,d.p.bg);}
void route(D&d,int x0,int y0,int x1,int y1,int w,u k,bool down){auto L=[&](int a,int b,int c,int e){int n=std::max({1,std::abs(c-a),std::abs(e-b)});for(int i=0;i<=n;++i)d.r(a+(c-a)*i/n-w/2,b+(e-b)*i/n-w/2,w,w,k);};
 int ax=std::abs(x1-x0),ay=std::abs(y1-y0),q=std::min(ax,ay),mx=down?x0:x1-(x1>x0?q:-q),my=down?y1-(y1>y0?q:-q):y0;L(x0,y0,mx,my);L(mx,my,x1,y1);}
void bullet(X&d,int x,int y,int t,int R=10){ad(d,x,y,R,d.tk(t));d.lc(std::to_string(t+1),x-10,21,y-6,INK);}
void Transit(X&d,int s,int T){const Pal&p=d.p;int o=d.ox;d.r(0,0,640,480,p.bg);const char*ti[10]={"Song","Phrase 1A","Glass Lead","Mixer","Chain 0A","Phrase 1A","Phrase 1A","Phrase 1A","Phrase 1A","Phrase 1A"},*su[10]={"Sunset Drive","Lead","Instrument 05","Sunset Drive","Lead","Lead","Lead","Lead","Lead","Lead"};
 int tx=o+16;if(s&&s!=3){bullet(d,o+26,24,T,12);tx+=30;}d.l(ti[s],tx,16,p.ink,18);d.l(su[s],tx+14+d.lw(ti[s],18),21,p.soft);
 for(int t=0;t<8;++t){int y=62+t*38;bool on=lev[t];bullet(d,d.sx+16,y,t);d.l(tn[t],d.sx+34,y-13,on?p.ink:p.soft);d.l(on?play[t]:"-",d.sx+34,y+1,p.soft);if(on)d.r(d.sx+64,y+6,32*lev[t]/100,4,d.tk(t));}
 d.r(d.sx+12,389,80,3,p.dim);for(int i=0;i<5;++i){int x=d.sx+12+i*20;bool a=i==(s==4?1:s>4?2:at(s));ad(d,x,390,a?9:5,a?p.ink:p.dim);if(!a)ad(d,x,390,3,p.bg);d.lc(SC[i],x-8,17,a?385:404,a?p.bg:p.soft);}
 d.l("120 BPM",d.sx+8,428,p.ink,18);d.l("A edit     B back     Select help",o+16,460,p.soft);
 if(s==0){for(int t=0;t<8;++t){int x=o+58+t*60,a=-1,b=-1;bullet(d,x,60,t);for(int r=0;r<16;++r)if(song(r,t)>=0){if(a<0)a=r;b=r;}
   for(int r=a;r<=b;++r)if(song(r,t)>=0)d.r(x-3,86+r*23-(r>a&&song(r-1,t)>=0?12:0),6,(r>a&&song(r-1,t)>=0?12:0)+(r<b&&song(r+1,t)>=0?12:0)+1,d.tk(t));
   for(int r=0;r<16;++r){int v=song(r,t),y=86+r*23;bool c=r==4&&t==T;if(c)rr(d,x+9,y-11,38,22,11,p.ink);if(v<0){d.r(x-1,y,3,3,p.dim);continue;}bool nw=r==0||song(r-1,t)!=v;if(nw)stop(d,x,y,c?9:7,d.tk(t),c);d.m(hx(v),x+16,y-9,c?p.bg:nw?p.ink:p.soft);}}
  for(int r=0;r<16;++r){int y=86+r*23;if(r==2)rr(d,o+10,y-10,28,20,6,p.ink);d.lc(hx(r),o+10,28,y-6,r==2?p.bg:r%4?p.soft:p.ink);}}
 if(s==1||s>4){bool pl=s>7,top=s==5||s==6,five=s==6||s==9,p2=s==7;int y0=top?152:82,st=top?19:24;const char*h[8]={"Note","Vol","Inst",p2?"FX4":"FX1",p2?"FX5":"FX2","FX3","FX4","FX5"};int xl[8]={52,108,146,184,262,340},xw[8]={52,132,190,248,338,428},xf[8]={52,104,136,172,241,310,379,448};int*xs=five?xf:top||pl?xw:xl;int nf=five?5:p2?2:3;for(int i=0;i<3+nf;++i)d.l(h[i],o+xs[i],y0-28,p.soft);
  static const int pit[16]={0,0,3,0,7,0,10,0,12,0,0,7,5,0,3,3};
  if(pl){}else if(!top){d.l("Melody",o+430,54,p.soft);for(int i=0;i<=12;i+=4)d.r(o+430+i*7,74,1,376,p.pan);}else for(int r=0;r<=16;r+=4)d.r(o+52+r*29,46,1,68,p.pan);
  if(pl)track(d,{{double(o+34),double(y0)},{double(o+34),double(y0+15*st)}},3,d.tk(T));int lx=-1,ly=0;for(int r=0;r<16&&!pl;++r)if(ph[r].n){int x=top?o+52+r*29:o+430+pit[r]*7,y=top?106-pit[r]*4:y0+r*st;if(lx>=0)route(d,lx,ly,x,y,6,d.tk(T),!top);lx=x;ly=y;}
  for(int r=0;r<16;++r){int y=y0+r*st;St&q=ph[r];bool on=q.n&&q.v>=0,c=r==4;if(r%4==0&&r)d.r(o+14,y-st/2,top||pl?496:402,1,p.dim);d.lc(hx(r).substr(1),o+(pl?6:12),pl?18:24,y-6,r%4?p.soft:p.ink);if(c)rr(d,o+(pl?46:42),y-10,pl?54:56,20,10,p.ink);if(q.n)d.m(q.n,o+52,y-9,c?p.bg:p.ink);else d.r(o+68,y,3,3,p.dim);
   if(on){d.m(hx(q.v),o+xs[1],y-9,p.ink);d.m("05",o+xs[2],y-9,p.soft);}F2 e[5]={{q.f,q.fv},f2[r],f3[r],f4[r],f5[r]};if(p2){e[0]=f4[r];e[1]=f5[r];}for(int k=0;k<nf;++k){int x=o+xs[3+k];if(e[k].f){d.l(e[k].f,x,y-6,p.ink);d.m(hx(e[k].v),x+(five?33:40),y-9,p.ink);}else d.r(x+12,y,3,3,p.dim);}
   if(pl){if(on)st2(d,o+34,y,d.tk(T),c);else if(q.n)track(d,{{o+29.,double(y)},{o+39.,double(y)}},3,d.tk(T));continue;}int sx=top?o+52+r*29:o+430+pit[r]*7,sy=top?106-pit[r]*4:y;if(on)stop(d,sx,sy,c?10:7,d.tk(T),c);else if(q.n)d.r(sx-(top?2:9),sy-(top?9:2),top?5:19,top?19:5,d.tk(T));}}
 if(s==4){static const int mel[4][16]={{0,-1,3,-1,7,-1,10,-1,12,-1,-1,7,5,-1,3,-1},{0,-1,-1,-1,7,-1,-1,-1,5,-1,-1,-1,3,-1,-1,-1},{12,-1,10,-1,7,-1,10,-1,5,-1,7,-1,3,-1,0,-1},{0,3,7,-1,0,3,7,-1,0,5,8,-1,0,5,8,-1}};static const int cp[8]={0,0,1,2,0,0,3,2},tr[8]={0,0,0,5,0,3,0,0xFB};
  const char*h[3]={"Phrase","Transpose","Melody"};int xs[3]={48,112,200};for(int i=0;i<3;++i)d.l(h[i],o+xs[i],54,p.soft);for(int i=0;i<=16;i+=4)d.r(o+204+i*19,74,1,376,p.pan);
  for(int r=0;r<16;++r){int y=82+r*24;bool c=r==4;d.lc(hx(r).substr(1),o+12,24,y-6,r%4?p.soft:p.ink);if(r==2)d.r(o+8,y-8,4,16,p.ink);if(r>7){d.r(o+64,y,3,3,p.dim);d.r(o+134,y,3,3,p.dim);continue;}if(c)rr(d,o+44,y-10,46,20,10,p.ink);d.m(hx(0x1A+cp[r]),o+55,y-9,c?p.bg:p.ink);d.m(hx(tr[r]),o+124,y-9,tr[r]?p.ink:p.soft);
   int lx=-1,ly=0;for(int k=0;k<16;++k){int m=mel[cp[r]][k];if(m<0)continue;int x=o+204+k*19,yy=y+8-m*4/3;if(lx>=0)route(d,lx,ly,x,yy,c?5:3,d.tk(T),false);lx=x;ly=yy;}for(int k=0;k<16;++k){int m=mel[cp[r]][k];if(m>=0)ad(d,o+204+k*19,y+8-m*4/3,c?5:4,c?p.ink:d.tk(T));}}}
 if(s==2){int X0=o+30,Y=170;double kx[5]={0,.08,.32,.66,1};const char*n[5]={"","Attack","Decay","Sustain","Release"};for(int i=0;i<4;++i){int xa=X0+int(kx[i]*470),xb=X0+int(kx[i+1]*470),ya=Y-int(env(kx[i])*84),yb=Y-int(env(kx[i+1])*84);for(int k=-3;k<=3;++k){d.c.line(xa,ya+k,xb,yb+k,d.tk(T));d.c.line(xa+k,ya,xb+k,yb,d.tk(T));}}
  for(int i=0;i<5;++i){int x=X0+int(kx[i]*470),y=Y-int(env(kx[i])*84);stop(d,x,y,9,d.tk(T));if(i){if(i==4)d.lr(n[i],x+10,y+14,p.soft);else d.l(n[i],x+14,y-18,p.soft);}}
  for(int i=0;i<8;++i){int y=216+i*31;bool c=i==0;int w=300*iv[i].v/255;d.l(iv[i].n,o+18,y-6,c?p.ink:p.soft);d.r(o+114,y-1,300,3,p.dim);d.r(o+114,y-3,w,7,d.tk(T));stop(d,o+114+w,y,c?11:8,d.tk(T),c);if(c)rr(d,o+450,y-12,54,24,12,p.ink);d.m(hx(iv[i].v),o+465,y-9,c?p.bg:p.ink);}}
 if(s==3){for(int t=0;t<8;++t){int x=o+40+t*63,y0=372,h=270*vol(t)/120;d.r(x-1,72,3,300,p.pan);d.r(x-4,y0-h,8,h,d.tk(t));if(lev[t])for(int j=0;j<h*lev[t]/100;j+=9)d.r(x+9,y0-j-6,6,6,d.tk(t));stop(d,x,y0-h,t==T?14:11,d.tk(t),t==T);bullet(d,x,y0+4,t);bool c=t==T;if(c)rr(d,x-24,392,48,24,12,p.ink);d.m(hx(0x60+t*7),x-12,395,c?p.bg:p.ink);d.lc(tn[t],x-30,60,54,p.soft);}
  const char*n[4]={"Reverb 48","Delay 30","Limit 82","Master B5"};for(int i=0;i<4;++i)d.l(n[i],o+24+i*126,434,p.ink);}
}
//──────── background patterns: only on the ground, one faint step away from it
const char*PN[9]={"NONE","DOTS","GRID","DIAGONAL","WAVES","CONTOUR","WEAVE","STARS","RINGS"};
bool pat(int k,int x,int y){switch(k){case 1:return x%12<2&&y%12<2;case 2:return x%16==0||y%16==0;case 3:return(x+y)%14<2;case 4:{int q=int(y+4*std::sin(x*.105)+400);return q%14<1+1;}
 case 5:{double h=std::sin(x*.011+1)*1.6+std::cos(y*.016)*1.5+std::sin((x+y)*.009)*1.4+std::sin(x*.021-y*.013);double f=h*3-std::floor(h*3);return f<.055;}
 case 6:{int a=x/8,b=y/8;return(a+b)%2?(y%4==0):(x%4==0);}case 7:{u h=u(x/20)*73856093u^u(y/20)*19349663u;h^=h>>13;int cx=2+h%16,cy=2+(h>>5)%16,dx=std::abs(x%20-cx),dy=std::abs(y%20-cy);return dx+dy<=int((h>>10)%2);}
 case 8:{double r=std::sqrt(double((x-560)*(x-560)+(y-470)*(y-470)));return std::fmod(r,18)<1.6;}}return false;}
void ground(Canvas&c,const Pal&p,int k,u bg,float f=.075f){auto*q=const_cast<u*>(c.pixels());u on=mix(bg,p.ink,p.light?f+.02f:f);for(int y=0;y<480;++y)for(int x=0;x<640;++x){u&v=q[y*DESIGN_W+x];if((v|0xFF000000)==bg&&pat(k,x,y))v=on;}}

void small(X&d,int x,int y,int t,int R){ad(d,x,y,R,d.tk(t%8));d.lc(std::to_string(t+1),x-10,21,y-6,INK);}
void phraseStrip(X&d,int T,int cur=4){static const int pit[16]={0,0,3,0,7,0,10,0,12,0,0,7,5,0,3,3};double o=d.ox+296;u k=d.tk(T);std::vector<Pt>p;auto Y=[&](int r){return 34.-pit[r]*22/12.;};
 double lx=-1,ly=0;for(int r=0;r<16;++r)if(ph[r].n){double x=o+r*14,y=std::round(Y(r));if(lx>=0){double h=std::abs(y-ly)/2,m=(x+lx)/2;h=std::min(h,(x-lx)/2);p.push_back({m-h,ly});p.push_back({m+h,y});}p.push_back({x,y});lx=x;ly=y;}
 track(d,p,3,k);for(int r=0;r<16;++r)if(ph[r].n){double x=o+r*14,y=std::round(Y(r));if(ph[r].v>=0)st2(d,x,y,k,r==cur);else track(d,{{x,y-5},{x,y+5}},3,k);}}
void chainStrip(X&d,int T){static const int m[4][16]={{0,-1,3,-1,7,-1,10,-1,12,-1,-1,7,5,-1,3,-1},{0,-1,-1,-1,7,-1,-1,-1,5,-1,-1,-1,3,-1,-1,-1},{12,-1,10,-1,7,-1,10,-1,5,-1,7,-1,3,-1,0,-1},{-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1}};static const int q[8]={0,0,1,2,0,0,3,2},tr[8]={0,0,0,5,0,3,0,-5};
 int o=d.ox+290;d.r(o+4*28,6,28,38,d.p.pan);for(int r=0;r<8;++r){d.r(o+r*28,6,1,38,d.p.dim);int lx=-1,ly=0;for(int i=0;i<16;++i){int n=m[q[r]][i];if(n<0)continue;int x=o+3+r*28+i*3/2,y=36-(n+tr[r])*8/5;if(lx>=0)route(d,lx,ly,x,y,3,d.tk(T),false);lx=x;ly=y;}}}
void ChainAll(X&d,int T,bool mel=false){const Pal&p=d.p;int o=d.ox;u k=d.tk(T);d.r(0,0,640,480,p.bg);
 // header: chain with its bank digit, track, the song cell it is seen through, and the top strip on AUDIO
 bullet(d,o+26,24,T,12);d.l("Chain 00A",o+46,16,p.ink,18);int tx=o+58+d.lw("Chain 00A",18);d.l("Lead",tx,21,p.soft);d.l("Song row 04",tx+38,21,p.soft);
 int py=24;if(mel)phraseStrip(d,T,-1);else for(int i=0;i<222;++i){double e=std::exp(-(i%74)/34.)*.9+.1;int y=24+int(std::sin(i*.33)*13*e+std::sin(i*.81)*4*e);d.r(o+290+i,std::min(y,py)-1,2,std::abs(y-py)+3,k);py=y;}
 // rows
 static const int id[8]={0x1A,0x1A,0x1B,0x1C,0x1A,0x1A,0x20,0x1C},bk[8]={0,0,0,0,0,0,1,0},tr[8]={0,0,0,5,0,3,0,0xFB};
 d.l("Phrase",o+52,54,p.soft);d.l("Transpose",o+126,54,p.soft);track(d,{{o+34.,82.},{o+34.,82.+7*24}},3,k);d.r(o+222,74,1,376,p.dim);
 for(int r=0;r<16;++r){int y=82+r*24;bool c=r==4,f=r<8,hollow=r==6;if(r%4==0&&r)d.r(o+14,y-12,258,1,p.dim);
  if(r==2)rr(d,o+5,y-9,18,18,6,p.ink);d.lc(hx(r).substr(1),o+5,18,y-6,r==2?p.bg:r%4?p.soft:p.ink);
  if(!f){d.r(o+72,y,3,3,p.dim);d.r(o+146,y,3,3,p.dim);continue;}
  bool nw=r==0||id[r]!=id[r-1];if(nw||c)st2(d,o+34,y,k,c);
  if(c)rr(d,o+50,y-10,50,20,10,p.ink);else if(hollow){rr(d,o+50,y-10,50,20,10,p.dim);rr(d,o+52,y-8,46,16,8,p.bg);}else rr(d,o+50,y-10,50,20,10,mix(p.bg,k,.28f));
  u nk=c?p.bg:hollow?p.soft:p.ink;d.l(std::to_string(bk[r]),o+59,y-6,c?p.dim:p.soft);d.m(hx(id[r]),o+68,y-9,nk);
  int v=tr[r]<128?tr[r]:tr[r]-256;d.m(hx(tr[r]),o+134,y-9,v?p.ink:p.soft);if(v){int w=std::abs(v)*4;d.r(v>0?o+222:o+222-w,y-3,w,7,k);d.l((v>0?"+":"")+std::to_string(v),v>0?o+226+w:o+176,y-6,p.soft);}else d.r(o+220,y-1,5,3,p.soft);}
 // the phrase under the cursor, view only
 rr(d,o+290,46,222,406,10,p.pan);d.l("Phrase 01A",o+304,56,p.ink);d.lr("view only",o+500,56,p.soft);int xs[3]={332,404,458};const char*h[3]={"Note","Vol","Inst"};for(int i=0;i<3;++i)d.l(h[i],o+xs[i],76,p.soft);
 for(int r=0;r<16;++r){int y=102+r*22;St&q=ph[r];if(r%4==0&&r)d.r(o+304,y-11,196,1,p.dim);d.lc(hx(r).substr(1),o+300,18,y-6,r%4?p.soft:p.ink);if(q.n)d.m(q.n,o+332,y-9,p.ink);else d.r(o+348,y,3,3,p.dim);if(q.n&&q.v>=0){d.m(hx(q.v),o+404,y-9,p.ink);d.m("05",o+458,y-9,p.soft);}}
 // key bar: only what is special here
 d.l("A+L / A+R  bank     R+Down  chain map     Select  help",o+16,460,p.soft);
 // sidebar: 16 tracks
 static const char*n16[16]={"KICK","BASS","LEAD","CHORD","PAD","BELL","HATS","NOISE","SNARE","CLAP","TOM","ARP","STRNG","VOX","RISER","FX"};static const char*pl[16]={"C-3","E-2","G#4","-","D-3","A-3","-","F-1","C-3","-","-","D#5","G-3","-","-","C-2"};
 for(int t=0;t<16;++t){int y=16+t*22;bool on=pl[t][0]!='-';if(t==T)rr(d,d.sx+2,y-11,100,22,8,p.pan);small(d,d.sx+14,y,t,9);d.l(n16[t],d.sx+27,y-6,on?p.ink:p.soft);d.lr(pl[t],d.sx+99,y-6,on?p.ink:p.soft);}
 // map with CHAIN MAP and PHRASE MAP under C and P
 int my=384;d.r(d.sx+12,my-1,80,3,p.dim);for(int i=1;i<3;++i)d.r(d.sx+11+i*20,my,3,28,p.dim);
 for(int i=0;i<5;++i){int x=d.sx+12+i*20;bool a=i==1;ad(d,x,my,8,a?p.ink:p.dim);if(!a)ad(d,x,my,6,p.bg);d.lc(SC[i],x-9,19,my-6,a?p.bg:p.soft);}
 for(int i=1;i<3;++i){ad(d,d.sx+12+i*20,my+27,5,p.dim);ad(d,d.sx+12+i*20,my+27,3,p.bg);}d.l("maps",d.sx+66,my+21,p.soft);
 d.l("120 BPM",d.sx+8,430,p.ink,18);d.l("Playing",d.sx+8,460,p.soft);}
struct Sz{int lab,val,cw,row,rows,y0,lx,nx;double z;std::vector<int>fx;int vol,ins,fv;bool rail;};
void tri(D&d,int x,int y,int R,bool down,u k){for(int i=-R;i<=R;++i)for(int j=0;j<=R;++j)if(std::abs(i)<=R-j){if(down)px(d,x+i,y+j,1,k);else px(d,x+j,y+i,1,k);}}
void Big(X&d,int T,const Sz&q,int page,int f0){const Pal&p=d.p;d.r(0,0,640,480,p.bg);u k=d.tk(T);int hh=q.row/2,R=q.rail?int(11*q.z):12;
 ad(d,14+R,26,R,k);d.lc("3",14,2*R+1,26-int(6*q.z),INK,q.lab);d.l("Phrase 1A",14+2*R+10,26-int(9*q.z),p.ink,int(18*q.z));
 phraseStrip(d,T);int hy=q.y0-hh-int(14*q.z);const char*F[5]={"FX1","FX2","FX3","FX4","FX5"};
 d.l("Note",q.nx,hy,p.soft,q.lab);if(!page){d.l("Vol",q.vol,hy,p.soft,q.lab);d.l("Inst",q.ins,hy,p.soft,q.lab);}for(size_t i=0;i<q.fx.size();++i)d.l(F[f0+i],q.fx[i],hy,p.soft,q.lab);
 int end=q.rail?556:510;double lw=3*std::min(q.z,1.5);track(d,{{double(q.lx),double(q.y0)},{double(q.lx),double(q.y0+(q.rows-1)*q.row+(q.rows<16?hh:0))}},lw,k);
 for(int r=0;r<q.rows;++r){int y=q.y0+r*q.row,dy=q.z>=2?4:q.z<1.4?3:1,vy=y-q.val/2+dy,ly=y-q.lab/2+dy/2;St&n=ph[r];bool on=n.n&&n.v>=0,c=r==4;if(r%4==0&&r)d.r(14,y-hh,end-14,1,p.dim);
  d.lc(hx(r).substr(1),6,int(18*q.z),ly,r%4?p.soft:p.ink,q.lab);if(c)rr(d,q.nx-6,y-q.val/2-2,3*q.cw+12,q.val+4,q.val/2+2,p.ink);
  if(n.n)d.m(n.n,q.nx,vy,c?p.bg:p.ink,q.val,q.cw);else d.r(q.nx+q.cw+q.cw/2,y,3,3,p.dim);
  if(on&&!page){d.m(hx(n.v),q.vol,vy,p.ink,q.val,q.cw);d.m("05",q.ins,vy,p.soft,q.val,q.cw);}
  F2 e[5]={{n.f,n.fv},f2[r],f3[r],f4[r],f5[r]};for(size_t i=0;i<q.fx.size();++i){F2&w=e[f0+i];int x=q.fx[i];if(w.f){d.l(w.f,x,ly,p.ink,q.lab);d.m(hx(w.v),x+q.fv,vy,p.ink,q.val,q.cw);}else d.r(x+q.cw,y,3,3,p.dim);}
  if(on){double a=std::min(q.z,1.6);if(c){ad(d,q.lx,y,5.5*a,k);ad(d,q.lx,y,3.5*a,p.ink);}else{ad(d,q.lx,y,4*a,k);ad(d,q.lx,y,2.2*a,p.bg);}}else if(n.n)track(d,{{q.lx-5.,double(y)},{q.lx+5.,double(y)}},3,k);}
 if(!q.rail){for(int t=0;t<8;++t){int y=62+t*38;bool on=lev[t];ad(d,d.sx+16,y,10,d.tk(t));d.lc(std::to_string(t+1),d.sx+6,21,y-8,INK,q.lab);d.l(tn[t],d.sx+34,y-17,on?p.ink:p.soft,q.lab);d.l(on?play[t]:"-",d.sx+34,y+1,p.soft,q.lab);}
  d.l("120 BPM",d.sx+8,428,p.ink,24);d.l("A edit    B back    Select help",16,458,p.soft,q.lab);return;}
 int cx=608,tr=int(std::min(11*q.z,17.));for(int t=0;t<8;++t){int y=26+t*42;if(t==T)rr(d,cx-24,y-20,48,40,12,p.pan);ad(d,cx,y,lev[t]?tr:tr-3,lev[t]?d.tk(t):mix(d.tk(t),p.bg,.45f));d.lc(std::to_string(t+1),cx-20,41,y-q.lab/2,INK,q.lab);}
 ad(d,cx,384,20,p.ink);d.lc("P",cx-20,41,384-q.lab/2,p.bg,q.lab);
 int a=q.lab/2;if(page){for(int i=-a;i<=a;++i)for(int j=0;j<=a;++j)if(std::abs(i)<=a-j)px(d,cx-14-j,434+i,1,p.ink);}else tri(d,cx+14,434,a,false,p.ink);
 d.lc(page?"2/2":"1/2",cx-28,57,452,p.soft,18);
 tri(d,q.lx,472,7,true,p.ink);
}
int main12(int,char**a){string o=string(a[1])+"/";auto go=[&](const char*n,const Sz*q,int pg,int f0){Canvas c;X d(c,Z[1],false);if(q)Big(d,2,*q,pg,f0);else{Transit(d,9,2);phraseStrip(d,2);}bmp(o+n+".bmp",c);};
 Sz t{16,24,16,24,16,82,34,50,1.33,{172,241,310,379,448},102,138,42,false};
 Sz m{18,27,18,32,12,98,46,66,1.5,{250,352,454},142,194,52,true};
 Sz b{24,36,20,47,8,114,52,76,2,{306,438},170,232,68,true},b2=b,m2=m;b2.fx={170,302,434};m2.fx={142,244};
 go("S0",nullptr,0,0);go("S1",&t,0,0);go("S2",&m,0,0);go("S3",&b,0,0);go("S4",&m2,1,3);go("S5",&b2,1,2);}//──────── WIDE: the square screen as it is, the sidebar at the far edge, the other tracks' notes between
const char*nt(int t,int r){static const char*const a[8][4]={{"C-3","C-3","C-3","C-3"},{"C-2","G-2","A#2","F-2"},{"","","",""},{"C-3","G#2","A#2","F-3"},{"C-4","D#4","G-4","A#3"},{"G-4","C-5","D#5","A#4"},{"F#3","F#3","A#3","F#3"},{"F-1","F-1","C-2","F-1"}};
 static const u m[8]={0x1111,0x4949,0,0x0101,0x0001,0x8420,0x5555,0x1010};return m[t]>>r&1?a[t][(r/4+(r%4==2))&3]:nullptr;}
void widen(D&d,int cut){auto*q=const_cast<u*>(d.c.pixels());for(int y=0;y<480;++y){u*w=q+y*DESIGN_W;for(int x=639;x>=cut;--x)w[x+214]=w[x];}d.r(cut,0,214,480,d.p.bg);}
template<class H,class N>void side(int x0,int cw,H h,N n){int i=0;for(int t=0;t<8;++t){if(t==T)continue;int x=x0+cw*i++;h(t,x);for(int r=0;r<16;++r)n(t,r,x,nt(t,r));}}
int main13(int,char**a){set_design_width(true);string o=string(a[1])+"/";
 {Canvas c;D d{c,::P[0]};A(d,1);widen(d,520);const Pal&p=d.p;side(500,33,[&](int t,int x){d.g(std::to_string(t+1),x,54,d.tt(t),2);},[&](int,int r,int x,const char*n){int y=78+r*22;if(n)d.l(n,x,y+2,p.soft);else d.r(x+8,y+7,6,2,p.dim);});bmp(o+"W0.bmp",c);}
 {Canvas c;D d{c,::P[1]};B(d,1);widen(d,544);const Pal&p=d.p;side(550,29,[&](int t,int x){d.lc(std::to_string(t+1),x,27,46,p.soft);},[&](int t,int r,int x,const char*n){int y=64+r*24;d.r(x,y,27,21,n?mix(d.tk(t),p.pan,.45f):p.pan);if(n)d.lc(n,x,27,y+4,p.ink);});bmp(o+"W1.bmp",c);}
 {Canvas c;D d{c,::P[2]};C(d,1);const Pal&p=d.p;d.r(616,49,222,1,p.pan);for(int r=4;r<16;r+=4)d.r(616,52+r*25-3,222,1,p.pan);side(626,31,[&](int t,int x){d.r(x,18,24,3,d.tk(t));d.l(std::to_string(t+1),x,25,p.soft);},[&](int,int r,int x,const char*n){int y=52+r*25;if(n)d.l(n,x,y+4,p.soft);else d.r(x+8,y+10,5,2,p.dim);});bmp(o+"W2.bmp",c);}
 {Canvas c;X d(c,Z[0],false);Pocket(d,1,T);widen(d,530);u B0=d.p.t[T],I=mix(B0,0xFF10131A,.9f);d.r(530,0,214,480,mix(B0,0xFF10131A,.9f));rr(d,532,12,212,396,9,B0);d.l("Other tracks",542,24,I,18);d.l("view only",542,47,mix(B0,I,.68f));
  for(int r=0;r<16;r+=4)d.r(536,83+r*20,204,20,mix(B0,I,.13f));side(537,29,[&](int t,int x){d.lc(std::to_string(t+1),x,28,69,I);},[&](int,int r,int x,const char*n){int y=84+r*20;if(n)d.lc(n,x,28,y+3,mix(B0,I,.75f));else d.r(x+10,y+8,8,2,mix(B0,I,.35f));});bmp(o+"W3.bmp",c);}
 {Canvas c;X d(c,Q[2],true);Desk(d,1);const Pal&p=d.p;d.r(640,0,214,480,p.bg);for(int y=6;y<480;y+=12)for(int x=6+(y/12%2)*6;x<854;x+=12)if(x>=640)d.r(x,y,2,2,sh(p.bg,.09f));win(d,638,10,208,456,"Other tracks - view only",d.tk(T),false);u alt=mix(p.pan,p.ink,.06f);for(int r=0;r<16;r+=4)d.r(641,60+r*25,202,24,alt);
  side(641,29,[&](int t,int x){bev(d,x,38,28,20,d.tk(t));d.lc(std::to_string(t+1),x,28,41,INK);},[&](int,int r,int x,const char*n){int y=60+r*25;if(n)d.lc(n,x,28,y+5,p.soft);else d.r(x+11,y+11,6,2,p.dim);});bmp(o+"W4.bmp",c);}
 {Canvas c;X d(c,Z[1],false);Transit(d,8,T);phraseStrip(d,T);widen(d,530);const Pal&p=d.p;for(int r=4;r<16;r+=4)d.r(510,82+r*24-12,228,1,p.dim);side(536,30,[&](int t,int x){track(d,{{double(x),58.},{double(x),448.}},2,mix(d.tk(t),p.bg,.35f));ad(d,x,52,9,d.tk(t));d.lc(std::to_string(t+1),x-10,21,46,INK);},[&](int,int r,int x,const char*n){int y=82+r*24;if(n){d.r(x-13,y-8,26,16,p.bg);d.lc(n,x-13,26,y-6,p.soft);}});bmp(o+"W5.bmp",c);}
}
