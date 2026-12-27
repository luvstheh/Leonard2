#include "pos.h"
U64 PAWN_A[2][64],KNIGHT_A[64],KING_A[64];Magic BM[64],RM[64];U64 Z_P[12][64],Z_S,Z_C[16],Z_E[8];uint8_t CMASK[64];
static U64 BT[64*512],RT[64*4096];
const char*STARTFEN="rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1";
static U64 slide(int s,U64 o,const int d[4][2]){U64 a=0;for(int i=0;i<4;i++){int f=(s&7)+d[i][0],r=(s>>3)+d[i][1];while(f>=0&&f<8&&r>=0&&r<8){a|=BIT(r*8+f);if(o&BIT(r*8+f))break;f+=d[i][0];r+=d[i][1];}}return a;}
void init_tables(){
  static bool done=false;if(done)return;done=true;
  const int bd[4][2]={{1,1},{1,-1},{-1,1},{-1,-1}},rd[4][2]={{1,0},{-1,0},{0,1},{0,-1}};
  const int nd[8][2]={{1,2},{2,1},{-1,2},{-2,1},{1,-2},{2,-1},{-1,-2},{-2,-1}};
  for(int s=0;s<64;s++){int f=s&7,r=s>>3;auto in=[](int f,int r){return f>=0&&f<8&&r>=0&&r<8;};
    for(int c=0;c<2;c++)for(int df:{-1,1}){int rr=r+(c?-1:1);if(in(f+df,rr))PAWN_A[c][s]|=BIT(rr*8+f+df);}
    for(auto&d:nd)if(in(f+d[0],r+d[1]))KNIGHT_A[s]|=BIT((r+d[1])*8+f+d[0]);
    for(int a=-1;a<2;a++)for(int b=-1;b<2;b++)if((a||b)&&in(f+a,r+b))KING_A[s]|=BIT((r+b)*8+f+a);}
  Rng g(12345);
  U64*bt=BT,*rt=RT;static U64 oc[4096],at[4096];static int ep[4096];int cnt=0;
  for(int k=0;k<2;k++)for(int s=0;s<64;s++){
    U64 edges=((0xFFULL|0xFF00000000000000ULL)&~(0xFFULL<<(s&56)))|((0x0101010101010101ULL|0x8080808080808080ULL)&~(0x0101010101010101ULL<<(s&7)));
    Magic&m=k?RM[s]:BM[s];auto d=k?rd:bd;m.mask=slide(s,0,d)&~edges;int bits=popc(m.mask);m.shift=64-bits;m.att=k?rt:bt;
    int n=0;U64 b=0;do{oc[n]=b;at[n++]=slide(s,b,d);b=(b-m.mask)&m.mask;}while(b);
    for(;;){m.magic=g.next()&g.next()&g.next();if(popc((m.mask*m.magic)>>56)<6)continue;cnt++;bool ok=true;
      for(int i=0;i<n&&ok;i++){int x=(oc[i]*m.magic)>>m.shift;if(ep[x]!=cnt){ep[x]=cnt;m.att[x]=at[i];}else if(m.att[x]!=at[i])ok=false;}
      if(ok)break;}
    (k?rt:bt)+=n;}
  for(auto&a:Z_P)for(auto&x:a)x=g.next();Z_S=g.next();for(auto&x:Z_C)x=g.next();for(auto&x:Z_E)x=g.next();
  memset(CMASK,15,64);CMASK[0]&=~2;CMASK[7]&=~1;CMASK[4]&=~3;CMASK[56]&=~8;CMASK[63]&=~4;CMASK[60]&=~12;
}
bool Pos::set(const std::string&f){
  memset(this,0,sizeof*this);memset(mail,NONE,64);ep=64;std::istringstream is(f);std::string a,b,c="-",e="-";int h=0,fm=1;is>>a>>b>>c>>e>>h>>fm;
  int r=7,x=0;for(char ch:a){if(ch=='/'){r--;x=0;}else if(ch>='1'&&ch<='8')x+=ch-'0';else{size_t q=std::string("PNBRQKpnbrqk").find(ch);if(q==std::string::npos||r<0||x>7)return false;put((int)q,r*8+x);x++;}}
  if(popc(pcs(0,K))!=1||popc(pcs(1,K))!=1)return false;
  stm=b=="b";for(char ch:c){if(ch=='K')castle|=1;if(ch=='Q')castle|=2;if(ch=='k')castle|=4;if(ch=='q')castle|=8;}
  if(e.size()==2){int s=(e[1]-'1')*8+e[0]-'a';if(s>=0&&s<64&&(PAWN_A[stm^1][s]&pcs(stm,P)))ep=s;}
  half=h;full=fm;if(stm)hash^=Z_S;hash^=Z_C[castle];if(ep<64)hash^=Z_E[ep&7];checkers=attackers(ksq(stm),all())&occ[stm^1];return true;}
