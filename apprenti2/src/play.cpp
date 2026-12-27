// Parties contre soi-même : données d'apprentissage et duels.
#include "learn.h"
#include <thread>
#include <mutex>
#include <cmath>
struct Ply{Rec r;bool keep;int mat;int pure;bool haspure;Move m;int surprise;};
struct Game{std::vector<Ply> v;int res=1;std::string fen;bool mate=false;};   // res : 0 noir, 1 nulle, 2 blanc
static Rec pack(const Pos&p){Rec r;memset(&r,0,sizeof r);r.occ=p.all();int i=0;for(U64 b=r.occ;b;i++){int s=poplsb(b);r.pc[i/2]|=p.mail[s]<<(4*(i&1));}r.stm=p.stm;return r;}
static bool opening(Rng&g,Searcher&s,Pos&p,std::vector<U64>&h,int lim,int*sc=nullptr){p.set(STARTFEN);h.clear();h.push_back(p.hash);int n=8+g.below(2);Pos q;Dirty d;
  for(int i=0;i<n;i++){MoveList l;legal(p,l);if(!l.n)return false;p.make(l.m[g.below(l.n)],q,d);p=q;h.push_back(p.hash);}
  MoveList l;legal(p,l);if(!l.n)return false;s.hist=h;int a=s.audace;s.audace=0;Limits L;L.soft_nodes=2000;L.hard_nodes=20000;Result r=s.think(p,L);s.audace=a;if(sc)*sc=p.stm?-r.score:r.score;return std::abs(r.score)<=lim;}
// juge : recherche neutre qui note les positions du camp audacieux ; faible : camp dont les notes ne sont pas fiables
static void play(Pos p,std::vector<U64> h,Searcher*s[2],const int nodes[2],Game&g,Searcher*judge=nullptr,int weak=-1){
  g.v.clear();g.fen=p.fen();g.mate=false;int ws=0,ds=0;
  for(int ply=0;;ply++){MoveList l;legal(p,l);if(!l.n){g.res=p.checkers?(p.stm?2:0):1;g.mate=p.checkers;return;}
    int rc=0;for(U64 x:h)rc+=x==p.hash;if(p.half>=100||rc>=3||ply>400||(popc(p.all())<=3&&!(p.bb[P]|p.bb[R]|p.bb[Q]))){g.res=1;return;}
    Searcher&e=*s[p.stm];e.hist=h;Limits L;L.soft_nodes=nodes[p.stm];L.hard_nodes=nodes[p.stm]*(weak==p.stm?1:8);Result r=e.think(p,L);bool pure=e.audace==0&&weak!=p.stm;int score=r.score;if(judge&&e.audace&&weak!=p.stm){judge->hist=h;score=judge->think(p,L).score;pure=true;}int wsc=p.stm?-score:score;
    Ply y;y.r=pack(p);y.r.score=std::max(-3000,std::min(3000,score));y.r.res=pure<<4;y.surprise=r.surprise;y.keep=!p.checkers&&!is_cap(r.m)&&!is_promo(r.m)&&std::abs(score)<2500&&ply>=1;y.mat=material(p,0)-material(p,1);y.pure=wsc;y.haspure=pure;y.m=r.m;g.v.push_back(y);
    if(pure){if(std::abs(wsc)>=1500){ws=(ws*wsc>0)?ws+(wsc>0?1:-1):(wsc>0?1:-1);}else ws=0;if(std::abs(ws)>=4){g.res=ws>0?2:0;return;}ds=(ply>=100&&std::abs(wsc)<=6)?ds+1:0;if(ds>=8){g.res=1;return;}}
    Pos n;Dirty d;p.make(r.m,n,d);p=n;h.push_back(p.hash);}}
// Déficit de matériel tenu au moins 8 demi-coups, dans une position qui reste jouable : un vrai sacrifice, pas un échange ni une gaffe.
static std::vector<int> sus(const Game&g,int side){int n=g.v.size();std::vector<int> o(n,0);if(n<9)return o;int b0=g.v[0].mat,sg=side?-1:1;
  std::vector<int> w(n,0);for(int i=0;i+8<=n;i++){int m=99,best=-9999;bool any=false;for(int j=i;j<i+8;j++){m=std::min(m,-sg*(g.v[j].mat-b0));if(g.v[j].haspure){any=true;best=std::max(best,sg*g.v[j].pure);}}if(m>=1&&(!any||best>=-120))w[i]=m;}
  int mx=0;for(int i=n-1;i>=0;i--){if(i+7<n)mx=std::max(mx,w[i]);else mx=0;o[i]=mx;int c=0;for(int j=std::max(0,i-7);j<=i;j++)c=std::max(c,w[j]);o[i]=std::max(mx,c);}return o;}
