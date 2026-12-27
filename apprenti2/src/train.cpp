// Entraîneur du réseau, processeur seul, sans aucune bibliothèque.
#include "learn.h"
#include <thread>
#include <cmath>
constexpr int NFA=768,NF=NIN+NFA;constexpr size_t WF=(size_t)NF*H,WT=WF+H+NOB*NHEAD*2*H+NOB*NHEAD; // poids + partie commune à toutes les zones du roi
static inline float sig(float x){return 1.f/(1.f+std::exp(-x));}
struct G{std::vector<float> g;double lv=0,la=0;U64 n=0;};
static void sample(const float*__restrict W,float*__restrict D,const Rec&r,float lambda,double&lv,double&la){
  int f[2][64],n=0,pc[32],sq[32],k[2]={0,0};int i=0;for(U64 b=r.occ;b;i++){sq[n]=poplsb(b);pc[n]=(r.pc[i/2]>>(4*(i&1)))&15;if(pc[n]==K)k[0]=sq[n];if(pc[n]==K+6)k[1]=sq[n];n++;}
  alignas(64) float a[2][H],ga[2][H];const float*bias=W+WF,*O=bias+H,*OB=O+NOB*NHEAD*2*H;
  for(int c=0;c<2;c++){int p=r.stm^c;int o=persp_o(p,k[p]),kb=kbucket(p,k[p]);memcpy(a[c],bias,sizeof a[c]);
    for(int j=0;j<n;j++){int x=fidx(p,o,0,pc[j],sq[j]);f[c][2*j]=kb*768+x;f[c][2*j+1]=NIN+x;const float*__restrict u=W+(size_t)f[c][2*j]*H,*__restrict v=W+(size_t)f[c][2*j+1]*H;float*__restrict t=a[c];for(int q=0;q<H;q++)t[q]+=u[q]+v[q];}}
  int b=std::min(7,(n-1)/4);float o[NHEAD];for(int h=0;h<NHEAD;h++){const float*__restrict w=O+(b*NHEAD+h)*2*H;float s=OB[b*NHEAD+h];for(int c=0;c<2;c++)for(int q=0;q<H;q++){float x=std::min(1.f,std::max(0.f,a[c][q]));s+=x*x*w[c*H+q];}o[h]=s;}
  bool valid=r.res>>4;float wr=(r.res&15)*0.5f;if(r.stm)wr=1-wr;float t=valid?lambda*sig(r.score/VSCALE)+(1-lambda)*wr:wr;float vw=valid?1.f:0.25f;
  float pv=sig(o[0]);lv+=vw*(pv-t)*(pv-t);float e[NHEAD];e[0]=vw*(pv-t);uint8_t cu=r.stm?r.cb:r.cw,ct=r.stm?r.cw:r.cb;float lab[4]={(r.stm?r.lb:r.lw)/255.f,(r.stm?r.lw:r.lb)/255.f,cu/254.f,ct/254.f};bool kn[4]={true,true,cu!=255,ct!=255};
  for(int h=0;h<4;h++){if(!kn[h]){e[h+1]=0;continue;}float p=sig(o[h+1]);e[h+1]=(h<2?0.1f:0.25f)*(p-lab[h]);la+=-(lab[h]*std::log(p+1e-7f)+(1-lab[h])*std::log(1-p+1e-7f));}
  memset(ga,0,sizeof ga);float*DB=D+WF,*DO=DB+H,*DOB=DO+NOB*NHEAD*2*H;
  for(int h=0;h<NHEAD;h++){if(e[h]==0)continue;const float*__restrict w=O+(b*NHEAD+h)*2*H;float*__restrict dw=DO+(b*NHEAD+h)*2*H;DOB[b*NHEAD+h]+=e[h];float eh=e[h];for(int c=0;c<2;c++){float*__restrict gg=ga[c];const float*__restrict aa=a[c];for(int q=0;q<H;q++){float x=std::min(1.f,std::max(0.f,aa[q]));dw[c*H+q]+=eh*x*x;gg[q]+=eh*w[c*H+q]*2*x*(aa[q]<1.f?1.f:0.f);}}}
  for(int c=0;c<2;c++){const float*__restrict gg=ga[c];for(int q=0;q<H;q++)DB[q]+=gg[q];for(int j=0;j<2*n;j++){float*__restrict d=D+(size_t)f[c][j]*H;for(int q=0;q<H;q++)d[q]+=gg[q];}}}
static bool save(const std::vector<float>&W,const std::string&out){
  std::unique_ptr<Net> n(new Net);auto cl=[](float x){return (int16_t)std::max(-32000.f,std::min(32000.f,std::round(x)));};
  for(int i=0;i<NIN;i++)for(int q=0;q<H;q++)n->ft[i][q]=cl(QA*(W[(size_t)i*H+q]+W[(size_t)(NIN+i%768)*H+q]));for(int q=0;q<H;q++)n->ftb[q]=cl(QA*W[WF+q]);
  const float*O=W.data()+WF+H;for(int b=0;b<NOB;b++)for(int h=0;h<NHEAD;h++){for(int q=0;q<2*H;q++)n->out[b][h][q]=cl(QB*O[(b*NHEAD+h)*2*H+q]);n->outb[b][h]=(int32_t)std::round(QA*QB*O[NOB*NHEAD*2*H+b*NHEAD+h]);}
  FILE*f=fopen(out.c_str(),"wb");if(!f)return false;int32_t hh=H;fwrite("APR3",1,4,f);fwrite(&hh,4,1,f);fwrite(n->ft,1,sizeof n->ft,f);fwrite(n->ftb,1,sizeof n->ftb,f);fwrite(n->out,1,sizeof n->out,f);fwrite(n->outb,1,sizeof n->outb,f);fclose(f);
  f=fopen((out+".poids").c_str(),"wb");if(!f)return false;fwrite(&hh,4,1,f);fwrite(W.data(),4,W.size(),f);fclose(f);return true;}
