// The Studio (simple, advanced), the sampler and the sound browser without the sidebar: the full width, square, X1.
// Made from nineteenth.cpp by mk20.py; the top line keeps the track, the tempo and that the song plays.
#include "nineteen_lib.cpp"
string HELP="A edit     B back     Select help";
void tri(D&d,int x,int y,u c){for(int j=0;j<9;++j)d.r(x+j,y+j/2,1,9-j/2*2,c);}
void full(K19&d,const string&sub,const string&pg){const Pal&p=d.p;int w=DESIGN_W,th=d.th;string ti=TI15[3],an=S(CT+1);u f=d.tk(CT);
 static const int m[6]={24,8,14,18,14,16},a[6]={56,46,60,72,64,52},b[6]={462,450,466,398,462,450};d.X=m[th];d.R=w-m[th];d.start();d.top=a[th];d.bot=b[th];
 d.r(0,0,w,480,p.bg);
 if(th==LI){string q=d.up_(ti);d.g(q,24,20,p.ink);int x=24+d.gw(q)+18;d.g("T"+an,x,20,d.tt(CT));x+=d.gw("T"+an)+18;d.t(sub,x,23,p.soft);int bx=w-24-d.gw("BPM",2);d.g("BPM",bx,25,p.soft,2);bx-=d.gw("120")+6;d.g("120",bx,20,p.ink);tri(d,bx-20,23,p.ink);if(pg.size())d.g(pg,bx-40-d.gw(pg,2),25,p.soft,2);}
 if(th==TI){d.l(ti,8,12,p.ink,18);int x=20+d.lw(ti,18),n=d.lw(an+"  "+N16[CT])+12;d.r(x,10,n,21,f);d.l(an+"  "+N16[CT],x+6,14,INK);d.l(sub,x+n+12,15,p.soft);int bx=w-8-d.lw("120 BPM",18);d.l("120 BPM",bx,12,p.ink,18);tri(d,bx-18,16,p.ink);if(pg.size())d.lr(pg,bx-34,16,p.soft);d.l(HELP,8,459,p.soft);}
 if(th==FI){d.r(0,0,w,46,f);d.g(an,14,8,INK,6);int x=26+d.gw(an,6);d.l(ti,x,7,INK,18);d.l(N16[CT]+string("     ")+sub,x,28,INK);int bx=w-14-d.lw("120 BPM",18);d.l("120 BPM",bx,7,INK,18);tri(d,bx-18,11,INK);if(pg.size())d.lr(pg,w-14,28,INK);}
 if(th==PO){d.r(0,0,w,480,d.k.ink);int sw=w-16;rr(d,8,12,sw,396,9,d.k.bg);rr(d,16,17,sw-16,48,6,d.k.ink);for(int r=0;r<16;++r)lamp(d,31+r*38+(r/4)*3,431,8,r==8?0xFFFFFFFF:d.k.bg,(ph[r].n&&ph[r].v>=0)||r==8);
  d.g(BIG,28,24,d.k.bg,7);int bx=44+d.gw(BIG,7);d.l(WHAT,bx,22,d.k.bg,18);d.l("Track "+an+"  "+N16[CT]+"     "+sub,bx,45,d.k.bg);d.lr(d.up_(ti),sw-10,22,d.k.bg,18);d.lr("120 BPM",sw-10,45,d.k.bg);tri(d,sw-26-d.lw("120 BPM"),46,d.k.bg);d.l(HELP,18,460,p.soft);if(pg.size())d.lr(pg,w-18,460,p.ink);}
 if(th==DE){for(int y=6;y<480;y+=12)for(int x=6+(y/12%2)*6;x<w;x+=12)d.r(x,y,2,2,sh(p.bg,.09f));u tb=sh(p.bg,-.32f),lt=0xFFF6F1EA;d.vg(0,0,w,31,sh(tb,.14f),tb);d.r(0,30,w,1,sh(tb,.35f));string q=an+"  "+N16[CT];int n=d.lw(q)+20;bev(d,8,4,n,22,f,true);d.lc(q,8,n,9,INK);d.l(HELP,n+24,9,lt);bev(d,w-108,4,100,22,p.pan);tri(d,w-100,10,p.ink);d.lr("120 BPM",w-16,9,p.ink);if(pg.size())d.lr(pg,w-122,9,lt);}
 if(th==TR){ad(d,26,24,12,f);d.lc(an,15,22,18,INK);d.l(ti,46,16,p.ink,18);d.l(sub,60+d.lw(ti,18),21,p.soft);int bx=w-16-d.lw("120 BPM",18);d.l("120 BPM",bx,16,p.ink,18);tri(d,bx-18,20,p.ink);int e=bx-34;if(pg.size()){d.lr(pg,e,21,p.soft);e-=d.lw(pg)+16;}std::vector<Pt>q;for(int x=74+d.lw(ti,18)+d.lw(sub)+16;x<=e;x+=3){double z=x/70.;q.push_back({double(x),25+11*(std::sin(z*7)*.55+std::sin(z*19+1)*.3)*(.55+.45*std::sin(z*2.2))});}track(d,q,2,f);d.l(HELP,16,460,p.soft);}
}
void Simple20(K19&d){BIG="9A";WHAT="Cutoff";TI15[3]="Studio 03";full(d,"OB POLY","");int th=d.th,y=d.top,rh=th==PO?21:24,ex=th==DE?34:0,kh=std::min(th==LI?92:122,d.bot-y-2*(d.TH+6)-86-ex-5*rh),W0=d.R-d.X;
 int slack=std::max(0,d.bot-y-2*(d.TH+6)-86-ex-5*rh-kh)/4;
 if(th==DE)window(d,8,36,DESIGN_W-16,d.top+d.TH+6+30+22+kh+8-36,"Studio 03 - OB POLY",true);
 if(th==LI){int nw=d.tw("Sources")+24;d.tabs(y,{"Synth","FX","Master","Punch","Record","Drumlab"},0,d.X,d.R-nw-8);d.next("Sources",y+1);}else d.tabs(y,{"Synth","FX","Master","Punch","Record","Drumlab","Sources","Harmony"},0);y+=d.TH+6+slack;topRow(d,y,"Advanced");y+=30+slack;
 d.head(y,"Macros",d.R-d.tw("Osc")-(th==TR?40:34));d.next("Osc",y-1);y+=24;int g=th==LI?20:12,w=(W0-2*g)/3;const char*n[3]={"Cutoff","Resonance","Env amount"},*vv[3]={"9A","40","6C"};int f[3]={0x9A,0x40,0x6C};for(int i=0;i<3;++i)d.knob(d.X+i*(w+g),y,w,kh,n[i],vv[i],f[i],i==0,true);
 y+=kh+8+slack;if(th==DE){window(d,8,y+4,DESIGN_W-16,472-y-4,"Shared by every synth and sample",false);y+=34;}
 d.tabs(y,{"Filter","Amp","Mods","Rack"},1);y+=d.TH+6;const char*r1[5]={"Attack","Decay","Sustain","Release","Volume"},*v1[5]={"08","50","8C","60","F0"},*r2[5]={"Pan","Root","Detune","Reverb","Delay"},*v2[5]={"80","C-4","80","28","10"};int f1[5]={8,0x50,0x8C,0x60,0xF0},f2_[5]={128,-1,128,0x28,0x10};
 int cw=int(W0*.29),cg=th==LI?14:8;for(int i=0;i<5;++i){d.cell(d.X,y+i*rh,cw-cg,rh-3,r1[i],v1[i],f1[i],0,false);d.cell(d.X+cw,y+i*rh,cw-cg,rh-3,r2[i],v2[i],f2_[i],0,false);}
 d.plot(d.X+2*cw+4,y,W0-2*cw-4,5*rh-5,envl,false,{.08,.34,.7},"");y+=5*rh+4;
 y=std::min(y+slack,d.bot-14);d.t("A / B",d.X,y,d.k.soft);d.t("Out",d.X+(th==LI?76:62),y,d.k.soft);int cx=d.R-d.tw("CPU 3%");d.t("CPU 3%",cx,y,d.k.soft);d.level(d.X+(th==LI?120:96),y+2,cx-d.X-(th==LI?136:112),.62);}
