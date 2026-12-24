#include "kit.h"
using std::string; using u=Argb;
struct Pal{const char*n;u bg,pan,ink,soft,dim;u t[8];bool light;};
// ground, flat panel, text, labels, empties, 8 tracks
Pal P[4]={
{"charcoal",0xFF161719,0xFF212327,0xFFF6F3EC,0xFFC3BDB2,0xFF5D5A61,{0xFF62D9BB,0xFF6FA0FF,0xFFF7D774,0xFFF58BB0,0xFFC8B4FF,0xFFFFA46E,0xFF8FD8F2,0xFFC5DE84},false},
{"clay",0xFF241D1B,0xFF322926,0xFFFBF0E4,0xFFD8C2B0,0xFF77625A,{0xFFE8957A,0xFFEBC27C,0xFFB4C48A,0xFF86BFA9,0xFF8DB4D2,0xFFADA2D6,0xFFD79BBE,0xFFE8D9BE},false},
{"plum",0xFF1D1830,0xFF2A2342,0xFFF7F1FF,0xFFC9BDE6,0xFF6A5F8C,{0xFFFF9EB5,0xFFFFBF86,0xFFFFE08A,0xFFA5E3B4,0xFF86DDE0,0xFF93B8FF,0xFFC3A6FF,0xFFF3A8E6},false},
{"oat",0xFFF2ECE1,0xFFE5DDCF,0xFF26221F,0xFF5E554C,0xFFA3978A,{0xFF7FCDB6,0xFF8FB4F2,0xFFEBC65E,0xFFEE93AE,0xFFB9A3EC,0xFFF2A06F,0xFF7EC6DE,0xFFAFC96A},true}};
const u INK=0xFF1B1A1C;
u mix(u a,u b,float f){u r=0xFF000000;for(int s=0;s<24;s+=8){int x=(a>>s)&255,y=(b>>s)&255;r|=u(int(x+(y-x)*f))<<s;}return r;}
struct D{Canvas&c;const Pal&p;
 u tk(int i)const{return p.t[i&7];}
 u tt(int i)const{return p.light?mix(tk(i),p.ink,.5f):tk(i);}   // a track colour used as text
 void r(int x,int y,int w,int h,u k){c.fill_rect(x,y,w,h,k);}
 void g(const string&s,int x,int y,u k,int z=3){c.set_font_style(7);c.draw_text(s,x,y,k,z==3?2:z,z);}
 int gw(const string&s,int z=3){return Canvas::text_width(s,z==3?2:z,z);}
 void l(const string&s,int x,int y,u k,int z=12){c.set_font_style(0);c.draw_label(s,x,y,k,z);}
 int lw(const string&s,int z=12){return Canvas::label_width(s,z);}
 void lc(const string&s,int x,int w,int y,u k,int z=12){l(s,x+(w-lw(s,z))/2,y,k,z);}
 void lr(const string&s,int x,int y,u k,int z=12){l(s,x-lw(s,z),y,k,z);}
 void m(const string&s,int x,int y,u k,int z=18,int cw=12){for(size_t i=0;i<s.size();++i)lc(s.substr(i,1),x+int(i)*cw,cw,y,k,z);} // fixed cells
};
string hx(int v){char b[8];std::snprintf(b,8,"%02X",v);return b;}
int song(int r,int t){static const int len[8]={11,10,11,9,8,7,10,5},from[8]={0,1,0,2,3,4,1,6};
 if(r<from[t]||r>=from[t]+len[t]||(t==5&&r==6))return -1; return t*4+((r-from[t])/2)%4;}
struct St{const char*n;int v;const char*f;int fv;};
St ph[16]={{"C-3",0x7F,"ARP",0x37},{0,0,0,0},{"D#3",0x60,0,0},{0,0,"VOL",0x40},{"G-3",0x7F,0,0},{0,0,0,0},{"A#3",0x58,"SLD",0x20},{0,0,0,0},
 {"C-4",0x7F,"DLY",0x30},{0,0,0,0},{0,0,"CUT",0x08},{"G-3",0x60,0,0},{"F-3",0x7F,0,0},{0,0,0,0},{"D#3",0x50,"RTG",0x02},{"OFF",-1,0,0}};