std::string Pos::fen()const{std::string s;for(int r=7;r>=0;r--){int e=0;for(int f=0;f<8;f++){int p=mail[r*8+f];if(p==NONE){e++;continue;}if(e)s+=char('0'+e);e=0;s+="PNBRQKpnbrqk"[p];}if(e)s+=char('0'+e);if(r)s+='/';}
  s+=stm?" b ":" w ";std::string c;for(int i=0;i<4;i++)if(castle>>i&1)c+="KQkq"[i];s+=c.empty()?"-":c;s+=' ';if(ep<64){s+=char('a'+(ep&7));s+=char('1'+(ep>>3));}else s+='-';return s+" "+std::to_string(half)+" "+std::to_string(full);}
void Pos::gen(MoveList&l,bool caps)const{
  int us=stm,th=us^1;U64 o=all(),en=occ[th],em=~o;U64 pw=pcs(us,P);int up=us?-8:8;
  U64 r7=us?0xFF00ULL:0xFF000000000000ULL,r3=us?0xFF0000000000ULL:0xFF0000ULL;
  auto sh=[&](U64 b){return us?b>>8:b<<8;};
  U64 pr=pw&r7,np=pw&~r7;
  for(U64 b=sh(pr)&em;b;){int t=poplsb(b);for(int q=3;q>=0;q--)l.push(mk(t-up,t,M_PROMO|q));}
  for(U64 b=pr;b;){int f=poplsb(b);for(U64 a=PAWN_A[us][f]&en;a;){int t=poplsb(a);for(int q=3;q>=0;q--)l.push(mk(f,t,M_PROMO|4|q));}}
  for(U64 b=np;b;){int f=poplsb(b);for(U64 a=PAWN_A[us][f]&en;a;)l.push(mk(f,poplsb(a),M_CAP));}
  if(ep<64)for(U64 b=PAWN_A[th][ep]&pw;b;)l.push(mk(poplsb(b),ep,M_EP));
  if(!caps){U64 s1=sh(np)&em;for(U64 b=s1;b;){int t=poplsb(b);l.push(mk(t-up,t,0));}for(U64 b=sh(s1&r3)&em;b;){int t=poplsb(b);l.push(mk(t-2*up,t,M_DOUBLE));}}
  for(int t=N;t<=K;t++)for(U64 b=pcs(us,t);b;){int f=poplsb(b);U64 a=t==N?KNIGHT_A[f]:t==B?bishop_a(f,o):t==R?rook_a(f,o):t==Q?bishop_a(f,o)|rook_a(f,o):KING_A[f];
    for(U64 x=a&en;x;)l.push(mk(f,poplsb(x),M_CAP));if(!caps)for(U64 x=a&em;x;)l.push(mk(f,poplsb(x),0));}
  if(!caps&&!checkers){int s=us?60:4;int c=us?castle>>2:castle;
    if((c&1)&&!(o&(3ULL<<(s+1)))&&!attacked(s+1,th)&&!attacked(s+2,th))l.push(mk(s,s+2,M_CASTLE));
    if((c&2)&&!(o&(7ULL<<(s-3)))&&!attacked(s-1,th)&&!attacked(s-2,th))l.push(mk(s,s-2,M_CASTLE));}
}
bool Pos::make(Move m,Pos&n,Dirty&d)const{
  n=*this;d.na=d.ns=0;int f=mfrom(m),t=mto(m),fl=mflag(m),p=mail[f],us=stm;
  if(fl==M_EP){int c=t^8;d.sub(mail[c],c);n.rem(c);}else if(fl&4){d.sub(mail[t],t);n.rem(t);}
  d.sub(p,f);n.rem(f);int q=fl&8?promo_t(m)+6*us:p;n.put(q,t);d.add(q,t);
  if(fl==M_CASTLE){int rf=t>f?f+3:f-4,rt=t>f?f+1:f-1;int r=mail[rf];d.sub(r,rf);n.rem(rf);n.put(r,rt);d.add(r,rt);}
  if(n.attacked(n.ksq(us),us^1))return false;
  if(ep<64)n.hash^=Z_E[ep&7];n.ep=64;if(fl==M_DOUBLE){int e=(f+t)/2;if(PAWN_A[us][e]&n.pcs(us^1,P)){n.ep=e;n.hash^=Z_E[e&7];}}
  n.hash^=Z_C[castle];n.castle&=CMASK[f]&CMASK[t];n.hash^=Z_C[n.castle];
  n.half=(p%6==P||(fl&4))?0:half+1;n.full+=us;n.stm^=1;n.hash^=Z_S;n.checkers=n.attackers(n.ksq(n.stm),n.all())&n.occ[us];return true;}