void Advanced20(K19&d){BIG="C8";WHAT="Osc 1 level";TI15[3]="Studio 03";full(d,"OB POLY","2 / 8");int th=d.th,y=d.top,W0=d.R-d.X;if(th==DE)window(d,8,36,DESIGN_W-16,436,"Studio 03 - OB POLY - every control",true);
 topRow(d,y,"Simple");y+=30;d.tabs(y,{"Macros","Osc 1","Osc 2","Filter","Env","LFO","Output","Cost"},1);y+=d.TH+8;int g=th==LI?20:10,kh=std::min(56,(d.bot-y-(th==PO?92:74))/3),ph_=d.bot-y-3*kh-10;
 auto saw=[](double t){double q=std::fmod(t*3,1.);return .92-.84*q;};auto pul=[](double t){return std::fmod(t*4,1.)<.36?.9:.1;};
 d.plot(d.X,y,(W0-g)/2,ph_,saw,true,{},"Osc 1: saw");d.plot(d.X+(W0+g)/2,y,(W0-g)/2,ph_,pul,true,{},"Osc 2: pulse");y+=ph_+12;
 struct C_{const char*n,*v;int f;};static const C_ q[12]={{"Osc 1 level","C8",0xC8},{"Osc 2 level","A0",0xA0},{"Osc 2 detune","0C",0x0C},{"Noise","18",0x18},{"Osc 1 saw","On",255},{"Osc 1 pulse","Off",0},{"Pulse width","5C",0x5C},{"PW offset","10",0x10},{"Osc 2 saw","Off",0},{"Osc 2 pulse","On",255},{"Sync","Off",0},{"Cross mod","00",0}};
 int w=(W0-3*g)/4;for(int i=0;i<12;++i){string s=q[i].v;if(s.size()<3&&!(s[0]=='O'))d.knob(d.X+i%4*(w+g),y+i/4*kh,w,kh-5,q[i].n,s,q[i].f,i==0,false);else d.swit(d.X+i%4*(w+g),y+i/4*kh,w,kh-5,q[i].n,s=="On");}}
