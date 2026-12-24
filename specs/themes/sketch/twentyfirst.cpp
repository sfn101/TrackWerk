// The biggest synths in the six themes, square, X1: D500 (4 partials) and DX7 (6 operators).
// Choice A: a table, one coloured column per part. Choice B: one part at a time. Values are made up.
#include "twentieth_lib.cpp"
using VS=std::vector<string>;
struct Syn{const char*model,*preset;int n;VS id,sub;int off;bool fm=false;std::vector<std::pair<int,int>>to={};int fb=-1;};
static const Syn D5{"D500","GLASS PAD",4,{"U1","U2","L1","L2"},{"Synth","Sample","Synth","Synth"},3},
 DX{"DX7","E.PIANO 1",6,{"1","2","3","4","5","6"},{"Out","To 1","Out","To 3","Out","To 5"},4,true,{{1,0},{3,2},{5,4}},5};
u pc(K19&d,const Syn&s,int i){static const u q[6]={0xFF8FD3B6,0xFF8DB7E8,0xFFF0D27A,0xFFEFA0B4,0xFFB9A2E6,0xFFF2B183};static const int four[4]={0,1,3,5};u c=q[s.fm?i:four[i]];return d.th==TR?sh(c,-.13f):d.th==PO?sh(c,-.06f):c;}
void row1(K19&d,int y,const Syn&s){int w=d.R-d.X,g=d.th==LI?16:8,a=int(w*.33),e=int(w*.23);d.cell(d.X,y,a-g,22,"Model",s.model,-1,1,false);d.cell(d.X+a,y,w-a-e-g,22,"Preset",s.preset,-1,1,false);d.cell(d.R-e,y,e,22,"","Simple",-1,3,false);}
void hatch(K19&d,int x,int y,int w,int h,u c){for(int j=0;j<h;++j)for(int i=(12-j%12)%12;i<w;i+=12)d.r(x+i,y+j,std::min(2,w-i),1,c);}
struct PCol{int x[6],w,nw;};
PCol cols(K19&d,const Syn&s,int nw){PCol c;c.nw=nw;int gp=s.fm?0:12,g=d.th==LI?10:d.th==TI||d.th==DE?4:6;double cw=(d.R-d.X-nw-gp+g)/double(s.n);c.w=int(cw)-g;for(int i=0;i<s.n;++i)c.x[i]=d.X+nw+int(i*cw)+(i>=2?gp:0);return c;}
// one part's name. m: 1 chosen or a table head, 0 not chosen (B)
void chip(K19&d,const Syn&s,int i,int x,int y,int w,int h,bool full_,bool sel_=false){u c=pc(d,s,i);int th=d.th;bool off=i==s.off;string t=s.fm&&s.n>2?(th==LI?"OP"+s.id[i]:"Op "+s.id[i]):s.id[i];int rad=th==TR?h/2:th==PO?5:0;
 if(th==PO&&!full_&&!off&&sel_){rr(d,x,y,w,h,rad,d.k.ink);rr(d,x+1,y+1,w-2,h-2,4,c);d.tc(t,x,w,y+(h-12)/2,INK);return;}
 if(full_&&!off){if(th==PO&&sel_){rr(d,x,y,w,h,rad,d.k.ink);d.tc(t,x,w,y+(h-12)/2,d.k.bg);return;}if(th==PO){rr(d,x,y,w,h,rad,d.k.ink);rr(d,x+2,y+2,w-4,h-4,3,c);}else if(th==TR)rr(d,x,y,w,h,rad,c);else if(th==DE)bev(d,x,y,w,h,c);else d.r(x,y,w,h,c);d.tc(t,x,w,y+(h-12)/2,INK);return;}
 d.ol(x,y,w,h,rad,th==PO?d.k.ink:c,d.k.bg);if(th!=PO)d.ol(x+1,y+1,w-2,h-2,rad?rad-1:0,c,d.k.bg);if(off&&(th!=LI||w>85))t+=" off";d.tc(t,x,w,y+(h-12)/2,off?d.k.soft:d.k.ink);}
