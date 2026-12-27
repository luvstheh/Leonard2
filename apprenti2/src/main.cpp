// Apprenti 2 : UCI, auto-jeu, entraînement, duels, mode nuit.
#include "learn.h"
#include <iostream>
#include <thread>
#include <cmath>
#include <ctime>
extern const unsigned char NETDATA[];extern const size_t NETSIZE;
static Net*embedded(){static Net*n=nullptr;static bool t=false;if(!t){t=true;Net*x=new Net;if(x->load_mem(NETDATA,NETSIZE))n=x;else delete x;}return n;}
static void uci(){
  TT tt;int threads=1,audace=70,variete=10;tt.resize(64);const Net*net=embedded();std::vector<std::unique_ptr<Searcher>> S;std::atomic<bool> stop{false};std::thread worker;
  auto build=[&]{S.clear();for(int i=0;i<threads;i++){S.emplace_back(new Searcher(&tt));S[i]->nn.init(net);S[i]->stop=&stop;S[i]->main=i==0;S[i]->audace=audace;}};build();
  Pos p;p.set(STARTFEN);std::vector<U64> h{p.hash};U64 seed=time(nullptr)*2654435761ULL;std::string line;auto wait=[&]{if(worker.joinable()){stop=true;worker.join();}};
  while(std::getline(std::cin,line)){std::istringstream is(line);std::string c;if(!(is>>c))continue;
    if(c=="uci"){printf("id name Apprenti 2\nid author chinowa et Claude\noption name Hash type spin default 64 min 1 max 4096\noption name Threads type spin default 1 min 1 max 64\noption name Audace type spin default 70 min 0 max 100\noption name Variete type spin default 10 min 0 max 50\noption name Reseau type string default <empty>\nuciok\n");}
    else if(c=="isready")puts("readyok");
    else if(c=="ucinewgame"){wait();tt.clear();for(auto&s:S)s->clear();seed=seed*6364136223846793005ULL+1442695040888963407ULL;}
    else if(c=="setoption"){wait();std::string n,v,x;is>>x>>n>>x>>v;if(n=="Hash")tt.resize(std::max(1,atoi(v.c_str())));if(n=="Threads"){threads=std::max(1,atoi(v.c_str()));build();}if(n=="Audace"){audace=std::max(0,std::min(100,atoi(v.c_str())));tt.clear();build();}if(n=="Variete")variete=atoi(v.c_str());
      if(n=="Reseau"&&!v.empty()&&v!="<empty>"){Net*q=new Net;if(v=="hce"){net=nullptr;delete q;}else if(q->load(v.c_str()))net=q;else{puts("info string reseau illisible");delete q;}tt.clear();build();}}
    else if(c=="position"){wait();std::string t;is>>t;if(t=="startpos"){p.set(STARTFEN);is>>t;}else{std::string f,x;while(is>>x&&x!="moves")f+=x+" ";if(!p.set(f)){puts("info string FEN illisible");p.set(STARTFEN);}}h.assign(1,p.hash);std::string m;while(is>>m){Move q=parse_move(p,m);if(!q)break;Pos n;Dirty d;p.make(q,n,d);p=n;h.push_back(p.hash);}}
    else if(c=="go"){wait();Limits L;std::string t;int64_t tm[2]={-1,-1},in[2]={0,0},mv=0,mtg=0;while(is>>t){if(t=="infinite")continue;int64_t v=0;is>>v;if(t=="wtime")tm[0]=v;if(t=="btime")tm[1]=v;if(t=="winc")in[0]=v;if(t=="binc")in[1]=v;if(t=="movetime")mv=v;if(t=="depth")L.depth=v;if(t=="nodes")L.soft_nodes=L.hard_nodes=v;if(t=="movestogo")mtg=v;}
      if(mv)L.soft_ms=L.hard_ms=std::max<int64_t>(1,mv-5);else if(tm[p.stm]>=0){int64_t T=std::max<int64_t>(1,tm[p.stm]-30),I=in[p.stm];double b=T/(double)(mtg?std::min<int64_t>(mtg+2,28):28)+I*0.75;L.soft_ms=std::max<int64_t>(1,std::min<double>(b*0.7,T*0.5));L.hard_ms=std::max<int64_t>(1,std::min<double>(b*3,T*0.45));}
      stop=false;worker=std::thread([&,L]{int nz=p.full<=8&&variete?variete:0;std::vector<std::thread> th;for(size_t i=0;i<S.size();i++){S[i]->hist=h;if(S[i]->noise!=nz&&i==0)tt.clear();S[i]->noise=nz;S[i]->noise_seed=seed;}
        S[0]->info=[&](const Result&r,const std::vector<Move>&pv,U64 n,int64_t ms){std::string sc=std::abs(r.score)>MATE-500?"mate "+std::to_string(r.score>0?(MATE-r.score+1)/2:-(MATE+r.score)/2):"cp "+std::to_string(r.score);printf("info depth %d score %s nodes %llu nps %lld time %lld pv",r.depth,sc.c_str(),(unsigned long long)n,(long long)(n*1000/(ms+1)),(long long)ms);for(Move m:pv)printf(" %s",mstr(m).c_str());puts("");fflush(stdout);};
        for(size_t i=1;i<S.size();i++)th.emplace_back([&,i]{Limits l;l.depth=100;S[i]->think(p,l);});Result r=S[0]->think(p,L);stop=true;for(auto&t:th)t.join();
        if(net)printf("info string craque %.0f surprise %d%s\n",100*r.aud,r.surprise,r.eclair?" eclair":"");printf("bestmove %s\n",mstr(r.m).c_str());fflush(stdout);});}
    else if(c=="stop")wait();
    else if(c=="eval"){wait();NNUE q;if(net){q.init(net);q.root(p);printf("valeur %d ; craque : moi %.1f%% adv %.1f%% ; sacrifice : moi %.1f%% adv %.1f%%\n",q.value(p),100*q.craque(p,p.stm),100*q.craque(p,p.stm^1),100*q.sacrifice(p,p.stm),100*q.sacrifice(p,p.stm^1));}else printf("valeur %d\n",hce(p));}
    else if(c=="quit")break;
    fflush(stdout);}
  if(worker.joinable()){stop=true;worker.join();}}
