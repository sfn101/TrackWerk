// SONG, CHAIN and INSTRUMENT in the final 16-track song: six themes, square and wide. Same measuring as fourteenth.cpp.
#include "fourteen_lib.cpp"
enum{LI,TI,FI,PO,DE,TR};
int CT=2;            // the track under the cursor
struct Col{u bg,ink,soft,dim,pan;};
struct S15:E{bool plain=false;int th;Col k;int X,R,Y,PY,H;  // content left, right, first row, row pitch, cell height
 S15(Canvas&c,const Pal&p,const char*n,int t):E(c,p,n),th(t){k={p.bg,p.ink,p.soft,p.dim,p.pan};int w=DESIGN_W;
  if(t==PO){u B=p.t[CT&7],I=mix(B,0xFF10131A,.9f);k={B,I,mix(B,I,.68f),mix(B,I,.35f),mix(B,I,.13f)};}
  if(t==DE)k.bg=p.pan;
  const int g[6][5]={{24,w-114,78,22,19},{8,w-114,64,24,21},{140,w-12,52,25,21},{18,w-122,86,20,18},{124,w-14,60,25,22},{16,w-118,72,24,20}};X=g[t][0];R=g[t][1];Y=g[t][2];PY=g[t][3];H=g[t][4];}
 int tw(const string&s){return th==LI?gw(s,2):lw(s);}
 void t(const string&s,int x,int y,u c){if(th==LI){string q=s;for(auto&ch:q)ch=char(toupper(ch));g(q,x,y+1,c,2);}else l(s,x,y,c);}
 void tc(const string&s,int x,int w,int y,u c){t(s,x+(w-tw(s))/2,y,c);}
 void tr(const string&s,int x,int y,u c){t(s,x-tw(s),y,c);}
 int vw(const string&s){return th==LI?gw(s):12*int(s.size());}
 void v(const string&s,int x,int y,int h,u c){if(th==LI)g(s,x,y+(h-15)/2,c);else m(s,x,y+(h-18)/2,c);}  // a value, centred in h
 void ol(int x,int y,int w,int h,int q,u line,u in){rr(*this,x,y,w,h,q,line);rr(*this,x+1,y+1,w-2,h-2,std::max(0,q-1),in);}
 void bv(int b_,const string&s,int x,int w,int y,int h,u kb,u kv){string bs=S(b_);int bw=th==LI?gw(bs,2):lw(bs),g0=th==LI?4:2,n=vw(s),x0=x+(w-bw-g0-n)/2;add(bs+s,x0,y,bw+g0+n,h);
  if(th==LI){D::g(bs,x0,y+(h-15)/2+5,kb,2);D::g(s,x0+bw+g0,y+(h-15)/2,kv);}else{D::l(bs,x0,y+(h-12)/2+1,kb);D::m(s,x0+bw+g0,y+(h-18)/2,kv);}}
 void none(int x,int w,int y,int h){if(th==LI)g("--",x+(w-gw("--"))/2,y+2,k.dim);else if(th==TR)r(x+w/2-1,y+h/2-1,3,3,k.dim);else r(x+w/2-4,y+h/2-1,8,2,k.dim);}
 // a chain or phrase number: st 0 filled, 1 cursor, 2 empty, 3 hollow (nothing in it yet). nw = differs from the row above
 void ref(int x,int y,int w,int bk,int val,int st,int tr_,bool nw){u c=tk(tr_);int h=H;u kv=k.ink,kb=k.soft;
  if(st==2){if(th==TI)r(x,y,w,h,k.pan);none(x,w,y,h);return;}
  if(st==1){kv=th==LI?INK:th==FI?INK:k.bg;kb=mix(kv,th==LI||th==FI?c:k.ink,.3f);
   if(th==LI)r(x,y-1,w,h+2,c);else if(th==TI)r(x,y,w,h,k.ink);else if(th==FI){r(x,y-2,w,h+4,c);}else if(th==PO)rr(*this,x,y,w,h+1,4,k.ink);else if(th==DE)bev(*this,x,y,w,h,k.ink,true);else rr(*this,x,y,w,h,10,k.ink);}
  else if(st==3){kv=k.soft;if(th==TR)ol(x,y,w,h,10,k.dim,k.bg);else ol(x,y,w,h,th==PO?4:0,th==TI?c:k.dim,k.bg);}
  else{if(!nw&&(th==LI||th==PO))kv=k.soft;
   if(th==TI){u f=nw?c:mix(c,k.bg,.45f);r(x,y,w,h,f);kv=p.light||nw?INK:k.ink;kb=mix(kv,f,.35f);}
   else if(th==FI){r(x,y-2,w,PY,mix(c,k.bg,.74f));if(nw)r(x,y-2,w,3,c);}
   else if(th==PO){if(nw)rr(*this,x,y,w,h,4,mix(k.bg,k.ink,.16f));}
   else if(th==DE){u f=nw?c:mix(c,k.bg,.55f);bev(*this,x,y,w,h,f);kv=INK;kb=mix(INK,f,.35f);}
   else if(th==TR&&!plain)rr(*this,x,y,w,h,10,mix(c,k.bg,nw?.62f:.8f));}
  bv(bk,hx(val),x,w,y,h,kb,kv);}
 void play(int x,int y,int w,bool tri){r(x,y+H-2,w,3,k.ink);if(tri)for(int j=0;j<5;++j)r(x-7+j,y+H/2-5+j,1,11-2*j,k.ink);}
 void num(const string&s,int x,int w,int r_,bool pl){int y=Y+r_*PY;if(pl){if(th==TR)rr(*this,x,y+1,w,H-2,6,k.ink);else r(x,y+1,w,H-2,th==DE||th==PO||th==TI||th==LI||th==FI?k.ink:k.ink);}u c=pl?k.bg:r_%4?k.soft:k.ink;if(th==LI)g(s,x+(w-gw(s))/2,y+2,c);else lc(s,x,w,y+(H-12)/2,c);}
 void arrow(bool right,int x,int y){for(int j=0;j<7;++j)r(right?x+j:x-j,y-6+j,1,13-2*j,k.ink);}
};
const char*TI15[5]={"Song","Chain 00A","","Instrument 05","Mixer"},*BIG=0,*WHAT=0;
void frame(S15&d,int s,const string&sub,const string&pg){const Pal&p=d.p;int w=DESIGN_W,th=d.th;string ti=TI15[s];u f=d.tk(CT);string an=S(CT+1);
 if(th==LI){d.r(0,0,w,480,p.bg);string q=ti;for(auto&c:q)c=char(toupper(c));d.g(q,24,20,p.ink);if(s)d.g("T"+an,24+d.gw(q)+18,20,d.tt(CT));else d.t(sub,24+d.gw(q)+18,23,p.soft);
  d.g("120",w-78,20,p.ink);d.g("BPM",w-78,42,p.soft,2);for(int t=0;t<16;++t){int y=78+t*21;d.g(S(t+1),w-78,y,d.tt(t),2);d.g(on(t)?P16[t]:"---",w-46,y,on(t)?p.ink:p.dim,2);}
  for(int i=0;i<5;++i){bool a=i==s;d.g(string(1,"SCPIM"[i]),w-106+i*20,432,a?p.ink:p.dim);if(a)d.r(w-106+i*20,451,15,3,f);}if(pg.size())d.g(pg,w-106,460,p.ink,2);}
 if(th==TI){int rx=w-107;d.r(0,0,w,480,p.bg);d.l(ti,8,12,p.ink,18);d.l(sub,22+d.lw(ti,18),17,p.soft);
  for(int t=0;t<16;++t){int y=12+t*23;bool o=on(t);d.r(rx,y,105,21,o?d.tk(t):p.pan);u k=o?INK:p.soft;d.l(S(t+1),rx+5,y+4,k);d.l(N16[t],rx+27,y+4,k);d.lr(P16[t],rx+101,y+4,k);}
  for(int i=0;i<5;++i){d.r(rx+i*19,390,16,24,i==s?p.ink:p.pan);d.lc(SC[i],rx+i*19,16,395,i==s?p.bg:p.soft);}if(pg.size())d.l(pg,rx,419,p.ink);d.l("120 BPM",rx,438,p.ink,18);d.l("A edit     B back     Select help",8,459,p.soft);}
 if(th==FI){d.r(0,0,w,480,p.bg);d.r(0,0,128,480,f);d.g(an,12,14,INK,CT>8?6:9);string a=ti,b="";auto q=ti.find(' ');if(q!=string::npos){a=ti.substr(0,q);b=ti.substr(q+1);}int z=d.lw(a,18)>60?12:18,tx=d.lw(a,18)>60?62:64;if(CT>8)tx=84,z=12;d.l(a,tx,z==18?18:22,INK,z);if(b.size())d.l(b,tx,40,INK,18);
  for(int t=0;t<16;++t){int y=80+t*20;bool a2=t==CT;if(a2)d.r(0,y-1,128,20,INK);u k=a2?f:INK;d.l(S(t+1),10,y+3,k);d.l(N16[t],32,y+3,k);d.lr(P16[t],120,y+3,k);}
  for(int i=0;i<5;++i){if(i==s)d.r(8+i*23,408,21,24,INK);d.lc(SC[i],8+i*23,21,413,i==s?f:INK);}if(pg.size())d.l(pg,10,436,INK);d.l("120 BPM",10,456,INK);}
 if(th==PO){int sx=w-106;u pan=mix(d.k.ink,0xFFFFFFFF,.1f);d.r(0,0,w,480,d.k.ink);int sw=w-122;rr(d,8,12,sw,396,9,d.k.bg);rr(d,16,17,sw-16,48,6,d.k.ink);
  for(int r=0;r<16;++r)lamp(d,24+r*32+(r/4)*2,431,8,r==8?0xFFFFFFFF:d.k.bg,(ph[r].n&&ph[r].v>=0)||r==8);
  const char*big[4]={"0A","1A","","9A"},*wh[4]={"Chain, row 04","Phrase, row 4","","Filter frequency"};string bg=BIG?BIG:s==0&&CT>8?"29":big[s];d.g(bg,28,24,d.k.bg,7);int bx=44+d.gw(bg,7);d.l(WHAT?WHAT:wh[s],bx,22,d.k.bg,18);d.l("Track "+an+"  "+N16[CT],bx,45,d.k.bg);string T2=ti;for(auto&c:T2)c=char(toupper(c));d.lr(T2,sw-10,22,d.k.bg,18);d.lr("120 BPM",sw-10,45,d.k.bg);
  for(int t=0;t<16;++t){int y=18+t*23;bool o=on(t);if(t==CT)rr(d,sx+1,y-11,103,22,6,pan);d.disc(sx+13,y,9,o?d.tk(t):pan);d.lc(S(t+1),sx+2,23,y-6,o?INK:p.soft);d.l(N16[t],sx+28,y-6,o?p.ink:p.soft);d.lr(P16[t],sx+101,y-6,p.soft);}
  for(int i=0;i<5;++i){if(i==s)rr(d,sx+5+i*19,398,18,24,4,p.ink);d.lc(SC[i],sx+5+i*19,18,404,i==s?d.k.ink:p.soft);}if(pg.size())d.l(pg,sx+8,428,p.ink);d.l("Playing",sx+8,460,p.soft);d.l("A edit     B back     Select help",14,460,p.soft);}
 if(th==DE){d.r(0,0,w,480,p.bg);for(int y=6;y<480;y+=12)for(int x=6+(y/12%2)*6;x<w;x+=12)d.r(x,y,2,2,sh(p.bg,.09f));u tb=sh(p.bg,-.32f),lt=0xFFF6F1EA;d.vg(0,0,112,480,sh(tb,.14f),tb);d.r(111,0,1,480,sh(tb,.35f));
  bev(d,5,5,101,26,p.pan);d.lc("120 BPM",5,101,9,p.ink,18);for(int t=0;t<16;++t){int y=35+t*23;bool o=on(t);u q=o?d.tk(t):mix(d.tk(t),tb,.62f);bev(d,5,y,101,21,t==CT?sh(q,-.12f):q,t==CT);u k=o?INK:lt;d.l(S(t+1),9,y+4,k);d.l(N16[t],28,y+4,k);d.lr(P16[t],101,y+4,k);}
  for(int i=0;i<5;++i){bev(d,5+i*21,408,18,24,i==s?p.pan:sh(tb,.16f),i==s);d.lc(SC[i],5+i*21,18,413,i==s?p.ink:lt);}if(pg.size())d.l(pg,8,434,lt);d.l("A edit  B back",8,449,lt);d.l("Select help",8,463,lt);}
 if(th==TR){int sx=w-106;d.r(0,0,w,480,p.bg);int tx=16;if(s){ad(d,26,24,12,f);d.lc(an,15,22,18,INK);tx=46;}d.l(ti,tx,16,p.ink,18);d.l(sub,tx+14+d.lw(ti,18),21,p.soft);
  for(int t=0;t<16;++t){int y=20+t*22;bool o=on(t);ad(d,sx+12,y,9,o?d.tk(t):mix(d.tk(t),p.bg,.45f));d.lc(S(t+1),sx+1,23,y-6,INK);d.l(N16[t],sx+27,y-6,o?p.ink:p.soft);d.lr(P16[t],sx+101,y-6,p.soft);}
  d.r(sx+10,389,80,3,p.dim);for(int i=0;i<5;++i){int x=sx+10+i*20;bool a=i==s;ad(d,x,390,a?9:5,a?p.ink:p.dim);if(!a)ad(d,x,390,3,p.bg);d.lc(SC[i],x-8,17,a?384:404,a?p.bg:p.soft);}if(pg.size())d.l(pg,sx+3,418,p.ink);d.l("120 BPM",sx+6,436,p.ink,18);d.l("A edit     B back     Select help",16,460,p.soft);
  // the strip beside the title: the melody on CHAIN, the scope elsewhere
  int a=s==0?280:s==1?300:310,b=w-122;if(s==1){dots=true;strip(d,a+4,(b-a-8)/15.,CT,-1);dots=false;}else{std::vector<Pt>q;for(int x=a;x<=b;x+=3){double z=(x-a)/70.;q.push_back({double(x),28+13*(std::sin(z*7)*.55+std::sin(z*19+1)*.3)*(.55+.45*std::sin(z*2.2))});}track(d,q,2,f);}}
}
void window(S15&d,int x,int y,int w,int h,const string&t,bool a){win(d,x,y,w,h,"",d.tk(CT),a);d.b.pop_back();d.l(t,x+10,y+6,INK);}
int song16(int r,int t){if(t<8)return song(r,t);static const int a[8]={2,2,4,0,8,3,6,1},n[8]={9,6,8,12,7,9,6,13};int q=t-8;if(r<a[q]||r>=a[q]+n[q]||(q==3&&(r==5||r==6)))return -1;return 0x21+q*4+((r-a[q])/(q%2?3:2))%3;}
void SongP(S15&d,int page){ // page 0/1 = eight tracks, 2 = all sixteen
 bool all=page==2;int n=all?16:8,t0=page==1?8:0,th=d.th;frame(d,0,"Sunset Drive",all?"":page?"9-16":"1-8");
 if(th==DE)window(d,118,10,DESIGN_W-126,456,"Song - Sunset Drive",true);
 int nw_=th==LI?34:24,x0=d.X+nw_+(all?8:12),right=(th==LI?526:d.R)-(all?0:12);double cw=(right-x0-(all?8:0))/double(n);int c=all?int(cw)-7:th==LI?48:46;if(th==TI&&!all)c=50;if(th==TR&&!all)c=36;d.plain=th==TR&&!all;
 int hy=th==LI?54:th==TI?46:th==FI?27:th==PO?69:th==DE?40:50;
 for(int i=0;i<n;++i){int t=t0+i,x=x0+int(i*cw)+(all&&i>7?8:0),lx=x;int off=th==TR&&!all?11:0;x+=off;
  if(th==LI){d.g(S(t+1),x+(c-d.gw(S(t+1)))/2,hy-3,d.tt(t));d.r(x,hy+15,c,3,d.tk(t));}
  else if(th==TI){d.r(x,hy-2,c,15,t==CT?d.k.ink:d.k.bg);d.tc(S(t+1),x,c,hy,t==CT?d.k.bg:d.k.ink);}
  else if(th==FI){d.r(x,hy-13,c,4,d.tk(t));d.tc(S(t+1),x,c,hy-3,d.k.ink);}
  else if(th==PO){if(t==CT)rr(d,x,hy-1,c,14,4,d.k.ink);d.tc(S(t+1),x,c,hy,t==CT?d.k.bg:d.k.ink);}
  else if(th==DE){bev(d,x,hy-3,c,17,d.tk(t),t==CT);d.tc(S(t+1),x,c,hy,INK);}
  else{int bx=all?x+c/2:lx;ad(d,bx,hy+3,9,d.tk(t));d.lc(S(t+1),bx-10,21,hy-3,INK);}
  if(th==TR){int a=-1,b=-1;for(int r=0;r<16;++r)if(song16(r,t)>=0){if(a<0)a=r;b=r;}int lx2=all?x+c/2:lx;for(int r=a;r<b;++r)if(song16(r,t)>=0&&song16(r+1,t)>=0)track(d,{{double(lx2),double(d.Y+r*24+10)},{double(lx2),double(d.Y+r*24+34)}},4,d.tk(t));}
  for(int r=0;r<16;++r){int y=d.Y+r*d.PY,q=song16(r,t);bool nw=r==0||song16(r-1,t)!=q,cur=r==4&&t==CT;if(q<0){d.ref(x,y,c,0,0,2,t,false);continue;}
   if(th==TR&&!all&&nw){ad(d,lx,y+10,6,d.tk(t));ad(d,lx,y+10,3.5,cur?d.k.ink:d.k.bg);}
   d.ref(x,y,c,t==7||t==12,q,cur?1:t==4&&q==16+3?3:0,t,nw);if(r==2)d.play(x,y,c,!all&&th!=TR&&th!=LI);}}
 for(int r=0;r<16;++r)d.num(hx(r),d.X,nw_,r,false);
 if(!all)d.arrow(page==0,page==0?(th==LI?526:d.R)-(th==TI?10:5):x0-(th==TR?14:6),hy+5);
 if(th==LI&&W()){int px=568;d.r(552,54,1,370,d.k.dim);d.t("Chain 00A",px,22,d.k.ink);d.tr("view",d.R-6,22,d.k.soft);d.t("Phr",px+34,hy,d.k.soft);d.t("Tsp",px+100,hy,d.k.soft);static const int pp[8]={0x1A,0x1A,0x1B,0x1C,0x1A,0x1A,0x20,0x1C},tt[8]={0,0,0,5,0,3,0,0xFB};
  for(int r=0;r<16;++r){int y=d.Y+r*d.PY;d.num(hx(r).substr(1),px,20,r,false);if(r>7){d.none(px+30,52,y,d.H);d.none(px+98,36,y,d.H);continue;}d.ref(px+30,y,52,r==6,pp[r],r==6?3:0,2,true);d.v(hx(tt[r]),px+100,y,d.H,tt[r]?d.k.ink:d.k.soft);}}
}
struct Pp{int b,p,t;};Pp ch15[8]={{0,0x1A,0},{0,0x1A,0},{0,0x1B,0},{0,0x1C,5},{0,0x1A,0},{0,0x1A,3},{1,0x20,0},{0,0x1C,-5}};
void ChainP(S15&d){int th=d.th;bool w=W();frame(d,1,"Lead   Song row 04","");int px=d.X+(th==LI?282:262);
 if(th==DE){window(d,118,10,px-118-10,456,"Chain 00A - Track 3",true);window(d,px-2,10,DESIGN_W-8-px+2,456,"Phrase 01A - view only",false);}
 int nx=d.X,cx=nx+(th==LI?26:th==TR?44:26),cw=th==LI?52:48,tx=cx+cw+16,ax=tx+(th==LI?34:26)+58,hy=th==LI?54:th==TI?46:th==FI?25:th==PO?70:th==DE?41:50;
 d.t(th!=LI?"Phrase":"Phr",cx,hy,d.k.soft);if(th==DE||th==PO||th==LI)d.t("Tsp",tx+2,hy,d.k.soft);else d.t("Transpose",tx+2,hy,d.k.soft);
 d.r(ax,d.Y,1,15*d.PY+d.H,d.k.dim);if(th==TR)track(d,{{double(nx+32),82.},{double(nx+32),82.+7*24}},4,d.tk(CT));
 for(int r=0;r<16;++r){int y=d.Y+r*d.PY;d.num(hx(r).substr(1),nx,20,r,r==2);if(r>7){d.ref(cx,y,cw,0,0,2,CT,false);d.none(tx,24,y,d.H);continue;}Pp&q=ch15[r];bool nw=r==0||ch15[r-1].p!=q.p;
  if(th==TR&&nw){ad(d,nx+32,y+10,r==4?7:6,d.tk(CT));ad(d,nx+32,y+10,3.5,r==4?d.k.ink:d.k.bg);}
  d.ref(cx,y,cw,q.b,q.p,r==4?1:q.b?3:0,CT,true);d.v(hx(q.t&255),tx,y,d.H,q.t?d.k.ink:d.k.soft);u bc=th==PO?d.k.ink:d.tk(CT);
  if(q.t){int l=std::abs(q.t)*3;d.r(q.t>0?ax+1:ax-l,y+d.H/2-4,l,8,bc);string s=(q.t>0?"+":"")+S(q.t);if(q.t>0)d.t(s,ax+l+6,y+(d.H-12)/2,d.k.soft);else d.tr(s,ax-l-5,y+(d.H-12)/2,d.k.soft);}else d.r(ax-3,y+d.H/2-1,7,3,d.k.soft);}
 // the phrase under the cursor
 int y0=d.Y,py=d.PY,ty=th==LI?21:th==TI?17:th==FI?7:0,h2=hy;
 if(th==LI)d.r(px-10,54,1,370,d.k.dim);if(th==FI)d.r(px-8,2,d.R-px+12,454,d.k.pan);if(th==PO){rr(d,px-8,68,d.R-px+8,338,6,d.k.pan);ty=71;h2=86;y0=101;py=19;}if(th==TR){rr(d,px-8,54,d.R-px+8,402,10,d.k.pan);ty=60;h2=78;y0=94;py=22;}
 if(th!=DE){d.t("Phrase 01A",px,ty,d.k.ink);d.tr(th==LI&&!w?"view":"view only",d.R-6,ty,d.k.soft);}
 int c0=px+(w?28:36),c1=px+(w?90:108),c2=px+(w?134:168),f0=px+184,fp=(d.R-f0)/3;d.t("Note",c0,h2,d.k.soft);d.t("Vol",c1,h2,d.k.soft);d.t(th==LI?"In":"Inst",c2,h2,d.k.soft);if(w)for(int j=0;j<3;++j)d.t("FX"+S(j+1),f0+j*fp,h2,d.k.soft);
 for(int r=0;r<16;++r){int y=y0+r*py,h=std::min(d.H,py);St&q=ph[r];string n=hx(r).substr(1);if(r&&r%4==0&&th!=TI&&th!=LI&&th!=PO)d.r(px,y-1-(th!=TR),d.R-px-6,1,d.k.dim);if(th==LI)d.g(n,px,y+2,r%4?d.k.dim:d.k.soft);else d.lc(n,px,16,y+(h-12)/2,r%4?d.k.soft:d.k.ink);
  if(th==TI){d.r(c0-4,y,45,h,d.k.pan);d.r(c1-4,y,33,h,d.k.pan);d.r(c2-4,y,33,h,d.k.pan);if(w)for(int j=0;j<3;++j)d.r(f0-4+j*fp,y,fp-6,h,d.k.pan);}
  if(q.n)d.v(q.n,c0,y,h,d.k.ink);else if(th!=TI)d.none(c0,36,y,h);if(q.n&&q.v>=0){d.v(hx(q.v),c1,y,h,d.k.soft);d.v("05",c2,y,h,d.k.soft);}
  if(w)for(int j=0;j<3;++j){F2 e=fx(r,j);if(e.f){d.t(e.f,f0+j*fp,y+(h-12)/2,d.k.ink);d.v(hx(e.v),f0+j*fp+(th==LI?40:36),y,h,d.k.soft);}else if(th!=TI)d.none(f0+j*fp,24,y,h);}}
}
// INSTRUMENT: the app's own rows, three to a line. f = how full its bar is (-1 none), k: 0 value 1 word 2 button
struct In{const char*n,*v;int f,k;};
In ins[11][3]={{{"Type","SAMPLER",-1,1},{0,"Load",-1,2},{0,"Edit",-1,2}},{{"Name","GLASS LEAD",-1,3},{0,0,-1,0},{0,0,-1,0}},{{"Root","C-4",-1,0},{"Detune","80",128,0},{"Tic","06",-1,0}},{{"Volume","FF",255,0},{"Transpose","ON",-1,0},{"Pan","80",128,0}},{{"Preset","",-1,4},{0,"Save",-1,2},{0,"Load",-1,2}},
 {{"Drive","22",0x22,0},{"Crush","0",0,0},{"Downsample","0",0,0}},{{"Filter","LP",-1,0},{"Freq","9A",0x9A,0},{"Res","40",0x40,0}},{{"Reverb","28",0x28,0},{"Delay","10",0x10,0},{"EQ","02",-1,0}},
 {{"Slice","OFF",-1,0},{"Start","00",0,0},{"End","FF",255,0}},{{"Loop","FWD",-1,0},{"Loop st","20",0x20,0},{"Loop end","E0",0xE0,0}},{{"Reverse","OFF",-1,0},{0,"Studio",-1,2},{0,"Record",-1,2}}};
