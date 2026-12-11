#!/usr/bin/env python3
"""Private V301 extension of the V300 closed-C fixed frame experiment.

Operate only on the already emitted native71 compiler source, not on
arbitrary assembly. Match exact paired entries and returns. Pure PUSH
frames preserve the original push/pop instructions and order. The
fixed-slot shapes use the original full-word stack adjustment and slots.
Same four-register calling ABI and restrictions as V300. Not a verifier.
"""
from pathlib import Path
import argparse,collections,re,subprocess,runpy


def off(s):
    n=int(s or '0',8)
    return n-0o1000000 if n>=0o400000 else n


def safe_prev(lines,start):
    j=start-1
    while j>=0 and (not lines[j].strip() or lines[j].strip().endswith(':')):j-=1
    prev=lines[j].strip().split()[0] if j>=0 else ''
    return prev in ('move','movei','movem','pushj','jrst','seto','setz','popj','addi','subi','jumpn','jumpe','jumpg','jumpl','jumple','jumpge','aoja','soja','aojn','sojn','add','sub','and','ior','xor','setzm','ldb','hrli','hrrz','tlz','trz')


def rewrite(src,mode):
    lines=src.splitlines(keepends=True)
    if not lines or lines[0].strip()!='.abi native71':raise ValueError('not native71 compiler source')
    pro={};fn='';edits=[]
    for i,line in enumerate(lines):
        l=line.strip()
        if re.fullmatch(r'[A-Za-z_][A-Za-z_0-9]*:',l):
            fn=l[:-1];j=i+1
            # A pure frame saves a contiguous prefix of AC10..12.
            k=0
            while j<len(lines) and k<3 and lines[j].strip()=='push 017,0%o'%(0o10+k):j+=1;k+=1
            if k and (j==len(lines) or not re.match(r'\s*push\s+0?17,0?1[0-6]\b',lines[j])):
                pro[fn]=(i+1,j,k,k,'push')
            elif i+1<len(lines):
                m=re.fullmatch(r'add 017,\[([0-7]+),,\1\]',lines[i+1].strip())
                if not m:continue
                n=int(m[1],8);j=i+2;k=0
                while j<len(lines) and k<3:
                    q=re.fullmatch(r'movem 0%o,([0-7]*)\(017\)'%(0o10+k),lines[j].strip())
                    if not q or off(q[1])+n!=k+1:break
                    j+=1;k+=1
                if k in (2,3) and k<=n<0o400000 and (j==len(lines) or not re.match(r'\s*movem\s+0?1[0-6],',lines[j])):
                    pro[fn]=(i+1,j,n,k,'fixed')
        if l!='popj 17,' or fn not in pro:continue
        a,b,n,k,kind=pro[fn]
        if mode not in (kind,'all'):continue
        if kind=='push':
            start=i-k
            if start<0 or [x.strip() for x in lines[start:i]]!=['pop 017,0%o'%(0o10+j) for j in reversed(range(k))]:continue
            # Do not absorb a suffix of a different register restore.
            if start>0 and re.fullmatch(r'\s*pop 0?17,0?1[0-6]\s*',lines[start-1]):continue
            repl='\tjrst p10frame_pop%d_v301\n'%k
        else:
            start=i-k-1
            if start<0:continue
            m=re.fullmatch(r'sub 017,\[([0-7]+),,\1\]',lines[i-1].strip())
            if not m or int(m[1],8)!=n:continue
            ok=True
            for j in range(k):
                q=re.fullmatch(r'move 0%o,([0-7]*)\(017\)'%(0o10+j),lines[start+j].strip())
                if not q or off(q[1])+n!=j+1:ok=False;break
            if not ok:continue
            repl='\tmove 7,[%o,,%o]\n\tjrst p10frame_fixed_exit%d_v301\n'%(n,n,k)
        if not safe_prev(lines,start):continue
        edits.append((start,i+1,fn,'exit',kind,k,n,repl))
    for fn in sorted({x[2] for x in edits}):
        a,b,n,k,kind=pro[fn]
        if kind=='push':
            if k==1:continue # one PUSH already minimal
            repl='\tjsp 7,p10frame_push%d_v301\n'%k
        else:repl='\tmove 0,[%o,,%o]\n\tjsp 7,p10frame_fixed_entry%d_v301\n'%(n,n,k)
        edits.append((a,b,fn,'entry',kind,k,n,repl))
    for start,end,fn,phase,kind,k,n,t in sorted(edits,reverse=True):lines[start:end]=[t]
    return ''.join(lines),edits


