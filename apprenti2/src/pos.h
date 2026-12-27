// Plateau en bitboards, copie à chaque coup.
#pragma once
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>
#include <sstream>
#include <cstdio>
#include <cstdlib>
#include <algorithm>
typedef uint64_t U64; typedef uint16_t Move;
enum { P, N, B, R, Q, K, NONE = 12 };      // pièce = type + 6*couleur
enum { WHITE, BLACK };
enum { M_QUIET=0, M_DOUBLE=1, M_CASTLE=2, M_CAP=4, M_EP=5, M_PROMO=8 }; // promo : 8+(N..Q -1), +4 si prise
inline int mfrom(Move m){return m&63;} inline int mto(Move m){return (m>>6)&63;} inline int mflag(Move m){return m>>12;}
inline Move mk(int f,int t,int fl){return (Move)(f|(t<<6)|(fl<<12));}
inline bool is_cap(Move m){return mflag(m)&4;} inline bool is_promo(Move m){return mflag(m)&8;}
inline int promo_t(Move m){return N+(mflag(m)&3);}
inline int lsb(U64 b){return __builtin_ctzll(b);} inline int msb(U64 b){return 63-__builtin_clzll(b);}
inline int popc(U64 b){return __builtin_popcountll(b);} inline int poplsb(U64&b){int s=lsb(b);b&=b-1;return s;}
#define BIT(s) (1ULL<<(s))
struct Rng{U64 s; explicit Rng(U64 x=1):s(x*0x9E3779B97F4A7C15ULL|1){} U64 next(){s^=s<<13;s^=s>>7;s^=s<<17;return s*0x2545F4914F6CDD1DULL;} int below(int n){return (int)((next()>>32)%n);} float f(){return (next()>>40)/float(1<<24);} };

struct Magic{U64 mask,magic;U64*att;int shift;};
extern U64 PAWN_A[2][64],KNIGHT_A[64],KING_A[64]; extern Magic BM[64],RM[64];
extern U64 Z_P[12][64],Z_S,Z_C[16],Z_E[8]; extern uint8_t CMASK[64];
void init_tables();
inline U64 bishop_a(int s,U64 o){const Magic&m=BM[s];return m.att[((o&m.mask)*m.magic)>>m.shift];}
inline U64 rook_a(int s,U64 o){const Magic&m=RM[s];return m.att[((o&m.mask)*m.magic)>>m.shift];}

struct Dirty{int na=0,ns=0;uint8_t ap[2],as[2],sp[2],ss[2]; void add(int p,int s){ap[na]=p;as[na++]=s;} void sub(int p,int s){sp[ns]=p;ss[ns++]=s;}};
struct MoveList{Move m[256];int sc[256];int n=0;void push(Move x){m[n++]=x;}};

struct Pos{
  U64 bb[6],occ[2],hash,checkers; uint8_t mail[64]; uint8_t stm,castle,ep; uint16_t half,full;
  U64 all()const{return occ[0]|occ[1];} U64 pcs(int c,int t)const{return bb[t]&occ[c];} int ksq(int c)const{return lsb(bb[K]&occ[c]);}
  void put(int p,int s){bb[p%6]|=BIT(s);occ[p/6]|=BIT(s);mail[s]=p;hash^=Z_P[p][s];}
  void rem(int s){int p=mail[s];bb[p%6]^=BIT(s);occ[p/6]^=BIT(s);mail[s]=NONE;hash^=Z_P[p][s];}
  U64 attackers(int s,U64 o)const{return (PAWN_A[BLACK][s]&bb[P]&occ[WHITE])|(PAWN_A[WHITE][s]&bb[P]&occ[BLACK])|(KNIGHT_A[s]&bb[N])|(KING_A[s]&bb[K])|(bishop_a(s,o)&(bb[B]|bb[Q]))|(rook_a(s,o)&(bb[R]|bb[Q]));}
  bool attacked(int s,int by)const{U64 o=all();return (PAWN_A[by^1][s]&pcs(by,P))||(KNIGHT_A[s]&pcs(by,N))||(KING_A[s]&pcs(by,K))||(bishop_a(s,o)&(bb[B]|bb[Q])&occ[by])||(rook_a(s,o)&(bb[R]|bb[Q])&occ[by]);}
  bool nonpawn(int c)const{return occ[c]&~(bb[P]|bb[K]);}
  bool set(const std::string&fen);
  std::string fen()const;
  void gen(MoveList&l,bool caps)const;
  bool make(Move m,Pos&n,Dirty&d)const;   // faux si le coup est illégal
  void make_null(Pos&n)const{n=*this;if(ep<64)n.hash^=Z_E[ep&7];n.ep=64;n.stm^=1;n.hash^=Z_S;n.half++;n.checkers=0;}
  bool see(Move m,int thr)const;
};
std::string mstr(Move m);
Move parse_move(const Pos&p,const std::string&s);
void legal(const Pos&p,MoveList&out);
U64 perft(const Pos&p,int d);
extern const char*STARTFEN;
inline int material(const Pos&p,int c){static const int v[5]={1,3,3,5,9};int s=0;for(int t=0;t<5;t++)s+=v[t]*popc(p.pcs(c,t));return s;}
