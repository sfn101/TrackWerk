#include "more_lib.cpp"
const Pal Z[2]={{"pop",0xFF22252B,0xFF2D3139,0xFFF6F3EC,0xFFBFC3CB,0xFF6B7280,{0xFF7FD9C0,0xFF93B5FF,0xFFF5D77E,0xFFF79DB8,0xFFCBB8FF,0xFFFFB183,0xFF9ADCF3,0xFFCDE291},false},
{"city",0xFFFAF8F4,0xFFECE8E0,0xFF1D2230,0xFF5A6072,0xFFB9B6AE,{0xFFE8788A,0xFFF09A5B,0xFFE3B938,0xFF4FB592,0xFF45AFC4,0xFF6690E6,0xFF9A7FDC,0xFFD673B4},true}};
void rr(D&d,int x,int y,int w,int h,int q,u k){for(int j=0;j<h;++j){int e=std::max(q-j,q-(h-1-j));double z=e>0?q-std::sqrt(std::max(0.,double(q*q)-(e-.5)*(e-.5))):0;int i=int(z+.5);d.r(x+i,y+j,w-2*i,1,k);}}
void lamp(X&d,int x,int y,int R,u k,bool on){if(on)d.disc(x,y,R+3,mix(k,d.p.bg,.72f));d.disc(x,y,R,on?k:d.p.pan);}
//──────── POCKET: one backlit screen, its light is the track you are on
void Pocket(X&d,int s,int T){const Pal&p=d.p;int o=d.ox;d.r(0,0,640,480,p.bg);
 u B=s==3?mix(p.t[T],0xFFFFFFFF,.25f):d.tk(T),I=mix(B,0xFF10131A,.9f),S=mix(B,I,.68f),G=mix(B,I,.13f);
 rr(d,o+8,8,520,404,12,sh(p.bg,-.45f));rr(d,o+12,12,512,396,9,B);
 // header: the value under the cursor, big
 const char*ti[4]={"SONG","PHRASE 1A","GLASS LEAD","MIXER"},*big[4]={"0A","G-3","9A","6E"},*wh[4]={"Chain, row 04","Note, step 4","Cutoff","Lead volume"};
 rr(d,o+20,17,496,48,6,I);d.g(big[s],o+32,24,B,7);int bx=o+48+d.gw(big[s],7);d.l(wh[s],bx,22,B,18);d.l(string("Track ")+std::to_string(T+1)+"  "+tn[T],bx,45,B);d.lr(ti[s],o+504,22,B,18);d.lr("120 BPM",o+504,45,B);
 if(s==0)for(int t=0;t<8;++t){int x=o+54+t*58;rr(d,x,67,50,14,4,I);d.lc(std::to_string(t+1),x,50,68,d.tk(t));}
 if(s==1){const char*h[4]={"Note","Volume","Inst","Effect"};int xs[4]={68,132,262,330};for(int i=0;i<4;++i)d.l(h[i],o+xs[i],69,S);}
 if(s==0)for(int r=0;r<16;++r){int y=84+r*20;d.lc(hx(r),o+20,28,y+3,r%4?S:I);if(r==2)d.r(o+16,y+2,4,14,I);for(int t=0;t<8;++t){int v=song(r,t),x=o+54+t*58;bool c=r==4&&t==T;if(c)rr(d,x,y-1,50,20,4,I);if(v<0)d.r(x+21,y+8,8,2,mix(B,I,.35f));else d.m(hx(v),x+13,y,c?B:I);if(t==T&&!c)d.r(x+2,y+3,3,12,S);}}
 if(s==1)for(int r=0;r<16;++r){int y=84+r*20;St&q=ph[r];bool c=r==4,on=q.n&&q.v>=0;if(r%4==0)d.r(o+20,y-1,496,20,G);d.lc(hx(r).substr(1),o+20,28,y+3,r%4?S:I);if(c)rr(d,o+54,y-1,64,20,4,I);if(q.n)d.m(q.n,o+68,y,c?B:I);else d.r(o+82,y+8,8,2,mix(B,I,.35f));
   if(on){for(int k=0;k<8;++k)d.r(o+132+k*8,y+4,6,10,k<=q.v/16?I:mix(B,I,.2f));d.m(hx(q.v),o+204,y,I);d.m("05",o+262,y,S);}if(q.f){d.l(q.f,o+330,y+3,I);d.m(hx(q.fv),o+376,y,I);}}
 if(s==2){for(int k=0;k<62;++k){int n=int(env(k/62.)*11+.5);for(int j=0;j<11;++j)d.r(o+20+k*8,174-j*8,6,6,j<n?I:G);}
  for(int i=0;i<8;++i){int y=192+i*26;bool c=i==0;d.l(iv[i].n,o+24,y+5,I);for(int k=0;k<32;++k)d.r(o+110+k*10,y+(c?1:4),8,c?20:13,k<iv[i].v/8?I:mix(B,I,.16f));if(c)rr(d,o+448,y-1,50,24,4,I);d.m(hx(iv[i].v),o+461,y+2,c?B:I);}}
 if(s==3){for(int t=0;t<8;++t){int x=o+24+t*62;u k=d.tk(t);for(int j=0;j<16;++j)d.r(x,328-j*15,34,12,j<vol(t)*16/120?I:mix(B,I,.14f));for(int j=0;j<30;++j)d.r(x+39,334-j*8,8,6,j<lev[t]*30/100?S:mix(B,I,.14f));d.lc(tn[t],x-4,56,348,I);bool c=t==T;if(c)rr(d,x-2,366,50,24,4,I);d.m(hx(0x60+t*7),x+11,369,c?B:I);(void)k;}}
 // 16 step lamps, as on a groovebox: where the notes are, where it plays
 for(int r=0;r<16;++r){int x=o+26+r*32+(r/4)*2;bool on=ph[r].n&&ph[r].v>=0;lamp(d,x,431,8,r==8?0xFFFFFFFF:d.tk(T),on||r==8);}
 d.l("A edit     B back     Select help",o+14,460,p.soft);
 for(int t=0;t<8;++t){int y=30+t*46;bool on=lev[t];if(t==T)rr(d,d.sx+2,y-20,98,42,8,p.pan);lamp(d,d.sx+18,y,9,d.tk(t),on);d.l(tn[t],d.sx+36,y-14,on?p.ink:p.soft);d.l(on?play[t]:"-",d.sx+36,y+1,p.soft);d.lr(std::to_string(t+1),d.sx+98,y-14,p.soft);}
 for(int i=0;i<5;++i){bool a=i==at(s);if(a)rr(d,d.sx+3+i*19,398,18,24,4,p.ink);d.lc(SC[i],d.sx+3+i*19,18,404,a?p.bg:p.soft);}d.l("Playing",d.sx+8,460,p.soft);
}
//──────── TRANSIT: tracks are lines on a city map, notes are stops
void seg(D&d,int x0,int y0,int x1,int y1,int w,u k){int n=std::max(std::abs(x1-x0),std::abs(y1-y0));for(int i=0;i<=n;++i){int x=x0+(x1-x0)*i/std::max(1,n),y=y0+(y1-y0)*i/std::max(1,n);d.r(x-w/2,y-(x0!=x1?1:0),w,x0!=x1?3:1,k);}}
void stop(X&d,int x,int y,int R,u k,bool big=false){d.disc(x,y,R,big?d.p.ink:k);d.disc(x,y,R-3,d.p.bg);}
void bullet(X&d,int x,int y,int t,int R=10){d.disc(x,y,R,d.tk(t));d.lc(std::to_string(t+1),x-10,21,y-6,INK);}
void Transit(X&d,int s,int T){const Pal&p=d.p;int o=d.ox;d.r(0,0,640,480,p.bg);const char*ti[4]={"Song","Phrase 1A","Glass Lead","Mixer"},*su[4]={"Sunset Drive","Lead","Instrument 05","Sunset Drive"};
 int tx=o+16;if(s==1||s==2){bullet(d,o+26,24,T,12);tx+=30;}d.l(ti[s],tx,16,p.ink,18);d.l(su[s],tx+14+d.lw(ti[s],18),21,p.soft);
 for(int t=0;t<8;++t){int y=62+t*38;bool on=lev[t];bullet(d,d.sx+16,y,t);d.l(tn[t],d.sx+34,y-13,on?p.ink:p.soft);d.l(on?play[t]:"-",d.sx+34,y+1,p.soft);if(on)d.r(d.sx+64,y+6,32*lev[t]/100,4,d.tk(t));}
 d.r(d.sx+12,389,80,3,p.dim);for(int i=0;i<5;++i){int x=d.sx+12+i*20;bool a=i==at(s);d.disc(x,390,a?9:5,a?p.ink:p.dim);if(!a)d.disc(x,390,3,p.bg);d.lc(SC[i],x-8,17,a?385:404,a?p.bg:p.soft);}
 d.l("120 BPM",d.sx+8,428,p.ink,18);d.l("A edit     B back     Select help",o+16,460,p.soft);
 if(s==0){for(int t=0;t<8;++t){int x=o+58+t*60,a=-1,b=-1;bullet(d,x,60,t);for(int r=0;r<16;++r)if(song(r,t)>=0){if(a<0)a=r;b=r;}
   for(int r=a;r<=b;++r)if(song(r,t)>=0)d.r(x-3,86+r*23-(r>a&&song(r-1,t)>=0?12:0),6,(r>a&&song(r-1,t)>=0?12:0)+(r<b&&song(r+1,t)>=0?12:0)+1,d.tk(t));
   for(int r=0;r<16;++r){int v=song(r,t),y=86+r*23;bool c=r==4&&t==T;if(c)rr(d,x+9,y-11,38,22,11,p.ink);if(v<0){d.r(x-1,y,3,3,p.dim);continue;}bool nw=r==0||song(r-1,t)!=v;if(nw)stop(d,x,y,c?9:7,d.tk(t),c);d.m(hx(v),x+16,y-9,c?p.bg:nw?p.ink:p.soft);}}
  for(int r=0;r<16;++r){int y=86+r*23;if(r==2)rr(d,o+10,y-10,28,20,6,p.ink);d.lc(hx(r),o+10,28,y-6,r==2?p.bg:r%4?p.soft:p.ink);}}
 if(s==1){const char*h[4]={"Note","Volume","Inst","Effect"};int xs[4]={50,116,186,236};for(int i=0;i<4;++i)d.l(h[i],o+xs[i],54,p.soft);d.l("Melody",o+350,54,p.soft);static const int pit[16]={0,0,3,0,7,0,10,0,12,0,0,7,5,0,3,3};int lx=-1,ly=0;
  for(int i=0;i<=12;i+=4)d.r(o+350+i*12,74,1,376,p.pan);
  for(int r=0;r<16;++r){int y=82+r*24;St&q=ph[r];bool on=q.n&&q.v>=0,c=r==4;if(r%4==0&&r)d.r(o+14,y-12,310,1,p.dim);if(q.n&&lx>=0){int x=o+350+pit[r]*12,dx=std::abs(x-lx),k=std::min(dx,y-ly);seg(d,lx,ly,lx,y-k,6,d.tk(T));seg(d,lx,y-k,x,y,8,d.tk(T));}if(q.n){lx=o+350+pit[r]*12;ly=y;}}
  for(int r=0;r<16;++r){int y=82+r*24;St&q=ph[r];bool on=q.n&&q.v>=0,c=r==4;d.lc(hx(r).substr(1),o+12,24,y-6,r%4?p.soft:p.ink);if(c)rr(d,o+42,y-11,56,22,11,p.ink);if(q.n)d.m(q.n,o+52,y-9,c?p.bg:p.ink);else d.r(o+68,y,3,3,p.dim);if(on){d.m(hx(q.v),o+124,y-9,p.ink);d.m("05",o+188,y-9,p.soft);}if(q.f){d.l(q.f,o+236,y-6,p.ink);d.m(hx(q.fv),o+278,y-9,p.ink);}
   if(on)stop(d,o+350+pit[r]*12,y,c?10:4+q.v/24,d.tk(T),c);else if(q.n)d.r(o+350+pit[r]*12-9,y-2,19,5,d.tk(T));}}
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
int main(int,char**a){string o=string(a[1])+"/";Canvas c;const char*sn[4]={"song","phrase","inst","mixer"};auto sv=[&](const string&n){bmp(o+n+".bmp",c);};
 for(int s=0;s<4;++s){X d(c,Z[0],false);Pocket(d,s,2);sv(string("POCKET-0-")+sn[s]);X e(c,Z[1],false);Transit(e,s,2);sv(string("TRANSIT-0-")+sn[s]);}
 int tr[3]={3,1,5};for(int i=0;i<3;++i){X d(c,Z[0],false);Pocket(d,1,tr[i]);sv("POCKET-t"+std::to_string(i));}
 const Pal*tp[3]={&::P[3],&Q[1],&::P[2]};for(int i=0;i<3;++i){X d(c,*tp[i],i==1);Transit(d,i==1?0:1,i+3);sv("TRANSIT-c"+std::to_string(i));}
 std::vector<std::vector<u>> im;void(*G[3])(D&,int)={A,B,C};int use[6]={5,3,7,4,1,2};
 for(int i=0;i<6;++i){const Pal&p=i<3?::P[i]:i==3?Z[0]:i==4?Q[2]:Z[1];X d(c,p,i==4);if(i<3)G[i](d,0);else if(i==3)Pocket(d,0,2);else if(i==4)Desk(d,0);else Transit(d,0,2);im.emplace_back(c.pixels(),c.pixels()+size_t(DESIGN_W)*DESIGN_H);ground(c,p,use[i],p.bg);sv("BG-"+std::to_string(i));}
 for(int k=1;k<9;++k){bool li=k>4;X d(c,li?Z[1]: ::P[0],false);if(li)Transit(d,1,2);else A(d,1);ground(c,d.p,k,d.p.bg);sv("PT-"+std::to_string(k));}
 const char*nm[6]={"Line","Tiles","Field","Pocket","Desktop","Transit"};const Pal&p=::P[1];D d{c,p};d.r(0,0,640,480,p.bg);d.l("Theme",12,10,p.ink,18);d.l("Tiles",76,15,p.soft);
 for(int i=0;i<6;++i){int x=12+(i%3)*208,y=36+(i/3)*156;bool on=i==1;d.r(x,y,200,150,on?p.ink:p.pan);thumb(d,im[i],x+4,y+4,192,120);d.l(nm[i],x+8,y+128,on?p.bg:p.ink,18);if(on)d.lr("in use",x+192,y+131,p.bg);}
 const char*n[5]={"Palette","Font","Sidebar","Background","Colours"},*v[5]={"CLAY","ATKINSON HYPERLEGIBLE","RIGHT","NONE","EDIT ONE BY ONE"},*q[5]={"2 of 58","comes with CLAY","","or one of 8 faint patterns","random, save, load"};
 for(int i=0;i<5;++i){int y=350+i*21;d.r(12,y,616,19,p.pan);d.l(n[i],22,y+3,p.soft);d.l(v[i],120,y+3,p.ink);d.l(q[i],320,y+3,p.soft);}for(int t=0;t<8;++t)d.r(460+t*21,352,18,14,p.t[t]);d.l("D-pad choose     A keep     B undo     Select help",12,462,p.soft);sv("picker");}
