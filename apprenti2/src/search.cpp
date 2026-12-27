#include "search.h"
#include <cmath>
void TT::resize(size_t mb){n=mb*1024*1024/sizeof(E);t.reset(new E[n]);clear();}
void TT::clear(){for(size_t i=0;i<n;i++){t[i].k.store(0,std::memory_order_relaxed);t[i].d.store(0,std::memory_order_relaxed);}age=0;}
// données : coup16 | score16 | éval16 | profondeur8 | borne2+âge6
static inline U64 pack(Move m,int s,int e,int d,int b){return (U64)m|((U64)(uint16_t)(int16_t)s<<16)|((U64)(uint16_t)(int16_t)e<<32)|((U64)(uint8_t)d<<48)|((U64)(uint8_t)b<<56);}
void TT::put(U64 key,Move m,int s,int ev,int dep,int bound){E&e=t[(size_t)(((unsigned __int128)key*n)>>64)];U64 d=e.d.load(std::memory_order_relaxed),k=e.k.load(std::memory_order_relaxed)^d;
  if(k==key){if(!m)m=(Move)d;if(bound!=3&&(int)(uint8_t)(d>>48)>dep+4&&(uint8_t)(d>>58)==(age&63))return;}
  U64 nd=pack(m,s,ev,std::max(dep,0),bound|((age&63)<<2));e.d.store(nd,std::memory_order_relaxed);e.k.store(key^nd,std::memory_order_relaxed);}
enum{UPPER=1,LOWER=2,EXACT=3};
static float envf(const char*k,float d){const char*e=getenv(k);return e?atof(e):d;}
float T_SAC=envf("T_SAC",0.25f),T_CRA=envf("T_CRA",0.6f),T_BON=envf("T_BON",5.f),T_MAR=envf("T_MAR",0.05f);
static int LMR[64][64];static bool lmr_init=[]{for(int d=1;d<64;d++)for(int m=1;m<64;m++)LMR[d][m]=(int)(0.8+std::log(d)*std::log(m)/2.25);return true;}();
static const int PV[7]={100,320,330,500,950,0,0};
int Searcher::eval(const Pos&p){
  int v=nn.net?nn.value(p):hce(p);
  if(audace&&T_BON>0&&nn.net&&std::abs(v)<1500){                      // l'audace vient du réseau, pas d'une règle écrite à la main
    float a=T_SAC*nn.sacrifice(p,root_side)+T_CRA*nn.craque(p,root_side),w=1.f/(1.f+std::exp(-v/VSCALE));int b=(int)(T_BON*audace*a*4*w*(1-w));v+=p.stm==root_side?b:-b;}
  if(noise)v+=(int)(((p.hash^noise_seed)*0x9E3779B97F4A7C15ULL>>40)%(2*noise+1))-noise;
  v=v*(200-p.half)/200;return std::max(-MATE+1000,std::min(MATE-1000,v));}