const char*play[8]={"C-3","E-2","G#4","---","D-3","A-3","---","F-1"};
int lev[8]={82,64,71,0,55,47,0,76};
const char*tn[8]={"KICK","BASS","LEAD","CHORD","PAD","BELL","HATS","NOISE"};
struct Pv{const char*n;int v;}; Pv iv[8]={{"CUTOFF",0x9A},{"RESO",0x40},{"DRIVE",0x22},{"SHAPE",0x70},{"ATTACK",0x08},{"DECAY",0x58},{"SUSTAIN",0x90},{"RELEASE",0x48}};
double env(double x){return x<.08?x/.08:x<.32?1-(x-.08)/.24*.42:x<.66?.58:std::max(0.,.58*(1-(x-.66)/.34));}
double wav(double x){return std::sin(x*25)*.62+std::sin(x*61+1)*.25;}
const int T=2; // the track in view
//───────────────────────────── A  LINE: text on a bare ground, no boxes at all
void railA(D&d,int s){const Pal&p=d.p;int x=560;d.g("120",x,20,p.ink);d.g("BPM",x,40,p.soft,2);
 for(int t=0;t<8;++t){int y=78+t*21;d.g(std::to_string(t+1),x,y,d.tt(t));d.g(play[t],x+24,y,lev[t]?p.ink:p.dim);}
 const char*k="SCPIM";for(int i=0;i<5;++i){d.g(string(1,k[i]),x-20+i*19,440,i==s?p.ink:p.dim);if(i==s)d.r(x-20+i*19,459,15,3,d.tk(T));}}
