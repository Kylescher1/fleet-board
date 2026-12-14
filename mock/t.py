import random,os
PORT=str(random.randint(18000,18999)); os.environ['FB_PORT']=PORT
# runs a build of fleet_board.dll in the mock game.  t.py old|new
import sys,os,json,time,math,subprocess,urllib.request
H=os.path.dirname(os.path.abspath(__file__)); which=sys.argv[1]; bid=sys.argv[2] if len(sys.argv)>2 else '5c25db8fe242'; ENV=dict(os.environ,FB_BUILD=bid)
for f in ('cmd.txt','ctl.txt',which+'/plan.json'):
    try: os.remove(os.path.join(H,f))
    except OSError: pass
log=open(os.path.join(H,which+'.log'),'w'); pr=subprocess.Popen([os.path.join(H,'host.exe'),'400',which],cwd=H,env=ENV,stdout=log,stderr=log)
def cmd(**k):
    r=urllib.request.Request('http://127.0.0.1:'+PORT+'/api/cmd',json.dumps(k).encode(),{'Content-Type':'application/json','X-Fleet-Board':'1'})
    try: return json.load(urllib.request.urlopen(r,timeout=5))
    except urllib.error.HTTPError as e: return json.loads(e.read() or b'{}')
def st():
    for _ in range(20):
        try: return {l.split()[0]:[float(x) for x in l.split()[1:]] for l in open(os.path.join(H,'ctl.txt'))}
        except (OSError,IndexError,ValueError): time.sleep(.05)
fails=0
def check(ok,what):
    global fails; fails+=not ok; print('ok  ' if ok else 'FAIL',what)
try:
    time.sleep(3); S=json.load(urllib.request.urlopen('http://127.0.0.1:'+PORT+'/api/state'))
    M={m['name']:m for m in S['machines']}; print('drivable:',sorted(n for n,m in M.items() if m.get('drivable')))
    a=st(); print('engines at rest:',{n:int(v[4]) for n,v in a.items()})
    # one hand test each: creep 2 s
    for n in ('hauler_2','truck','compactor_2','hooklift','large_loader_2','dozer_2'):
        if not M.get(n,{}).get('drivable'): print('    ',n,'not drivable in this build'); continue
        p=st()[n]; r=cmd(op='machine.test',name=n,what='creep'); time.sleep(4.5); q=st()[n]
        f=(q[0]-p[0])*math.sin(p[2])+(q[1]-p[1])*math.cos(p[2]); check(r.get('ok') and f>.05,f'{n} creeps forward {f:.2f} m {r.get("error","")}')
        if n=='dozer_2':
            p=st()[n]; cmd(op='machine.test',name=n,what='right'); time.sleep(2.6); q=st()[n]; check(q[2]<p[2]-.02,f'{n} turns right on the spot {math.degrees(p[2]-q[2]):.1f} deg')
    # send the hauler to a point
    r=cmd(op='place.set',kind='park',x=-12,z=45,h=0); r=cmd(op='truck.park',name='hauler_2',place=r['id']); 
    t0=time.time(); moved=0
    while time.time()-t0<50:
        time.sleep(1); q=st()['hauler_2']
        if math.hypot(q[0]+12,q[1]-45)<3: break
    q=st()['hauler_2']; check(math.hypot(q[0]+12,q[1]-45)<3,f'hauler_2 sent to (-12, 45): is at ({q[0]:.1f}, {q[1]:.1f}) after {time.time()-t0:.0f} s')
    if which=='new':
        cmd(op='machine.stop',name='hauler_2'); time.sleep(2); check(int(st()['hauler_2'][4])==0,'released: the engine stops by itself')
        check(st()['compactor_2'][3]<.05,'the others stand still')
        # a truck to a point off to its right, so the wheels must steer the right way round
        n='truck'; p=st()[n]; r=cmd(op='place.set',kind='park',x=p[0]-25,z=p[1]+28,h=-40); cmd(op='truck.park',name=n,place=r['id']); t0=time.time(); g=(p[0]-25,p[1]+28)
        while time.time()-t0<45 and math.hypot(st()[n][0]-g[0],st()[n][1]-g[1])>5: time.sleep(1)
        q=st()[n]; check(math.hypot(q[0]-g[0],q[1]-g[1])<=5,f'truck sent 25 m right, 28 m on: {math.hypot(q[0]-g[0],q[1]-g[1]):.1f} m from it')
        # the player gets in: the board lets go at once, and his engine is his
        cmd(op='machine.stop',name=n); open(os.path.join(H,'cmd.txt'),'w').write('seat 4'); time.sleep(1.5); q=st()['hauler_2']; check(q[5]==0 and abs(q[6]-.06)<.02 and q[7]==0,'seated: his inputs are left alone'); open(os.path.join(H,'cmd.txt'),'w').write('seat 1'); time.sleep(1)
        # an engine that will not start: one useful report
        open(os.path.join(H,'cmd.txt'),'w').write('dead 4'); time.sleep(1); r=cmd(op='place.set',kind='park',x=-12,z=95,h=0); cmd(op='truck.park',name='hauler_2',place=r['id']); t0=time.time()
        while time.time()-t0<45 and 'does not respond' not in open(os.path.join(H,which+'.log')).read(): time.sleep(1)
        time.sleep(12)   # (a second report would come in this time)
        L=open(os.path.join(H,which+'.log')).read(); check(L.count('hauler_2 does not respond')==1,'no answer is reported once')
finally: pr.kill(); pr.wait(); log.close()
print('--- log'); print(''.join(l for l in open(os.path.join(H,which+'.log')) if 'asset' not in l)[-1900:]); print('FAILED' if fails else 'PASSED',fails)