int main(int ac,char**av){
  init_tables();setvbuf(stdout,nullptr,_IOLBF,1<<16);std::string c=ac>1?av[1]:"uci";auto arg=[&](const char*k,std::string d){for(int i=2;i+1<ac;i++)if(!strcmp(av[i],k))return std::string(av[i+1]);return d;};
  int th=atoi(arg("-t",std::to_string(std::max(1u,std::thread::hardware_concurrency()))).c_str());
  if(c=="gen"){GenCfg g;g.net=arg("-net","hce");g.out=arg("-out","data/x.bin");g.minutes=atof(arg("-min","10").c_str());g.nodes=atoi(arg("-nodes","3000").c_str());g.seed=atoll(arg("-seed","1").c_str());g.threads=th;gen_data(g);}
  else if(c=="train"){TrainCfg t;std::istringstream is(arg("-data",""));std::string f;while(is>>f)t.data.push_back(f);t.out=arg("-out","nets/x.net");t.init=arg("-init","");t.epochs=atoi(arg("-ep","16").c_str());t.lr=atof(arg("-lr","0.001").c_str());t.lambda=atof(arg("-lambda","0.7").c_str());t.wd=atof(arg("-wd","1").c_str());t.threads=th;return !train(t);}
  else if(c=="duel"){duel({arg("-a","hce"),atoi(arg("-aa","0").c_str())},{arg("-b","hce"),atoi(arg("-ab","0").c_str())},atoi(arg("-n","100").c_str()),atoi(arg("-nodes","5000").c_str()),th,atoll(arg("-seed","1").c_str()),arg("-pgn",""),atoi(arg("-nodesb","0").c_str()),atoi(arg("-handi","0").c_str()));}
  else if(c=="nuit")nuit(atof(arg("-h","8").c_str()),th,arg("-dir","cerveau"),atof(arg("-chunk","50").c_str()),atoi(arg("-n","400").c_str()),(U64)(1e6*atof(arg("-mini","8").c_str())));
  else if(c=="params")printf("%zu\n",NPARAMS);
  else uci();return 0;}
