// The Studio (simple, advanced), the mixer, the sampler and the sound browser in the six themes, square, X1.
// Every text is measured, as in fourteenth.cpp. The sound data is made up; the control names are the app's own.
#include "eighteen_lib.cpp"
#include <functional>
using Fn=std::function<double(double)>;
struct K19:S18{using S18::S18;int top,bot,TH;u c;
 void start(){const int a[6]={56,46,14,72,38,52},b[6]={462,450,466,404,456,450};top=a[th];bot=b[th];TH=th==TR?30:22;c=th==PO?k.ink:tk(CT);}
 u onc(){return th==PO?k.bg:INK;}                       // text on the accent
 u low(float f=.74f){return mix(th==PO?k.ink:tk(CT),k.bg,f);} // the accent, faded
 static string up_(string s){for(char&q:s)q=char(std::toupper((unsigned char)q));return s;}
 // one value in a row: the INSTRUMENT page's own cell. kind 0 number, 1 word, 2 button, 3 button that opens something
 void cell(int x,int y,int w,int h,const string&n,const string&s_,int f8,int kind,bool cur){int Rr=x+w,pad=0;u kl=k.soft,kv=k.ink;
  if(kind>1){if(cur){if(th==PO||th==TR)rr(*this,x,y,w,h,th==TR?h/2:5,k.ink);else r(x,y,w,h,c);}else if(th==TI)r(x,y,w,h,mix(c,k.bg,.35f));else if(th==DE)bev(*this,x,y,w,h,sh(k.bg,-.06f));else if(th==LI)ol(x,y,w,h,0,k.soft,k.bg);else if(th==FI)r(x,y,w,h,low(.6f));else if(th==PO)ol(x,y,w,h,5,k.ink,k.bg);else ol(x,y,w,h,h/2,k.soft,k.bg);
   u q=cur?(th==PO||th==TR?k.bg:INK):th==TI?INK:k.ink;int e=kind==3?14:0;tc(s_,x,w-e,y+(h-12)/2,q);if(e)chev(x+(w-e+tw(s_))/2+8,y+h/2-1,1,q);return;}
  int f=f8<0?0:w*f8/255;bool bar=f8>=0;
  if(th==TI){r(x,y,w,h,cur?k.ink:k.pan);if(bar)r(x,y,f,h,cur?c:mix(c,k.pan,.6f));pad=8;if(cur){kl=INK;kv=k.bg;}else kl=k.ink;}
  else if(th==DE){bev(*this,x,y,w,h,cur?k.ink:sh(k.bg,.25f),true);if(bar)r(x+6,y+h-5,(w-50)*f8/255,3,c);pad=8;if(cur){kl=mix(k.bg,k.ink,.15f);kv=k.bg;}}
  else if(th==FI){if(cur)r(x-4,y-1,w+4,h+2,c);if(bar){r(x,y+h-2,w-42,2,cur?mix(INK,c,.6f):k.pan);r(x,y+h-2,(w-42)*f8/255,2,cur?INK:c);}if(cur)kl=kv=INK;Rr-=4;}
  else if(th==PO){if(cur)rr(*this,x-4,y-1,w+4,h+2,5,k.ink);if(bar){int nb=(w-40)/8;for(int z=0;z<nb;++z)r(x+z*8,y+h-4,6,3,z<(f8*nb+127)/255?(cur?k.bg:k.ink):mix(k.bg,k.ink,cur?.7f:.16f));}if(cur)kl=kv=k.bg;Rr-=6;}
  else if(th==TR){rr(*this,x,y,w,h,h/2,cur?k.ink:k.pan);pad=10;Rr-=2;if(bar){int a=x+12,b_=x+w-42,mm=a+(b_-a)*f8/255;r(a,y+h-4,b_-a,1,cur?k.soft:k.dim);r(a,y+h-5,mm-a,3,c);}if(cur){kl=mix(k.bg,k.ink,.2f);kv=k.bg;}}
  else{if(cur)r(Rr-(kind?gw(up_(s_),2):gw(s_))-4,y,(kind?gw(up_(s_),2):gw(s_))+8,h,c),kv=INK;if(bar){r(x,y+h-1,w-46,2,k.pan);r(x,y+h-1,(w-46)*f8/255,2,c);}}
  int up=bar&&(th==PO||th==TR||th==DE||th==FI)?2:0;t(n,x+pad,y+(h-12)/2-up,kl);string s=th==LI&&kind?up_(s_):s_;
  if(kind){if(th==LI)g(s,Rr-gw(s,2),y+(h-10)/2,kv,2);else lr(s,Rr-(pad?8:2),y+(h-12)/2,kv);}else v(s,Rr-vw(s)-(th==LI?0:pad?6:2),y-(bar&&th==FI?1:0),h,kv);}
 // a row of names, one of them open
 void tabs(int y,std::vector<string>n,int cur,int x0=-1,int x1=-1){if(x0<0)x0=X;if(x1<0)x1=R;int tot=0;for(auto&s:n)tot+=tw(s);double gap=double(x1-x0-tot)/n.size(),x=x0;int h=22;if(gap>26&&th!=TR)gap=26;
  if(th==TR){double a=x0+(gap+tw(n[0]))/2;std::vector<double>cx;for(auto&s:n){cx.push_back(x+(gap+tw(s))/2);x+=gap+tw(s);}track(*this,{{a,y+7.},{cx.back(),y+7.}},3,k.dim);if(cur)track(*this,{{a,y+7.},{cx[cur],y+7.}},4,c);
   for(int i=0;i<int(n.size());++i){ad(*this,cx[i],y+7,i==cur?7:5,i==cur?k.ink:i<cur?c:k.dim);ad(*this,cx[i],y+7,i==cur?3.5:2.5,i==cur?c:k.bg);tc(n[i],int(cx[i])-60,120,y+17,i==cur?k.ink:k.soft);}return;}
  if(th==DE)r(x0,y+h-1,x1-x0,1,sh(k.bg,-.38f));if(th==LI||th==PO)r(x0,y+h-1,x1-x0,1,k.dim);if(th==FI)r(x0,y+h-1,x1-x0,1,k.pan);
  for(int i=0;i<int(n.size());++i){int w=int(gap+tw(n[i])),xx=int(x);bool a=i==cur;u q=a?k.ink:k.soft;
   if(th==TI){r(xx,y,w-3,h,a?c:k.pan);if(a)q=INK;tc(n[i],xx,w-3,y+5,q);}
   else if(th==FI){if(a){r(xx,y,w,h,low());r(xx,y,w,3,c);}tc(n[i],xx,w,y+6,q);}
   else if(th==PO){if(a){rr(*this,xx,y,w,h,5,k.ink);r(xx,y+h-5,w,5,k.ink);q=k.bg;}tc(n[i],xx,w,y+5,q);}
   else if(th==DE){bev(*this,xx,y+(a?0:3),w,h-(a?0:4),a?k.bg:sh(k.bg,-.1f));if(a){r(xx+1,y+h-1,w-2,1,k.bg);r(xx+1,y+1,w-2,3,c);}tc(n[i],xx,w,y+6,q);}
   else{tc(n[i],xx,w,y+4,q);if(a)r(xx+(w-tw(n[i]))/2,y+h-3,tw(n[i]),3,c);}
   x+=gap+tw(n[i]);}}
 void head(int y,const string&s,int x1){t(s,X+(th==TR?16:0),y+2,th==LI||th==FI?tt(CT):k.ink);int a=X+tw(s)+(th==TR?26:10);if(th==TR){track(*this,{{double(a),y+8.},{double(x1-2),y+8.}},3,c);ad(*this,X+5,y+8,5,c);ad(*this,X+5,y+8,2.5,k.bg);}else r(a,y+7,x1-a,th==FI||th==TI?3:1,th==FI||th==TI?c:k.dim);}
 void arc(int cx,int cy,double R0,double w,double f,u q){std::vector<Pt>p;for(int i=0;i<=40;++i){double a=(135+270*f*i/40)*3.14159265/180;p.push_back({cx+R0*std::cos(a),cy+R0*std::sin(a)});}track(*this,p,w,q);}
 Pt at(int cx,int cy,double R0,double f){double a=(135+270*f)*3.14159265/180;return{cx+R0*std::cos(a),cy+R0*std::sin(a)};}
 // one control. Every theme has its own: LINE a value over a thin line, TILES a tile that fills, FIELD a field with a level line,
 // POCKET a ring of LCD segments, DESKTOP a real knob, TRANSIT a loop line with one stop
 void knob(int x,int y,int w,int h,const string&n,const string&s,int f8,bool cur,bool big){double f=f8/255.;bool word=s.size()>2;
  auto val=[&](int cx,int cy,u q){if(word)lc(s,cx-40,80,cy-6,q);else v(s,cx-vw(s)/2,cy-9,18,q);};
  if(th==LI){int z=big?6:3,vh=5*z;if(cur&&!big)r(x-4,y-3,w+4,h-4,low(.78f));t(n,x,y,cur?k.ink:k.soft);int vy=y+(big?26:17);if(cur)r(x-4,vy-4,gw(s,word?2:z)+8,(word?10:vh)+8,c);g(s,x,vy+(word&&!cur?2:0),cur?INK:k.ink,word?2:z);int ly=big?vy+vh+16:vy+8,lx=big?x:x+58,lw_=big?w-12:w-70;r(lx,ly,lw_,1,k.dim);r(lx,ly-1,int(lw_*f),3,c);r(lx+int(lw_*f)-1,ly-6,3,13,k.ink);return;}
  if(th==TI){u q=cur?k.ink:k.pan,e=cur?c:mix(c,k.pan,.6f);r(x,y,w,h,q);if(big)r(x,y+h-int(h*f),w,int(h*f),e);else r(x,y,int(w*f),h,e);u a=cur?INK:k.ink;if(big){t(n,x+10,y+10,a);if(!word)g(s,x+10,y+h-36,a,5);}else{t(n,x+8,y+7,a);if(word)l(s,x+8,y+h-19,a);else m(s,x+8,y+h-23,a);}return;}
  if(th==FI){r(x,y,w,h,cur?c:low());r(x,y,w,big?5:3,cur?mix(INK,c,.6f):low(.5f));r(x,y,int(w*f),big?5:3,cur?INK:c);u a=cur?INK:k.ink;if(big){t(n,x+10,y+14,a);g(s,x+10,y+h-46,a,7);}else{t(n,x+8,y+9,cur?INK:k.soft);if(word)l(s,x+8,y+h-19,a);else m(s,x+8,y+h-23,a);}return;}
  int R0=big?std::min(th==DE?38:46,(h-(th==DE?46:24))/2):std::min(20,h/2-3),cx=big?x+w/2:x+R0+4,cy=y+R0+1;
  if(th==PO){int N=big?15:11;if(cur){if(big)rr(*this,x,y-4,w,h+4,8,k.ink);else rr(*this,x-2,y-2,w-2,h,8,k.ink);}u on_=cur?k.bg:k.ink,off=mix(k.bg,k.ink,cur?.72f:.16f);for(int i=0;i<N;++i){double q=(i+.0)/(N-1);Pt a=at(cx,cy,R0-1.5,q),b_=at(cx,cy,R0-(big?10:5),q);track(*this,{a,b_},big?5:3.6,i<int(f*N+.5)?on_:off);}if(big){val(cx,cy,on_);tc(n,x,w,y+h-15,on_);}else{t(n,cx+R0+10,cy-16,on_);v(s,cx+R0+10,cy-1,18,on_);}return;}
  if(th==DE){for(int i=0;i<11;++i){Pt a=at(cx,cy,R0-1,i/10.);ad(*this,a.x,a.y,big?2.6:1.9,i<=int(f*10+.5)?mix(c,k.ink,.12f):sh(k.bg,-.18f));}double q=R0-(big?8:6);u cap_=cur?mix(k.ink,c,.12f):sh(k.bg,-.12f);ad(*this,cx+1.5,cy+2.5,q,sh(k.bg,-.28f));ad(*this,cx,cy,q,sh(cap_,-.35f));for(int i=0;i<8;++i)ad(*this,cx-i*.25,cy-1-i*.35,q-1.2-i*.5,sh(cap_,cur?.03f*i:-.06f+.05f*i));Pt a=at(cx,cy,q-3,f),b_=at(cx,cy,q*.35,f);track(*this,{b_,a},big?4:3,cur?c:k.ink);
   if(big){tc(n,x,w,y+h-15,k.ink);}else t(n,cx+R0+8,y+4,k.ink);int bw=word?std::max(44,lw(s)+12):34,bx=big?cx-bw/2:cx+R0+8,by=big?y+h-39:y+21;bev(*this,bx,by,bw,20,cur?k.ink:sh(k.bg,.25f),true);if(word)lc(s,bx,bw,by+4,cur?k.bg:k.ink);else m(s,bx+5,by+1,cur?k.bg:k.ink);return;}
  arc(cx,cy,R0-4,big?4:3,1,k.dim);if(f>0)arc(cx,cy,R0-4,big?7:5,f,c);Pt a=at(cx,cy,R0-4,f);ad(*this,a.x,a.y,big?7:5,cur?k.ink:c);ad(*this,a.x,a.y,big?3.5:2.5,cur?c:k.bg);if(big){if(cur)rr(*this,cx-17,cy-11,34,22,10,k.ink);val(cx,cy,cur?k.bg:k.ink);tc(n,x,w,y+h-15,k.ink);return;}
  int lx=cx+R0+12;t(n,lx,cy-17,k.ink);if(cur)rr(*this,lx-6,cy-3,vw(s)+12,21,10,k.ink);v(s,lx,cy-1,18,cur?k.bg:k.ink);}
 // an on / off control: the same place as a knob, drawn as a switch
 void swit(int x,int y,int w,int h,const string&n,bool o){string s=o?"On":"Off";int cy=y+h/2,ox=x+(th==PO||th==TR?6:th==DE?6:0);
  if(th==LI){t(n,x,y,k.soft);g(o?"ON":"OFF",x,y+19,o?k.ink:k.soft,2);r(x+58,y+24,30,1,k.dim);r(x+(o?79:58),y+20,9,9,o?c:k.dim);return;}
  if(th==TI||th==FI){r(x,y,w,h,th==TI?k.pan:low());if(th==FI)r(x,y,w,3,o?c:low(.5f));t(n,x+8,y+(th==FI?9:7),th==FI?k.soft:k.ink);l(s,x+8,y+h-19,o?k.ink:k.soft);r(x+w-38,y+h-20,30,12,th==TI?k.bg:low(.5f));r(x+w-(o?23:38),y+h-20,15,12,o?c:k.dim);return;}
  int bw=36,bh=20;if(th==PO){rr(*this,ox,cy-10,bw,bh,5,o?k.ink:mix(k.bg,k.ink,.3f));rr(*this,ox+2,cy-8,bw-4,bh-4,4,k.bg);rr(*this,ox+(o?18:4),cy-6,14,12,3,o?k.ink:mix(k.bg,k.ink,.45f));}
  else if(th==DE){bev(*this,ox,cy-10,bw,bh,o?mix(c,k.ink,.1f):sh(k.bg,-.18f),true);bev(*this,ox+(o?19:2),cy-8,15,16,sh(k.bg,.3f));}
  else{track(*this,{{ox+6.,double(cy)},{ox+30.,double(cy)}},o?5:3,o?c:k.dim);ad(*this,o?ox+30:ox+6,cy,7,o?c:k.dim);ad(*this,o?ox+30:ox+6,cy,3.5,k.bg);}
  t(n,x+56,cy-13,k.ink);t(s,x+56,cy+2,k.soft);}
 // a picture of a curve, 0..1 upward; mid: it swings around the middle (a wave). st: where the stops are
 void plot(int x,int y,int w,int h,Fn f,bool mid,std::vector<double>st,const string&name){
  if(th==LI){r(x,mid?y+h/2:y+h-1,w,1,k.dim);}else if(th==TI)r(x,y,w,h,k.pan);else if(th==FI)r(x,y,w,h,low(.86f));else if(th==DE){u q=sh(p.bg,-.5f);bev(*this,x,y,w,h,q,true);for(int i=1;i<8;++i)r(x+w*i/8,y+2,1,h-4,sh(q,.1f));for(int i=1;i<4;++i)r(x+2,y+h*i/4,w-4,1,sh(q,.1f));}else if(th==TR){rr(*this,x,y,w,h,8,k.pan);if(mid)r(x+8,y+h/2,w-16,1,k.dim);}
  int nh=name.size()?18:0;if(nh)t(name,x+(th==LI?0:8),y+(th==LI?0:5),th==DE?0xFFF3EBDC:k.soft);int px_=th==LI||th==PO?0:th==TI?4:th==FI?0:8,x0=x+px_,ww=w-2*px_,y0=y+4+nh,hh=h-8-nh;if(th==LI||th==PO)y0=y+nh,hh=h-nh-1;if(th==FI)hh=h-nh-4;auto Yv=[&](double q){return y0+(1-std::max(0.,std::min(1.,q)))*(hh-1);};
  if(th==TI||th==PO){int pi=th==TI?6:7,cw=pi-(th==TI?1:2),n=ww/pi;for(int i=0;i<n;++i){double q=f((i+.5)/n),a=Yv(q),b_=mid?Yv(.5):y0+hh;if(a>b_)std::swap(a,b_);if(th==TI)r(x0+i*pi,int(a),cw,std::max(2,int(b_-a)),c);else for(int j=0;j<hh/pi;++j){int yy=y0+hh-(j+1)*pi;bool o=yy+pi/2>=a-3&&yy+pi/2<=b_+(mid?3:0);r(x0+i*pi,yy,cw,cw,o?k.ink:mix(k.bg,k.ink,.13f));}}return;}
  if(th==FI){int pv=-1;for(int i=0;i<ww;++i){int a=int(Yv(f(double(i)/ww))),b_=int(mid?Yv(.5):y0+hh);if(pv<0)pv=a;int l0=std::min(a,b_),l1=std::max(a,b_);r(x0+i,l0,1,std::max(1,l1-l0),low(.45f));int m0=std::min(a,pv),m1=std::max(a,pv);r(x0+i,m0,1,m1-m0+3,c);pv=a;}return;}
  std::vector<Pt>q;int n=ww/3;for(int i=0;i<=n;++i)q.push_back({x0+double(i)*ww/n,Yv(f(std::min(.9999,double(i)/n)))});track(*this,q,th==LI?2:th==DE?2.4:4,c);if(th==TR)for(double s:st){double xx=x0+s*ww,yy=Yv(f(std::min(.9999,s)));ad(*this,xx,yy,5.5,c);ad(*this,xx,yy,3,k.bg);}else if(th==LI)for(double s:st)r(int(x0+s*ww)-2,int(Yv(f(std::min(.9999,s))))-2,5,5,k.ink);else for(double s:st)ad(*this,x0+s*ww,Yv(f(std::min(.9999,s))),3.5,0xFFF3EBDC);}
 void level(int x,int y,int w,double f){int h=8;if(th==PO||th==TI){int n=w/8;for(int i=0;i<n;++i)r(x+i*8,y,6,h,i<n*f?c:th==PO?mix(k.bg,k.ink,.16f):k.pan);}else if(th==TR){track(*this,{{x+3.,y+4.},{x+w-3.,y+4.}},2,k.dim);track(*this,{{x+3.,y+4.},{x+3+(w-6)*f,y+4.}},6,c);}else if(th==LI){r(x,y+4,w,1,k.dim);r(x,y+3,int(w*f),3,c);}else if(th==DE){bev(*this,x,y-1,w,h+2,sh(k.bg,-.08f),true);r(x+2,y+1,int((w-4)*f),h-2,c);}else{r(x,y,w,h,k.pan);r(x,y,int(w*f),h,c);}}
 // the scroll tab, pointing down
 void down(const string&s,int x,int y,int w){u f=c,q=onc();if(th==PO||th==TR)rr(*this,x,y,w,18,6,f);else if(th==DE)bev(*this,x,y,w,18,f);else r(x,y,w,18,f);int n=tw(s),x0=x+(w-n-15)/2;t(s,x0,y+3,q);for(int j=0;j<5;++j)for(int e=-1;e<2;e+=2)r(x0+n+9+e*(4-j),y+6+j,2,2,q);}
 void next(const string&s,int y){int w=tw(s)+24;S18::tab(1,th==LI?up_(s):s,R-w,y,w,th==PO?k.bg:c);}
 void star(double cx,double cy,double Rr,u q){for(int j=-8;j<9;++j)for(int i=-8;i<9;++i){double a=std::atan2(double(i),double(-j)),z=std::fmod(a+6.2831853*2,1.2566371);z=std::min(z,1.2566371-z);double e=.42,A=.6283185,lim=Rr*e*std::sin(A)/(std::sin(z)*(1-e*std::cos(A))+e*std::sin(A)*std::cos(z));::px(*this,int(cx)+i,int(cy)+j,lim-std::hypot(i,j)+.5,q);}}
};
double envl(double t){return t<.08?t/.08:t<.34?1-(t-.08)/.26*.45:t<.7?.55:.55*(1-(t-.7)/.3);}
void topRow(K19&d,int y,const char*b){int w=d.R-d.X,g=d.th==LI?16:8,a=int(w*.33),e=int(w*.23);d.cell(d.X,y,a-g,22,"Model","OB POLY",-1,1,false);d.cell(d.X+a,y,w-a-e-g,22,"Preset","WARM BRASS",-1,1,false);d.cell(d.R-e,y,e,22,"",b,-1,3,false);}
void Simple(K19&d){BIG="9A";WHAT="Cutoff";TI15[3]="Studio 03";frame(d,3,"OB POLY","");d.start();int th=d.th,y=d.top,rh=th==PO?21:24,ex=th==DE?34:0,kh=std::min(th==LI?92:122,d.bot-y-2*(d.TH+6)-86-ex-5*rh),W0=d.R-d.X;
 int slack=std::max(0,d.bot-y-2*(d.TH+6)-86-ex-5*rh-kh)/4;
 if(th==DE)window(d,118,10,DESIGN_W-126,d.top+d.TH+6+30+22+kh+8-10,"Studio 03 - OB POLY",true);
 if(th==LI){int nw=d.tw("Drumlab")+24;d.tabs(y,{"Synth","FX","Master","Punch","Record"},0,d.X,d.R-nw-8);d.next("Drumlab",y+1);}else d.tabs(y,{"Synth","FX","Master","Punch","Record","Drumlab","Sources","Harmony"},0);y+=d.TH+6+slack;topRow(d,y,"Advanced");y+=30+slack;
 d.head(y,"Macros",d.R-d.tw("Osc")-(th==TR?40:34));d.next("Osc",y-1);y+=24;int g=th==LI?20:12,w=(W0-2*g)/3;const char*n[3]={"Cutoff","Resonance","Env amount"},*vv[3]={"9A","40","6C"};int f[3]={0x9A,0x40,0x6C};for(int i=0;i<3;++i)d.knob(d.X+i*(w+g),y,w,kh,n[i],vv[i],f[i],i==0,true);
 y+=kh+8+slack;if(th==DE){window(d,118,y+4,DESIGN_W-126,466-y-4,"Shared by every synth and sample",false);y+=34;}
 d.tabs(y,{"Filter","Amp","Mods","Rack"},1);y+=d.TH+6;const char*r1[5]={"Attack","Decay","Sustain","Release","Volume"},*v1[5]={"08","50","8C","60","F0"},*r2[5]={"Pan","Root","Detune","Reverb","Delay"},*v2[5]={"80","C-4","80","28","10"};int f1[5]={8,0x50,0x8C,0x60,0xF0},f2_[5]={128,-1,128,0x28,0x10};
 int cw=int(W0*.29),cg=th==LI?14:8;for(int i=0;i<5;++i){d.cell(d.X,y+i*rh,cw-cg,rh-3,r1[i],v1[i],f1[i],0,false);d.cell(d.X+cw,y+i*rh,cw-cg,rh-3,r2[i],v2[i],f2_[i],0,false);}
 d.plot(d.X+2*cw+4,y,W0-2*cw-4,5*rh-5,envl,false,{.08,.34,.7},"");y+=5*rh+4;
 y=std::min(y+slack,d.bot-14);d.t("A / B",d.X,y,d.k.soft);d.t("Out",d.X+(th==LI?76:62),y,d.k.soft);int cx=d.R-d.tw("CPU 3%");d.t("CPU 3%",cx,y,d.k.soft);d.level(d.X+(th==LI?120:96),y+2,cx-d.X-(th==LI?136:112),.62);}
