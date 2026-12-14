# multiplayer in the fake game: whose machine is whose, hosting and as a guest, on the new build (where the loader cannot say)
import random,os,json,time,math,subprocess,urllib.request,urllib.error
PORT=str(random.randint(18000,18999)); os.environ['FB_PORT']=PORT
H=os.path.dirname(os.path.abspath(__file__)); bad=0
def ck(ok,w):
    global bad; bad+=not ok; print('ok  ' if ok else 'FAIL',w)
def get(full=0): return json.load(urllib.request.urlopen('http://127.0.0.1:'+PORT+'/api/state'+('?full=1' if full else ''),timeout=5))
def cmd(**k):
    r=urllib.request.Request('http://127.0.0.1:'+PORT+'/api/cmd',json.dumps(k).encode(),{'Content-Type':'application/json','X-Fleet-Board':'1'})
    try: return json.load(urllib.request.urlopen(r,timeout=5))
    except urllib.error.HTTPError as e: return json.loads(e.read() or b'{}')
def rows():
    for _ in range(40):
        try: return {l.split()[0]:[float(x) for x in l.split()[1:]] for l in open(H+'/ctl.txt')}
        except (OSError,IndexError,ValueError): time.sleep(.05)
def game(s): open(H+'/cmd.txt','w').write(s); time.sleep(1)
def run(name,env,body,bid='25c710534b58',notick=True):
    global PORT
    print('--',name); PORT=str(int(PORT)+1); os.environ['FB_PORT']=PORT
    for f in ('cmd.txt','ctl.txt','new/plan.json'):
        try: os.remove(H+'/'+f)
        except OSError: pass
    e=dict(os.environ,FB_BUILD=bid,**env); 
    if notick: e['FB_NOTICK']='1'
    L=open(H+'/mp.log','w'); p=subprocess.Popen([H+'/host.exe','200','new'],cwd=H,env=e,stdout=L,stderr=L); up()
    try: body()
    finally: p.kill(); p.wait(); L.close(); print('\n'.join('   '+l.strip() for l in open(H+'/mp.log') if 'multiplayer' in l))
def up():
    for _ in range(120):
        try:
            if get()['machines']: time.sleep(1); return
        except OSError: pass
        time.sleep(.5)
M=lambda: {m['name']:m for m in get()['machines']}
def host():
    m=M(); ck(m['hauler_2']['drivable'] and m['truck']['drivable'],'hosting: the board can drive the hauler and the truck'); ck('walker_2' in m,'a friend who never moved is seen as a person'); ck('walker_3' not in m,'an unused spare figure is not')
    p=rows()['hauler_2']; r=cmd(op='machine.goto',name='hauler_2',x=0,z=70,h=0); ck(r.get('ok'),'a hauler is sent off '+str(r.get('error',''))); near=99
    for _ in range(80): time.sleep(.25); q=rows()['hauler_2']; near=min(near,math.hypot(q[0]-0,q[1]-40))
    ck(math.hypot(q[0]-p[0],q[1]-p[1])>3,f'and drives: {math.hypot(q[0]-p[0],q[1]-p[1]):.1f} m'); ck(near>8,f'towards the friend, who stands still, it never comes nearer than {near:.1f} m: '+M()['hauler_2']['run']['why'])
    game('own 4 1'); a=rows()['hauler_2']; m=M()['hauler_2']; ck(not m['drivable'] and 'another player' in m['whyNot'],'a friend climbs in: '+m['whyNot']); c=rows()['hauler_2']; ck(c[5]==0 and c[6]==0,'the board writes nothing to it any more: %s'%c[5:9]); ck(not cmd(op='machine.goto',name='hauler_2',x=0,z=0).get('ok'),'and cannot send it')
    ck(M()['truck']['drivable'],'the truck is still ours'); game('own 4 0'); ck(M()['hauler_2']['drivable'],'the friend climbs out: ours again')
