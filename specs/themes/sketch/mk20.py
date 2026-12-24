import re
s=open('nineteenth.cpp',encoding='utf-8').read()
open('nineteen_lib.cpp','w',encoding='utf-8',newline='\n').write(s[:s.index('int main(')])
def fn(a,b):
    i=s.index('void '+a+'(K19&d)');return s[i:s.index(b,i)]
S=fn('Simple','void Advanced');A=fn('Advanced','const int VL');P=fn('Sampler','void Sounds');B=fn('Sounds','int main')
def R(t,*prs):
    for a,b in prs:
        assert a in t,a
        t=t.replace(a,b)
    return t
W=('window(d,118,','window(d,8,');W2=('DESIGN_W-126','DESIGN_W-16')
S=R(S,('void Simple','void Simple20'),('frame(d,3,"OB POLY","");d.start();','full(d,"OB POLY","");'),W,W2,('window(d,8,10,','window(d,8,36,'),('kh+8-10,','kh+8-36,'),('466-y-4','472-y-4'),
 ('if(th==LI){int nw=d.tw("Drumlab")+24;d.tabs(y,{"Synth","FX","Master","Punch","Record"},0,d.X,d.R-nw-8);d.next("Drumlab",y+1);}else ','if(th==LI){int nw=d.tw("Sources")+24;d.tabs(y,{"Synth","FX","Master","Punch","Record","Drumlab"},0,d.X,d.R-nw-8);d.next("Sources",y+1);}else '))
A=R(A,('void Advanced','void Advanced20'),('frame(d,3,"OB POLY","2 / 8");d.start();','full(d,"OB POLY","2 / 8");'),W,W2,('window(d,8,10,DESIGN_W-16,456','window(d,8,36,DESIGN_W-16,436'),
 ('(d.bot-y-(th==PO?92:74))/4','(d.bot-y-(th==PO?92:74))/3'),('4*kh','3*kh'),('(W0-2*g)/3','(W0-3*g)/4'),('i%3','i%4'),('i/3','i/4'))
i=A.index('q[12]={')+7;A=A[:i]+'{"Osc 1 level","C8",0xC8},{"Osc 2 level","A0",0xA0},{"Osc 2 detune","0C",0x0C},{"Noise","18",0x18},{"Osc 1 saw","On",255},{"Osc 1 pulse","Off",0},{"Pulse width","5C",0x5C},{"PW offset","10",0x10},{"Osc 2 saw","Off",0},{"Osc 2 pulse","On",255},{"Sync","Off",0},{"Cross mod","00",0}'+A[A.index('};',i):]
P=R(P,('void Sampler','void Sampler20'),('frame(d,3,"BREAK 01","");d.start();','full(d,"BREAK 01","");'),W,W2,('window(d,8,10,DESIGN_W-16,456','window(d,8,36,DESIGN_W-16,436'),('int g=th==LI?10:8','int g=th==LI?13:8'),('5*rh','4*rh'),('(W0+g)/3','(W0+g)/4'),('i%3','i%4'),('i/3','i/4'))
i=P.index('q[15]={')+7;P=P[:i]+'{"Slice","02",-1,0},{"Start",th==LI?"0.500":"0.500 s",-1,1},{"Length",th==LI?"0.125":"0.125 s",-1,1},{"Pitch","00",128,0},{"Mode",th==LI?"Trans":"Transient",-1,1},{"Type","Drums",-1,1},{"Sens","40",0x40,0},{"Pan","80",128,0},{"","Find hits",-1,2},{"","Add mark",-1,2},{"",th==LI?"Remove":"Remove mark",-1,2},{"",th==LI?"Clear all":"Clear marks",-1,2},{"Audition","On",-1,1},{"","To phrase",-1,2},{"",th==LI?"To inst":"To instrument",-1,2}'+P[P.index('};int g',i) if '};int g' in P else P.index('};',i):]
B=R(B,('void Sounds','void Sounds20'),('frame(d,3,"for Instrument 03","1-11");d.start();','HELP="A load     B back     Select help";full(d,"for Instrument 03","");HELP="A edit     B back     Select help";'),W,W2,('window(d,8,10,','window(d,8,36,'),('lb+30-10','lb+30-36'),('466-y-2','472-y-2'),
 ('int cw=86','static const char*ty_[11]={"Keys","Keys","Brass","Brass","Brass","Choir","Lead","Bass","Pad","Lead","Strings"};int cw=100'),
 ('int(rw*.42),ty,q2);','int(rw*(th==LI?.32:.34)),ty,q2);d.t(ty_[i],lx+30+int(rw*(th==LI?.68:.65)),ty,q2);'))
head='''// The Studio (simple, advanced), the sampler and the sound browser without the sidebar: the full width, square, X1.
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
'''
main='''int main(int,char**a){string o=string(a[1])+"/";int bad=0;const Pal p6[6]={::P[0],::P[1],::P[2],Z[0],Q[2],Z[1]};set_design_width(false);
 struct F_{const char*n;void(*f)(K19&);};const F_ f[4]={{"simple",Simple20},{"adv",Advanced20},{"sampler",Sampler20},{"sounds",Sounds20}};
 for(auto&s:f)for(int t=0;t<6;++t){Canvas c;string nm=string(s.n)+S(t);K19 d(c,p6[t],nm.c_str(),t);s.f(d);bmp(o+"P20"+nm+".bmp",c);if(d.bad)printf("%s: %d problems\\n",nm.c_str(),d.bad);bad+=d.bad;}
 printf("total %d problems\\n",bad);return bad?1:0;}
'''
open('twentieth.cpp','w',encoding='utf-8',newline='\n').write(head+S+A+P+B+main)
l=open('lab19.py').read();l=l[:l.index("grid('screens19")]
for i,(k,n,t,u) in enumerate([('simple','studio-simple','Synth Studio, simple, full width','No sidebar. Track, tempo and playing sit in the top line.'),('adv','studio-advanced','Synth Studio, advanced, full width','Four controls across, so the two waves are taller.'),('sampler','sampler','Sampler, full width','A longer and taller wave, with the controls four across.'),('sounds','sounds','Sound browser, full width','Room for the type of each sound.')]):
    l+="grid('screens20-%d-%s.png','%s','%s',[('P20%s'+str(i),N[i]) for i in range(6)],3)\n"%(i+1,n,t,u,k)
open('lab20.py','w').write(l)