bool Searcher::rep(const Pos&p)const{int n=hist.size(),l=std::min<int>(p.half,n-1);for(int i=4;i<=l;i+=2)if(hist[n-1-i]==p.hash)return true;return false;}
bool Searcher::check_stop(){if(halt)return true;if((nodes&1023)==0){if(stop&&stop->load(std::memory_order_relaxed))halt=true;else if(main&&(nodes>=lim.hard_nodes||(lim.hard_ms!=INT64_MAX&&ms()>=lim.hard_ms)))halt=true;}else if(nodes>=lim.hard_nodes)halt=true;return halt;}
int Searcher::hget(const Pos&p,Move m,int ply)const{int f=mfrom(m),t=mto(m),i=p.mail[f]*64+t;int s=hh->q[p.stm][f][t];if(ply>=1&&ss[ply+4-1].m)s+=hh->cont[ss[ply+4-1].pt][i];if(ply>=2&&ss[ply+4-2].m)s+=hh->cont[ss[ply+4-2].pt][i];return s;}
#define S(x) ss[(x)+4]
int Searcher::qs(const Pos&p,int a,int b,int ply){
  nodes++;if(check_stop())return 0;pvn[ply]=0;if(p.half>=100||rep(p))return draw(p);if(ply>=MAXPLY-2)return eval(p);
  bool pvn_=b-a>1;U64 d;Move tm=0;int te=INF;
  if(tt->get(p.hash,d)){tm=(Move)d;int s=(int16_t)(d>>16);te=(int16_t)(d>>32);int bo=(d>>56)&3;if(s>MATE-500)s-=ply;else if(s<-MATE+500)s+=ply;if(!pvn_&&(bo==EXACT||(bo==LOWER&&s>=b)||(bo==UPPER&&s<=a)))return s;}
  int best=-INF,st=-INF;if(!p.checkers){st=te!=INF?te:eval(p);best=st;if(best>=b)return best;if(best>a)a=best;}
  MoveList l;p.gen(l,!p.checkers);for(int i=0;i<l.n;i++){Move m=l.m[i];int v=mflag(m)==M_EP?P:p.mail[mto(m)]%6;l.sc[i]=m==tm?1<<30:is_cap(m)?1000000+PV[v]*32+hh->cap[p.mail[mfrom(m)]][mto(m)][v]/16:is_promo(m)?900000:hget(p,m,ply);}
  int oa=a,leg=0;Move bm=0;Pos n;Dirty di;
  for(int i=0;i<l.n;i++){int j=i;for(int k=i+1;k<l.n;k++)if(l.sc[k]>l.sc[j])j=k;std::swap(l.m[i],l.m[j]);std::swap(l.sc[i],l.sc[j]);Move m=l.m[i];
    if(best>-MATE+500){if(is_promo(m)&&(mflag(m)&3)!=3)continue;if(!p.checkers){int v=mflag(m)==M_EP?P:p.mail[mto(m)]%6;if(!is_promo(m)&&st+PV[v]+180<=a){best=std::max(best,st+PV[v]+180);continue;}if(!p.see(m,0))continue;}else if(!is_cap(m)&&leg>=2)continue;}
    if(!p.make(m,n,di))continue;leg++;S(ply).m=m;S(ply).pt=p.mail[mfrom(m)]*64+mto(m);nn.push(n,di);hist.push_back(n.hash);int s=-qs(n,-b,-a,ply+1);hist.pop_back();nn.pop();if(halt)return 0;
    if(s>best){best=s;if(s>a){a=s;bm=m;if(s>=b)break;}}}
  if(p.checkers&&!leg&&best==-INF)return -MATE+ply;
  int ts=best>MATE-500?best+ply:best<-MATE+500?best-ply:best;tt->put(p.hash,bm,ts,p.checkers?INF:st,0,best>=b?LOWER:best>oa?EXACT:UPPER);return best;}