void Advanced(K19&d){BIG="C8";WHAT="Osc 1 level";TI15[3]="Studio 03";frame(d,3,"OB POLY","2 / 8");d.start();int th=d.th,y=d.top,W0=d.R-d.X;if(th==DE)window(d,118,10,DESIGN_W-126,456,"Studio 03 - OB POLY - every control",true);
 topRow(d,y,"Simple");y+=30;d.tabs(y,{"Macros","Osc 1","Osc 2","Filter","Env","LFO","Output","Cost"},1);y+=d.TH+8;int g=th==LI?20:10,kh=std::min(56,(d.bot-y-(th==PO?92:74))/4),ph_=d.bot-y-4*kh-10;
 auto saw=[](double t){double q=std::fmod(t*3,1.);return .92-.84*q;};auto pul=[](double t){return std::fmod(t*4,1.)<.36?.9:.1;};
 d.plot(d.X,y,(W0-g)/2,ph_,saw,true,{},"Osc 1: saw");d.plot(d.X+(W0+g)/2,y,(W0-g)/2,ph_,pul,true,{},"Osc 2: pulse");y+=ph_+12;
 struct C_{const char*n,*v;int f;};static const C_ q[12]={{"Osc 1 level","C8",0xC8},{"Osc 2 level","A0",0xA0},{"Osc 2 detune","0C",0x0C},{"Osc 1 saw","On",255},{"Osc 1 pulse","Off",0},{"Pulse width","5C",0x5C},{"Osc 2 saw","Off",0},{"Osc 2 pulse","On",255},{"PW offset","10",0x10},{"Sync","Off",0},{"Cross mod","00",0},{"Noise","18",0x18}};
 int w=(W0-2*g)/3;for(int i=0;i<12;++i){string s=q[i].v;if(s.size()<3&&!(s[0]=='O'))d.knob(d.X+i%3*(w+g),y+i/3*kh,w,kh-5,q[i].n,s,q[i].f,i==0,false);else d.swit(d.X+i%3*(w+g),y+i/3*kh,w,kh-5,q[i].n,s=="On");}}