static const Net*get_net(const std::string&f){if(f.empty()||f=="hce")return nullptr;Net*n=new Net;if(!n->load(f.c_str())){fprintf(stderr,"réseau illisible : %s\n",f.c_str());exit(1);}return n;}
// Étiquette « il craque » : de combien les chances de gain du camp fort montent dans les 8 demi-coups qui suivent.
static void crack(const Game&g,int side,std::vector<int>&o){int n=g.v.size();o.assign(n,255);double fin=g.res==1?0.5:((g.res==2)==(side==0)?1.0:0.0);auto pw=[&](int i){double v=g.v[i].pure;if(side)v=-v;return 1/(1+std::exp(-v/VSCALE));};
  for(int i=0;i<n;i++){int a=i;while(a<n&&!g.v[a].haspure)a++;if(a>=n||a>i+1)continue;int b=i+8;while(b<n&&!g.v[b].haspure)b++;double q=(b<n?pw(b):fin)-pw(a);o[i]=(int)(254*std::min(1.0,std::max(0.0,q/0.4)));}}
void gen_data(const GenCfg&c){
  const Net*net=get_net(c.net);FILE*f=fopen(c.out.c_str(),"wb");if(!f){fprintf(stderr,"écriture impossible\n");return;}std::mutex mu;U64 npos=0,ng=0,nm[3]={0,0,0},nd=0,ecl=0;double pts[3]={0,0,0};int nsac=0;double ck=0;U64 ckn=0;
  auto t0=std::chrono::steady_clock::now();auto el=[&]{return std::chrono::duration<double>(std::chrono::steady_clock::now()-t0).count();};double last=0;
  auto work=[&](int id){Rng g(c.seed*1000+id+17);TT t1,t2,t3;t1.resize(8);t2.resize(8);t3.resize(8);Searcher a(&t1),b(&t2),j(&t3);a.nn.init(net);b.nn.init(net);j.nn.init(net);Game gm;
    while(el()<c.minutes*60){Pos p;std::vector<U64> h;a.audace=b.audace=0;t1.clear();t2.clear();t3.clear();a.clear();b.clear();j.clear();
      // 0 : neutre contre neutre ; 1 : fort (souvent audacieux) contre adversaire faillible ; 2 : audacieux contre neutre
      float x=g.f();int mode=!net?0:x<0.35?0:x<0.75?1:2,sc=0;if(!opening(g,a,p,h,mode==1?450:130,&sc))continue;
      Searcher*s[2]={&a,&a};int nd2[2]={c.nodes,c.nodes},strong=g.below(2),weak=-1;Searcher*jd=nullptr;
      if(mode==1){strong=sc>0?1:0;weak=strong^1;b.audace=g.f()<0.3?0:30+g.below(71);s[strong]=&b;nd2[weak]=(int)(25*std::pow(16.0,g.f()));jd=&j;}
      if(mode==2){b.audace=30+g.below(71);s[strong]=&b;jd=&j;}
      play(p,h,s,nd2,gm,jd,weak);std::vector<int> cr;if(mode==1)crack(gm,strong,cr);
      auto sw=sus(gm,0),sb=sus(gm,1);std::vector<Rec> o;double cs=0;int cn=0;for(size_t i=0;i<gm.v.size();i++){auto&y=gm.v[i];if(y.surprise>=80&&s[y.r.stm]->audace)ecl++;if(!y.keep)continue;y.r.res|=gm.res;y.r.lw=gm.res==2?std::min(255,sw[i]*85):0;y.r.lb=gm.res==0?std::min(255,sb[i]*85):0;y.r.cw=y.r.cb=255;if(mode==1){(strong?y.r.cb:y.r.cw)=cr[i];if(cr[i]!=255){cs+=cr[i]/254.;cn++;}}o.push_back(y.r);}
      std::lock_guard<std::mutex> k(mu);fwrite(o.data(),32,o.size(),f);npos+=o.size();ng++;nm[mode]++;nd+=gm.res==1;pts[mode]+=gm.res==1?0.5:((gm.res==2)==(strong==0));ck+=cs;ckn+=cn;if(!gm.v.empty()&&((gm.res==2&&sw[0]>=2)||(gm.res==0&&sb[0]>=2)))nsac++;
      if(el()-last>120){last=el();printf("  %.0f min : %llu parties, %llu positions\n",last/60,(unsigned long long)ng,(unsigned long long)npos);fflush(stdout);}}};
  std::vector<std::thread> th;for(int i=0;i<c.threads;i++)th.emplace_back(work,i);for(auto&t:th)t.join();fclose(f);
  printf("auto-jeu : %llu parties, %llu positions (%.0f/s), nulles %.0f%%, gagnées par sacrifice %.1f%%, craque moyen %.3f | fort contre faillible %.1f%% (%llu) | audacieux contre neutre %.1f%% (%llu)\n",(unsigned long long)ng,(unsigned long long)npos,npos/el(),100.0*nd/ng,100.0*nsac/ng,ck/std::max<U64>(1,ckn),100*pts[1]/std::max<U64>(1,nm[1]),(unsigned long long)nm[1],100*pts[2]/std::max<U64>(1,nm[2]),(unsigned long long)nm[2]);fflush(stdout);if(net)delete net;}
