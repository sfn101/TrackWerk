// X1.5 and X2 done right: the X1 measures, drawn on a smaller page, with ONE factor z on every letter, box, gap, circle and arrow.
// Every text must stay inside the box it was given (reg), and 4 px from the next text; otherwise the run fails.
#include "fifteen_lib2.cpp"
int shrink=0; // test of the check itself: smaller boxes must report problems
// the scroll sign: a tab that names the next thing, with an open chevron (never a filled triangle), and the faded edge of what is there
struct S18:S15{using S15::S15;
 void chev(int x,int y,int dir,u c){for(int j=0;j<5;++j)for(int s=-1;s<2;s+=2)r(dir?x+j:x+4-j,y+s*(4-j),2,2,c);}
 void peek(int x,int y,int w,u c){if(th==LI)r(x,y+5,w,8,c);else if(th==TR)r(x,y+H/2-2,w,4,c);else r(x,y,w,H,c);}
 void tab(int e,const string&s,int x,int y,int w,u c){u f=th==PO?k.ink:c,v=th==PO?c:INK;if(th==PO||th==TR)rr(*this,x,y,w,18,6,f);else if(th==DE)bev(*this,x,y,w,18,f);else r(x,y,w,18,f);
  int n=tw(s),g0=(w-n-9)/2,tx=e?x+g0:x+w-g0-n;if(th==LI){add(s,tx,y+4,n,10);D::g(s,tx,y+4,v,2);}else{add(s,tx,y+3,n,12);D::l(s,tx,y+3,v);}chev(e?x+w-g0-6:x+g0,y+8,e,v);}
};
void SongS(S18&d,int t0){ // page 0/1 = eight tracks, 2 = all sixteen
 const bool all=false;const int n=8,th=d.th;frame(d,0,"Sunset Drive",S(t0+1)+"-"+S(t0+8));
 if(th==DE)window(d,118,10,DESIGN_W-126,456,"Song - Sunset Drive",true);
 int nw_=th==LI?34:24,lim=th==LI?526:d.R,x0=d.X+nw_+(th==TR?4:12),right=lim-(th==TR?22:26);double cw=(right-x0-(all?8:0))/double(n);int c=th==LI?47:th==TI?50:46;if(th==TR&&!all)c=36;d.plain=th==TR&&!all;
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
   d.ref(x,y,c,t==7||t==12,q,cur?1:t==4&&q==16+3?3:0,t,nw);if(r==2)d.play(x,y,c,false);}}
 for(int r=0;r<16;++r)d.num(hx(r),d.X,nw_,r,false);
 const int tw=th==LI?32:28;if(th==LI)lim+=4;const int ty=th==FI?hy-13:hy-4;for(int e=0;e<2;++e){int t=e?t0+8:t0-1;if(t<0||t>15)continue;int x=e?lim-tw:d.X-(th==TR?6:0),w=e?tw:24;if(e)
  for(int r=0;r<16;++r){int q=song16(r,t),y=d.Y+r*d.PY;if(q<0)continue;for(int i=0;i<4;++i)d.peek(x+i*7,y,7,mix(d.tk(t),th==PO?d.k.bg:d.k.bg,.3f+.2f*i));}
  d.tab(e,S(t+1),x,ty,w,d.tk(t));}
 // which tracks are on screen, marked beside the track list
 static const int bx[6]={552,528,3,529,0,528},by[6]={72,12,80,7,34,9};static const double bp[6]={21,23,20,23,23.1,22};d.r(bx[th],by[th]+int(t0*bp[th]),3,int(8*bp[th])-2,th==FI?INK:th==DE?0xFFFFFFFF:d.p.ink);
}
struct V:S15{double z;int w,h,sx;double bx=0,by=0,bw=0,bh=0;std::vector<string> out;
 V(Canvas&c,const Pal&p,const char*n,int t,double z_):S15(c,p,n,t),z(z_){w=int(DESIGN_W/z);h=int(480/z);sx=w-66;reg(0,0,w,h);}
 int q(double a){return int(std::floor(a*z+.5));}
 void reg(double x,double y,double a,double b){bx=x;by=y;bw=a;bh=b;}
 void R(double x,double y,double a,double b,u c){D::r(q(x),q(y),q(x+a)-q(x),std::max(1,q(y+b)-q(y)),c);}
 void RR(double x,double y,double a,double b,double e,u c){rr(*this,q(x),q(y),q(x+a)-q(x),q(y+b)-q(y),q(e),c);}
 void AD(double x,double y,double e,u c){ad(*this,x*z,y*z,e*z,c);}
 void TK(std::vector<Pt> p,double t,u c){for(auto&a:p)a.x*=z,a.y*=z;track(*this,p,t*z,c);}
 void OL(double x,double y,double a,double b,double e,u line,u in){RR(x,y,a,b,e,line);RR(x+1,y+1,a-2,b-2,std::max(0.,e-1),in);}
 double LW(const string&s,int b=12){return lw(s,18)*b/18.;}
 void put(const string&s,double x,double y,double a,int b,u c,int cell){int e=shrink;if(x<bx+e+.5||x+a>bx+bw-e-.5||y<by+e||y+b>by+bh-e){++bad;printf("%s: '%s' leaves its box\n",nm,s.c_str());}
  add(s,q(x),q(y),int(std::ceil(a*z)),q(b));char o[80];snprintf(o,80,"%d\t%d\t%d\t%d\t%06x\t",q(x),q(y),q(b),q(cell),unsigned(c&0xffffff));out.push_back(o+s);}
 void L(const string&s,double x,double y,u c,int b=12){put(s,x,y,LW(s,b),b,c,0);}
 void LC(const string&s,double x,double a,double y,u c,int b=12){L(s,x+(a-LW(s,b))/2,y,c,b);}
 void LR(const string&s,double x,double y,u c,int b=12){L(s,x-LW(s,b),y,c,b);}
 void M(const string&s,double x,double y,u c){put(s,x,y,12.*s.size(),18,c,12);}
 void MR(const string&s,double x,double y,u c){M(s,x-12.*s.size(),y,c);}
 void G(const string&s,double x,double y,u c,double cell){int a=q(cell);add(s,q(x),q(y),gw(s,a),5*a);D::g(s,q(x),q(y),c,a);}
 void AR(double x,double y,u c){for(int j=0;j<q(6);++j)D::r(q(x)+j,q(y)-q(6)+j,1,2*(q(6)-j)-1,c);}
  void CH(double x,double y,int d,u c){double a=1.8;for(double j=0;j<=4;j+=.25)for(int s=-1;s<2;s+=2){if(d==2)R(x+4+s*(4-j),y+j,a,a,c);else R(d?x+j:x+4-j,y+s*(4-j),a,a,c);}}
 double TW(const string&s){return LW(s)+(s.empty()?10:18);}
 void TAB(int dir,const string&s,double x,double y,u f,u v){double w=TW(s);if(th==TI)R(x,y,w,16,f);else RR(x,y,w,16,5,f);reg(x,y,w,16);if(s.size())L(s,x+(dir==0?12:4),y+2,v);if(dir==0)CH(x+2,y+7,0,v);else if(dir==1)CH(x+w-8,y+7,1,v);else CH(x+w-13,y+6,2,v);}
 void DN(double x,double y,u c){for(int j=0;j<q(6);++j)D::r(q(x)-q(6)+j,q(y)+j,2*(q(6)-j)-1,1,c);}
 // eight tracks, the ones on the page, at the X1 row height
 void side(int page,double top,double pt){for(int i=0;i<8;++i){int t_=i;double y=top+i*pt;bool o=on(t_);u kk=o?INK:p.soft;reg(sx,y-1,62,th==TR?22:23);
   if(th==TI){R(sx,y,62,21,o?tk(t_):k.pan);reg(sx,y,62,21);L(S(t_+1),sx+5,y+4,kk);LR(P16[t_],sx+58,y+4,kk);}
   else{u pan=mix(th==PO?k.ink:p.bg,0xFFFFFFFF,.1f);if(t_==CT&&th==PO)RR(sx,y,62,22,6,pan);AD(sx+12,y+11,9,o?tk(t_):th==PO?pan:mix(tk(t_),p.bg,.45f));LC(S(t_+1),sx+3,18,y+5,th==TR?INK:kk);LR(P16[t_],sx+59,y+5,o?p.ink:p.soft);}}
  double y=top+8*pt+5;for(int i=0;i<5;++i){bool a=i==page;double x=sx-2+i*13;u pap=th==PO?k.ink:p.bg;
   if(th==TI)R(x,y,12,20,a?k.ink:k.pan);else if(a&&th==PO)RR(x,y,12,20,3,p.ink);else if(a)AD(x+6,y+10,7,p.ink);
   reg(x-1,y,14,20);LC(SC[i],x,12,y+4,a?(th==TI?k.bg:pap):p.soft);}
  reg(sx,y+21,62,h-y-21);LC("120 BPM",sx,62,y+24,p.ink);}
};
void Song17(V&d,int n,double pt,double c,int rows,double y0,double hy,double ty,int t0){auto&k=d.k;const double x0=40;d.R(0,0,d.w+1,d.h+1,k.bg);d.side(0,ty<10?6:12,23);
 d.reg(0,0,d.sx-4,hy-3);d.L("Song",8,ty,k.ink,18);d.L("Sunset Drive",22+d.LW("Song",18),ty+5,k.soft);d.LR(S(t0+1)+"-"+S(t0+n),x0+n*pt-(pt-c),ty+5,k.ink);
 for(int i=0;i<n;++i){int t=t0+i;double x=x0+i*pt;d.R(x,hy-2,c,15,t==CT?k.ink:k.bg);d.reg(x,hy-2,c,15);d.LC(S(t+1),x,c,hy,t==CT?k.bg:k.ink);
  for(int r=0;r<rows;++r){double y=y0+r*24;int q=song16(r,t);bool nw=r==0||song16(r-1,t)!=q,cur=r==4&&t==CT,hol=t==4&&q==19;u tc=d.tk(t);if(q<0){d.R(x,y,c,21,k.pan);d.R(x+c/2-4,y+9.5,8,2,k.dim);continue;}
   u f=cur?k.ink:nw?tc:mix(tc,k.bg,.45f),kv=cur?k.bg:hol?k.soft:nw?INK:k.ink;if(hol)d.OL(x,y,c,21,0,tc,k.bg),f=k.bg;else d.R(x,y,c,21,f);
   d.reg(x,y,c,21);string b=S(t==7);double bw=d.LW(b),a=x+(c-bw-2-24)/2;d.M(hx(q),a+bw+2,y+1.5,kv);d.reg(x,y,c,21);d.b.pop_back();d.L(b,a,y+5.5,mix(kv,f,.35f));d.b.pop_back();d.add(b+hx(q),d.q(a),d.q(y+1.5),d.q(bw+26),d.q(18));if(r==2)d.R(x,y+19,c,2,k.ink);}}
 for(int r=0;r<rows;++r){d.reg(0,y0+r*24,x0-2,21);d.LC(hx(r),8,24,y0+r*24+4.5,r%4?k.soft:k.ink);}
 double xe=x0+n*pt;if(t0+n<16){int t=t0+n;for(int r=0;r<rows;++r)if(song16(r,t)>=0)for(int j=0;j<3;++j)d.R(xe+j*(d.sx-4-xe)/3,y0+r*24,(d.sx-4-xe)/3,21,mix(d.tk(t),k.bg,.35f+.22f*j));string b=S(t+1);d.TAB(1,b,d.sx-4-d.TW(b),hy-3,d.tk(t),INK);}
 if(t0){string b=S(t0);d.TAB(0,b,x0-4-d.TW(b),hy-3,d.tk(t0-1),INK);}
 double yb=y0+rows*24;const bool hint=ty>10;if(hint){d.reg(x0,yb-3,d.sx-4-x0,20);d.L("A edit     B back     Select help",x0+8,yb+1,k.soft);}else for(int i=0;i<n;++i)if(song16(rows,t0+i)>=0)for(int j=0;j<3;++j)d.R(x0+i*pt,yb+j*5,c,5,mix(d.tk(t0+i),k.bg,.35f+.22f*j));d.TAB(2,hx(rows),x0-3-d.TW(hx(rows)),yb-1,k.ink,k.bg);}