const int VL[8]={0xD0,0xC4,0x9A,0x88,0x70,0x8C,0xA4,0x60};
void Mixer(K19&d){BIG="9A";WHAT="Volume";TI15[4]="Mixer";frame(d,4,"Sunset Drive","1-8");d.start();int th=d.th,y=d.top,ex=th==DE?20:th==LI?4:0,bh=22+50+22,fh=d.bot-y-22-54-bh-ex-4;if(th==DE)window(d,118,10,DESIGN_W-126,y+22+fh+62-10,"Mixer - Sunset Drive",true);
 int mw=48,tw_=34,x0=d.X,cw=(d.R-x0-mw-tw_-6)/8;
 auto strip_=[&](int x,int w,int t_,int f8,double l,double r_,const string&nm,const string&num){bool ms=t_<0,cur=t_==CT;u q=ms?(th==PO?d.k.ink:d.k.soft):th==PO?d.k.ink:d.tk(t_);int fy=y+22,b_=fy+fh,h=int(fh*f8/255.),lm=int(fh*l),rm=int(fh*r_);
  // the number
  if(th==LI){d.g(num,x+(w-d.gw(num,ms?2:3))/2,y+(ms?3:0),ms?d.k.ink:d.tt(t_),ms?2:3);d.r(x,y+18,w,ms?1:3,q);}else if(th==TI){if(cur)d.r(x,y,w,17,d.k.ink);d.tc(num,x,w,y+3,cur?d.k.bg:d.k.ink);}else if(th==FI){d.r(x,y,w,4,q);d.tc(num,x,w,y+7,d.k.ink);}else if(th==PO){if(cur)rr(d,x,y,w,16,4,d.k.ink);d.tc(num,x,w,y+2,cur?d.k.bg:d.k.ink);}else if(th==DE){bev(d,x,y,w,18,ms?sh(d.k.bg,-.08f):q,cur);d.tc(num,x,w,y+3,ms?d.k.ink:INK);}else if(ms)d.tc(num,x,w,y+3,d.k.ink);else{ad(d,x+w/2,y+9,9,q);d.lc(num,x+w/2-10,21,y+3,INK);}
  // level and volume
  int c_=x+w/2;if(th==LI){d.r(c_-9,fy,1,fh,d.k.dim);d.r(c_-10,b_-h,3,h,q);d.r(c_-17,b_-h,17,3,d.k.ink);d.r(c_+4,b_-lm,4,lm,mix(q,d.k.bg,.25f));d.r(c_+10,b_-rm,4,rm,mix(q,d.k.bg,.25f));}
  else if(th==TI){d.r(x,fy,w,fh,d.k.pan);d.r(x,b_-h,w,h,mix(q,d.k.bg,.45f));d.r(x+6,b_-lm,(w-14)/2,lm,q);d.r(x+8+(w-14)/2,b_-rm,(w-14)/2,rm,q);d.r(x,b_-h,w,3,d.k.ink);}
  else if(th==FI){d.r(x,fy,w,fh,mix(q,d.k.bg,.84f));d.r(x,b_-h,w,h,mix(q,d.k.bg,.6f));d.r(x,b_-lm,w/2-1,lm,q);d.r(x+w/2+1,b_-rm,w-w/2-1,rm,q);d.r(x,b_-h,w,4,d.k.ink);}
  else if(th==PO){int n=fh/8;for(int j=0;j<n;++j){int yy=b_-(j+1)*8+2;d.r(x+2,yy,w-22,6,j<n*f8/255?q:mix(d.k.bg,d.k.ink,.14f));d.r(x+w-17,yy,7,6,j<n*l?d.k.soft:mix(d.k.bg,d.k.ink,.14f));d.r(x+w-8,yy,7,6,j<n*r_?d.k.soft:mix(d.k.bg,d.k.ink,.14f));}}
  else if(th==DE){bev(d,c_-13,fy,6,fh,sh(d.k.bg,-.45f),true);int kx=c_-21,ky=std::min(b_-20,std::max(fy,b_-h-10));d.r(kx+2,ky+3,22,20,sh(d.k.bg,-.3f));bev(d,kx,ky,22,20,cur?d.k.ink:sh(d.k.bg,-.05f));d.r(kx+3,ky+9,16,3,q);bev(d,c_+5,fy,15,fh,sh(d.p.bg,-.5f),true);for(int j=0;j<(fh-4)/5;++j){int yy=b_-3-(j+1)*5+1;double z=double(j)/((fh-4)/5);if(z<l)d.r(c_+7,yy,5,4,ms?0xFFF3EBDC:q);if(z<r_)d.r(c_+13,yy,5,4,ms?0xFFF3EBDC:q);}}
  else{double xl=c_-8,yh=b_-6-(fh-14)*f8/255.;track(d,{{xl,fy+4.},{xl,b_-4.}},2,d.k.dim);track(d,{{xl,yh},{xl,b_-4.}},6,q);ad(d,xl,yh,9,cur?d.k.ink:q);ad(d,xl,yh,5,cur?q:d.k.bg);if(lm>4)track(d,{{c_+8.,b_-double(lm)},{c_+8.,b_-3.}},4,mix(q,d.k.bg,.35f));if(rm>4)track(d,{{c_+15.,b_-double(rm)},{c_+15.,b_-3.}},4,mix(q,d.k.bg,.35f));}
  int ty=b_+6;bool all=th!=LI||cur||ms;if(all)d.tc(nm,x-4,w+8,ty,d.k.soft);string s=hx(f8);if(cur){int bw=d.vw(s)+12;if(th==PO||th==TR)rr(d,c_-bw/2,ty+15,bw,20,th==TR?10:4,d.k.ink);else if(th==DE)bev(d,c_-bw/2,ty+15,bw,20,d.k.ink,true);else d.r(c_-bw/2,ty+15,bw,20,th==TI?d.k.ink:d.c);}d.v(s,c_-d.vw(s)/2,ty+16,18,cur?(th==LI||th==FI?INK:d.k.bg):d.k.ink);
  char z[16];double db=20*std::log10(f8/255.);std::snprintf(z,16,"%.1f",db);if(th!=LI)d.tc(f8==255?"0 dB":z,x-4,w+8,ty+37,d.k.soft);else if(all)d.tc(f8==255?"0DB":z,x-4,w+8,ty+38,d.k.soft);};
 int gap=th==LI||th==TR?6:th==FI?3:6;for(int t=0;t<8;++t){double l=on(t)?VL[t]/255.*(.5+.06*(t*5%7)):0.;strip_(x0+t*cw,cw-gap,t,VL[t],l,l*.93,N16[t],S(t+1));}
 int ex_=x0+8*cw;d.tab(1,"9",ex_,y-(th==FI?0:1),28,d.tk(8));for(int i=0;i<4;++i)d.r(ex_+i*7,y+22+int(fh*.25),7,fh-int(fh*.25),mix(d.tk(8),d.k.bg,.35f+.18f*i));
 strip_(d.R-mw,mw,-1,255,.7,.64,"MIX",th==LI?"ALL":"All");
 y+=22+fh+58;if(th==DE){y+=12;window(d,118,y,DESIGN_W-126,466-y,"Master",false);y+=30;}else{d.head(y,"Master",d.R);y+=22;}
 int g=th==LI?16:8,w=(d.R-d.X+g)/3;struct Q_{const char*n,*v;int f,k;};static const Q_ q[6]={{"Reverb","40",0x40,0},{"Delay","2C",0x2C,0},{"EQ","01",-1,0},{"OTT","20",0x20,0},{"Limiter","40",0x40,0},{"Mix","FF",255,0}};for(int i=0;i<6;++i)d.cell(d.X+i%3*w,y+i/3*25,w-g,21,q[i].n,q[i].v,q[i].f,q[i].k,false);y+=52;
 d.t("Loudest -3.1 dB",d.X,y,d.k.soft);d.tr("Room left 3.1 dB",d.R,y,d.k.soft);}
