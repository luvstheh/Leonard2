#include "nnue.h"
#include <cmath>
const uint8_t KB[64]={3,2,1,0,0,1,2,3, 5,5,4,4,4,4,5,5, 6,6,6,6,6,6,6,6, 6,6,6,6,6,6,6,6, 7,7,7,7,7,7,7,7, 7,7,7,7,7,7,7,7, 7,7,7,7,7,7,7,7, 7,7,7,7,7,7,7,7};
bool Net::load_mem(const uint8_t*d,size_t n){if(n!=NET_BYTES||memcmp(d,"APR3",4))return false;int32_t h;memcpy(&h,d+4,4);if(h!=H)return false;d+=8;
  memcpy(ft,d,sizeof ft);d+=sizeof ft;memcpy(ftb,d,sizeof ftb);d+=sizeof ftb;memcpy(out,d,sizeof out);d+=sizeof out;memcpy(outb,d,sizeof outb);return true;}
bool Net::load(const char*path){FILE*f=fopen(path,"rb");if(!f)return false;std::vector<uint8_t> b(NET_BYTES+1);size_t n=fread(b.data(),1,b.size(),f);fclose(f);return load_mem(b.data(),n);}
void Finny::reset(const Net&n){for(auto&a:e)for(auto&x:a){memcpy(x.v,n.ftb,sizeof x.v);memset(x.bb,0,sizeof x.bb);}}
void NNUE::init(const Net*n){net=n;if(!n)return;st.resize(260);if(!fin)fin.reset(new Finny);fin->reset(*n);top=0;}
void NNUE::root(const Pos&p){if(!net)return;top=0;Acc&a=st[0];a.ok[0]=a.ok[1]=false;a.refresh[0]=a.refresh[1]=true;ensure(p);}
void NNUE::push(const Pos&n,const Dirty&d,bool null){if(!net)return;Acc&a=st[++top];a.ok[0]=a.ok[1]=false;a.refresh[0]=a.refresh[1]=false;if(null){a.d.na=a.d.ns=0;return;}a.d=d;
  int p=d.ap[0];if(p%6==K){int c=p/6,t=d.as[0],f=0;for(int i=0;i<d.ns;i++)if(d.sp[i]==p)f=d.ss[i];if(persp_o(c,f)!=persp_o(c,t)||kbucket(c,f)!=kbucket(c,t))a.refresh[c]=true;}(void)n;}
void NNUE::refresh(const Pos&p,int c){int k=p.ksq(c),o=persp_o(c,k),kb=kbucket(c,k);auto&e=fin->e[c][kb*2+((o&7)!=0)];
  for(int q=0;q<12;q++){U64 b=p.pcs(q/6,q%6),ad=b&~e.bb[q],su=e.bb[q]&~b;e.bb[q]=b;
    while(ad){const int16_t*w=net->ft[fidx(c,o,kb,q,poplsb(ad))];for(int i=0;i<H;i++)e.v[i]+=w[i];}
    while(su){const int16_t*w=net->ft[fidx(c,o,kb,q,poplsb(su))];for(int i=0;i<H;i++)e.v[i]-=w[i];}}
  memcpy(st[top].v[c],e.v,sizeof e.v);st[top].ok[c]=true;}
void NNUE::ensure(const Pos&p){for(int c=0;c<2;c++){if(st[top].ok[c])continue;int j=top;while(!st[j].ok[c]&&!st[j].refresh[c]&&j>0)j--;
    if(!st[j].ok[c]){refresh(p,c);continue;}
    int k=p.ksq(c),o=persp_o(c,k),kb=kbucket(c,k);
    for(;j<top;j++){Acc&a=st[j+1];const int16_t*__restrict s=st[j].v[c];int16_t*__restrict t=a.v[c];const Dirty&d=a.d;
      if(d.na==1&&d.ns==1){const int16_t*__restrict x=net->ft[fidx(c,o,kb,d.ap[0],d.as[0])],*__restrict y=net->ft[fidx(c,o,kb,d.sp[0],d.ss[0])];for(int i=0;i<H;i++)t[i]=s[i]+x[i]-y[i];}
      else if(d.na==1&&d.ns==2){const int16_t*__restrict x=net->ft[fidx(c,o,kb,d.ap[0],d.as[0])],*__restrict y=net->ft[fidx(c,o,kb,d.sp[0],d.ss[0])],*__restrict z=net->ft[fidx(c,o,kb,d.sp[1],d.ss[1])];for(int i=0;i<H;i++)t[i]=s[i]+x[i]-y[i]-z[i];}
      else{memcpy(t,s,sizeof(int16_t)*H);for(int q=0;q<d.na;q++){const int16_t*x=net->ft[fidx(c,o,kb,d.ap[q],d.as[q])];for(int i=0;i<H;i++)t[i]+=x[i];}for(int q=0;q<d.ns;q++){const int16_t*x=net->ft[fidx(c,o,kb,d.sp[q],d.ss[q])];for(int i=0;i<H;i++)t[i]-=x[i];}}
      a.ok[c]=true;}}}
static int32_t dot(const int16_t*__restrict a,const int16_t*__restrict w){int32_t s=0;for(int i=0;i<H;i++){int16_t v=std::min<int16_t>(std::max<int16_t>(a[i],0),QA);int16_t t=(int16_t)(v*w[i]);s+=(int32_t)t*v;}return s;}
float NNUE::head(const Pos&p,int h){ensure(p);int b=obucket(p);const int16_t*w=net->out[b][h];int64_t s=(int64_t)dot(st[top].v[p.stm],w)+dot(st[top].v[p.stm^1],w+H);return ((float)s/QA+net->outb[b][h])/(QA*QB);}
int NNUE::value(const Pos&p){return (int)(head(p,0)*VSCALE);}
float NNUE::sacrifice(const Pos&p,int side){return 1.f/(1.f+std::exp(-head(p,side==p.stm?1:2)));}
float NNUE::craque(const Pos&p,int side){return 1.f/(1.f+std::exp(-head(p,side==p.stm?3:4)));}
