import re,subprocess,os
here=os.path.dirname(os.path.abspath(__file__))
root=os.path.dirname(os.path.dirname(here)).replace('\\','/')
src=root+'/src'
out=root+'/build/hosttest'
os.makedirs(out,exist_ok=True)
t=root+'/hosttest/VideoModeTest.cpp'
heads=re.findall(r'#include "([^"]+)\.h"',open(t).read())
cpps=[src+'/'+h+'.cpp' for h in heads if os.path.exists(src+'/'+h+'.cpp') and h!='Platform/Deadline']
extra=os.environ.get('EXTRA','').split()
cpps+=[src+'/'+e for e in extra]
cmd=['clang++','-std=c++20','-Wall','-Wextra','-D_CRT_SECURE_NO_WARNINGS','-I',src,'-I',root+'/iop/monitor',t]+cpps+[here+'/stub_deadline.cpp','-o',out+'/VideoModeTest.exe']
r=subprocess.run(cmd,capture_output=True,text=True)
print('rc',r.returncode,len(cpps)); print('\n'.join(l for l in r.stderr.splitlines() if 'undefined symbol' in l or 'error' in l)[:3000])
if r.returncode==0:
    r=subprocess.run([out+'/VideoModeTest.exe'],capture_output=True,text=True); print(r.returncode); print(r.stdout[-400:])