double amp(double t){static const double hit[9]={0,.125,.25,.312,.5,.625,.75,.812,.906},a[9]={.95,.42,.82,.35,.9,.4,.86,.5,.62},dk[9]={9,22,13,26,9,22,13,20,16};int i=8;while(t<hit[i])--i;double z=t-hit[i];return a[i]*std::exp(-z*dk[i])*(.72+.28*std::sin(t*913)*std::sin(t*377+2))+.02;}
void Sampler(K19&d){BIG="02";WHAT="Slice";TI15[3]="Sampler";frame(d,3,"BREAK 01","");d.start();int th=d.th,y=d.top,W0=d.R-d.X;if(th==DE)window(d,118,10,DESIGN_W-126,456,"Sampler - BREAK 01",true);
 d.tabs(y,{"Slice","Edit","FX","File"},0);y+=d.TH+8;int rh=th==PO?24:26,wh=d.bot-y-22-5*rh-8,x=d.X,cy;static const double hit[10]={0,.125,.25,.312,.5,.625,.75,.812,.906,1};int s0=2;u c=d.c;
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
 struct Q_{const char*n,*v;int f,k;};const Q_ q[15]={{"Slice","02",-1,0},{"Start",th==LI?"0.500":"0.500 s",-1,1},{"Length",th==LI?"0.125":"0.125 s",-1,1},{"Mode","Transient",-1,1},{"Type","Drums",-1,1},{"Sens","40",0x40,0},{"Pitch","00",128,0},{"Pan","80",128,0},{"Audition","On",-1,1},{"","Add mark",-1,2},{"","Remove mark",-1,2},{"","Clear marks",-1,2},{"","Find hits",-1,2},{"","To phrase",-1,2},{"",th==LI?"To inst":"To instrument",-1,2}};
 int g=th==LI?10:8,w=(W0+g)/3;for(int i=0;i<15;++i)d.cell(x+i%3*w,y+i/3*rh,w-g,rh-4,q[i].n,q[i].v,q[i].f,q[i].k,i==0);}
