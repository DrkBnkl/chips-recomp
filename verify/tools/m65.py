"""65SC02 instruction table and C emitter (shared by the analyser and the recompiler)."""
T={}
def d(s,mode,cyc):
    for tok in s.split(): m,o=tok.split(':'); T[int(o,16)]=(m,mode,cyc)
d('ORA:09 AND:29 EOR:49 ADC:69 BIT:89 LDA:A9 CMP:C9 SBC:E9 LDY:A0 LDX:A2 CPY:C0 CPX:E0','imm',2)
d('ORA:05 AND:25 EOR:45 ADC:65 STA:85 LDA:A5 CMP:C5 SBC:E5 LDY:A4 LDX:A6 CPY:C4 CPX:E4 BIT:24 STY:84 STX:86 STZ:64','zp',3)
d('TSB:04 TRB:14 ASL:06 ROL:26 LSR:46 ROR:66 DEC:C6 INC:E6','zp',5)
d('ORA:15 AND:35 EOR:55 ADC:75 STA:95 LDA:B5 CMP:D5 SBC:F5 LDY:B4 BIT:34 STY:94 STZ:74','zpx',4)
d('ASL:16 ROL:36 LSR:56 ROR:76 DEC:D6 INC:F6','zpx',6)
d('LDX:B6 STX:96','zpy',4)
d('ORA:0D AND:2D EOR:4D ADC:6D STA:8D LDA:AD CMP:CD SBC:ED LDY:AC LDX:AE CPY:CC CPX:EC BIT:2C STY:8C STX:8E STZ:9C','abs',4)
d('TSB:0C TRB:1C ASL:0E ROL:2E LSR:4E ROR:6E DEC:CE INC:EE','abs',6)
d('ORA:1D AND:3D EOR:5D ADC:7D LDA:BD CMP:DD SBC:FD LDY:BC BIT:3C','abx',4)
d('STA:9D STZ:9E','abx',5); d('ASL:1E ROL:3E LSR:5E ROR:7E','abx',6); d('DEC:DE INC:FE','abx',7)
d('ORA:19 AND:39 EOR:59 ADC:79 LDA:B9 CMP:D9 SBC:F9 LDX:BE','aby',4); d('STA:99','aby',5)
d('ORA:01 AND:21 EOR:41 ADC:61 STA:81 LDA:A1 CMP:C1 SBC:E1','izx',6)
d('ORA:11 AND:31 EOR:51 ADC:71 LDA:B1 CMP:D1 SBC:F1','izy',5); d('STA:91','izy',6)
d('ORA:12 AND:32 EOR:52 ADC:72 STA:92 LDA:B2 CMP:D2 SBC:F2','izp',5)
d('ASL:0A ROL:2A LSR:4A ROR:6A INC:1A DEC:3A','acc',2)
d('CLC:18 SEC:38 CLI:58 SEI:78 CLV:B8 CLD:D8 SED:F8 TYA:98 TAY:A8 TXA:8A TXS:9A TAX:AA TSX:BA DEX:CA INX:E8 DEY:88 INY:C8 NOP:EA','imp',2)
d('PHP:08 PHA:48 PHY:5A PHX:DA','imp',3); d('PLP:28 PLA:68 PLY:7A PLX:FA','imp',4)
d('BPL:10 BMI:30 BVC:50 BVS:70 BRA:80 BCC:90 BCS:B0 BNE:D0 BEQ:F0','rel',2)
d('JMP:4C','abs',3); d('JSR:20','abs',6); d('JMP:6C','ind',6); d('JMP:7C','iax',6)
d('BRK:00','imm',7); d('RTI:40 RTS:60','imp',6)
d('NOP:02 NOP:22 NOP:42 NOP:62 NOP:82 NOP:C2 NOP:E2','imm',2)
d('NOP:44','zp',3); d('NOP:54 NOP:D4 NOP:F4','zpx',4); d('NOP:5C','abs',8); d('NOP:DC NOP:FC','abs',4)
ODD={o for o in range(256) if o not in T or (T[o][0]=='NOP' and o!=0xEA)}|{0}  # BRK and reserved opcodes: data, unless seen running
for o in range(256):
    if o not in T: T[o]=('NOP','imp',1)
LEN={'imp':1,'acc':1,'imm':2,'zp':2,'zpx':2,'zpy':2,'izx':2,'izy':2,'izp':2,'rel':2,'abs':3,'abx':3,'aby':3,'ind':3,'iax':3}
FMT={'imp':'','acc':' A','imm':' #$%02X','zp':' $%02X','zpx':' $%02X,X','zpy':' $%02X,Y','izx':' ($%02X,X)','izy':' ($%02X),Y',
     'izp':' ($%02X)','abs':' $%04X','abx':' $%04X,X','aby':' $%04X,Y','ind':' ($%04X)','iax':' ($%04X,X)'}