// what feeds what, drawn over the names: 22 px
void links(K19&d,const Syn&s,const PCol&c,int y){int th=d.th;double w=th==TR?4:th==LI?2:th==PO?3:2.4;auto q=[&](int i){return th==PO?d.k.ink:pc(d,s,i);};
 if(!s.fm){const char*n[2]={th==LI?"Mix":"Upper: mix",th==LI?"Ring":"Lower: ring"};for(int k=0;k<2;++k){int a=c.x[k*2]+c.w/2,b=c.x[k*2+1]+c.w/2,tw=d.tw(n[k])+16,m=(a+b)/2;d.tc(n[k],a,b-a,y+3,d.k.ink);track(d,{{double(a),y+20.},{double(a),y+9.},{m-tw/2.,y+9.}},w,q(k*2));track(d,{{m+tw/2.,y+9.},{double(b),y+9.},{double(b),y+20.}},w,q(k*2+1));}return;}
 for(auto&e:s.to){int g=e.second<e.first?-1:1;double a=c.x[e.first]+c.w/2+10*g,b=c.x[e.second]+c.w/2-10*g;u k=q(e.first);track(d,{{a,y+20.},{a,y+7.},{b,y+7.},{b,y+18.}},w,k);track(d,{{b-4,y+14.},{b,y+18.5},{b+4,y+14.}},w,k);}
 int g=s.to[0].second<s.to[0].first?1:-1;double a=c.x[s.fb]+c.w/2+4*g,b=a+18*g;track(d,{{a,y+20.},{a,y+7.},{b,y+7.},{b,y+18.}},w,q(s.fb));track(d,{{b-4,y+14.},{b,y+18.5},{b+4,y+14.}},w,q(s.fb));}
void val(K19&d,const string&s,int x,int w,int y,int h,u c){bool num=s.size()&&(isdigit((unsigned char)s[0])||s[0]=='+'||s[0]=='-');if(d.th==LI){string q=d.up_(s);d.g(q,x+(w-d.gw(q,2))/2,y+(h-10)/2,c,2);}else if(num)d.m(s,x+(w-12*int(s.size()))/2,y+(h-18)/2,c);else d.lc(s,x,w,y+(h-12)/2,c);}
void tcell(K19&d,const Syn&s,int i,const string&v,int f,int x,int y,int w,int h,bool cur){int th=d.th;u c=pc(d,s,i),k=d.k.ink;bool off=i==s.off,bar=f>=0;u bg=mix(c,d.k.bg,off?.93f:th==TR||th==DE?.66f:.82f),bc=off?mix(c,d.k.bg,.6f):c;double q=std::max(0,f)/100.;if(h<24)bar=bar&&th!=PO;int b=bar?(th==LI?0:th==DE?2:3):0;
 if(cur)k=th==PO||th==TR||th==DE?d.k.bg:INK;else if(off)k=mix(d.k.soft,d.k.bg,.15f);
 if(th==LI){if(cur)d.r(x,y,w,h-3,c);if(bar&&!cur){d.r(x,y+h-3,w,1,d.k.dim);d.r(x,y+h-4,int(w*q),3,bc);}}
 if(th==TI){u t=mix(c,d.k.bg,off?.9f:.76f);d.r(x,y,w,h-3,cur?d.k.ink:t);if(bar)d.r(x,y,int(w*q),h-3,cur?c:mix(c,d.k.bg,off?.78f:.5f));if(off)hatch(d,x,y,w,h-3,mix(c,d.k.bg,.72f));b=0;}
 if(th==FI){d.r(x,y,w,h,cur?c:bg);if(off&&!cur)hatch(d,x,y,w,h,mix(c,d.k.bg,.78f));if(bar){d.r(x,y+h-3,w,2,cur?mix(INK,c,.6f):mix(c,d.k.bg,.7f));d.r(x,y+h-3,int(w*q),2,cur?INK:bc);}}
 if(th==PO){if(cur)rr(d,x,y,w,h-1,5,d.k.ink);if(bar){int n=(w-8)/7;for(int z=0;z<n;++z)d.r(x+4+z*7,y+h-5,5,3,z<int(q*n+.5)?(cur?d.k.bg:off?d.k.soft:d.k.ink):mix(d.k.bg,d.k.ink,cur?.7f:.16f));}}
 if(th==DE){bev(d,x,y,w,h-2,cur?d.k.ink:mix(c,sh(d.k.bg,.25f),off?.9f:.68f),true);if(off)hatch(d,x+1,y+1,w-2,h-4,mix(c,d.k.bg,.6f));if(bar)d.r(x+3,y+h-6,int((w-6)*q),2,cur?c:off?bc:sh(c,-.12f));}
 if(th==TR){d.r(x,y,w,h,bg);if(off)hatch(d,x,y,w,h,mix(c,d.k.bg,.7f));if(cur)rr(d,x+3,y+1,w-6,h-2,(h-2)/2,d.k.ink);if(bar){d.r(x+12,y+h-4,w-24,1,mix(c,d.k.ink,.2f));d.r(x+12,y+h-5,int((w-24)*q),3,cur?c:off?bc:sh(c,-.14f));}}
 val(d,v,x,w,y-b,h-(th==LI||th==TI||th==PO?3:th==DE?2:0),k);}
