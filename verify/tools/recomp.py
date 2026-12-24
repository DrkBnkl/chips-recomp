#!/usr/bin/env python3
"""Static recompiler: basic blocks found by the analyser -> C source.
usage: recomp.py out.c blocks.txt [blocks2.txt ...]"""
import sys; sys.path.insert(0,sys.path[0]); from m65 import *
out=sys.argv[1]; raw={}
for f in sys.argv[2:]:
    for l in open(f):
        p,e,_,h=l.split(); k=(int(p,16),bytes.fromhex(h)); raw[k]=raw.get(k,0)|int(e)
def insns(pc,b):
    i=0
    while i<len(b): n=length(b[i]); yield pc+i,b[i:i+n]; i+=n
# 1. drop never-executed blocks that disagree with the instruction grid of executed code
head,tail=set(),set()
for (pc,b),e in raw.items():
    if e:
        for a,i in insns(pc,b): head.add(a); tail.update(range(a+1,a+len(i)))
def sane(pc,b):
    for a,i in insns(pc,b):
        if a in tail and a not in head: return False
        if any(x in head and x not in tail for x in range(a+1,a+len(i))): return False
    return True
blocks={k:e for k,e in raw.items() if e or sane(*k)}
# 2. operand bytes that the program itself rewrites are read at run time
targets=set()
for pc,b in blocks:
    for a,i in insns(pc,b):
        m,mode,_=T[i[0]]
        if m in WRITES and mode=='abs': targets.add(i[1]|i[2]<<8)
dyn=set(); opw=set()
for pc,b in blocks:
    for a,i in insns(pc,b):
        if a in targets: opw.add(a)
        for x in range(a+1,a+len(i)):
            if x in targets: dyn.add(x)
groups={}
for (pc,b),e in blocks.items():
    groups.setdefault((pc,tuple((i[0]) for _,i in insns(pc,b))),[]).append((b,e))
for (pc,sk),v in groups.items():
    ex=[b for b,e in v if e]
    if len(ex)>1:
        for n in range(len(ex[0])):
            if len({b[n] for b in ex})>1: dyn.add(pc+n)
final={}
for (pc,sk),v in groups.items():
    for b,e in v:
        m=bytes(0 if pc+n in dyn and n not in {a-pc for a,_ in insns(pc,b)} else 255 for n in range(len(b)))
        key=(pc,bytes(x&y for x,y in zip(b,m)),m); final[key]=final.get(key,0)|e
order=sorted(final)
o=open(out,'w'); w=o.write
w('/* GENERATED from the game ROM by recomp.py - do not edit.\n   %d basic blocks. */\n#include "ops.h"\n#include "recomp.h"\n/* leave the block if a store has just changed one of its remaining bytes */\n#define CHK(n,e) if (code_gen!=g) { if (code_wr>=n && code_wr<e) { PC=n; return; } g=code_gen; }\n\n'%len(order))
labels={k[0] for k in order}
names=[]
for idx,(pc,b,m) in enumerate(order):
    nm='L_%04X'%pc; 
    if idx and order[idx-1][0]==pc or idx+1<len(order) and order[idx+1][0]==pc: nm+='_%d'%idx
    names.append(nm); body=[]; wr=False; L=list(insns(pc,b))
    for q,(a,i) in enumerate(L):
        def B(n): return 'ram[0x%04X]'%(a+n) if (a+n) in dyn else '0x%02X'%i[n]
        nxt='0x%04X'%((a+len(i))&0xffff)
        b1=B(1) if len(i)>1 else '0'
        ww='0'
        if len(i)==3: ww='0x%04X'%(i[1]|i[2]<<8) if a+1 not in dyn and a+2 not in dyn else '(%s|%s<<8)'%(B(1),B(2))
        tgt='0'
        if T[i[0]][1]=='rel': tgt='0x%04X'%((a+2+((i[1]^128)-128))&0xffff) if a+1 not in dyn else '(u16)(%s+(s8)%s)'%(nxt,b1)
        last=q==len(L)-1
        c=emit(i[0],b1,ww,'0x%04X'%a,nxt,tgt)
        if last and not is_end(i[0]): c+=' PC=%s;'%nxt
        elif not last and T[i[0]][0] in WRITES and T[i[0]][1]!='acc' and T[i[0]][1] not in('zp','zpx','zpy'): c+=' CHK(%s,0x%04X)'%(nxt,pc+len(b)); wr=True
        d=disasm(a,i)+('  (operand patched at run time)' if any(x in dyn for x in range(a+1,a+len(i))) else '')
        body.append('    %-78s /* %04X %s */\n'%(c,a,d))
    w('static void %s(void) {\n%s%s}\n'%(nm,'    u32 g=code_gen;\n' if wr else '',''.join(body)))
w('\n')
for i,(pc,b,m) in enumerate(order):
    w('static const u8 b%d[]={%s}'%(i,','.join(map(str,b))))
    if 0 in m: w(', m%d[]={%s}'%(i,','.join(map(str,m))))
    w(';\n')
w('const Block blocks[]={\n')
for i,(pc,b,m) in enumerate(order): w(' {0x%04X,%d,b%d,%s,%s},\n'%(pc,len(b),i,'m%d'%i if 0 in m else '0',names[i]))
w('};\nconst int n_blocks=%d;\n'%len(order))
print('%d blocks (%d seen running), %d patched operand bytes: %s'%(len(order),sum(final.values()),len(dyn),' '.join('%04X'%x for x in sorted(dyn))))
if opw: print('opcode bytes with a direct write:',' '.join('%04X'%x for x in sorted(opw)))