def guest(): s=get(); m=M(); ck(s['host'] is False and not m['hauler_2']['drivable'],'a guest only watches: '+m['hauler_2']['whyNot']); ck(not cmd(op='machine.goto',name='hauler_2',x=-12,z=45).get('ok'),'and cannot send a machine'); p=rows()['hauler_2']; time.sleep(2); ck(rows()['hauler_2'][:2]==p[:2],'nothing moves')
def unsure(): m=M(); ck(not any(v['drivable'] for v in m.values()),'a list that is not one entry a machine: drives none: '+m['hauler_2']['whyNot'])
def solo(): m=M(); ck(m['hauler_2']['drivable'] and 'walker_2' not in m,'alone: as before')
run('hosting, new build',dict(FB_SESSION='1',FB_FLAT='1'),host); run('a guest, new build',dict(FB_SESSION='1',FB_PLAYER='1'),guest); run('hosting, the list is not what we think',dict(FB_SESSION='1',FB_OWNERS='bad'),unsure); run('alone',{},solo)
def modded():
    m=M()
    for nm,tx,tz in (('mod_l60d',-40,90),('mod_t370',-90,-90)):
        q=m[nm]; ck(q['drivable'] and q['kind']=='hauler',f'{nm}: a mod\'s dump truck is known: '+q['whyNot']); p=rows()[nm]; r=cmd(op='machine.goto',name=nm,x=tx,z=tz); ck(r.get('ok'),'it is sent off '+str(r.get('error','')))
    t0=time.time(); 
    while time.time()-t0<60:
        time.sleep(.5); m=M()
        if all((m[n]['run'] or {}).get('st')=='parked' for n,x,z in (('mod_l60d',-40,90),('mod_t370',-90,-90))): break
    for n,x,z in (('mod_l60d',-40,90),('mod_t370',-90,-90)): d=math.hypot(m[n]['x']-x,m[n]['z']-z); ck(d<4,f'{n} arrives, {d:.1f} m from the point after {time.time()-t0:.0f} s; {(m[n]["run"] or {}).get("why")}')
    for n in ('mod_l60d','mod_t370'):
        r=cmd(op='machine.test',name=n,what='tip'); print('     lab',r); time.sleep(3.5); ck(M()[n]['bed']>15,f'{n}: its body goes up, {M()[n]["bed"]:.0f} deg')
    time.sleep(5)
    for n in ('mod_l60d','mod_t370'): print('     lower',cmd(op='machine.test',name=n,what='lower')); time.sleep(6); ck(M()[n]['bed']<26,f'{n}: and down, {M()[n]["bed"]:.0f} deg')
run('trucks that mods bring',dict(FB_FLAT='1'),modded); run('the same, steering the other way round',dict(FB_FLAT='1',FB_FLIP='1'),modded)
def bedup():
    m=M()['hauler_2']; ck(abs(m['bed']-41)<1.5,'a bed left up is seen: %.1f deg'%m['bed']); p=rows()['hauler_2']; cmd(op='machine.goto',name='hauler_2',x=0,z=70,h=0); far=0; b=41
    for _ in range(60):
        time.sleep(.2); q=rows()['hauler_2']; b=M()['hauler_2']['bed']
        if b>8: far=max(far,math.hypot(q[0]-p[0],q[1]-p[1]))
    ck(far<.6 and b<2,f'it comes down first ({b:.1f} deg now, rolled {far:.2f} m with it up)'); ck(math.hypot(q[0]-p[0],q[1]-p[1])>3,'and then it drives')
run('a bed left up',dict(FB_BED='41',FB_FLAT='1'),bedup); run('hosting, old build, the loader knows too',dict(FB_SESSION='1'),lambda:(ck(M()['hauler_2']['drivable'],'drives'),),'5c25db8fe242',False)
print('-- the game closes and is started again at once: its port is still in use')
PORT=str(int(PORT)+1); e=dict(os.environ,FB_BUILD='25c710534b58',FB_NOTICK='1',FB_PORT=PORT); L=open(H+'/mp.log','w'); a=subprocess.Popen([H+'/host.exe','200','new'],cwd=H,env=e,stdout=L,stderr=L); up()
b=subprocess.Popen([H+'/host.exe','200','new'],cwd=H,env=e,stdout=L,stderr=L); time.sleep(4); a.kill(); a.wait(); t0=time.time(); ok=False
while time.time()-t0<170 and not ok:
    try: get(); ok=True
    except OSError: time.sleep(.5)
ck(ok,f'the board opens by itself, {time.time()-t0:.0f} s after the first game closed'); b.kill(); b.wait(); L.close()
print('FAILED' if bad else 'PASSED',bad)