struct Row_{const char*n;VS v;std::vector<int>f;};
static Fn dxenv(int i){static const double e[6][8]={{.03,1,.25,.75,.35,.0,.65,0},{.02,1,.12,.45,.3,.0,.65,0},{.05,1,.3,.6,.45,.2,.75,0},{.02,1,.1,.3,.4,.0,.6,0},{.08,.8,.3,.7,.5,.6,.8,0},{.02,1,.08,.5,.3,.2,.7,0}};const double*q=e[i];return[q](double t){double x0=0,y0=0;const double xs[4]={q[0],q[2],q[4],.99};double ys[4]={q[1],q[3],q[5]*.9+.05,0};if(q[4]<q[2])ys[2]=ys[1];double s=q[6];for(int k=0;k<3;++k){if(t<xs[k])return y0+(ys[k]-y0)*(t-x0)/std::max(.001,xs[k]-x0);x0=xs[k];y0=ys[k];}if(t<s)return y0;return y0*std::max(0.,1-(t-s)/.22);};}
void open(K19&d,const Syn&s,const string&pg,const VS&tb,int sel,int&y,const string&part=""){TI15[3]="Studio 03";full(d,string(s.model)+(part.size()?"  "+part:""),pg);y=d.top;if(d.th==DE)window(d,8,36,DESIGN_W-16,436,string("Studio 03 - ")+s.model+" - every control",true);row1(d,y,s);y+=30;d.tabs(y,tb,sel);y+=d.TH+(d.th==PO?4:8);}
void table(K19&d,const Syn&s,int y,int nw,const std::vector<Row_>&R_,int cr,int cc,bool env,const string&info){int th=d.th;PCol c=cols(d,s,nw);if(s.n==6)d.t(th==LI?"ALG 5":"Algorithm 5",d.X,y+6,d.k.soft);links(d,s,c,y);y+=22;int ch=th==PO?20:24;
 for(int i=0;i<s.n;++i){chip(d,s,i,c.x[i],y,c.w,ch,true);}y+=ch;
 for(int i=0;i<s.n;++i){if((th==FI||th==TR))d.r(c.x[i],y+(th==TR?2:0),c.w,17,mix(pc(d,s,i),d.k.bg,i==s.off?.93f:th==TR?.66f:.82f));d.tc(s.sub[i],c.x[i],c.w,y+3,th==FI||th==TR?d.k.ink:d.k.soft);}d.t(s.n==4?"Source":"Goes",d.X,y+3,d.k.soft);y+=th==TR?19:17;
 int inf=info.size()&&th!=PO?22:0,left=d.bot-y-inf,n=int(R_.size()),ph_=0;if(env)ph_=std::max(44,std::min(110,left-n*24));int rh=std::min(37,(left-ph_)/n);
 if(env){u old=d.c;for(int i=0;i<s.n;++i){d.c=th==PO?d.k.ink:i==s.off?mix(pc(d,s,i),d.k.bg,.5f):pc(d,s,i);d.plot(c.x[i],y+2,c.w,ph_-8,dxenv(i),false,{},"");}d.c=old;d.t("Shape",d.X,y+ph_/2-10,d.k.soft);y+=ph_;}
 for(int j=0;j<n;++j){int yy=y+j*rh;d.t(R_[j].n,d.X,yy+(rh-12)/2-(th==LI?(R_[j].f[0]<0?2:1):R_[j].f[0]<0||(th==PO&&rh<24)?1:th==TI?1:3),j==cr?d.k.ink:d.k.soft);for(int i=0;i<s.n;++i)tcell(d,s,i,R_[j].v[i],R_[j].f[i],c.x[i],yy,c.w,rh,j==cr&&i==cc);}
 if(inf)d.t(info,d.X,std::min(y+n*rh+7,d.bot-13),d.k.ink);}