bool train(const TrainCfg&c){
  std::vector<Rec> D,V;for(auto&s:c.data){FILE*f=fopen(s.c_str(),"rb");if(!f){fprintf(stderr,"données absentes : %s\n",s.c_str());continue;}fseek(f,0,SEEK_END);size_t n=ftell(f)/32;rewind(f);std::vector<Rec> t(n);n=fread(t.data(),32,n,f);fclose(f);size_t v=n/40;D.insert(D.end(),t.begin(),t.begin()+n-v);V.insert(V.end(),t.begin()+n-v,t.end());}
  if(D.size()<1000){fprintf(stderr,"pas assez de données\n");return false;}
  std::vector<float> W(WT,0.f),M(WT,0.f),U(WT,0.f);Rng g(c.seed);bool loaded=false;
  if(!c.init.empty()){FILE*f=fopen(c.init.c_str(),"rb");int32_t h=0;if(f){loaded=fread(&h,4,1,f)==1&&h==H&&fread(W.data(),4,WT,f)==WT;fclose(f);}if(!loaded){fprintf(stderr,"départ de zéro (poids absents)\n");std::fill(W.begin(),W.end(),0.f);}}
  if(!loaded){for(size_t i=(size_t)NIN*H;i<WF;i++)W[i]=(g.f()-0.5f)*0.2f;for(int q=0;q<H;q++)W[WF+q]=0.1f+0.1f*g.f();for(size_t i=WF+H;i<WT-NOB*NHEAD;i++)W[i]=(g.f()-0.5f)*0.1f;}
  printf("entraînement : %zu positions (+%zu de contrôle), %zu paramètres\n",D.size(),V.size(),NPARAMS);fflush(stdout);
  int T=c.threads;std::vector<G> gs(T);for(auto&x:gs)x.g.assign(WT,0.f);std::vector<uint32_t> ix(D.size());for(size_t i=0;i<ix.size();i++)ix[i]=i;
  size_t nb=D.size()/c.batch;if(!nb)nb=1;U64 step=0,tot=nb*c.epochs;auto t0=std::chrono::steady_clock::now();
  auto par=[&](auto fn){std::vector<std::thread> th;for(int i=1;i<T;i++)th.emplace_back(fn,i);fn(0);for(auto&t:th)t.join();};
  for(int ep=1;ep<=c.epochs;ep++){for(size_t i=ix.size()-1;i>0;i--)std::swap(ix[i],ix[g.next()%(i+1)]);double lv=0,la=0;U64 cnt=0;
    for(size_t b=0;b<nb;b++){step++;size_t s=b*c.batch,e=std::min(D.size(),s+c.batch),n=e-s;
      par([&](int t){G&x=gs[t];x.lv=x.la=0;for(size_t i=s+n*t/T;i<s+n*(t+1)/T;i++)sample(W.data(),x.g.data(),D[ix[i]],c.lambda,x.lv,x.la);});
      double pr=(double)step/tot;float lr=c.lr*(0.02+0.98*0.5*(1+std::cos(3.14159265*pr)));if(step<200&&!loaded)lr*=step/200.f;float b1=0.9f,b2=0.999f,c1=1-std::pow(b1,(double)step),c2=1-std::pow(b2,(double)step);float in=1.f/n;
      par([&](int t){size_t A=WT*t/T,B=WT*(t+1)/T;float*__restrict g0=gs[0].g.data();for(int k=1;k<T;k++){float*__restrict gk=gs[k].g.data();for(size_t i=A;i<B;i++){g0[i]+=gk[i];gk[i]=0;}}
        float*__restrict w=W.data(),*__restrict m=M.data(),*__restrict u=U.data();float l1=lr/c1,ic2=1/c2;for(size_t i=A;i<B;i++){float wd=i<(size_t)NIN*H?1-lr*(float)c.wd:1-lr*0.01f;float q=g0[i]*in;g0[i]=0;m[i]=b1*m[i]+(1-b1)*q;u[i]=b2*u[i]+(1-b2)*q*q;float x=w[i]*wd-l1*m[i]/(std::sqrt(u[i]*ic2)+1e-8f);w[i]=std::min(1.95f,std::max(-1.95f,x));}});
      for(auto&x:gs){lv+=x.lv;la+=x.la;}cnt+=n;}
    std::vector<double> vl(T,0),va(T,0);par([&](int t){std::vector<float> dm(WT);for(size_t i=V.size()*t/T;i<V.size()*(t+1)/T;i++)sample(W.data(),dm.data(),V[i],c.lambda,vl[t],va[t]);});double v1=0,v2=0;for(int t=0;t<T;t++){v1+=vl[t];v2+=va[t];}
    printf("  époque %d/%d : valeur %.5f (contrôle %.5f), audace %.4f (contrôle %.4f), %.0f s\n",ep,c.epochs,lv/cnt,v1/std::max<size_t>(1,V.size()),la/cnt,v2/std::max<size_t>(1,V.size()),std::chrono::duration<double>(std::chrono::steady_clock::now()-t0).count());fflush(stdout);}
  return save(W,c.out);}
