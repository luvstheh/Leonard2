#pragma once
#include "search.h"
struct __attribute__((packed)) Rec{U64 occ;uint8_t pc[16];int16_t score;uint8_t stm,res,lw,lb,cw,cb;}; // 32 octets ; score côté trait ; res = résultat | valide<<4 ; cw/cb = 255 si inconnu
static_assert(sizeof(Rec)==32);
struct GenCfg{std::string net,out;double minutes=10;int nodes=3000,threads=2;U64 seed=1;};
void gen_data(const GenCfg&);
struct TrainCfg{std::vector<std::string> data;std::string out,init;int epochs=16,threads=2,batch=8192;double lr=1e-3,lambda=0.7,wd=0.01;U64 seed=1;};
bool train(const TrainCfg&);
struct Side{std::string net;int audace=0;};
struct DuelRes{int w=0,d=0,l=0;double score()const{int n=w+d+l;return n?(w+0.5*d)/n:0.5;}};
DuelRes duel(Side a,Side b,int games,int nodes,int threads,U64 seed,const std::string&pgn="",int nodesB=0,int handi=0);
void nuit(double hours,int threads,const std::string&dir,double chunk,int games,U64 mini);