static const VS T5={"Patch","Tone","LFO","Wave","Filter","Filter env","Amp","Cost"},T7={"Voice","Ops","Env","Scale","LFO","Cost"};
void D5A(K19&d){BIG="64";WHAT="U1 cutoff";int y;open(d,D5,"5 / 8",T5,4,y);
 table(d,D5,y,d.th==LI?134:100,{{"Filter",{"On","On","On","Off"},{-1,-1,-1,-1}},{"Cutoff",{"64","80","42","50"},{64,80,42,50}},{"Resonance",{"22","0","35","10"},{22,0,35,10}},{"Key follow",{"1/2","1","1/2","0"},{50,100,50,0}},{"Velocity",{"40","60","25","0"},{40,60,25,0}},{"Env amount",{"71","30","88","50"},{71,30,88,50}},{"Bias note",{"C-4","C-4","A-3","C-4"},{-1,-1,-1,-1}},{"Bias",{"0","-3","+2","0"},{50,29,64,50}},{"LFO",{"1","1","2","1"},{-1,-1,-1,-1}},{"LFO amount",{"12","0","34","0"},{12,0,34,0}}},1,0,false,"U1 cutoff 64: lower is darker");}
void DXA(K19&d){BIG="1.00";WHAT="Op 3 ratio";int y;open(d,DX,"2 / 6",T7,1,y);
 table(d,DX,y,d.th==LI?108:84,{{"Level",{"99","99","75","99","99","58"},{99,99,75,99,99,58}},{"Ratio",{"1.00","14.00","1.00","1.00","1.00","1.00"},{3,45,3,3,3,3}},{"Fine",{"0","0","0","0","0","0"},{0,0,0,0,0,0}},{"Detune",{"+3","0","-7","0","+7","0"},{71,50,0,50,100,50}},{"Mode",{"Ratio","Ratio","Ratio","Ratio","Ratio","Ratio"},{-1,-1,-1,-1,-1,-1}},{"Velocity",{"2","7","2","6","0","6"},{28,99,28,85,0,85}},{"Active",{"On","On","On","On","Off","On"},{-1,-1,-1,-1,-1,-1}}},1,2,false,"Op 3 ratio 1.00: same pitch as the note");}
void DXE(K19&d){BIG="50";WHAT="Op 2 rate 2";int y;open(d,DX,"3 / 6",T7,2,y);
 table(d,DX,y,d.th==LI?108:84,{{"Rate 1",{"96","95","95","95","82","95"},{96,95,95,95,82,95}},{"Rate 2",{"25","50","20","29","30","20"},{25,50,20,29,30,20}},{"Rate 3",{"25","35","20","20","25","20"},{25,35,20,20,25,20}},{"Rate 4",{"67","78","50","50","60","50"},{67,78,50,50,60,50}},{"Level 1",{"99","99","99","99","80","99"},{99,99,99,99,80,99}},{"Level 2",{"75","45","60","30","70","50"},{75,45,60,30,70,50}},{"Level 3",{"0","0","20","0","60","20"},{0,0,20,0,60,20}},{"Level 4",{"0","0","0","0","0","0"},{0,0,0,0,0,0}}},1,1,true,"");}