int Searcher::ab(const Pos&p,int a,int b,int d,int ply,bool cut){
  if(d<=0)return qs(p,a,b,ply);
  nodes++;if(check_stop())return 0;pvn[ply]=0;bool pvnode=b-a>1,root=ply==0;Move ex=S(ply).ex;
  if(!root){if(p.half>=100||rep(p)){if(p.checkers){MoveList l;legal(p,l);if(!l.n)return -MATE+ply;}return draw(p);}
    if(popc(p.all())<=3&&!(p.bb[P]|p.bb[R]|p.bb[Q]))return draw(p);
    if(ply>=MAXPLY-2)return eval(p);a=std::max(a,-MATE+ply);b=std::min(b,MATE-ply-1);if(a>=b)return a;}
  bool chk=p.checkers;U64 td;Move tm=0;int ts=0,te=INF,tdep=-1,tb=0;
  if(!ex&&tt->get(p.hash,td)){tm=(Move)td;ts=(int16_t)(td>>16);te=(int16_t)(td>>32);tdep=(uint8_t)(td>>48);tb=(td>>56)&3;if(ts>MATE-500)ts-=ply;else if(ts<-MATE+500)ts+=ply;
    if(!pvnode&&tdep>=d&&p.half<90&&(tb==EXACT||(tb==LOWER&&ts>=b)||(tb==UPPER&&ts<=a)))return ts;}
  int ev,raw;if(chk){raw=INF;ev=S(ply).ev=ply>=2?S(ply-2).ev:0;}else if(ex){raw=ev=S(ply).ev;}else{raw=te!=INF?te:eval(p);S(ply).ev=raw;ev=raw;if(tb&&(tb==EXACT||(tb==LOWER&&ts>ev)||(tb==UPPER&&ts<ev)))ev=ts;}
  bool imp=!chk&&ply>=2&&S(ply).ev>S(ply-2).ev;S(ply+1).k=0;
  Pos n;Dirty di;
  if(!pvnode&&!chk&&!ex&&std::abs(b)<MATE-500){
    if(d<=8&&ev-75*(d-imp)>=b)return ev>MATE-500?ev:(ev+b)/2;
    if(d<=3&&ev+220*d+60<=a){int v=qs(p,a,b,ply);if(v<=a||halt)return v;}
    if(ev>=b&&S(ply).ev>=b-20*d+120&&d>=3&&S(ply-1).m&&p.nonpawn(p.stm)){int r=3+d/3+std::min((ev-b)/200,3);p.make_null(n);S(ply).m=0;S(ply).pt=0;nn.push(n,di,true);hist.push_back(n.hash);int v=-ab(n,-b,-b+1,d-r,ply+1,!cut);hist.pop_back();nn.pop();if(halt)return 0;if(v>=b)return v>MATE-500?b:v;}
  }
  if(d>=4&&!tm&&!ex&&(pvnode||cut))d--;
  MoveList l;p.gen(l,false);
  for(int i=0;i<l.n;i++){Move m=l.m[i];if(m==tm)l.sc[i]=1<<30;else if(is_cap(m)){int v=mflag(m)==M_EP?P:p.mail[mto(m)]%6;int s=PV[v]*16+hh->cap[p.mail[mfrom(m)]][mto(m)][v]/4;l.sc[i]=(p.see(m,-50)?2000000:-2000000)+s;}else if(is_promo(m))l.sc[i]=(mflag(m)&3)==3?2500000:-3000000;else l.sc[i]=m==S(ply).k?1000000:hget(p,m,ply);}
  int best=-INF,oa=a,leg=0,nq=0,nc=0;Move bm=0,qs_[64],cs_[32];
  for(int i=0;i<l.n;i++){int j=i;for(int k=i+1;k<l.n;k++)if(l.sc[k]>l.sc[j])j=k;std::swap(l.m[i],l.m[j]);std::swap(l.sc[i],l.sc[j]);Move m=l.m[i];if(m==ex)continue;
    bool quiet=!is_cap(m)&&!is_promo(m);int h=quiet?hget(p,m,ply):0;
    if(!root&&best>-MATE+500&&p.nonpawn(p.stm)){int lr=std::max(0,d-LMR[std::min(d,63)][std::min(leg+1,63)]);
      if(quiet){if(leg>=(4+d*d)/(2-imp)&&!chk)continue;if(lr<=7&&!chk&&S(ply).ev+110+85*lr<=a&&std::abs(a)<MATE-500)continue;if(d<=4&&h<-4000*d)continue;if(d<=8&&!p.see(m,-25*lr*lr-20))continue;}
      else if(d<=7&&l.sc[i]<1000000&&!p.see(m,-100*d))continue;}
    int ext=0;
    if(!root&&m==tm&&!ex&&d>=7&&tdep>=d-3&&(tb&LOWER)&&std::abs(ts)<MATE-500&&ply<2*rd){int sb=ts-2*d;S(ply).ex=m;Move sm=S(ply).m;int v=ab(p,sb-1,sb,(d-1)/2,ply,cut);S(ply).ex=0;S(ply).m=sm;pvn[ply]=0;if(halt)return 0;if(v<sb)ext=1+(!pvnode&&v<sb-25);else if(sb>=b)return sb;else if(ts>=b)ext=-1;}
    if(!p.make(m,n,di))continue;leg++;
    if(n.checkers&&!ext&&ply<2*rd&&(d<=6||pvnode))ext=p.see(m,0);
    S(ply).m=m;S(ply).pt=p.mail[mfrom(m)]*64+mto(m);nn.push(n,di);hist.push_back(n.hash);int nd=d-1+ext,s=0;
    if(d>=2&&leg>1+root+pvnode){int r;if(quiet){r=LMR[std::min(d,63)][std::min(leg,63)];r-=h/8000;r+=!imp;}else r=LMR[std::min(d,63)][std::min(leg,63)]/2;r-=pvnode;r+=cut;r-=(n.checkers!=0);r+=(tm&&is_cap(tm)&&quiet);
      r=std::max(0,std::min(r,nd-1));s=-ab(n,-a-1,-a,nd-r,ply+1,true);if(s>a&&r>0)s=-ab(n,-a-1,-a,nd,ply+1,!cut);}
    else if(!pvnode||leg>1)s=-ab(n,-a-1,-a,nd,ply+1,!cut);
    if(pvnode&&(leg==1||s>a))s=-ab(n,-b,-a,nd,ply+1,false);
    hist.pop_back();nn.pop();if(halt)return 0;
    if(s>best){best=s;if(s>a){a=s;bm=m;if(pvnode){pv[ply][0]=m;memcpy(pv[ply]+1,pv[ply+1],sizeof(Move)*pvn[ply+1]);pvn[ply]=pvn[ply+1]+1;}
        if(s>=b){int bo=std::min(170*d-80,1700);
          if(quiet){S(ply).k=m;auto up=[&](Move x,int v){int f=mfrom(x),t=mto(x),q=p.mail[f]*64+t;hput(hh->q[p.stm][f][t],v);for(int o:{1,2})if(ply>=o&&S(ply-o).m)hput(hh->cont[S(ply-o).pt][q],v);};up(m,bo);for(int q=0;q<nq;q++)up(qs_[q],-bo);}
          auto uc=[&](Move x,int v){if(is_cap(x))hput(hh->cap[p.mail[mfrom(x)]][mto(x)][mflag(x)==M_EP?P:p.mail[mto(x)]%6],v);};if(!quiet)uc(m,bo);for(int q=0;q<nc;q++)uc(cs_[q],-bo);
          break;}}}
    if(quiet){if(nq<64)qs_[nq++]=m;}else if(nc<32)cs_[nc++]=m;}
  if(!leg)return ex?a:chk?-MATE+ply:draw(p);
  if(!ex){int x=best>MATE-500?best+ply:best<-MATE+500?best-ply:best;tt->put(p.hash,bm,x,raw,d,best>=b?LOWER:best>oa?EXACT:UPPER);}
  return best;}