void Inst17(V&d,int first,int last,int cols,bool help){auto&k=d.k;const Pal&p=d.p;d.R(0,0,d.w+1,d.h+1,k.ink);double top=help?12:6,pw=d.sx-14,H0=(help?298:235)-top;d.RR(8,top,pw,H0,9,k.bg);d.RR(14,top+5,pw-12,48,6,k.ink);
 d.side(3,help?12:5,23);d.G("9A",24,top+12,k.bg,7);double bx=34+d.gw("9A",d.q(7))/d.z;d.reg(14,top+5,pw-12,48);d.L("Filter frequency",bx,top+10,k.bg,18);d.L("Instrument 05  Track 3",bx,top+33,k.bg);
 std::vector<std::vector<In*>>v;static In sec[2]={{"Shape",0,-1,9},{"Send",0,-1,9}};std::vector<In*>cur;auto fl=[&]{if(cur.size())v.push_back(cur);cur.clear();};
 for(int i=2;i<8;++i){if(i==4)continue;if(i==5){fl();v.push_back({&sec[0]});}if(i==7){fl();v.push_back({&sec[1]});}for(int j=0;j<3;++j){cur.push_back(&ins[i][j]);if(int(cur.size())==cols)fl();}}fl();
 double gx=18,gr=8+pw-9,y=top+58,cw=(gr-gx+12)/cols,fw=cw-12;for(int i=first;i<last&&i<int(v.size());++i,y+=23.7){
  if(v[i][0]->k==9){d.reg(8,y,pw,20);d.L(v[i][0]->n,gx,y+6,k.ink);double a=gx+d.LW(v[i][0]->n)+10;d.R(a,y+12,gr-a,1,k.dim);continue;}
  for(int j=0;j<int(v[i].size());++j){In&q=*v[i][j];double x=gx+j*cw;bool on_=&q==&ins[6][1];u kl=k.soft,kv=k.ink;if(on_){d.RR(x-4,y-1,fw+8,21,5,k.ink);kl=kv=k.bg;}bool bar=q.f>=0;int up=bar?2:0;d.reg(x-4,y-1,fw+8,21);
   d.L(q.n,x,y+3.5-up,kl);d.MR(q.v,x+fw-2,y+.5,kv);if(bar){int m=std::min(14,int((fw-12*std::strlen(q.v)-6)/8));for(int s=0;s<m;++s)d.R(x+s*8,y+15,6,3,s<(q.f*m+127)/255?kv:mix(k.bg,k.ink,on_?.7f:.16f));}}}
 {string b=help?"EQ":"Sample";d.TAB(2,b,gr-d.TW(b),top+H0-(help?18:22),k.ink,k.bg);}
 if(help){d.reg(0,299,d.sx,21);d.L("A edit     B back     Select help",14,303,p.soft);}}
