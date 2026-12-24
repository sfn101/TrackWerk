// Screen size X1.5 and X2: SONG in TILES and INSTRUMENT in POCKET, whole view scaled, and the text alone scaled.
#include "fifteen_lib.cpp"
struct Z16:S15{double z;bool chk=true;Z16(Canvas&c,const Pal&p,const char*n,int t,double z_):S15(c,p,n,t),z(z_){}
 int q(double a){return int(a*z+.5);}
 // the app's letters exist only at 12 and 18, so lab16.py sets these at their true size (same widths as the app's font)
 std::vector<string> out;void T(const string&s,int x,int y,u c,int px,int cell=0){char h[80];snprintf(h,80,"%d\t%d\t%d\t%d\t%06x\t",x,y,px,cell,unsigned(c&0xffffff));out.push_back(h+s);}
 int LW(const string&s,int b=12){return int(std::ceil(lw(s,18)*q(b)/18.));}
 void L(const string&s,int x,int y,u c,int b=12){if(chk)add(s,x,y,LW(s,b),q(b));T(s,x,y,c,q(b));}
 void LC(const string&s,int x,int w,int y,u c,int b=12){L(s,x+(w-LW(s,b))/2,y,c,b);}
 void LR(const string&s,int x,int y,u c,int b=12){L(s,x-LW(s,b),y,c,b);}
 int VW(const string&s){return q(12)*int(s.size());}
 void V(const string&s,int x,int y,int h,u c){y+=(h-q(18))/2;if(chk)add(s,x,y,VW(s),q(18));T(s,x,y,c,q(18),q(12));}
 void tri(int x,int y,int n,bool down){for(int j=0;j<n;++j)if(down)r(x-n+1+j,y+j,2*(n-j)-1,1,k.ink);else r(x+j,y-n+1+j,1,2*(n-j)-1,k.ink);}
 // numbers and playing notes only: the names go
 void side(int sx,int w){for(int t=0;t<16;++t){int pt=z>1.7?26:25,h=pt-2,y=8+t*pt;bool o=on(t);u kk=INK;
   if(th==TI){r(sx,y,w,h,o?tk(t):k.pan);kk=o?INK:k.soft;}else{if(t==CT)rr(*this,sx-2,y,w+2,h,6,mix(k.ink,0xFFFFFFFF,.1f));int R=h/2;ad(*this,sx+R,y+R,R-(z>1.7?0:1),o?tk(t):mix(k.ink,0xFFFFFFFF,.14f));kk=o?INK:p.soft;}
   int b=12,nb=th==PO&&(z>1.7||t>8)?9:12;if(th==TI)L(S(t+1),sx+4,y+(h-q(b))/2,kk);else LC(S(t+1),sx,h+1,y+(h-q(nb))/2,kk,nb);L(o?P16[t]:"-",sx+w-3-LW(o?P16[t]:"-"),y+(h-q(b))/2,th==TI?kk:p.soft);}}
};
void Song16(Z16&d,int n){auto&k=d.k;int w=DESIGN_W,sw=d.q(12)*2+d.q(24),sx=w-sw-6;d.r(0,0,w,480,k.bg);d.side(sx,sw);
 int row=d.z>1.7?48:33,h=row-(d.z>1.7?4:3),rows=d.z>1.7?8:12,y0=d.z>1.7?80:68,nw_=d.q(20),x0=10+nw_+6;bool chain=W()&&d.z<1.7;int right=chain?x0+8*65:sx-22;double cw=(right-x0)/double(n);int c=int(cw)-(d.z>1.7?6:4),hy=y0-d.q(12)-(d.z>1.7?4:3);
 d.L("Song",10,7,k.ink,18);d.L("Sunset Drive",10+d.LW("Song",18)+16,7+d.q(4),k.soft);if(!chain)d.LR("120 BPM",right-4,7+d.q(4),k.ink);
 for(int t=0;t<n;++t){int x=x0+int(t*cw);d.r(x,hy-2,c,d.q(12)+3,t==CT?k.ink:k.bg);d.LC(S(t+1),x,c,hy,t==CT?k.bg:k.ink);
  for(int r=0;r<rows;++r){int y=y0+r*row,q=song16(r,t);bool nw=r==0||song16(r-1,t)!=q,cur=r==4&&t==CT;u tc=d.tk(t);if(q<0){d.r(x,y,c,h,k.pan);d.r(x+c/2-d.q(4),y+h/2-1,d.q(8),d.q(1.5),k.dim);continue;}
   bool hol=t==4&&q==19;u f=cur?k.ink:nw?tc:mix(tc,k.bg,.45f),kv=cur?k.bg:hol?k.soft:nw?INK:k.ink;if(hol)d.ol(x,y,c,h,0,tc,k.bg),f=k.bg;else d.r(x,y,c,h,f);
   string b=S(t==7),v=hx(q);int bw=d.LW(b),g=d.q(2),a=x+(c-bw-g-d.VW(v))/2;d.add(b+v,a,y+(h-d.q(18))/2,bw+g+d.VW(v),d.q(18));d.T(b,a,y+(h-d.q(12))/2+1,mix(kv,f,.35f),d.q(12));d.T(v,a+bw+g,y+(h-d.q(18))/2,kv,d.q(18),d.q(12));
   if(r==2)d.r(x,y+h-3,c,4,k.ink);}}
 for(int r=0;r<rows;++r)d.LC(hx(r),6,nw_+4,y0+r*row+(h-d.q(12))/2,r%4?k.soft:k.ink);
 d.tri(6+nw_/2+2,y0+rows*row+3,7,true);d.tri(right+(chain?-2:4),hy+d.q(6),d.q(6),false);
 int ny=8+16*(d.z>1.7?26:25)+4,nh=d.q(16)+(d.z>1.7?2:0);d.r(sx,ny,nh,nh,k.ink);d.LC("S",sx,nh,ny+(nh-d.q(12))/2,k.bg);d.L(n==4?"1-4":"1-8",d.z>1.7?sx+nh+5:sx+nh+7,ny+(nh-d.q(12))/2,k.ink);
 if(chain){int px=right+22;d.r(px,7,sx-14-px,457,k.pan);d.L("Chain 00A",px+8,12,k.ink);d.LR("120",sx-20,12,k.ink);d.L("Phr",px+38,hy,k.soft);d.L("Tsp",px+104,hy,k.soft);static const int tt[8]={0,0,0,5,0,3,0,0xFB};
  for(int r=0;r<12;++r){int y=y0+r*row;d.LC(hx(r).substr(1),px+6,20,y+(h-d.q(12))/2,r%4?k.soft:k.ink);if(r>7){d.r(px+50,y+h/2-1,12,2,k.dim);d.r(px+116,y+h/2-1,12,2,k.dim);continue;}d.V(hx(ch15[r].p),px+38,y,h,k.ink);d.V(hx(tt[r]),px+104,y,h,tt[r]?k.ink:k.soft);}}
}
struct Ln{const char*sec;In*a,*b;};
void Inst16(Z16&d){auto&k=d.k;const Pal&p=d.p;int w=DESIGN_W;bool big=d.z>1.7;int sw=big?84:62,sx=w-sw-6,pw=sx-18;d.r(0,0,w,480,k.ink);rr(d,8,8,pw,464,9,k.bg);int hh=big?82:62;rr(d,16,14,pw-16,hh,6,k.ink);
 int bz=big?12:9;d.g("9A",28,14+(hh-5*bz)/2,k.bg,bz);int bx=28+d.gw("9A",bz)+18;d.L("Filter frequency",bx,14+(big?6:5),k.bg,18);d.L("Instrument 05    Track 3",bx,14+hh-d.q(12)-(big?8:7),k.bg);
 d.side(sx,sw);int ny=8+16*(big?26:25)+4,nh=d.q(16)+(big?2:0);rr(d,sx,ny,nh,nh,5,p.ink);d.LC("I",sx,nh,ny+(nh-d.q(12))/2,k.ink);
 static In none{0,0,-1,0};std::vector<Ln>v;auto pr=[&](int i,int j,int i2,int j2){v.push_back({0,&ins[i][j],i2<0?&none:&ins[i2][j2]});};
 if(!big){pr(2,0,2,1);pr(2,2,3,0);pr(3,1,3,2);}v.push_back({"Shape",0,0});pr(5,0,5,1);pr(5,2,6,0);pr(6,1,6,2);v.push_back({"Send",0,0});pr(7,0,7,1);pr(7,2,-1,0);
 int gx=24,gr=8+pw-14,top=14+hh+8,cw=(gr-gx+16)/2,fw=cw-16;double st=(458-top)/double(v.size());int h=int(st)-(big?5:4);
 for(size_t i=0;i<v.size();++i){int y=top+int(i*st);if(v[i].sec){d.L(v[i].sec,gx,y+(h-d.q(12))/2,k.ink);int a=gx+d.LW(v[i].sec)+12;d.r(a,y+h/2,gr-a,big?2:1,k.dim);continue;}
  for(int j=0;j<2;++j){In&q=*(j?v[i].b:v[i].a);if(!q.v)continue;int x=gx+j*cw;bool cur=&q==&ins[6][1];u kl=k.soft,kv=k.ink;if(cur){rr(d,x-6,y-1,fw+12,h+2,6,k.ink);kl=kv=k.bg;}bool bar=q.f>=0;int up=bar?3:0;
   d.L(q.n,x,y+(h-d.q(12))/2-up,kl);d.V(q.v,x+fw-d.VW(q.v),y-up,h,kv);if(bar){int m=(fw-d.VW(q.v)-12)/d.q(8);for(int s=0;s<m;++s)d.r(x+s*d.q(8),y+h-4-(big?1:0),d.q(6),big?5:4,s<(q.f*m+127)/255?kv:mix(k.bg,k.ink,cur?.7f:.16f));}}}
 d.tri(8+pw/2+12,461,7,true);for(int j=0;j<7;++j)d.r(8+pw/2-12-j,461+j,2*j+1,1,k.ink);
}
// only the text 1.5 times bigger, on the X1 grid: nothing measured, this one is the bad example
void SongT(Z16&d){d.chk=false;auto&k=d.k;double z=d.z;int w=640;d.r(0,0,w,480,k.bg);d.L("Song",8,8,k.ink,18);d.L("Sunset Drive",80,14,k.soft);
 int rx=w-107;for(int t=0;t<16;++t){int y=12+t*23;bool o=on(t);d.r(rx,y,105,21,o?d.tk(t):k.pan);u c=o?INK:k.soft;d.L(S(t+1),rx+5,y+1,c);d.L(N16[t],rx+27,y+1,c);d.LR(P16[t],rx+101,y+1,c);}
 for(int i=0;i<5;++i){d.r(rx+i*19,390,16,24,i==0?k.ink:k.pan);d.LC(SC[i],rx+i*19,16,393,i==0?k.bg:k.soft);}d.L("120 BPM",rx,438,k.ink,18);d.L("A edit   B back   Select help",8,457,k.soft);
 int x0=d.X+36;double cw=(d.R-12-x0)/8.;for(int t=0;t<8;++t){int x=x0+int(t*cw),c=50;d.r(x,42,c,18,t==CT?k.ink:k.bg);d.LC(S(t+1),x,c,42,t==CT?k.bg:k.ink);
  for(int r=0;r<16;++r){int y=d.Y+r*d.PY,h=d.H,q=song16(r,t);bool nw=r==0||song16(r-1,t)!=q,cur=r==4&&t==CT;if(q<0){d.r(x,y,c,h,k.pan);d.r(x+21,y+9,8,2,k.dim);continue;}u f=cur?k.ink:nw?d.tk(t):mix(d.tk(t),k.bg,.45f),kv=cur?k.bg:nw?INK:k.ink;d.r(x,y,c,h,f);d.L(S(t==7),x+1,y+3,mix(kv,f,.35f));d.V(hx(q),x+13,y,h,kv);}}
 for(int r=0;r<16;++r)d.LC(hx(r),d.X-4,30,d.Y+r*d.PY+1,r%4?k.soft:k.ink);(void)z;}
int main(int,char**a){string o=string(a[1])+"/";int bad=0;auto go=[&](const char*n,bool w,const Pal&p,int t,double z,auto f){set_design_width(w);Canvas c;Z16 d(c,p,n,t,z);f(d);bmp(o+"P16"+n+".bmp",c);{std::ofstream f2(o+"P16"+n+".txt");for(auto&x:d.out)f2<<x<<"\n";}if(d.bad)printf("%s: %d problems\n",n,d.bad);bad+=d.bad;};
 go("songM",0,::P[1],TI,1.5,[](Z16&d){Song16(d,8);});go("songL",0,::P[1],TI,2,[](Z16&d){Song16(d,4);});
 go("wideM",1,::P[1],TI,1.5,[](Z16&d){Song16(d,8);});go("wideL",1,::P[1],TI,2,[](Z16&d){Song16(d,8);});
 go("instM",0,Z[0],PO,1.5,Inst16);go("instL",0,Z[0],PO,2,Inst16);go("text",0,::P[1],TI,1.5,SongT);
 printf("total %d problems\n",bad);return bad?1:0;}
