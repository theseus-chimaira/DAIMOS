#!/usr/bin/env python3
"""Private size experiment for exact native71 GCC frame sequences.

Only closed compiler-produced C, four register arguments, no inline ASM,
computed interior entry, code-address arithmetic or asynchronous frame
inspection contract. Not a general assembler optimizer or verifier.
"""
from pathlib import Path
import argparse,collections,re,subprocess


def off(s):
    n=int(s or '0',8)
    return n-0o1000000 if n>=0o400000 else n


def rewrite(src, mode):
    lines=src.splitlines(keepends=True)
    fn='';pro={};epi=[];edits=[]
    if not lines[0].strip()=='.abi native71':
        raise ValueError('not native71 compiler source')
    for i,line in enumerate(lines):
        l=line.strip()
        if re.fullmatch(r'[A-Za-z_][A-Za-z_0-9]*:',l):fn=l[:-1]
        m=re.fullmatch(r'add 017,\[([0-7]+),,\1\]',l)
        if m and i and lines[i-1].strip()==fn+':':
            n=int(m[1],8);j=i+1;special=False
            q=re.fullmatch(r'movem 016,([0-7]+)\(017\)',lines[j].strip())
            if q and off(q[1])+n==1:special=True;j+=1
            a=re.fullmatch(r'movei 0,([0-7]+)\(017\)',lines[j].strip())
            z=re.fullmatch(r'blt 0,([0-7]*)\(017\)',lines[j+2].strip())
            if a and z and lines[j+1].strip()=='hrli 0,010':
                k=off(a[1])+n;e=off(z[1])+n
                if (special,k,e) in ((False,1,4),(False,1,5),(False,1,6),(True,2,7)) and e<=n<0o400000:
                    assert fn not in pro
                    pro[fn]=(i,j+3,n,e,special)
        if l!='movei 0,010' or i+4>=len(lines):continue
        a=re.fullmatch(r'hrli 0,([0-7]+)\(017\)',lines[i+1].strip());z=re.fullmatch(r'blt 0,0?1([345])',lines[i+2].strip());m=re.fullmatch(r'sub 017,\[([0-7]+),,\1\]',lines[i+3].strip())
        if not (a and z and m and lines[i+4].strip()=='popj 17,'):continue
        n=int(m[1],8);k=off(a[1])+n;e=int(z[1])+1;start=i;special=k==2
        if special:
            q=re.fullmatch(r'move 016,([0-7]+)\(017\)',lines[i-1].strip())
            if not(q and off(q[1])+n==1 and e==6):continue
            start-=1;e=7
        elif k!=1:continue
        if fn not in pro or pro[fn][2:]!=(n,e,special):continue
        # Consecutive exact source instructions, no interior label.
        # Allow a preceding label but inspect its actual predecessor too.
        j=start-1
        while j>=0 and (not lines[j].strip() or lines[j].strip().endswith(':')):j-=1
        prev=lines[j].strip().split()[0] if j>=0 else ''
        if prev not in ('move','movei','movem','pushj','jrst','seto','setz','popj','addi','subi','jumpn','jumpe','jumpg','jumpl','jumple','jumpge','aoja','soja','aojn','sojn','add','sub','and','ior','xor','setzm','ldb','hrli','hrrz','tlz','trz'):continue
        epi.append((fn,start,i+5,n,e,special))
    # Limit both ends to paired compiler frames. No changed C source.
    for fn,start,end,n,e,sp in epi:
        if mode in ('exit','both'):
            edits.append((start,end,fn,'exit',n,e,'\tmove 7,[%o,,%o]\n\tjrst p10frame_exit%d_v300\n'%(n,n,e)))
    if mode=='both':
        for fn in sorted({x[0] for x in epi}):
            start,end,n,e,sp=pro[fn]
            edits.append((start,end,fn,'entry',n,e,'\tmove 0,[%o,,%o]\n\tjsp 7,p10frame_entry%d_v300\n'%(n,n,e)))
    for start,end,fn,kind,n,e,t in sorted(edits,reverse=True):lines[start:end]=[t]
    return ''.join(lines),edits


def helper(mode):
    s=['; V300 shared native71 fixed-frame helpers. AC0/6/7 volatile.', '.abi native71','.text']
    for e in (4,5,6,7):
        special=e==7;last=0o10+e-1-int(special);name='p10frame_exit%d_v300'%e
        s+=['.globl '+name,name+':',' move 6,17',' sub 6,7',' movei 0,10']
        if special:s+=[' move 16,1(6)']
        s+=[' hrli 0,%d(6)'%(2 if special else 1),' blt 0,%o'%last,' move 17,6',' popj 17,']
        if mode=='both':
            name='p10frame_entry%d_v300'%e
            s+=['.globl '+name,name+':',' move 6,17',' add 17,0']
            if special:s+=[' movem 16,1(6)']
            s+=[' movei 0,%d(6)'%(2 if special else 1),' hrli 0,10',' blt 0,%o(6)'%e,' jrst (7)']
    return '\n'.join(s)+'\n'


def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('objects',type=Path);p.add_argument('output',type=Path);p.add_argument('--mode',choices=('exit','both'),required=True);p.add_argument('--closed-c-domain',action='store_true',required=True);a=p.parse_args();a.output.mkdir();out=[];counts=collections.Counter();sites=[]
    for i,p in enumerate(map(Path,a.objects.read_text().splitlines())):
        src=p.with_suffix('.s')
        if not src.is_file():out.append(p);continue
        s=src.read_text();rebound=a.output/('%02d-control.dobj'%i)
        subprocess.run(['das','-F','-C','-O',str(rebound),str(src)],check=True)
        if rebound.read_bytes()!=p.read_bytes():raise ValueError('source mismatch '+str(src))
        t,edits=rewrite(s,a.mode)
        if not edits:out.append(p);continue
        dest=a.output/('%02d-%s.s'%(i,src.stem));dest.write_text(t);obj=dest.with_suffix('.dobj');subprocess.run(['das','-F','-C','-O',str(obj),str(dest)],check=True);out.append(obj)
        for start,end,fn,k,n,e,_ in edits:counts[k,e]+=1;sites.append((src.name,fn,start+1,end,k,n,e,end-start-2))
    h=a.output/'p10frame_helpers_v300.s';h.write_text(helper(a.mode));obj=h.with_suffix('.dobj');subprocess.run(['das','-F','-C','-O',str(obj),str(h)],check=True);out.append(obj)
    (a.output/'objects.list').write_text(''.join(str(p)+'\n' for p in out));(a.output/'sites.tsv').write_text('source\tfunction\tfirst_line\tlast_line\tkind\tframe\tshape\tgross_words\n'+''.join('\t'.join(map(str,row))+'\n' for row in sites));print(a.mode,counts,'gross',sum(x[-1] for x in sites))

if __name__=='__main__':main()
