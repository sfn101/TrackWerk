// X1.5 and X2 done right: the X1 measures, drawn on a smaller page, with ONE factor z on every letter, box, gap, circle and arrow.
// Every text must stay inside the box it was given (reg), and 4 px from the next text; otherwise the run fails.
#include "fifteen_lib.cpp"
int shrink=0; // test of the check itself: smaller boxes must report problems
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
void Song17(V&d,int n,double pt,double c,int rows,double y0,double hy,double ty,bool help){auto&k=d.k;const double x0=40;d.R(0,0,d.w+1,d.h+1,k.bg);d.side(0,ty<10?6:12,23);
 d.reg(0,0,d.sx-4,hy-3);d.L("Song",8,ty,k.ink,18);d.L("Sunset Drive",22+d.LW("Song",18),ty+5,k.soft);d.LR("1-"+S(n),x0+n*pt-(pt-c),ty+5,k.ink);
 for(int t=0;t<n;++t){double x=x0+t*pt;d.R(x,hy-2,c,15,t==CT?k.ink:k.bg);d.reg(x,hy-2,c,15);d.LC(S(t+1),x,c,hy,t==CT?k.bg:k.ink);
  for(int r=0;r<rows;++r){double y=y0+r*24;int q=song16(r,t);bool nw=r==0||song16(r-1,t)!=q,cur=r==4&&t==CT,hol=t==4&&q==19;u tc=d.tk(t);if(q<0){d.R(x,y,c,21,k.pan);d.R(x+c/2-4,y+9.5,8,2,k.dim);continue;}
   u f=cur?k.ink:nw?tc:mix(tc,k.bg,.45f),kv=cur?k.bg:hol?k.soft:nw?INK:k.ink;if(hol)d.OL(x,y,c,21,0,tc,k.bg),f=k.bg;else d.R(x,y,c,21,f);
   d.reg(x,y,c,21);string b=S(t==7);double bw=d.LW(b),a=x+(c-bw-2-24)/2;d.M(hx(q),a+bw+2,y+1.5,kv);d.reg(x,y,c,21);d.b.pop_back();d.L(b,a,y+5.5,mix(kv,f,.35f));d.b.pop_back();d.add(b+hx(q),d.q(a),d.q(y+1.5),d.q(bw+26),d.q(18));if(r==2)d.R(x,y+19,c,2,k.ink);}}
 for(int r=0;r<rows;++r){d.reg(0,y0+r*24,x0-2,21);d.LC(hx(r),8,24,y0+r*24+4.5,r%4?k.soft:k.ink);}
 d.AR(x0+n*pt-(pt-c)+3,hy+6,k.ink);d.DN(20,hy+3,k.ink);if(help){d.reg(0,y0+rows*24-3,d.sx-4,d.h-y0-rows*24+3);d.L("A edit     B back     Select help",8,y0+rows*24+1,k.soft);}}
void Inst17(V&d,int first,int last,int cols,bool help){auto&k=d.k;const Pal&p=d.p;d.R(0,0,d.w+1,d.h+1,k.ink);double top=help?12:6,pw=d.sx-14,H0=(help?298:235)-top;d.RR(8,top,pw,H0,9,k.bg);d.RR(14,top+5,pw-12,48,6,k.ink);
 d.side(3,help?12:5,23);d.G("9A",24,top+12,k.bg,7);double bx=34+d.gw("9A",d.q(7))/d.z;d.reg(14,top+5,pw-12,48);d.L("Filter frequency",bx,top+10,k.bg,18);d.L("Instrument 05  Track 3",bx,top+33,k.bg);
 std::vector<std::vector<In*>>v;static In sec[2]={{"Shape",0,-1,9},{"Send",0,-1,9}};std::vector<In*>cur;auto fl=[&]{if(cur.size())v.push_back(cur);cur.clear();};
 for(int i=2;i<8;++i){if(i==4)continue;if(i==5){fl();v.push_back({&sec[0]});}if(i==7){fl();v.push_back({&sec[1]});}for(int j=0;j<3;++j){cur.push_back(&ins[i][j]);if(int(cur.size())==cols)fl();}}fl();
 double gx=18,gr=8+pw-9,y=top+58,cw=(gr-gx+12)/cols,fw=cw-12;for(int i=first;i<last&&i<int(v.size());++i,y+=23.7){
  if(v[i][0]->k==9){d.reg(8,y,pw,20);d.L(v[i][0]->n,gx,y+6,k.ink);double a=gx+d.LW(v[i][0]->n)+10;d.R(a,y+12,gr-a,1,k.dim);continue;}
  for(int j=0;j<int(v[i].size());++j){In&q=*v[i][j];double x=gx+j*cw;bool on_=&q==&ins[6][1];u kl=k.soft,kv=k.ink;if(on_){d.RR(x-4,y-1,fw+8,21,5,k.ink);kl=kv=k.bg;}bool bar=q.f>=0;int up=bar?2:0;d.reg(x-4,y-1,fw+8,21);
   d.L(q.n,x,y+3.5-up,kl);d.MR(q.v,x+fw-2,y+.5,kv);if(bar){int m=std::min(14,int((fw-12*std::strlen(q.v)-6)/8));for(int s=0;s<m;++s)d.R(x+s*8,y+15,6,3,s<(q.f*m+127)/255?kv:mix(k.bg,k.ink,on_?.7f:.16f));}}}
 d.DN(gr-8,top+H0-11,k.ink);
 if(help){d.reg(0,299,d.sx,21);d.L("A edit     B back     Select help",14,303,p.soft);}}