void A(D&d,int s){const Pal&p=d.p;d.r(0,0,DESIGN_W,DESIGN_H,p.bg);const int y0=78;
 const char*ti[4]={"SONG","PHRASE 1A","INST 05","MIXER"};d.g(ti[s],24,20,p.ink);
 if(s==1){d.g("T3",24+d.gw(ti[s])+20,20,d.tt(T));} if(s==0)d.g("SUNSET DRIVE",24+d.gw(ti[s])+20,20,p.soft);
 if(s==2)d.g("GLASS LEAD",24+d.gw(ti[s])+20,20,d.tt(T));
 railA(d,s==3?4:s==0?0:s+1);
 if(s==0){for(int t=0;t<8;++t)d.g(std::to_string(t+1),76+t*57,54,d.tt(t),2);
  for(int r=0;r<16;++r){int y=y0+r*22;d.g(hx(r),24,y,r%4?p.dim:p.soft);for(int t=0;t<8;++t){int v=song(r,t);bool cur=r==4&&t==T;
   if(cur)d.r(72+t*57,y-4,40,23,d.tk(T));d.g(v<0?"--":hx(v),76+t*57,y,cur?INK:v<0?p.dim:d.tt(t));}}
  d.r(64,y0+2*22-2,3,19,p.ink);}
 if(s==1){const char*h[5]={"NOTE","VOL","IN","FX1","FX2"};int hxs[5]={76,150,206,270,390};for(int i=0;i<5;++i)d.g(h[i],hxs[i],54,p.soft,2);
  for(int r=0;r<16;++r){int y=y0+r*22;St&q=ph[r];bool cur=r==4;d.g(hx(r).substr(1),24,y,r%4?p.dim:p.soft);
   if(cur)d.r(72,y-4,57,23,d.tk(T));d.g(q.n?q.n:"---",76,y,cur?INK:q.n?p.ink:p.dim);
   bool n=q.n&&q.v>=0;d.g(n?hx(q.v):"--",150,y,n?p.soft:p.dim);d.g(n?"05":"--",206,y,n?p.soft:p.dim);
   d.g(q.f?q.f:"---",270,y,q.f?d.tt(T):p.dim);d.g(q.f?hx(q.fv):"00",328,y,q.f?p.ink:p.dim);d.g("---",390,y,p.dim);d.g("00",448,y,p.dim);}}
 if(s==2){for(int i=0;i<8;++i){int y=y0+i*22+(i>3?22:0);d.g(iv[i].n,24,y,p.soft);bool cur=i==0;if(cur)d.r(166,y-4,40,23,d.tk(T));d.g(hx(iv[i].v),170,y,cur?INK:p.ink);
   d.r(226,y+6,280,3,p.pan);d.r(226,y+6,280*iv[i].v/255,3,d.tk(T));}
  int py=-1;for(int x=0;x<482;++x){int y=422-int(env(x/482.)*110);if(py>=0)for(int k=0;k<3;++k)d.c.line(24+x-1,py+k,24+x,y+k,d.tk(T));py=y;}}
 if(s==3){for(int t=0;t<8;++t){int x=24+t*62;d.g(std::to_string(t+1),x+12,54,d.tt(t),2);d.r(x+16,y0,3,250,p.pan);int h=250*(60+lev[t]/3+t*3)/120;d.r(x+16,y0+250-h,3,h,d.tk(t));
   if(lev[t])d.r(x+8,y0+250-250*lev[t]/100,19,3,p.ink);bool cur=t==T;if(cur)d.r(x-3,342,40,23,d.tk(T));d.g(hx(0x60+t*7),x+1,346,cur?INK:p.ink);}
  d.g("REVERB",24,392,p.soft);d.g("48",142,392,p.ink);d.g("DELAY",220,392,p.soft);d.g("30",320,392,p.ink);d.g("MASTER",24,416,p.soft);d.g("B5",142,416,p.ink);d.g("LIMIT",220,416,p.soft);d.g("82",320,416,p.ink);}
}
//───────────────────────────── B  TILES: every filled thing is a flat block in its track's colour
void railB(D&d,int s){const Pal&p=d.p;int x=550;for(int t=0;t<8;++t){int y=48+t*40;d.r(x,y,82,36,lev[t]?d.tk(t):p.pan);d.l(std::to_string(t+1),x+8,y+8,lev[t]?INK:p.soft,18);d.lr(lev[t]?play[t]:"-",x+75,y+8,lev[t]?INK:p.soft,18);}
 const char*k[5]={"S","C","P","I","M"};for(int i=0;i<5;++i){d.r(x+i*17,384,14,24,i==s?p.ink:p.pan);d.lc(k[i],x+i*17,14,389,i==s?p.bg:p.soft);}d.l("120 BPM",x,424,p.ink,18);}
