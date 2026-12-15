import re,subprocess,sys,os
here=os.path.dirname(os.path.abspath(__file__))
root=os.path.dirname(os.path.dirname(here)).replace('\\','/')
src=root+'/src'
out=root+'/build/hosttest'
os.makedirs(out,exist_ok=True)
inc=re.compile(r'#include "([^"]+)"')
def closure(test):
    seen=set(); cpps=set(); stack=[test]
    while stack:
        f=stack.pop()
        for h in inc.findall(open(f,errors='ignore').read()):
            for base in (src, root+'/iop/monitor'):
                hp=os.path.join(base,h)
                if os.path.exists(hp) and hp not in seen:
                    seen.add(hp); stack.append(hp)
                    cp=hp[:-2]+'.cpp'
                    if hp.endswith('.h') and os.path.exists(cp) and cp not in cpps:
                        cpps.add(cp); stack.append(cp)
    return sorted(cpps)
tests=sys.argv[1:] or sorted(f for f in os.listdir(root+'/hosttest') if f.endswith('.cpp'))
for t in tests:
    tp=root+'/hosttest/'+t
    cpps=closure(tp)
    bad=('Deadline','Pad','Lock','Thread','Event','Iop','Exec','Power','Broker','Vblank','Clock','Demangle','BootTimer','IopFile')
    cpps=[c for c in cpps if '/Gs/' not in c.replace('\\','/') and not ('/Platform/' in c.replace('\\','/') and os.path.basename(c)[:-4] in bad)]
    if 'Monitor' in t: cpps+=[root+'/iop/monitor/BatchPack.c',root+'/iop/monitor/DeviceState.c',root+'/iop/monitor/CardExports.c',root+'/iop/monitor/UsbVolume.c',root+'/iop/monitor/UsbExports.c']
    exe=out+'/'+t[:-4]+'.exe'
    cmd=['clang++','-std=c++20','-Wall','-Wextra','-D_CRT_SECURE_NO_WARNINGS','-I',src,'-I',root+'/iop/monitor',tp]+[c for c in cpps if c.endswith('.cpp')]+[here+'/stub_deadline.cpp','-o',exe]
    objs=[]
    for c in [c for c in cpps if c.endswith('.c')]:
        o=out+'/'+os.path.basename(c)+'.o'
        rr=subprocess.run(['clang','-std=c11','-Wall','-Wextra','-I',src,'-I',root+'/iop/monitor','-c',c,'-o',o],capture_output=True,text=True)
        print('C',os.path.basename(c),rr.returncode,rr.stderr[:500]); objs.append(o)
    cmd=cmd+objs
    r=subprocess.run(cmd,capture_output=True,text=True)
    print('==',t,'compile rc',r.returncode,'sources',len(cpps))
    if r.stderr.strip(): print(r.stderr[:3000])
    if r.returncode==0:
        r=subprocess.run([exe],capture_output=True,text=True)
        print('run rc',r.returncode); print(r.stdout[-600:]); print(r.stderr[-300:])