BR={'BPL':'!fN','BMI':'fN','BVC':'!fV','BVS':'fV','BRA':'1','BCC':'!fC','BCS':'fC','BNE':'!fZ','BEQ':'fZ'}
ENDS=set(BR)|{'JMP','JSR','RTS','RTI','BRK'}
WRITES={'STA','STX','STY','STZ','TSB','TRB','ASL','ROL','LSR','ROR','DEC','INC'}
def length(o): return LEN[T[o][1]]
def is_end(o): return T[o][0] in ENDS
def disasm(pc,b):
    m,mode,_=T[b[0]]
    if mode=='rel': return '%s $%04X'%(m,(pc+2+((b[1]^128)-128))&0xffff)
    f=FMT[mode]
    if '%' not in f: return m+f
    return m+f%(b[1] if len(b)==2 else b[1]|b[2]<<8)
def emit(op,b1,w,pc,nxt,tgt):
    """C statement for one instruction. b1/w/pc/nxt/tgt are C expressions."""
    m,mode,cyc=T[op]; pre='now+=%d; '%(cyc*4+2); ea=None; rd=wr=None
    if mode=='imm': rd=b1
    elif mode=='zp': rd='ram[%s]'%b1; wr='WZ(%s,%%s)'%b1
    elif mode in('zpx','zpy'):
        e='(u8)(%s + %s)'%(b1,mode[2].upper()); rd='ram[%s]'%e; wr='WZ(%s,%%s)'%e
    elif mode!='imp' and mode!='acc' and mode!='rel':
        ea={'abs':w,'abx':'(u16)(%s + X)'%w,'aby':'(u16)(%s + Y)'%w,'izx':'Z16(%s + X)'%b1,
            'izy':'(u16)(Z16(%s)+Y)'%b1,'izp':'Z16(%s)'%b1,'ind':'W16(%s)'%w,'iax':'W16(%s + X)'%w}[mode]
        rd='RD(%s)'%ea; wr='WR(%s,%%s)'%ea
    if mode=='acc':
        return pre+'A=%s(A);'%{'INC':'inc8','DEC':'dec8'}.get(m,m.lower())
    if m in BR:
        c=BR[m]
        return pre+('now+=4; PC=%s;'%tgt if c=='1' else 'if (%s) { now+=4; PC=%s; } else PC=%s;'%(c,tgt,nxt))
    if m=='JMP': return pre+'PC=%s;'%(ea)
    if m=='JSR': return pre+'PUSH((%s - 1)>>8); PUSH(%s - 1); PC=%s;'%(nxt,nxt,w)
    if m=='RTS': return pre+'{ u8 l=PULL(); PC=(u16)((l|PULL()<<8)+1); }'
    if m=='RTI': return pre+'setflags(PULL()); { u8 l=PULL(); PC=l|PULL()<<8; }'
    if m=='BRK': return pre+'PUSH(%s>>8); PUSH(%s); PUSH(flags()); fI=1; fD=0; PC=W16(0xFFFE);'%(nxt,nxt)
    simple={'CLC':'fC=0;','SEC':'fC=1;','CLI':'fI=0;','SEI':'fI=1;','CLV':'fV=0;','CLD':'fD=0;','SED':'fD=1;',
     'TYA':'A=Y; NZ(A);','TAY':'Y=A; NZ(Y);','TXA':'A=X; NZ(A);','TAX':'X=A; NZ(X);','TSX':'X=S; NZ(X);','TXS':'S=X;',
     'DEX':'X--; NZ(X);','INX':'X++; NZ(X);','DEY':'Y--; NZ(Y);','INY':'Y++; NZ(Y);','NOP':'',
     'PHP':'PUSH(flags());','PHA':'PUSH(A);','PHX':'PUSH(X);','PHY':'PUSH(Y);','PLP':'setflags(PULL());',
     'PLA':'A=PULL(); NZ(A);','PLX':'X=PULL(); NZ(X);','PLY':'Y=PULL(); NZ(Y);'}
    if m in simple: return pre+simple[m]
    if m in('LDA','LDX','LDY'): return pre+'%s=%s; NZ(%s);'%(m[2],rd,m[2])
    if m in('STA','STX','STY'): return pre+wr%m[2]+';'
    if m=='STZ': return pre+wr%'0'+';'
    if m in('ORA','AND','EOR'): return pre+'A%s=%s; NZ(A);'%({'ORA':'|','AND':'&','EOR':'^'}[m],rd)
    if m in('ADC','SBC'): return pre+'%s(%s);'%(m.lower(),rd)
    if m in('CMP','CPX','CPY'): return pre+'cmp(%s,%s);'%({'CMP':'A','CPX':'X','CPY':'Y'}[m],rd)
    if m=='BIT': return pre+('fZ=!(A&%s);'%rd if mode=='imm' else 'bitt(%s);'%rd)
    f={'INC':'inc8','DEC':'dec8'}.get(m,m.lower())
    if ea: return pre+'{ u16 a=%s; WR(a,%s(RD(a))); }'%(ea,f)
    e=b1 if mode=='zp' else '(u8)(%s + X)'%b1
    return pre+'{ u8 a=%s; WZ(a,%s(ram[a])); }'%(e,f)
