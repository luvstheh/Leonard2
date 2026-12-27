# match.py "cmdA" "optsA" "cmdB" "optsB" parties base inc [graine] [pgn] : moteurs UCI externes, 2 parties à la fois
import sys,chess,chess.engine,chess.pgn,random,math,threading,shlex,time
A,oa,B,ob,n,base,inc=sys.argv[1:8];n=int(n);base=float(base);inc=float(inc);seed=int(sys.argv[8]) if len(sys.argv)>8 else 1;pg=sys.argv[9] if len(sys.argv)>9 else None
def opts(s): return {k:(int(v) if v.lstrip('-').isdigit() else (v=='true') if v in('true','false') else v) for k,v in (x.split('=') for x in s.split(',') if x)}
V={1:1,2:3,3:3,4:5,5:9}
def mat(b): return sum(V.get(p.piece_type,0)*(1 if p.color else -1) for p in b.piece_map().values())
def opening(r):
    while True:
        b=chess.Board()
        for _ in range(8):
            m=list(b.legal_moves)
            if not m: break
            b.push(r.choice(m))
        if not b.is_game_over(): yield b
jobs=[];chk=chess.engine.SimpleEngine.popen_uci(shlex.split(A))

for i in range((n+1)//2):
    r=random.Random(seed*1000+i)
    for b in opening(r):
        if abs(chk.analyse(b,chess.engine.Limit(nodes=60000))['score'].white().score(mate_score=9999))<=80: break
    jobs+=[(b,0),(b,1)]
chk.quit();jobs=jobs[:n];L=threading.Lock();R=[0,0,0];st=[[0,0,0,0,0] for _ in 'AB'];PG=open(pg,'w') if pg else None
def sac(ms,side):
    s=1 if side else -1;d=[-s*(x-ms[0]) for x in ms];w=[min(d[i:i+8]) for i in range(max(0,len(d)-7))];return max(w+[0])
def work():
    e=[chess.engine.SimpleEngine.popen_uci(shlex.split(A)),chess.engine.SimpleEngine.popen_uci(shlex.split(B))];e[0].configure(opts(oa));e[1].configure(opts(ob))
    while True:
        with L:
            if not jobs: break
            b0,c=jobs.pop(0)
        b=b0.copy();clk=[base,base];g=object();ms=[mat(b)];res=None;ck=[0,0]
        while res is None:
            if b.is_game_over(claim_draw=True): res=b.result(claim_draw=True);break
            if len(b.move_stack)>500: res='1/2-1/2';break
            i=0 if b.turn else 1;w=(i^c);t=time.time()
            r=e[w].play(b,chess.engine.Limit(white_clock=max(.01,clk[0]),black_clock=max(.01,clk[1]),white_inc=inc,black_inc=inc),game=g)
            clk[i]-=time.time()-t
            if clk[i]<-0.3: print('temps dépassé','AB'[w],round(clk[i],2),flush=True)
            clk[i]=max(clk[i],0)+inc
            if b.gives_check(r.move): ck[w]+=1
            b.push(r.move);ms.append(mat(b))
        with L:
            a=1 if res=='1/2-1/2' else (2 if (res=='1-0')==(c==0) else 0);R[2-a]+=1
            for k in(0,1):
                s=sac(ms,(k^c)==0);win=a==(2 if k==0 else 0);st[k][0]+=s>=1;st[k][1]+=s>=2;st[k][2]+=win;st[k][3]+=win and s>=2;st[k][4]+=ck[k]
            if PG: print(chess.pgn.Game.from_board(b),end='\n\n',file=PG,flush=True)
    for x in e: x.quit()
T=[threading.Thread(target=work) for _ in range(2)];[t.start() for t in T];[t.join() for t in T]
N=sum(R);s=(R[0]+.5*R[1])/N;el=lambda s:-400*math.log10(1/min(.999,max(.001,s))-1);sd=(sum(c*(v-s)**2 for c,v in zip(R,(1,.5,0)))/N/N)**.5
print(f'A +{R[0]} ={R[1]} -{R[2]}  {100*s:.1f}%  Elo {el(s):+.0f} [{el(s-1.96*sd):+.0f},{el(s+1.96*sd):+.0f}]')
for k in(0,1): print('  ','AB'[k],f'gambits {100*st[k][0]/N:.0f}%  sacrifices {100*st[k][1]/N:.0f}%  victoires {st[k][2]} dont par sacrifice {st[k][3]}  échecs/partie {st[k][4]/N:.1f}')