void Phr17(V&d,int nfx,int rows,double y0,double hy,double ty,bool help){const Pal&p=d.p;u k=d.tk(T);d.R(0,0,d.w+1,d.h+1,p.bg);d.side(2,ty<10?4:9,ty<10?22.5:23);
 d.AD(26,ty+8,12,k);d.reg(14,ty-4,24,24);d.LC("3",14,24,ty+2,INK);d.reg(0,0,d.sx,hy-2);d.L("Phrase 1A",46,ty,p.ink,18);
 const double nx=52,vx=106,ix=140,f0=180,pi=69;d.reg(0,hy-1,d.sx,15);d.L("Note",nx,hy,p.soft);d.L("Vol",vx,hy,p.soft);d.L("Inst",ix,hy,p.soft);for(int j=0;j<nfx;++j)d.L("FX"+S(j+1),f0+j*pi,hy,p.soft);d.AR(f0+(nfx-1)*pi+36,hy+6,p.ink);d.DN(15,hy+3,p.ink);
 double right=f0+nfx*pi-8;for(int r=4;r<rows;r+=4)d.R(16,y0+r*24-12,right-16,1,p.dim);d.TK({{34,y0},{34,y0+(rows-1)*24+(ty<10?8:12)}},4,k);
 for(int r=0;r<rows;++r){double y=y0+r*24;St&q=ph[r];bool c=r==4,v=q.n&&q.v>=0;d.reg(0,y-11,d.sx-4,21);d.LC(hx(r).substr(1),6,18,y-6,r%4?p.soft:p.ink);if(v){d.AD(34,y,c?6:4.5,k);d.AD(34,y,c?4:2.5,c?p.ink:p.bg);}else if(q.n)d.R(28,y-1,13,4,k);if(c)d.RR(nx-6,y-10,48,20,9,p.ink);
  if(q.n)d.M(q.n,nx,y-9,c?p.bg:p.ink);else d.R(nx+16,y-1,3,3,p.dim);if(v){d.M(hx(q.v),vx,y-9,p.ink);d.M("05",ix,y-9,p.soft);}for(int j=0;j<nfx;++j){double x=f0+j*pi;F2 e=fx(r,j);if(e.f){d.L(e.f,x,y-6,p.ink);d.M(hx(e.v),x+33,y-9,p.ink);}else d.R(x+11,y-1,3,3,p.dim);}}
 // the melody, in the room beside the title
 static const int pit[16]={0,0,3,0,7,0,10,0,12,0,0,7,5,0,3,3};double a=156,dx=(d.sx-16-a)/15.;std::vector<Pt>m;double lx=-1,ly=0;auto Y=[&](int r){return ty+20-pit[r]*(ty<10?1.4:2.);};
 for(int r=0;r<16;++r)if(ph[r].n){double x=a+r*dx,y=Y(r);if(lx>=0){double e=std::min(std::abs(y-ly)/2,(x-lx)/2),c=(x+lx)/2;m.push_back({c-e,ly});m.push_back({c+e,y});}m.push_back({x,y});lx=x;ly=y;if(y<6||y>hy-6){++d.bad;puts("melody leaves its place");}}d.TK(m,3,k);
 for(int r=0;r<16;++r)if(ph[r].n){double x=a+r*dx,y=Y(r);if(ph[r].v<0){d.TK({{x,y-5},{x,y+5}},3,k);continue;}if(r==4){d.AD(x,y,5.5,k);d.AD(x,y,3.5,p.ink);}else{d.AD(x,y,4,k);d.AD(x,y,2,p.bg);}}
 if(help){d.reg(0,300,d.sx,20);d.L("A edit     B back     Select help",16,304,p.soft);}}
int main(int n_,char**a){string o=string(a[1])+"/";if(getenv("SHRINK"))shrink=3;(void)n_;int bad=0;auto go=[&](const char*n,bool w,const Pal&p,int t,double z,auto f){set_design_width(w);Canvas c;V d(c,p,n,t,z);f(d);bmp(o+"P17"+n+".bmp",c);{std::ofstream f2(o+"P17"+n+".txt");for(auto&x:d.out)f2<<x<<"\n";}if(d.bad)printf("%s: %d problems\n",n,d.bad);bad+=d.bad;};
 go("songM",0,::P[1],TI,1.5,[](V&d){Song17(d,6,50,46,10,64,46,12,true);});go("songL",0,::P[1],TI,2,[](V&d){Song17(d,4,50,46,8,48,31,6,false);});
 go("wideM",1,::P[1],TI,1.5,[](V&d){Song17(d,8,56,50,10,64,46,12,true);});go("wideL",1,::P[1],TI,2,[](V&d){Song17(d,6,50,46,8,48,31,6,false);});
 go("instM",0,Z[0],PO,1.5,[](V&d){Inst17(d,0,9,2,true);});go("instL",0,Z[0],PO,2,[](V&d){Inst17(d,3,10,2,false);});
 go("phrM",0,Z[1],TR,1.5,[](V&d){Phr17(d,2,9,82,56,14,true);});go("phrL",0,Z[1],TR,2,[](V&d){Phr17(d,1,8,60,35,5,false);});
 printf("total %d problems\n",bad);return bad?1:0;}