Result Searcher::think(const Pos&p,const Limits&L){
  lim=L;t0=std::chrono::steady_clock::now();nodes=0;halt=false;root_side=p.stm;for(auto&s:ss)s=SS();nn.root(p);if(hist.empty()||hist.back()!=p.hash)hist.push_back(p.hash);if(main)tt->age++;
  size_t hs=hist.size();Result r;MoveList l;legal(p,l);if(!l.n)return r;r.m=l.m[0];int sc=0,stab=0;
  for(int d=1;d<=std::min(L.depth,MAXPLY/2);d++){rd=d;int w=18,a=-INF,b=INF;if(d>=5){a=std::max(-INF,sc-w);b=std::min(INF,sc+w);}
    int dd=d;for(;;){int s=ab(p,a,b,std::max(1,dd),0,false);hist.resize(hs);if(halt)break;if(s<=a){b=(a+b)/2;a=std::max(-INF,s-w);dd=d;}else if(s>=b){b=std::min(INF,s+w);if(dd>d-2)dd--;if(pvn[0])r.m=pv[0][0];}else{sc=s;break;}w+=w;if(w>600){a=-INF;b=INF;}}
    if(halt){nn.top=0;break;}
    if(pvn[0]){stab=pv[0][0]==r.m?stab+1:0;r.m=pv[0][0];}r.score=sc;r.depth=d;
    if(main&&info){r.nodes=nodes;info(r,std::vector<Move>(pv[0],pv[0]+pvn[0]),nodes,ms());}
    if(main){if(nodes>=L.soft_nodes)break;if(L.soft_ms!=INT64_MAX){double f=stab>=6?0.6:stab>=3?0.8:stab==0?1.4:1.0;if(ms()>=(int64_t)(L.soft_ms*f)||l.n==1)break;}if(std::abs(sc)>MATE-500&&d>2*(MATE-std::abs(sc))+4)break;}}
  // Coup « éclair » : paraît mauvais au premier coup d'oeil (sa propre intuition), mais le calcul profond le confirme.
  if(main&&nn.net&&(audace>0||stats)&&l.n>1){
    bool was=halt;halt=false;lim.hard_nodes=~0ULL;lim.hard_ms=INT64_MAX;nn.root(p);U64 n0=nodes;int64_t t1=ms();Pos n;Dirty di;int bi=-INF,in[256];
    for(auto&s:ss)s=SS();
    for(int i=0;i<l.n;i++){p.make(l.m[i],n,di);nn.push(n,di);hist.push_back(n.hash);in[i]=-qs(n,-INF,INF,1);hist.resize(hs);nn.pop();bi=std::max(bi,in[i]);}
    int cur=0;for(int i=0;i<l.n;i++)if(l.m[i]==r.m)cur=bi-in[i];r.surprise=cur;
    if(audace>0&&T_MAR>=0&&r.depth>=6&&std::abs(r.score)<600&&cur<150){
      lim.hard_nodes=nodes+n0*2/5;if(L.hard_ms!=INT64_MAX)lim.hard_ms=std::min<int64_t>(L.hard_ms,t1+std::max<int64_t>(2,t1*2/5));
      int target=r.score-(int)(audace*T_MAR);std::vector<int> c;for(int i=0;i<l.n;i++)if(bi-in[i]>=std::max(80,cur+50)&&bi-in[i]<1200&&l.m[i]!=r.m)c.push_back(i);
      std::sort(c.begin(),c.end(),[&](int x,int y){return in[x]>in[y];});if(c.size()>6)c.resize(6);int best=cur;
      for(int i:c){if(bi-in[i]<=best)continue;p.make(l.m[i],n,di);S(0).m=l.m[i];S(0).pt=p.mail[mfrom(l.m[i])]*64+mto(l.m[i]);nn.push(n,di);hist.push_back(n.hash);
        int v=-ab(n,-target,-target+1,2,1,true);if(!halt&&v>=target-60)v=-ab(n,-target,-target+1,r.depth-1,1,true);hist.resize(hs);nn.top=0;if(halt)break;
        if(v>=target){best=bi-in[i];r.m=l.m[i];r.surprise=best;r.eclair=true;}}}
    halt=was;nn.top=0;}
  r.nodes=nodes;if(nn.net){nn.root(p);r.aud=nn.craque(p,root_side);}return r;}