void Sounds(K19&d){BIG="04";WHAT="WARM BRASS";TI15[3]="Sounds";frame(d,3,"for Instrument 03","1-11");d.start();int th=d.th,y=d.top,W0=d.R-d.X,lh=th==PO?58:84,ex=th==DE?34:0;
 int ly=y+d.TH+10,rh=th==PO?20:th==DE?22:25,rows=11,lb=ly+rows*rh;if(th==DE)window(d,118,10,DESIGN_W-126,lb+30-10,"Sounds - for Instrument 03",true);
 d.tabs(y,{"All","Factory","Yours","Stars"},0);
 static const char*cat[11]={"All","Bass","Bell","Brass","Choir","Drums","Keys","Lead","Pad","Pluck","Strings"};static const char*nm[11]={"SOFT TINE","GLASS KEYS","SLOW HORN","WARM BRASS","BRIGHT STAB","OLD CHOIR","ACID LINE","RUBBER BASS","NIGHT PAD","MY LEAD 2","THIN STRINGS"},*sy[11]={"E.PIANO","DX7","OB POLY","OB POLY","OB POLY","FORMANT CHOIR","OPEN303","REESE BASS","PADSYNTH","PLAITS","DCO POLY"};static const bool st[11]={0,1,0,1,0,0,1,0,0,1,0},mine[11]={0,0,0,0,0,0,0,0,0,1,0};
 int cw=86,lx=d.X+cw+14,lr_=d.R;u c=d.c;d.r(lx-9,ly,1,rows*rh-4,d.k.dim);
 for(int i=0;i<11;++i){int yy=ly+i*rh,h=rh-3;bool a=i==0;int ty=yy+(h-12)/2;if(a){if(th==TI)d.r(d.X,yy,cw,h,mix(c,d.k.bg,.45f));else if(th==FI)d.r(d.X,yy,cw,h,d.low(.6f));else if(th==PO)rr(d,d.X,yy,cw,h,5,mix(d.k.bg,d.k.ink,.18f));else if(th==DE)bev(d,d.X,yy,cw,h,mix(c,d.k.bg,.4f),true);else if(th==TR)rr(d,d.X,yy,cw,h,h/2,mix(c,d.k.bg,.6f));else d.r(d.X,yy+h-1,d.tw("All"),2,c);}
  d.t(cat[i],d.X+(th==LI?0:8),ty,a?d.k.ink:d.k.soft);
  bool cur=i==3;u q=cur?(th==LI||th==FI?INK:d.k.bg):d.k.ink,q2=cur?mix(q,th==LI||th==FI?c:d.k.ink,.25f):d.k.soft;int rw=lr_-lx;if(cur){if(th==PO||th==TR)rr(d,lx,yy,rw,h,th==TR?h/2:5,d.k.ink);else if(th==DE)bev(d,lx,yy,rw,h,d.k.ink,true);else d.r(lx,yy,rw,h,th==TI?d.k.ink:c);}else if(th==TI)d.r(lx,yy,rw,h,d.k.pan);
  if(st[i])d.star(lx+15,yy+h/2,6.5,cur?(th==TI||th==DE||th==TR?c:q):th==PO?d.k.ink:c);d.t(nm[i],lx+30,ty,q);d.t(sy[i],lx+30+int(rw*.42),ty,q2);if(mine[i])d.tr("yours",lr_-10,ty,q2);}
 y=lb+4;d.down("12",d.R-54,y,54);d.t("1-11 of 248",lx+30,y+3,d.k.soft);y+=26;
 if(th==DE){window(d,118,y+2,DESIGN_W-126,466-y-2,"Listen",false);y+=32;}
 int ph_=d.bot-y,pw=int(W0*.46);if(ph_>100)ph_=100;d.plot(d.X,y,pw,ph_,[](double t){double e=t<.1?t/.1:std::exp(-(t-.1)*1.7);return .5+.46*e*(.65*std::sin(t*62)+.35*std::sin(t*131));},true,{},"");int tx=d.X+pw+16,sp=std::min(24,(ph_-12)/2);d.t("WARM BRASS",tx,y,d.k.ink);d.t(th==LI?"HOLD L: LISTEN":"Hold L to listen",tx,y+sp,d.k.soft);d.t(th==LI?"A: LOAD   R: STAR":"A loads it, R stars it",tx,y+2*sp,d.k.soft);(void)lh;(void)ex;}
int main(int,char**a){string o=string(a[1])+"/";int bad=0;const Pal p6[6]={::P[0],::P[1],::P[2],Z[0],Q[2],Z[1]};set_design_width(false);
 struct F_{const char*n;void(*f)(K19&);};const F_ f[5]={{"simple",Simple},{"adv",Advanced},{"mixer",Mixer},{"sampler",Sampler},{"sounds",Sounds}};
 for(auto&s:f)for(int t=0;t<6;++t){Canvas c;string nm=string(s.n)+S(t);K19 d(c,p6[t],nm.c_str(),t);s.f(d);bmp(o+"P19"+nm+".bmp",c);if(d.bad)printf("%s: %d problems\n",nm.c_str(),d.bad);bad+=d.bad;}
 printf("total %d problems\n",bad);return bad?1:0;}