// B: the names on top are the picker; everything below belongs to the chosen one, in its colour
void pick(K19&d,const Syn&s,int&y,int sel){PCol c=cols(d,s,0);links(d,s,c,y);y+=22;int ch=d.th==PO?20:24;for(int i=0;i<s.n;++i)chip(d,s,i,c.x[i],y,c.w,ch,i==sel,true);y+=ch+(d.th==PO?6:10);d.c=d.th==PO?d.k.ink:pc(d,s,sel);}
void D5B(K19&d){BIG="64";WHAT="U1 cutoff";int y;open(d,D5,"5 / 8",T5,4,y,"U1");pick(d,D5,y,0);int W0=d.R-d.X,g=d.th==LI?20:10,kh=std::min(54,(d.bot-y-72)/3),p=d.bot-y-3*kh-8;if(d.th==PO)p-=2;
 d.plot(d.X,y,(W0-g)/2,p,[](double t){return t<.55?.62:t<.68?.62+.3*std::sin((t-.55)/.13*3.1416):std::max(0.,.62-(t-.68)*2.2);},false,{.62},"U1 filter");d.plot(d.X+(W0+g)/2,y,(W0-g)/2,p,envl,false,{.08,.34,.7},"U1 filter env");y+=p+8;
 struct C_{const char*n,*v;int f;};static const C_ q[10]={{"Cutoff","64",163},{"Resonance","22",56},{"Env amount","71",181},{"Velocity","40",102},{"Key follow","1/2",128},{"Bias","0",128},{"Bias note","C-4",128},{"LFO amount","12",30},{"LFO","1",0},{"Filter","On",255}};
 int w=(W0-3*g)/4;for(int i=0;i<10;++i){string v=q[i].v;int x=d.X+i%4*(w+g),yy=y+i/4*kh;if(i==9)d.swit(x,yy,w,kh-5,q[i].n,true);else d.knob(x,yy,w,kh-5,q[i].n,v,q[i].f,i==0,false);}}
void DXB(K19&d){BIG="1.00";WHAT="Op 3 ratio";int y;open(d,DX,"2 / 4",{"Voice","Ops","LFO","Cost"},1,y,"Op 3");pick(d,DX,y,2);int W0=d.R-d.X,g=d.th==LI?20:10,rh=std::min(25,(d.bot-y-62)/7),p=std::min(130,d.bot-y-7*rh-8);
 d.plot(d.X,y,(W0-g)/2,p,[e=dxenv(2)](double t){return e(t)*.84;},false,{.05,.3,.45,.75},"Op 3 envelope");d.plot(d.X+(W0+g)/2,y,(W0-g)/2,p,[](double t){return t<.45?.35+.5*t/.45:.85-.65*(t-.45)/.55;},false,{.45},"Op 3 over the keys");y+=p+8;
 struct C_{const char*n,*v;int f,k;};static const C_ q[21]={{"Level","75",193,0},{"Ratio","1.00",-1,0},{"Fine","0",0,0},{"Detune","-7",0,0},{"Mode","Ratio",-1,1},{"Velocity","2",73,0},{"Amp mod","0",0,0},
  {"Rate 1","95",245,0},{"Rate 2","20",52,0},{"Rate 3","20",52,0},{"Rate 4","50",129,0},{"Level 1","99",255,0},{"Level 2","60",155,0},{"Level 3","20",52,0},
  {"Level 4","0",0,0},{"Rate scale","3",109,0},{"Break","C-3",-1,1},{"Left","12",31,0},{"Left curve","-Lin",-1,1},{"Right","30",77,0},{"Right curve","-Exp",-1,1}};
 int w=(W0+g)/3;for(int i=0;i<21;++i)d.cell(d.X+i/7*w,y+i%7*rh,w-g,rh-(d.th==PO?1:3),q[i].n,q[i].v,q[i].f,q[i].k,i==1);}
int main(int,char**a){string o=string(a[1])+"/";int bad=0;const Pal p6[6]={::P[0],::P[1],::P[2],Z[0],Q[2],Z[1]};set_design_width(false);
 struct F_{const char*n;void(*f)(K19&);};const F_ f[5]={{"d5a",D5A},{"d5b",D5B},{"dxa",DXA},{"dxe",DXE},{"dxb",DXB}};
 for(auto&s:f)for(int t=0;t<6;++t){Canvas c;string nm=string(s.n)+S(t);K19 d(c,p6[t],nm.c_str(),t);s.f(d);bmp(o+"P21"+nm+".bmp",c);if(d.bad)printf("%s: %d problems\n",nm.c_str(),d.bad);bad+=d.bad;}
 printf("total %d problems\n",bad);return bad?1:0;}