void Sampler20(K19&d){BIG="02";WHAT="Slice";TI15[3]="Sampler";full(d,"BREAK 01","");int th=d.th,y=d.top,W0=d.R-d.X;if(th==DE)window(d,8,36,DESIGN_W-16,436,"Sampler - BREAK 01",true);
 d.tabs(y,{"Slice","Edit","FX","File"},0);y+=d.TH+8;int rh=th==PO?24:26,wh=d.bot-y-22-4*rh-8,x=d.X,cy;static const double hit[10]={0,.125,.25,.312,.5,.625,.75,.812,.906,1};int s0=2;u c=d.c;
 // slice numbers above the wave, the chosen one marked
 for(int i=0;i<9;++i){int a=x+int(hit[i]*W0),nw=d.tw(hx(i));if(i==s0){int w=int((hit[i+1]-hit[i])*W0);if(th==PO||th==TR)rr(d,a,y,w,17,th==TR?8:4,d.k.ink);else if(th==DE)bev(d,a,y,w,17,d.k.ink,true);else d.r(a,y,w,17,th==TI?d.k.ink:c);d.tc(hx(i),a,w,y+3,th==LI||th==FI?INK:d.k.bg);}else d.t(hx(i),a+3,y+3,d.k.soft);(void)nw;}
 y+=20;wh-=20;cy=y+wh/2;int sa=x+int(hit[s0]*W0),sw=int((hit[s0+1]-hit[s0])*W0);
 if(th==TI)d.r(x,y,W0,wh,d.k.pan);if(th==FI)d.r(x,y,W0,wh,d.low(.86f));if(th==DE)bev(d,x,y,W0,wh,sh(d.p.bg,-.5f),true);if(th==TR)rr(d,x,y,W0,wh,8,d.k.pan);if(th==LI)d.r(x,cy,W0,1,d.k.dim);
 u sel=th==PO?d.k.ink:th==TI?mix(d.k.ink,d.k.pan,.75f):th==FI?d.low(.62f):th==DE?sh(d.p.bg,-.15f):th==TR?mix(c,d.k.bg,.68f):d.low(.8f);d.r(sa,y+(th==DE),sw,wh-2*(th==DE),sel);
 int pi=th==LI?2:th==TI?6:th==PO?7:th==TR?4:1;for(int i=0;i*pi<W0-pi;++i){double a=0;for(int j=0;j<8;++j)a=std::max(a,amp((i+j/8.)*pi/double(W0)));int xx=x+i*pi,h=std::max(1,int(a*(wh/2-6)));bool in=xx>=sa&&xx<sa+sw;u q=in||th==PO?c:th==DE?mix(c,sh(d.p.bg,-.5f),.3f):mix(c,d.k.bg,.35f);
  if(th==PO){u o=in?d.k.bg:d.k.ink,f=mix(d.k.bg,d.k.ink,in?.75f:.1f);for(int j=0;j<wh/2/7;++j)for(int e=0;e<2;++e)d.r(xx,e?cy+1+j*7:cy-6-j*7,5,5,j*7<h?o:f);}
  else if(th==TR)d.r(xx+1,cy-h,2,2*h,q);else d.r(xx,cy-h,th==TI?5:1,2*h,q);}
 for(int i=1;i<9;++i){int a=x+int(hit[i]*W0);if(th==TR)continue;d.r(a,y,1,wh,th==PO?d.k.ink:th==DE?0xFFF3EBDC:i==s0||i==s0+1?d.k.ink:d.k.soft);}
 if(th==TR){track(d,{{x+8.,double(cy)},{d.R-8.,double(cy)}},4,c);for(int i=0;i<9;++i){double a=std::max(x+9.,x+hit[i]*W0);ad(d,a,cy,i==s0?9:7,i==s0?d.k.ink:c);ad(d,a,cy,i==s0?4.5:3.5,i==s0?c:d.k.bg);}}
 int pl=x+int(.41*W0);d.r(pl,y+1,2,wh-2,th==DE?0xFFFFFFFF:d.k.ink);
 y+=wh+6;d.t("Sunset Break, stereo, 2.00 s",x,y,d.k.soft);d.tr("9 hits found",d.R,y,d.k.soft);y+=20;
 struct Q_{const char*n,*v;int f,k;};const Q_ q[15]={{"Slice","02",-1,0},{"Start",th==LI?"0.500":"0.500 s",-1,1},{"Length",th==LI?"0.125":"0.125 s",-1,1},{"Pitch","00",128,0},{"Mode",th==LI?"Trans":"Transient",-1,1},{"Type","Drums",-1,1},{"Sens","40",0x40,0},{"Pan","80",128,0},{"","Find hits",-1,2},{"","Add mark",-1,2},{"",th==LI?"Remove":"Remove mark",-1,2},{"",th==LI?"Clear all":"Clear marks",-1,2},{"Audition","On",-1,1},{"","To phrase",-1,2},{"",th==LI?"To inst":"To instrument",-1,2}};
 int g=th==LI?13:8,w=(W0+g)/4;for(int i=0;i<15;++i)d.cell(x+i%4*w,y+i/4*rh,w-g,rh-4,q[i].n,q[i].v,q[i].f,q[i].k,i==0);}