void B(D&d,int s){const Pal&p=d.p;d.r(0,0,DESIGN_W,DESIGN_H,p.bg);const char*ti[4]={"Song","Phrase 1A","Glass Lead","Mixer"},*su[4]={"Sunset Drive","Track 3   Lead","Instrument 05   Track 3","Sunset Drive"};
 d.l(ti[s],8,12,p.ink,18);d.l(su[s],8+d.lw(ti[s],18)+14,17,p.soft);railB(d,s==3?4:s==0?0:s+1);
 if(s==0){for(int r=0;r<16;++r){int y=48+r*25;d.lc(hx(r),4,28,y+5,r%4?p.soft:p.ink);for(int t=0;t<8;++t){int v=song(r,t),x=38+t*63;bool cur=r==4&&t==T;d.r(x,y,60,22,cur?p.ink:v<0?p.pan:d.tk(t));
    if(v>=0)d.m(hx(v),x+18,y+1,cur?p.bg:INK);}}d.r(32,48+2*25,4,22,p.ink);}
 if(s==1){int xs[4]={38,146,230,298},ws[4]={105,81,65,240};const char*h[4]={"Note","Volume","Inst","Effect"};for(int i=0;i<4;++i)d.l(h[i],xs[i]+8,46,p.soft);
  for(int r=0;r<16;++r){int y=64+r*24;St&q=ph[r];bool cur=r==4,n=q.n!=nullptr,o=n&&q.v>=0;d.lc(hx(r).substr(1),6,26,y+4,r%4?p.soft:p.ink);
   d.r(xs[0],y,ws[0],21,cur?p.ink:o?d.tk(T):p.pan);if(n)d.m(q.n,xs[0]+34,y,cur?p.bg:o?INK:p.ink);
   d.r(xs[1],y,ws[1],21,p.pan);if(o){d.r(xs[1],y,ws[1]*q.v/127,21,mix(d.tk(T),p.pan,.45f));d.m(hx(q.v),xs[1]+28,y,p.ink);}
   d.r(xs[2],y,ws[2],21,p.pan);if(o)d.m("05",xs[2]+20,y,p.ink);
   d.r(xs[3],y,ws[3],21,p.pan);if(q.f){d.r(xs[3],y,60,21,d.tk(5));d.lc(q.f,xs[3],60,y+4,INK);d.m(hx(q.fv),xs[3]+72,y,p.ink);}}}
 if(s==2){d.r(8,48,530,128,p.pan);for(int x=0;x<530;++x){int h=int(env(x/530.)*112);d.r(8+x,176-h,1,h,d.tk(T));}
  for(int i=0;i<8;++i){int x=8+(i%4)*133,y=186+(i/4)*136;bool cur=i==0;d.r(x,y,130,130,p.pan);int h=130*iv[i].v/255;d.r(x,y+130-h,130,h,cur?d.tk(T):mix(d.tk(T),p.pan,.62f));
   u k=cur&&h>112?INK:p.ink;d.l(iv[i].n,x+10,y+10,k);d.m(hx(iv[i].v),x+10,y+100,cur?INK:p.ink,18);if(cur)d.c.stroke_rect(x,y,130,130,p.ink,3);}}
 if(s==3){for(int t=0;t<8;++t){int x=8+t*66,H=330,h=H*(60+lev[t]/3+t*3)/120;bool cur=t==T;d.r(x,48,63,H,p.pan);d.r(x,48+H-h,63,h,d.tk(t));if(lev[t])d.r(x+48,48+H-h*lev[t]/100,8,h*lev[t]/100,INK);
   d.l(tn[t],x+7,48+H-20,INK);d.r(x,382,63,28,cur?p.ink:p.pan);d.m(hx(0x60+t*7),x+19,385,cur?p.bg:p.ink);}
  const char*n[4]={"Reverb","Delay","Limit","Master"};int v[4]={0x48,0x30,0x82,0xB5};for(int i=0;i<4;++i){int x=8+i*133;d.r(x,418,130,28,p.pan);d.l(n[i],x+9,425,p.soft);d.m(hx(v[i]),x+96,421,p.ink);}}
 d.l("A edit     B back     Select help",8,459,p.soft);}