void Phr17(V&d,int nfx,int rows,double y0,double hy,double ty,int f){const Pal&p=d.p;u k=d.tk(T);d.R(0,0,d.w+1,d.h+1,p.bg);d.side(2,ty<10?4:9,ty<10?22.5:23);
 d.AD(26,ty+8,12,k);d.reg(14,ty-4,24,24);d.LC("3",14,24,ty+2,INK);d.reg(0,0,d.sx,hy-2);d.L("Phrase 1A",46,ty,p.ink,18);
 const double nx=52,vx=106,ix=140,f0=f?(nfx==1?191:194):180,pi=nfx==1?69:62;const string pre=nfx==1?"":"FX";d.reg(0,hy-1,d.sx,15);d.L("Note",nx,hy,p.soft);d.L("Vol",vx,hy,p.soft);d.L("Inst",ix,hy,p.soft);for(int j=0;j<nfx;++j)d.L("FX"+S(f+j+1),f0+j*pi,hy,p.soft);if(f+nfx<5){string b=pre+S(f+nfx+1);double x=d.sx-4-d.TW(b);d.TAB(1,b,x,hy-3,p.ink,p.bg);if(nfx>1)for(int r=0;r<rows;++r)if(fx(r,f+nfx).f)for(int j=0;j<4;++j)d.R(x+4+j*8,y0+r*24-6,8,12,mix(p.soft,p.bg,.35f+.18f*j));}
 if(f)d.TAB(0,S(f),164,hy-3,p.ink,p.bg);d.TAB(2,hx(rows).substr(1),4,y0+rows*24-10,p.ink,p.bg);if(ty>10){d.reg(0,303,d.sx,17);d.L("A edit     B back     Select help",46,305,p.soft);}
 for(int j=0;j<3;++j)if(ph[rows].n)d.R(nx+j*0,y0+rows*24-6+j*4,33,4,mix(p.soft,p.bg,.35f+.2f*j));
 double right=f0+nfx*pi-8;for(int r=4;r<rows;r+=4)d.R(16,y0+r*24-12,right-16,1,p.dim);d.TK({{34,y0},{34,y0+(rows-1)*24+(ty<10?8:12)}},4,k);
 for(int r=0;r<rows;++r){double y=y0+r*24;St&q=ph[r];bool c=r==4,v=q.n&&q.v>=0;d.reg(0,y-11,d.sx-4,21);d.LC(hx(r).substr(1),6,18,y-6,r%4?p.soft:p.ink);if(v){d.AD(34,y,c?6:4.5,k);d.AD(34,y,c?4:2.5,c?p.ink:p.bg);}else if(q.n)d.R(28,y-1,13,4,k);if(c)d.RR(nx-6,y-10,48,20,9,p.ink);
  if(q.n)d.M(q.n,nx,y-9,c?p.bg:p.ink);else d.R(nx+16,y-1,3,3,p.dim);if(v){d.M(hx(q.v),vx,y-9,p.ink);d.M("05",ix,y-9,p.soft);}for(int j=0;j<nfx;++j){double x=f0+j*pi;F2 e=fx(r,f+j);if(e.f){d.L(e.f,x,y-6,p.ink);d.M(hx(e.v),x+33,y-9,p.ink);}else d.R(x+11,y-1,3,3,p.dim);}}
 // the melody, in the room beside the title
 static const int pit[16]={0,0,3,0,7,0,10,0,12,0,0,7,5,0,3,3};double a=156,dx=(d.sx-16-a)/15.;std::vector<Pt>m;double lx=-1,ly=0;auto Y=[&](int r){return ty+20-pit[r]*(ty<10?1.4:2.);};
 for(int r=0;r<16;++r)if(ph[r].n){double x=a+r*dx,y=Y(r);if(lx>=0){double e=std::min(std::abs(y-ly)/2,(x-lx)/2),c=(x+lx)/2;m.push_back({c-e,ly});m.push_back({c+e,y});}m.push_back({x,y});lx=x;ly=y;if(y<6||y>hy-6){++d.bad;puts("melody leaves its place");}}d.TK(m,3,k);
 for(int r=0;r<16;++r)if(ph[r].n){double x=a+r*dx,y=Y(r);if(ph[r].v<0){d.TK({{x,y-5},{x,y+5}},3,k);continue;}if(r==4){d.AD(x,y,5.5,k);d.AD(x,y,3.5,p.ink);}else{d.AD(x,y,4,k);d.AD(x,y,2,p.bg);}}
}
int main18(int n_,char**a){string o=string(a[1])+"/";if(getenv("SHRINK"))shrink=3;(void)n_;int bad=0;auto go=[&](const char*n,bool w,const Pal&p,int t,double z,auto f){set_design_width(w);Canvas c;V d(c,p,n,t,z);f(d);bmp(o+"P18"+n+".bmp",c);{std::ofstream f2(o+"P18"+n+".txt");for(auto&x:d.out)f2<<x<<"\n";}if(d.bad)printf("%s: %d problems\n",n,d.bad);bad+=d.bad;};
 auto g6=[&](const char*n,int t0,int ct){CT=ct;Pal p6[6]={::P[0],::P[1],::P[2],Z[0],Q[2],Z[1]};for(int t=0;t<6;++t){set_design_width(false);Canvas c;string nm=string(n)+char('0'+t);S18 d(c,p6[t],nm.c_str(),t);SongS(d,t0);bmp(o+"P18"+nm+".bmp",c);if(d.bad)printf("%s: %d problems\n",nm.c_str(),d.bad);bad+=d.bad;}CT=2;};
 g6("a",0,2);g6("b",0,7);g6("c",1,8);g6("d",8,15);g6("e",8,8);
 go("songM",0,::P[1],TI,1.5,[](V&d){Song17(d,6,48,44,10,64,46,12,0);});go("songL",0,::P[1],TI,2,[](V&d){Song17(d,4,50,46,7,48,31,6,0);});
 CT=6;go("songN",0,::P[1],TI,1.5,[](V&d){Song17(d,6,48,44,10,64,46,12,1);});CT=2;
 go("instM",0,Z[0],PO,1.5,[](V&d){Inst17(d,0,9,2,true);});go("instL",0,Z[0],PO,2,[](V&d){Inst17(d,3,10,2,false);});
 go("phrM",0,Z[1],TR,1.5,[](V&d){Phr17(d,2,9,82,56,14,0);});go("phrN",0,Z[1],TR,1.5,[](V&d){Phr17(d,2,9,82,56,14,1);});go("phrL",0,Z[1],TR,2,[](V&d){Phr17(d,1,7,60,35,5,0);});go("phrK",0,Z[1],TR,2,[](V&d){Phr17(d,1,7,60,35,5,1);});
 printf("total %d problems\n",bad);return bad?1:0;}
