// Réseau : (768 x 8 zones du roi) -> H par camp -> 8 groupes de sorties x 5 têtes.
// Tête 0 : valeur. Têtes 1-2 : chance de gagner EN AYANT SACRIFIÉ (camp au trait / autre camp).
// Têtes 3-4 : chance que l'adversaire CRAQUE dans les 8 demi-coups (camp au trait / autre camp).
#pragma once
#include "pos.h"
#include <memory>
#ifndef HSIZE
#define HSIZE 256
#endif
constexpr int H=HSIZE,NKB=8,NIN=768*NKB,NOB=8,NHEAD=5,QA=255,QB=64;constexpr float VSCALE=200.f;
extern const uint8_t KB[64];
inline int persp_o(int c,int k){return (c?56:0)^((k&7)<4?7:0);}           // roi ramené sur l'aile roi (colonnes e-h)
inline int kbucket(int c,int k){return KB[k^persp_o(c,k)];}
inline int fidx(int c,int o,int kb,int p,int s){return kb*768+(((p/6)!=c)*6+p%6)*64+(s^o);}
inline int obucket(const Pos&p){return std::min(7,(popc(p.all())-1)/4);}
struct alignas(64) Net{int16_t ft[NIN][H];int16_t ftb[H];int16_t out[NOB][NHEAD][2*H];int32_t outb[NOB][NHEAD];
  bool load(const char*path);bool load_mem(const uint8_t*d,size_t n);};
constexpr size_t NET_BYTES=8+sizeof(int16_t)*(size_t)(NIN*H+H+NOB*NHEAD*2*H)+4*NOB*NHEAD;
constexpr size_t NPARAMS=(size_t)NIN*H+H+NOB*NHEAD*2*H+NOB*NHEAD;
struct alignas(64) Acc{int16_t v[2][H];bool ok[2];bool refresh[2];Dirty d;};
struct Finny{struct alignas(64) E{int16_t v[H];U64 bb[12];};E e[2][NKB*2];void reset(const Net&n);};
struct NNUE{const Net*net=nullptr;std::vector<Acc> st;std::unique_ptr<Finny> fin;int top=0;
  void init(const Net*n);void root(const Pos&p);
  void push(const Pos&after,const Dirty&d,bool null=false);void pop(){top--;}
  void ensure(const Pos&p);
  int value(const Pos&p);             // centipions, camp au trait
  float sacrifice(const Pos&p,int side); float craque(const Pos&p,int side); // probabilités 0..1 au profit de « side »
private: void refresh(const Pos&p,int c);float head(const Pos&p,int h);};