static const int SV[7]={100,320,330,500,950,0,0};
bool Pos::see(Move m,int thr)const{
  int f=mfrom(m),t=mto(m),fl=mflag(m);if(fl==M_CASTLE)return thr<=0;
  int g=fl==M_EP?100:mail[t]==NONE?0:SV[mail[t]%6];int nx=mail[f]%6;if(fl&8){g+=SV[promo_t(m)]-100;nx=promo_t(m);}
  int bal=g-thr;if(bal<0)return false;bal-=SV[nx];if(bal>=0)return true;
  U64 o=(all()^BIT(f))|BIT(t);if(fl==M_EP)o^=BIT(t^8);U64 dg=bb[B]|bb[Q],rq=bb[R]|bb[Q];U64 at=attackers(t,o)&o;int side=stm^1;
  for(;;){U64 my=at&occ[side];if(!my)break;int pt=P;for(;pt<K;pt++)if(my&bb[pt])break;
    o^=BIT(lsb(my&bb[pt]));if(pt==P||pt==B||pt==Q)at|=bishop_a(t,o)&dg;if(pt==R||pt==Q)at|=rook_a(t,o)&rq;at&=o;side^=1;
    bal=-bal-1-SV[pt];if(bal>=0){if(pt==K&&(at&occ[side]))side^=1;break;}}
  return side!=stm;}
std::string mstr(Move m){if(!m)return "0000";std::string s;for(int q:{mfrom(m),mto(m)}){s+=char('a'+(q&7));s+=char('1'+(q>>3));}if(is_promo(m))s+="nbrq"[mflag(m)&3];return s;}
void legal(const Pos&p,MoveList&o){MoveList l;p.gen(l,false);Pos n;Dirty d;o.n=0;for(int i=0;i<l.n;i++)if(p.make(l.m[i],n,d))o.push(l.m[i]);}
Move parse_move(const Pos&p,const std::string&s){MoveList l;legal(p,l);for(int i=0;i<l.n;i++)if(mstr(l.m[i])==s)return l.m[i];return 0;}
U64 perft(const Pos&p,int d){if(!d)return 1;MoveList l;p.gen(l,false);Pos n;Dirty x;U64 c=0;for(int i=0;i<l.n;i++)if(p.make(l.m[i],n,x))c+=perft(n,d-1);return c;}