void InstP(S15&d){int th=d.th;frame(d,3,"Glass Lead","");int gx=d.X+(th==PO?2:th==DE?4:0),gr=W()?d.R-226:d.R,top=th==FI?14:th==DE?38:th==PO?72:th==TR?52:th==LI?56:46,bot=th==PO?404:th==DE?460:th==FI?466:th==LI?462:450;
 if(th==DE)window(d,118,10,(W()?gr+8:DESIGN_W-8)-118,456,"Instrument 05 - Glass Lead",true);
 double step=(bot-top)/14.;int cw=(gr-gx+8)/3,h=int(step)-4,line=0;u c=d.tk(CT);
 auto sec=[&](const char*s){int y=top+int(line++*step)+6;d.t(s,gx+(th==TR?16:0),y+2,th==LI||th==FI?d.tt(CT):d.k.ink);int a=gx+d.tw(s)+(th==TR?26:10);if(th==TR){track(d,{{double(a),y+8.},{double(gr-2),y+8.}},3,c);ad(d,gx+5,y+8,5,c);ad(d,gx+5,y+8,2.5,d.k.bg);}else d.r(a,y+7,gr-a,th==FI||th==TI?3:1,th==FI||th==TI?c:d.k.dim);};
 for(int i=0;i<11;++i){if(i==5)sec("Shape");if(i==7)sec("Send");if(i==8)sec("Sample");int y=top+int(line++*step);
  for(int j=0;j<3;++j){In&q=ins[i][j];if(!q.v)continue;int x=gx+j*cw,gp=th==LI?16:8,w=q.k==3?2*cw-gp:cw-gp;bool cur=i==6&&j==1;int R=x+w;u kl=d.k.soft,kv=d.k.ink;
   if(q.k==2){if(th==TI)d.r(x,y,w,h,mix(c,d.k.bg,.35f));else if(th==DE)bev(d,x,y,w,h,sh(d.k.bg,-.06f));else if(th==LI)d.ol(x,y,w,h,0,d.k.soft,d.k.bg);else if(th==FI)d.r(x,y,w,h,d.k.pan);else if(th==PO)d.ol(x,y,w,h,5,d.k.ink,d.k.bg);else d.ol(x,y,w,h,h/2,d.k.soft,d.k.bg);d.tc(q.v,x,w,y+(h-12)/2,th==TI&&!d.p.light?INK:d.k.ink);continue;}
   if(q.k==4){d.t(q.n,x+(th==TI||th==DE||th==TR?8:0),y+(h-12)/2,kl);continue;}
   int f=q.f<0?0:w*q.f/255,pad=0;bool bar=q.f>=0;
   if(th==TI){d.r(x,y,w,h,cur?d.k.ink:d.k.pan);if(bar)d.r(x,y,f,h,cur?c:mix(c,d.k.pan,.6f));pad=8;if(cur){kl=INK;kv=d.k.bg;}else kl=d.k.ink;}
   else if(th==DE){bev(d,x,y,w,h,cur?d.k.ink:sh(d.k.bg,.25f),true);if(bar)d.r(x+2,y+h-5,(w-4)*q.f/255,3,c);pad=8;if(cur){kl=mix(d.k.bg,d.k.ink,.15f);kv=d.k.bg;}}
   else if(th==FI){if(cur)d.r(x-4,y-1,w+4,h+2,c);if(bar){d.r(x,y+h-2,w-4,2,cur?mix(INK,c,.6f):d.k.pan);d.r(x,y+h-2,(w-4)*q.f/255,2,cur?INK:c);}if(cur)kl=kv=INK;pad=0;R-=4;}
   else if(th==PO){if(cur)rr(d,x-4,y-1,w+4,h+2,5,d.k.ink);if(bar)for(int z=0;z<14;++z)d.r(x+z*8,y+h-4,6,3,z<(q.f*14+127)/255?(cur?d.k.bg:d.k.ink):mix(d.k.bg,d.k.ink,cur?.7f:.16f));if(cur)kl=kv=d.k.bg;R-=6;}
   else if(th==TR){if(cur)rr(d,x,y,w,h,h/2,d.k.ink);else rr(d,x,y,w,h,h/2,d.k.pan);pad=10;R-=2;if(bar){int a=x+12,b=x+w-42,m_=a+(b-a)*q.f/255;d.r(a,y+h-4,b-a,1,cur?d.k.soft:d.k.dim);d.r(a,y+h-5,m_-a,3,c);}if(cur){kl=mix(d.k.bg,d.k.ink,.2f);kv=d.k.bg;}}
   else{if(cur)d.r(R-d.vw(q.v)-4,y,d.vw(q.v)+8,h,c),kv=INK;if(bar){d.r(x,y+h-1,w-46,2,d.k.pan);d.r(x,y+h-1,(w-46)*q.f/255,2,c);}}
   int up=bar&&(th==PO||th==TR||th==DE||th==FI)?2:0;d.t(q.n,x+pad,y+(h-12)/2-up,kl);string s=q.v;
   if(q.k){if(th==LI)d.g(s,q.k==3?x+cw:R-d.gw(s,2),y+(h-(q.k==3?15:10))/2,kv,q.k==3?3:2);else if(q.k==3)d.l(s,x+76,y+(h-18)/2,kv,18);else d.lr(s,R-(pad?8:2),y+(h-12)/2,kv);}
   else d.v(s,R-d.vw(s)-(th==LI?0:pad?6:2),y-up,h,kv);}}
 if(!W())return;
 // wide: where the eight MODs are right now
 int mx=gr+16,mr=d.R,my=th==DE?10:th==TR?54:th==PO?68:th==FI?6:44,mb=th==PO?404:th==DE?466:452;if(th==DE){mx=gr+16;window(d,mx,10,DESIGN_W-8-mx,456,"Mods - live, view only",false);mx+=10;mr=DESIGN_W-18;my=34;}
 else{if(th==TI)d.r(mx,my,mr-mx,mb-my,d.k.pan);if(th==FI)d.r(mx,my,mr-mx,mb-my,d.k.pan);if(th==PO)rr(d,mx,my,mr-mx,mb-my,6,d.k.pan);if(th==TR)rr(d,mx,my,mr-mx,mb-my,10,d.k.pan);if(th==LI)d.r(mx,56,1,400,d.k.dim);mx+=12;mr-=10;my+=10;d.t("Mods, live",mx,my,d.k.ink);d.tr(th==LI?"view":"view only",mr,my,d.k.soft);my+=20;}
 struct M{const char*a,*b;int v;};M mo[8]={{"ADSR","Cutoff",0xA8},{"LFO","Pitch",0x58},{"Random","Pan",0x90},{"AHD","Drive",0x30},{"LFO","Rack 1",0x70},{"Off","",-1},{"Off","",-1},{"Off","",-1}};
 double ms=(mb-my-4)/8.;for(int i=0;i<8;++i){int y=my+int(i*ms)+4;bool o=mo[i].v>=0;d.t(S(i+1),mx,y,o?d.k.ink:d.k.soft);d.t(mo[i].a,mx+18,y,o?d.k.ink:d.k.soft);if(!o)continue;d.tr(mo[i].b,mr-(th==LI?0:0),y,d.k.soft);int bw=mr-mx-18-42;u bc=th==PO?d.k.ink:c;if(th==TR){d.r(mx+18,y+24,bw,1,d.k.dim);track(d,{{mx+19.,y+24.},{mx+18.+bw*mo[i].v/255,y+24.}},4,bc);}else{d.r(mx+18,y+20,bw,8,th==LI?d.k.pan:mix(d.k.pan,d.k.ink,.12f));d.r(mx+18,y+20,bw*mo[i].v/255,8,bc);}d.v(hx(mo[i].v),mr-d.vw("00"),y+15,18,d.k.ink);}
}
int main15(int,char**a){string o=string(a[1])+"/";int bad=0;const Pal*pp[6]={&::P[0],&::P[1],&::P[2],&Z[0],&Q[2],&Z[1]};
 for(int w=0;w<2;++w){set_design_width(w);for(int t=0;t<6;++t){auto go=[&](string n,auto f){n=(w?"W":"S")+n+S(t);Canvas c;S15 d(c,*pp[t],n.c_str(),t);f(d);bmp(o+"P15"+n+".bmp",c);if(d.bad)printf("%s: %d problems\n",n.c_str(),d.bad);bad+=d.bad;};
  if(w&&t!=LI)go("song",[](S15&d){SongP(d,2);});else{go("song",[](S15&d){SongP(d,0);});CT=10;go("songb",[](S15&d){SongP(d,1);});CT=2;}
  go("chain",ChainP);go("inst",InstP);}}
 printf("total %d problems\n",bad);return bad?1:0;}