//───────────────────────────── C  FIELD: one big colour field says which track you are on
void C(D&d,int s){const Pal&p=d.p;d.r(0,0,DESIGN_W,DESIGN_H,p.bg);bool all=s==0||s==3;
 u f=all?p.pan:d.tk(T),k=all?p.ink:INK;d.r(0,0,150,480,f);
 const char*big[4]={"S","3","3","M"},*ti[4]={"Song","Phrase 1A","Glass Lead","Mixer"},*su[4]={"Sunset Drive","Track 3","Instrument 05","8 tracks"};
 d.g(big[s],20,24,k,14);d.l(ti[s],20,112,k,18);d.l(su[s],20,138,k);
 for(int t=0;t<8;++t){int y=186+t*24;bool on=!all&&t==T;u q=all?(lev[t]?p.ink:p.soft):INK;if(all)d.r(0,y,6,20,d.tk(t));if(on)d.r(0,y-2,150,24,INK);
  d.l(std::to_string(t+1),20,y+3,on?d.tk(T):q);d.l(tn[t],40,y+3,on?d.tk(T):q);d.lr(lev[t]?play[t]:"-",136,y+3,on?d.tk(T):q);}
 const char*mp[5]={"S","C","P","I","M"};int at=s==3?4:s==0?0:s+1;for(int i=0;i<5;++i){if(i==at)d.r(16+i*24,420,22,24,k);d.lc(mp[i],16+i*24,22,425,i==at?f:k);}d.l("120 BPM",20,454,k);
 const int X=176;
 if(s==0){for(int t=0;t<8;++t){d.r(X+34+t*52,24,46,4,d.tk(t));d.l(std::to_string(t+1),X+34+t*52,32,p.ink);}
  for(int r=0;r<16;++r){int y=56+r*25;if(r%4==0)d.l(hx(r),X-4,y+4,p.soft);for(int t=0;t<8;++t){int v=song(r,t),x=X+34+t*52;bool cur=r==4&&t==T;if(cur)d.r(x-6,y-1,46,24,d.tk(T));
    if(v>=0){bool st=song(r-1<0?15:r-1,t)!=v;d.m(hx(v),x,y,cur?INK:st?p.ink:p.soft);if(!cur)d.r(x+28,y+7,8,8,d.tk(t));}else d.r(x+9,y+10,5,2,p.dim);}}
  d.r(X+22,56+2*25,4,22,p.ink);}
 if(s==1){int xs[4]={40,132,196,262};const char*h[4]={"Note","Vol","Inst","Effect"};for(int i=0;i<4;++i)d.l(h[i],X+xs[i],24,p.soft);
  for(int r=0;r<16;++r){int y=52+r*25;St&q=ph[r];bool cur=r==4,o=q.n&&q.v>=0;if(r%4==0)d.r(X,y-3,440,1,p.pan);d.m(hx(r).substr(1),X,y,r%4?p.dim:p.ink);
   if(cur)d.r(X+xs[0]-8,y-1,56,24,d.tk(T));if(q.n)d.m(q.n,X+xs[0],y,cur?INK:p.ink);else d.r(X+xs[0]+4,y+10,5,2,p.dim);
   if(o){d.m(hx(q.v),X+xs[1],y,p.soft);d.m("05",X+xs[2],y,p.soft);}if(q.f){d.l(q.f,X+xs[3],y+4,d.tt(T));d.m(hx(q.fv),X+xs[3]+44,y,p.ink);}}}
 if(s==2){for(int x=0;x<440;++x){int h=int(std::fabs(wav(x/440.*3))*env(x/440.)*62)+1;d.r(X+x,88-h,1,h*2,d.tk(T));}
  for(int i=0;i<8;++i){int y=176+i*34+(i>3?14:0);bool cur=i==0;d.l(iv[i].n,X,y+4,cur?p.ink:p.soft);d.r(X+100,y+2,270,18,p.pan);d.r(X+100,y+2,270*iv[i].v/255,18,cur?d.tk(T):mix(d.tk(T),p.bg,.55f));
   if(cur)d.r(X+386,y-1,40,24,d.tk(T));d.m(hx(iv[i].v),X+394,y,cur?INK:p.ink);}}
 if(s==3){for(int t=0;t<8;++t){int y=24+t*42;bool cur=t==T;d.l(tn[t],X,y+9,p.ink);d.r(X+64,y,310,32,p.pan);int w=310*(60+lev[t]/3+t*3)/120;d.r(X+64,y,w,32,d.tk(t));if(lev[t])d.r(X+64,y+24,w*lev[t]/100,8,INK);
   if(cur)d.r(X+386,y+4,40,24,d.tk(T));d.m(hx(0x60+t*7),X+394,y+5,cur?INK:p.ink);}
  const char*n[4]={"Reverb","Delay","Limit","Master"};int v[4]={0x48,0x30,0x82,0xB5};for(int i=0;i<4;++i){int x=X+i*110;d.l(n[i],x,380,p.soft);d.m(hx(v[i]),x,400,p.ink);d.r(x,430,96,6,p.pan);d.r(x,430,96*v[i]/255,6,p.ink);}}
}
int main(int,char**a){string o=string(a[1])+"/";Canvas c;void(*F[3])(D&,int)={A,B,C};const char*sn[4]={"song","phrase","inst","mixer"};
 for(int f=0;f<3;++f)for(Pal&p:P)for(int s=0;s<4;++s){D d{c,p};c.reset_clip();F[f](d,s);bmp(o+char('A'+f)+"-"+p.n+"-"+sn[s]+".bmp",c);}}
