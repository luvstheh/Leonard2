// Évaluation d'Apprenti 1 (816 poids appris) : sert seulement de professeur pour la toute première génération.
#include "pos.h"
static const int G4[816]={
#include "g4.inc"
};
int hce(const Pos&p){static const int PH[6]={0,1,1,2,4,0};int mg=0,eg=0,ph=0;const int*w=G4;
  U64 pf[2]={p.pcs(0,P),p.pcs(1,P)};
  for(U64 b=p.all();b;){int s=poplsb(b),q=p.mail[s],t=q%6,c=q/6,i=c?s^56:s,sg=c?-1:1;mg+=sg*(w[t]+w[12+t*64+i]);eg+=sg*(w[6+t]+w[396+t*64+i]);ph+=PH[t];
    const U64 FA=0x0101010101010101ULL;int f=s&7,r=s>>3;U64 fm=FA<<f,adj=(f?FA<<(f-1):0)|(f<7?FA<<(f+1):0);
    if(t==P){if(popc(pf[c]&fm)>1){mg+=sg*w[808];eg+=sg*w[809];}if(!(pf[c]&adj)){mg+=sg*w[810];eg+=sg*w[811];}
      U64 fr=c?(r?BIT(r*8)-1:0):(r<7?~0ULL<<(r*8+8):0);if(!(pf[c^1]&(fm|adj)&fr)){int rel=c?7-r:r;if(rel>=1&&rel<7){mg+=sg*w[792+rel];eg+=sg*w[800+rel];}}}
    else if(t<K){U64 a=(t==N?KNIGHT_A[s]:t==B?bishop_a(s,p.all()):t==R?rook_a(s,p.all()):bishop_a(s,p.all())|rook_a(s,p.all()))&~p.occ[c];int m=popc(a);mg+=sg*w[780+t-1]*m;eg+=sg*w[784+t-1]*m;
      int k=p.ksq(c^1);mg+=sg*w[788+t-1]*popc(a&(KING_A[k]|BIT(k)));if(t==R&&!(pf[c]&fm))mg+=sg*w[(pf[c^1]&fm)?815:814];}}
  int bp=(popc(p.pcs(0,B))>=2)-(popc(p.pcs(1,B))>=2);mg+=bp*w[812];eg+=bp*w[813];
  ph=std::min(ph,24);int v=(mg*ph+eg*(24-ph))/24;return p.stm?-v:v;}
