# the board on a game build it does not know, with and without a tick: it must not touch the site, hook or fall over
import random,os,subprocess,time,json,urllib.request,re
PORT=str(random.randint(18000,18999)); os.environ['FB_PORT']=PORT
H=os.path.dirname(os.path.abspath(__file__)); bad=0
def ck(ok,w):
    global bad; bad+=not ok; print('ok  ' if ok else 'FAIL',w)
for nt in (0,1):
    e=dict(os.environ,FB_BUILD='0123456789ab'); 
    if nt: e['FB_NOTICK']='1'
    L=open(H+'/unk.log','w'); p=subprocess.Popen([H+'/host.exe','14','new'],cwd=H,env=e,stdout=L,stderr=L); time.sleep(6); page=None
    try: page=json.load(urllib.request.urlopen('http://127.0.0.1:'+PORT+'/api/state',timeout=3))
    except Exception as x: page=None
    if not nt:
        for q in ('terrain','trees','features'):
            try: urllib.request.urlopen('http://127.0.0.1:'+PORT+'/api/'+q,timeout=3).read()
            except Exception: pass
        r=urllib.request.Request('http://127.0.0.1:'+PORT+'/api/cmd',json.dumps(dict(op='machine.test',name='hauler_2',what='creep')).encode(),{'Content-Type':'application/json','X-Fleet-Board':'1'})
        try: print('    a command answers:',urllib.request.urlopen(r,timeout=3).read()[:120])
        except urllib.error.HTTPError as x: print('    a command answers:',x.read()[:120])
    p.wait(40); L.close(); t=open(H+'/unk.log').read(); n='no tick' if nt else 'with tick'
    ck(p.returncode==0,n+': runs to its end'); ck('HookCall asked' not in t and 'hook none' in t,n+': no hook asked for'); ck(set(re.findall(r'touched (\d+)',t))=={'0'},n+': the site is never touched, not even behind a guard')
    ck((page is None) if nt else (page is not None and page['machines']==[]),n+(': does nothing at all' if nt else ': the page works, with no machines'))
    print('   '+'\n   '.join(l for l in t.splitlines() if '[log]' in l))
print('FAILED' if bad else 'PASSED',bad)