void Sounds20(K19&d){BIG="04";WHAT="WARM BRASS";TI15[3]="Sounds";HELP="A load     B back     Select help";full(d,"for Instrument 03","");HELP="A edit     B back     Select help";int th=d.th,y=d.top,W0=d.R-d.X,lh=th==PO?58:84,ex=th==DE?34:0;
 int ly=y+d.TH+10,rh=th==PO?20:th==DE?22:25,rows=11,lb=ly+rows*rh;if(th==DE)window(d,8,36,DESIGN_W-16,lb+30-36,"Sounds - for Instrument 03",true);
 d.tabs(y,{"All","Factory","Yours","Stars"},0);
 static const char*cat[11]={"All","Bass","Bell","Brass","Choir","Drums","Keys","Lead","Pad","Pluck","Strings"};static const char*nm[11]={"SOFT TINE","GLASS KEYS","SLOW HORN","WARM BRASS","BRIGHT STAB","OLD CHOIR","ACID LINE","RUBBER BASS","NIGHT PAD","MY LEAD 2","THIN STRINGS"},*sy[11]={"E.PIANO","DX7","OB POLY","OB POLY","OB POLY","FORMANT CHOIR","OPEN303","REESE BASS","PADSYNTH","PLAITS","DCO POLY"};static const bool st[11]={0,1,0,1,0,0,1,0,0,1,0},mine[11]={0,0,0,0,0,0,0,0,0,1,0};
 static const char*ty_[11]={"Keys","Keys","Brass","Brass","Brass","Choir","Lead","Bass","Pad","Lead","Strings"};int cw=100,lx=d.X+cw+14,lr_=d.R;u c=d.c;d.r(lx-9,ly,1,rows*rh-4,d.k.dim);
 for(int i=0;i<11;++i){int yy=ly+i*rh,h=rh-3;bool a=i==0;int ty=yy+(h-12)/2;if(a){if(th==TI)d.r(d.X,yy,cw,h,mix(c,d.k.bg,.45f));else if(th==FI)d.r(d.X,yy,cw,h,d.low(.6f));else if(th==PO)rr(d,d.X,yy,cw,h,5,mix(d.k.bg,d.k.ink,.18f));else if(th==DE)bev(d,d.X,yy,cw,h,mix(c,d.k.bg,.4f),true);else if(th==TR)rr(d,d.X,yy,cw,h,h/2,mix(c,d.k.bg,.6f));else d.r(d.X,yy+h-1,d.tw("All"),2,c);}
  d.t(cat[i],d.X+(th==LI?0:8),ty,a?d.k.ink:d.k.soft);
  bool cur=i==3;u q=cur?(th==LI||th==FI?INK:d.k.bg):d.k.ink,q2=cur?mix(q,th==LI||th==FI?c:d.k.ink,.25f):d.k.soft;int rw=lr_-lx;if(cur){if(th==PO||th==TR)rr(d,lx,yy,rw,h,th==TR?h/2:5,d.k.ink);else if(th==DE)bev(d,lx,yy,rw,h,d.k.ink,true);else d.r(lx,yy,rw,h,th==TI?d.k.ink:c);}else if(th==TI)d.r(lx,yy,rw,h,d.k.pan);
  if(st[i])d.star(lx+15,yy+h/2,6.5,cur?(th==TI||th==DE||th==TR?c:q):th==PO?d.k.ink:c);d.t(nm[i],lx+30,ty,q);d.t(sy[i],lx+30+int(rw*(th==LI?.32:.34)),ty,q2);d.t(ty_[i],lx+30+int(rw*(th==LI?.68:.65)),ty,q2);if(mine[i])d.tr("yours",lr_-10,ty,q2);}
 y=lb+4;d.down("12",d.R-54,y,54);d.t("1-11 of 248",lx+30,y+3,d.k.soft);y+=26;
 if(th==DE){window(d,8,y+2,DESIGN_W-16,472-y-2,"Listen",false);y+=32;}
 int ph_=d.bot-y,pw=int(W0*.46);if(ph_>100)ph_=100;d.plot(d.X,y,pw,ph_,[](double t){double e=t<.1?t/.1:std::exp(-(t-.1)*1.7);return .5+.46*e*(.65*std::sin(t*62)+.35*std::sin(t*131));},true,{},"");int tx=d.X+pw+16,sp=std::min(24,(ph_-12)/2);d.t("WARM BRASS",tx,y,d.k.ink);d.t(th==LI?"HOLD L: LISTEN":"Hold L to listen",tx,y+sp,d.k.soft);d.t(th==LI?"A: LOAD   R: STAR":"A loads it, R stars it",tx,y+2*sp,d.k.soft);(void)lh;(void)ex;}
int main(int,char**a){string o=string(a[1])+"/";int bad=0;const Pal p6[6]={::P[0],::P[1],::P[2],Z[0],Q[2],Z[1]};set_design_width(false);
 struct F_{const char*n;void(*f)(K19&);};const F_ f[4]={{"simple",Simple20},{"adv",Advanced20},{"sampler",Sampler20},{"sounds",Sounds20}};
 for(auto&s:f)for(int t=0;t<6;++t){Canvas c;string nm=string(s.n)+S(t);K19 d(c,p6[t],nm.c_str(),t);s.f(d);bmp(o+"P20"+nm+".bmp",c);if(d.bad)printf("%s: %d problems\n",nm.c_str(),d.bad);bad+=d.bad;}
 printf("total %d problems\n",bad);return bad?1:0;}
