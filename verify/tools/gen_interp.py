import sys; sys.path.insert(0,sys.path[0]); from m65 import *
print('/* generated: analysis-only instruction stepper */\n#include "ops.h"\nconst u8 op_len[256]={%s};\nconst u8 op_kind[256]={%s};'%(
 ','.join(str(length(o)) for o in range(256)),
 ','.join(str({'JMP':2 if T[o][1]=='abs' else 3,'JSR':4,'RTS':3,'RTI':3,'BRK':3,'BRA':5}.get(T[o][0],1 if T[o][0] in BR else 0)) for o in range(256))))
print('const u8 op_odd[256]={%s};'%','.join(str(int(o in ODD)) for o in range(256)))
print('void step_insn(void){ u8 op=ram[PC], b1=ram[(u16)(PC+1)]; u16 w=b1|ram[(u16)(PC+2)]<<8; u16 pc=PC; (void)w;\n PC=(u16)(pc+op_len[op]);\n switch(op){')
for o in range(256):
    print(' case 0x%02X: { u16 nxt=PC; (void)nxt; %s break; }'%(o,emit(o,'b1','w','pc','nxt','(u16)(nxt+(s8)b1)')))
print(' }\n}')