DuelRes duel(Side A,Side B,int games,int nodes,int threads,U64 seed,const std::string&pgn,int nodesB,int handi){if(!nodesB)nodesB=nodes;
  const Net*na=get_net(A.net),*nb=B.net==A.net?na:get_net(B.net);std::mutex mu;DuelRes R;std::atomic<int> next{0};struct St{int bri=0,mv=0,sac=0,gam=0,wsac=0,wmate=0;double wl=0;int w=0,chk=0;}st[2];U64 plies=0;FILE*f=pgn.empty()?nullptr:fopen(pgn.c_str(),"w");
  auto work=[&](int id){(void)id;TT t1,t2;t1.resize(16);t2.resize(16);Searcher a(&t1),b(&t2);a.nn.init(na);b.nn.init(nb);a.stats=b.stats=true;Game gm;
    for(;;){int k=next++;if(k*(handi?1:2)>=games)return;Rng g(seed*7919+k*31+5);Pos p;std::vector<U64> h;int sc0=0;a.audace=0;do{t1.clear();a.clear();}while(!opening(g,a,p,h,handi?handi+100:130,&sc0)||(handi&&std::abs(sc0)<handi-100));a.audace=A.audace;b.audace=B.audace;
      for(int c=0;c<2;c++){if(handi&&c!=(sc0>0))continue;t1.clear();t2.clear();a.clear();b.clear();Searcher*s[2]={c?&b:&a,c?&a:&b};int nn2[2]={c?nodesB:nodes,c?nodes:nodesB};play(p,h,s,nn2,gm);std::vector<int> sv[2]={sus(gm,0),sus(gm,1)};
        std::lock_guard<std::mutex> l(mu);int rs=gm.res==1?1:((gm.res==2)==(c==0)?2:0);if(rs==2)R.w++;else if(rs==1)R.d++;else R.l++;plies+=gm.v.size();
        for(auto&y:gm.v){int e=y.r.stm^c;st[e].mv++;st[e].bri+=y.surprise>=80;}for(int e=0;e<2;e++){int col=e^c;int d=gm.v.empty()?0:sv[col][0];bool win=gm.res==(col?0:2);if(d>=2)st[e].sac++;if(d>=1)st[e].gam++;if(win){st[e].w++;st[e].wl+=gm.v.size()/2.0;if(d>=2)st[e].wsac++;}}
        if(f){fprintf(f,"%s|%s%d|%s%d|%d|",gm.fen.c_str(),c?"B":"A",c?B.audace:A.audace,c?"A":"B",c?A.audace:B.audace,gm.res);for(auto&y:gm.v)fprintf(f,"%s ",mstr(y.m).c_str());fprintf(f,"\n");}}}};
  std::vector<std::thread> th;for(int i=0;i<threads;i++)th.emplace_back(work,i);for(auto&t:th)t.join();if(f)fclose(f);int n=R.w+R.d+R.l;double s=R.score(),e=s<=0?-999:s>=1?999:-400*std::log10(1/s-1),sd=std::sqrt(std::max(1e-9,(R.w*(1-s)*(1-s)+R.d*(.5-s)*(.5-s)+R.l*s*s)/n/n)),er=s>0&&s<1?400/std::log(10)*sd/(s*(1-s))*1.96:0;
  printf("duel A(%s,%d) contre B(%s,%d) : +%d =%d -%d  %.1f%%  Elo %+.0f ±%.0f\n",A.net.c_str(),A.audace,B.net.c_str(),B.audace,R.w,R.d,R.l,100*s,e,er);
  for(int i=0;i<2;i++)printf("   %c : coups surprenants %.1f par partie, parties avec sacrifice (>=2 pions) %.1f%%, avec gambit %.1f%%, gagnées par sacrifice %.1f%% des victoires, victoire moyenne en %.0f coups\n","AB"[i],(double)st[i].bri/n,100.0*st[i].sac/n,100.0*st[i].gam/n,100.0*st[i].wsac/std::max(1,st[i].w),st[i].wl/std::max(1,st[i].w));fflush(stdout);
  if(na&&na!=nb)delete na;if(nb)delete nb;return R;}
