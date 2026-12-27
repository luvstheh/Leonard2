// Mode nuit : jouer contre soi-même, apprendre, se battre en duel, ne garder que ce qui est vraiment meilleur.
#include "learn.h"
#include <filesystem>
#include <ctime>
#include <cstdarg>
#ifdef _WIN32
#include <windows.h>
#endif
namespace fs=std::filesystem;
static void note(const std::string&dir,const char*f,...){char b[600];va_list a;va_start(a,f);vsnprintf(b,sizeof b,f,a);va_end(a);char d[40];time_t t=time(nullptr);strftime(d,sizeof d,"%d/%m %H:%M",localtime(&t));printf("[%s] %s\n",d,b);fflush(stdout);if(FILE*o=fopen((dir+"/journal.txt").c_str(),"a")){fprintf(o,"[%s] %s\n",d,b);fclose(o);}}
void nuit(double hours,int threads,const std::string&dir,double chunk,int games,U64 mini){
  fs::create_directories(dir+"/donnees");std::string best=dir+"/meilleur.net",cand=dir+"/candidat.net";if(!fs::exists(best)){fprintf(stderr,"fichier absent : %s\n",best.c_str());return;}
#ifdef _WIN32
  SetThreadExecutionState(ES_CONTINUOUS|ES_SYSTEM_REQUIRED); // pas de mise en veille pendant l'entraînement
#endif
  for(auto&e:fs::directory_iterator(dir+"/donnees"))if(e.path().extension()==".tmp"){std::error_code ec;fs::path q=e.path();q.replace_extension("");fs::rename(e.path(),q,ec);} // parties d'une nuit coupée
  auto t0=std::chrono::steady_clock::now();auto left=[&]{return hours*60-std::chrono::duration<double>(std::chrono::steady_clock::now()-t0).count()/60;};
  note(dir,"Debut : %.1f heures prevues, %d coeurs",hours,threads);int kept=0,tried=0;U64 seed=(U64)time(nullptr);
  for(;left()>1;){double m=std::min(chunk,left()*0.75);char nm[64];snprintf(nm,sizeof nm,"/donnees/p_%lld.bin",(long long)time(nullptr));std::string part=dir+nm;
    note(dir,"Auto-jeu pendant %.0f min",m);GenCfg g;g.net=best;g.out=part+".tmp";g.minutes=m;g.nodes=2500;g.threads=threads;g.seed=++seed%1000003;gen_data(g);std::error_code ec;fs::rename(part+".tmp",part,ec);
    std::vector<fs::path> f;for(auto&e:fs::directory_iterator(dir+"/donnees"))if(e.path().extension()==".bin")f.push_back(e.path());std::sort(f.begin(),f.end());std::reverse(f.begin(),f.end()); // plus récent d'abord
    TrainCfg t;U64 tot=0;for(auto&x:f){U64 n=fs::file_size(x)/32;if(tot+n>60000000ULL&&tot)break;tot+=n;t.data.push_back(x.string());}
    if(tot<mini){note(dir,"%.1f millions de positions en stock, il en faut %.0f pour apprendre : on continue a jouer",tot/1e6,mini/1e6);continue;}
    note(dir,"Apprentissage sur %.1f millions de positions",tot/1e6);t.out=cand;t.init="";t.epochs=tot>20000000?8:10;t.wd=tot>20000000?2:tot>10000000?4:8;t.lr=0.0015;t.lambda=0.7;t.threads=threads;t.seed=seed;if(!train(t))continue;
    DuelRes r=duel({cand,0},{best,0},games,5000,threads,++seed);tried++;bool ok=r.score()>=0.52;
    note(dir,"Duel nouveau contre ancien : +%d =%d -%d (%.1f%%) -> %s",r.w,r.d,r.l,100*r.score(),ok?"GARDE":"rejete, on garde l'ancien");
    if(ok){kept++;fs::copy_file(best,dir+"/avant.net",fs::copy_options::overwrite_existing,ec);fs::copy_file(cand,best,fs::copy_options::overwrite_existing,ec);}}
  note(dir,"Fini : %d progres gardes sur %d essais. Les parties sont conservees pour la prochaine nuit.",kept,tried);}
