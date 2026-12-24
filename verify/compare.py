#!/usr/bin/env python3
"""Plays the original and the reconstruction with the same random input and compares
every finished picture and the game state. usage: compare.py rom [pictures] [seed] [level ...]"""
import sys,random,subprocess,os
from concurrent.futures import ThreadPoolExecutor
rom=sys.argv[1]; N=int(sys.argv[2]) if len(sys.argv)>2 else 600; seed=int(sys.argv[3]) if len(sys.argv)>3 else 1
levels=[int(x)-1 for x in sys.argv[4:]] or range(149)
lo=hi=0
def rng():
    global lo,hi
    t=((lo>>2)-lo-(0 if lo>>1&1 else 1))&255; top=hi>>7
    hi=(hi<<1|t&1)&255; lo=lo>>1|top<<7
    return lo^hi
def letter():
    while 1:
        v=rng()&31
        if v<26: return v+12
words={}
for i in range(256): words[(-i)%256]=[letter() for _ in range(4)]
for i in (0x61,0x6A,0x71): words[i][0]=letter()
def script(level):
    R=random.Random(seed*1000+level); o=[]; t=20
    for i in range(5):
        if i==4: o+=['%d m %x %x'%(t,0x268B+k,words[level][k]) for k in range(4)]; t+=1
        o+=['%d 1 0'%t,'%d 0 0'%(t+3)]; t+=9
    end=t+N
    while t<end:
        x=R.random()
        if x<.9: b=R.choice([16,32,64,128]); d=R.choice([2,2,4,8,16])
        elif x<.95: b=1; d=2
        elif x<.965: b=R.choice([2,4,8]); d=2
        else: b=0; d=R.choice([3,20])
        o.append('%d %x 0'%(t,b)); t+=d
        if R.random()<.02: o+=['%d 0 1'%t,'%d 0 0'%(t+3),'%d 0 1'%(t+10),'%d 0 0'%(t+13)]; t+=16
        if x>=.9: o.append('%d 0 0'%t); t+=3
    return '\n'.join(o+['%d q'%(t+2)])+'\n'
def run(l):
    p='build/v%d'%l; open(p+'.txt','w').write(script(l)); r=[]
    for e in ('original','native'):
        subprocess.run(['build/'+e,rom,p+'.txt',p+'.'+e],stderr=subprocess.DEVNULL); r.append(open(p+'.'+e).read().split('\n'))
    bad=next((i for i,(a,b) in enumerate(zip(*r)) if a!=b),None)
    if bad is None and len(r[0])!=len(r[1]): bad=min(map(len,r))
    for x in ('.txt','.original','.native'): os.remove(p+x)
    return l,len(r[1])-1,bad
total=errors=0
with ThreadPoolExecutor(os.cpu_count()) as ex:
    for l,n,bad in ex.map(run,levels):
        total+=n
        if bad is not None or n<1: errors+=1; print('Level %d: Abweichung ab Bild %s'%(l+1,bad))
print('%d Level, %d Bilder verglichen, %d Level mit Abweichung'%(len(levels),total,errors)); sys.exit(errors>0)
