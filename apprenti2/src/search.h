#pragma once
#include "nnue.h"
#include <atomic>
#include <chrono>
#include <functional>
int hce(const Pos&p);
constexpr int INF=32000,MATE=31000,MAXPLY=240;
struct TT{struct E{std::atomic<U64> k,d;};std::unique_ptr<E[]> t;size_t n=0;uint8_t age=0;void resize(size_t mb);void clear();
  bool get(U64 key,U64&d)const{const E&e=t[(size_t)(((unsigned __int128)key*n)>>64)];d=e.d.load(std::memory_order_relaxed);return (e.k.load(std::memory_order_relaxed)^d)==key;}
  void put(U64 key,Move m,int s,int ev,int dep,int bound);};
extern float T_SAC,T_CRA,T_BON,T_MAR;   // dosage des ressorts (réglable par variables d'environnement pour les essais)
struct Limits{int64_t soft_ms=INT64_MAX,hard_ms=INT64_MAX;U64 soft_nodes=~0ULL,hard_nodes=~0ULL;int depth=100;};
struct Result{Move m=0;int score=0,depth=0;U64 nodes=0;float aud=0;int surprise=0;bool eclair=false;};
struct Searcher{
  TT*tt;NNUE nn;std::vector<U64> hist;      // clés de la partie
  int audace=0;                             // 0..100 : poids de la tête Audace APPRISE
  bool stats=false;                         // mesure la surprise du coup joué
  int noise=0;U64 noise_seed=0;             // variété des ouvertures
  std::atomic<bool>*stop=nullptr;bool main=true;std::function<void(const Result&,const std::vector<Move>&,U64,int64_t)> info;
  U64 nodes=0;
  Searcher(TT*t):tt(t){hh.reset(new Hist);clear();}
  void clear(){memset(hh.get(),0,sizeof(Hist));}
  Result think(const Pos&p,const Limits&l);
  int eval(const Pos&p);
private:
  struct Hist{int16_t q[2][64][64],cap[12][64][6],cont[12*64][12*64];};std::unique_ptr<Hist> hh;
  struct SS{int ev=0;Move m=0,ex=0,k=0;int pt=0;};SS ss[MAXPLY+10];Move pv[MAXPLY+2][MAXPLY+2];int pvn[MAXPLY+2];
  int root_side=0,rd=1;bool halt=false;Limits lim;std::chrono::steady_clock::time_point t0;
  int64_t ms()const{return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now()-t0).count();}
  int draw(const Pos&p)const{int c=audace/4;return p.stm==root_side?-c:c;}
  bool rep(const Pos&p)const;bool check_stop();
  int hget(const Pos&p,Move m,int ply)const;void hput(int16_t&h,int b){h+=b-h*std::abs(b)/16384;}
  int ab(const Pos&p,int a,int b,int d,int ply,bool cut);int qs(const Pos&p,int a,int b,int ply);
};