def helper(mode):
    s=['; V301 common native71 small-frame helpers (toolchain experiment).','.abi native71','.text']
    if mode in ('push','all'):
        # Shared fallthrough restores all contiguous prefixes in order.
        for k in (3,2,1):
            name='p10frame_pop%d_v301'%k;s+=['.globl '+name,name+':',' pop 17,%o'%(0o10+k-1)]
        s+=[' popj 17,']
        for k in (2,3):
            name='p10frame_push%d_v301'%k;s+=['.globl '+name,name+':']+[' push 17,%o'%(0o10+j) for j in range(k)]+[' jrst (7)']
    if mode in ('fixed','all'):
        for k in (2,3):
            name='p10frame_fixed_entry%d_v301'%k;s+=['.globl '+name,name+':',' move 6,17',' add 17,0']+[' movem %o,%o(6)'%(0o10+j,j+1) for j in range(k)]+[' jrst (7)']
            name='p10frame_fixed_exit%d_v301'%k;s+=['.globl '+name,name+':',' move 6,17',' sub 6,7']+[' move %o,%o(6)'%(0o10+j,j+1) for j in range(k)]+[' move 17,6',' popj 17,']
    return '\n'.join(s)+'\n'


def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('objects',type=Path);p.add_argument('output',type=Path);p.add_argument('--mode',choices=('push','fixed','all'),required=True);p.add_argument('--closed-c-domain',action='store_true',required=True);a=p.parse_args();a.output.mkdir();out=[];counts=collections.Counter();sites=[]
    for i,p in enumerate(map(Path,a.objects.read_text().splitlines())):
        # V300's changed compiler-generated objects; never rewrite a
        # handwritten DSH/library module or the V300 helper itself.
        if not re.fullmatch(r'\d\d-[a-zA-Z0-9_]+\.dobj',p.name):out.append(p);continue
        src=p.with_suffix('.s');s=src.read_text();control=a.output/('%02d-control.dobj'%i)
        subprocess.run(['das','-F','-C','-O',str(control),str(src)],check=True)
        if control.read_bytes()!=p.read_bytes():raise ValueError('source mismatch '+str(src))
        t,edits=rewrite(s,a.mode)
        if not edits:out.append(p);continue
        dest=a.output/('%02d-%s.s'%(i,src.stem.split('-',1)[-1]));dest.write_text(t);obj=dest.with_suffix('.dobj');subprocess.run(['das','-F','-C','-O',str(obj),str(dest)],check=True);out.append(obj)
        for start,end,fn,phase,kind,k,n,txt in edits:
            gross=end-start-len(txt.splitlines());counts[kind,phase,k]+=1;sites.append((src.name,fn,start+1,end,kind,phase,k,n,gross))
    h=a.output/'p10frame_small_v301.s';h.write_text(helper(a.mode));obj=h.with_suffix('.dobj');subprocess.run(['das','-F','-C','-O',str(obj),str(h)],check=True);out.append(obj)
    (a.output/'objects.list').write_text(''.join(str(p)+'\n' for p in out));(a.output/'sites.tsv').write_text('source\tfunction\tfirst_line\tlast_line\tkind\tphase\tsaved\tframe\tgross_words\n'+''.join('\t'.join(map(str,row))+'\n' for row in sites));print(a.mode,counts,'gross',sum(x[-1] for x in sites),flush=True)


if __name__=='__main__':main()
