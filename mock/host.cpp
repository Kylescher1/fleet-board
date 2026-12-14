// runs the real fleet_board.dll on a site laid out as Kyle's: figures in the middle, delivered machines after them
#include <windows.h>
#include <cstdio>
#include <cstdint>
#include <cstring>
#include <cmath>
#include <string>
#include <vector>
#include <algorithm>
#include "../src/builds.h"
static const fb::Build* B=nullptr; static uint8_t* trap=nullptr; static long touched=0;
static LONG WINAPI Veh(EXCEPTION_POINTERS* e){auto r=e->ExceptionRecord;if(trap&&r->ExceptionCode==EXCEPTION_ACCESS_VIOLATION&&r->ExceptionInformation[1]>=(uintptr_t)trap&&r->ExceptionInformation[1]<(uintptr_t)trap+0x40000)touched++;return EXCEPTION_CONTINUE_SEARCH;}
static void* vt[32];
static void* Pos(double* o,uintptr_t m){memcpy(o,(void*)(m+0x1500),24);o[3]=0;return o;}
// Machines move as the real ones do (from the disassembly of build 5c25db8fe242):
//   each frame every row is cleared (+3C = 1) and only the seated machine's is filled; each step runs ML_TICK, then
//   resets the run flags (site+0x15E60), then the hooked code, then the engines, then the gate: a machine whose engine
//   is not running gets no drive, lift, tilt or tracks. A machine with a row all at rest falls asleep.
struct K{const char*n;int f,r,at;char st;double lf,lr,fo,max,vmax,start;};   // fo: the frame's origin ahead of the point that follows the heading
static K KS[]={{"hauler",0x1280,0x12E0,0x1280,'H',1.75,2.525,0,45,14,.45},{"large_loader",0x1100,0x1160,0x1160,'H',1.32,.88,0,40,14,.5},{"compactor",0x1020,0x1080,0x1080,'H',1.58,1.66,0,36,3.33,.55},
 {"truck",0x1040,0,0x1040,'W',3.327,0,1.4035,35,14,1.4},{"hooklift",0x1000,0,0x1000,'W',5.085,0,2.4475,35,12,1.4},{"dozer",0x1380,0,0x1380,'T',0,0,0,0,2.6,.83},{"mod_l60d",0x1700,0x1760,0x1700,'H',2.0482,4.684,0,45,12,.45}, {"mod_t370",0x1700,0,0x1700,'W',4.145,0,2.305,40,12,1.0}};
struct M{uint8_t* p;std::string n;double x,z,v=0,h=0,g=0;const K* k=0;double starting=0;bool asleep=false;int seat=0;double bed=getenv("FB_BED")?atof(getenv("FB_BED")):0;};
static const double PI=3.14159265358979;
// a mod's dump truck, laid out in memory as the real ones are (bodies, joints, axles and controls by name)
struct Str{const char* p;uint64_t n;uint64_t pad[2];};
static void S(uint8_t* a,const char* t){Str s{t,strlen(t),{0,0}};memcpy(a,&s,32);} static void F(uint8_t* a,double v){float f=(float)v;memcpy(a,&f,4);} static void I(uint8_t* a,int v){memcpy(a,&v,4);} static void Q(uint8_t* a,void* v){memcpy(a,&v,8);}
static void Build1(M& k); static void Bodies(M& k);
static void Frame(uint8_t* m,int off,double x,double z,double h){float s=(float)sin(h),c=(float)cos(h);float R[3][4]={{c,0,-s,0},{0,1,0,0},{s,0,c,0}};double P[3]={x,0,z};memcpy(m+off,R,48);memcpy(m+off+0x40,P,24);}
static void Put(M& k){double P[3]={k.x,0,k.z};double rx=k.x,rz=k.z;
 if(k.k&&k.k->r){double hr=k.h-k.g,hx=k.x-sin(k.h)*k.k->lf,hz=k.z-cos(k.h)*k.k->lf;rx=hx-sin(hr)*k.k->lr;rz=hz-cos(hr)*k.k->lr;Frame(k.p,k.k->r,rx,rz,hr);if(k.k->st=='H'&&!strcmp(k.k->n,"hauler")){double b=k.bed*PI/180+atan2(.745,.421),z=-2.075+.8557*cos(b);double Y=.55+.8557*sin(b);Frame(k.p,B->haulerBody,rx+sin(hr)*z,rz+cos(hr)*z,hr);memcpy(k.p+B->haulerBody+0x48,&Y,8);}}
 if(k.k){Frame(k.p,k.k->f,k.x,k.z,k.h);if(k.k->at==k.k->r){P[0]=rx;P[2]=rz;}}else memcpy(k.p+B->figurePos,P,24);
 memcpy(k.p+0x1500,P,24);if(!strncmp(k.k?k.k->n:"","mod_",4))Bodies(k);}
static void Pitch(uint8_t* a,double x,double y,double z,double h,double pt){float s=(float)sin(h),c=(float)cos(h),u=(float)sin(pt),v=(float)cos(pt);float R[3][4]={{c,0,-s,0},{-s*u,v,-c*u,0},{s*v,u,c*v,0}};double P[3]={x,y,z};memcpy(a+0x20,R,48);memcpy(a+0x60,P,24);}
static void Bodies(M& k){uint8_t* L;memcpy(&L,k.p+0x12F8,8);if(!L)return;bool hg=k.k->st=='H';double hr=k.h-(hg?k.g:0),hz=hg?-2.0482:0,x=k.x,z=k.z;Pitch(L,x,0,z,k.h,0);int b=1;
 if(hg){x=k.x+sin(k.h)*hz-sin(hr)*hz;z=k.z+cos(k.h)*hz-cos(hr)*hz;Pitch(L+0xE0,x,0,z,hr,0);b=2;} double y0=hg?.6963:1.4425,z0=hg?-8.3508:-4.047,t=k.bed*PI/180; // the bed turns about its pivot: its model origin moves
 double oz=z0-(cos(t)*z0-sin(t)*y0),oy=y0-(sin(t)*z0+cos(t)*y0);Pitch(L+0xE0*b,x+sin(hr)*oz,oy,z+cos(hr)*oz,hr,t);}
static void Build1(M& k){bool hg=k.k->st=='H';auto all=[](int n){return (uint8_t*)calloc(1,n);};uint8_t* s=all(0x1400);auto list=[&](int off,uint8_t* a,int bytes){Q(s+off,a);Q(s+off+8,a+bytes);};int nb=hg?3:2;
 uint8_t* L=all(0xE0*nb);Q(k.p+0x12E8,s);Q(k.p+0x12F8,L);Q(k.p+0x1300,L+0xE0*nb);Q(k.p,(void*)((uint8_t*)GetModuleHandleA(0)+0x1E434E0));
 uint8_t* bo=all(0x190*nb);S(bo,hg?"tractor":"chassis");if(hg)S(bo+0x190,"trailer_frame");S(bo+0x190*(nb-1),"bed");list(0x20,bo,0x190*nb);
 uint8_t* hi=all(0xE0);S(hi,"tip");I(hi+0x24,nb-2);I(hi+0x28,nb-1);F(hi+0x40,-1);F(hi+0x54,(hg?54:52)*PI/180);list(0x38,hi,0xE0);
 if(hg){uint8_t* j=all(0x1C0);S(j,"hitch");I(j+0x24,1);F(j+0x38,-2.0482);S(j+0x40,"roll");F(j+0x68,1);F(j+0x70,-.2618);F(j+0x74,.2618);S(j+0x100,"steer");F(j+0x124,1);F(j+0x130,-.7854);F(j+0x134,.7854);list(0x68,j,0x1C0);}
 double ax[2][3]={{1.84,-1.62,-2.99},{-.6035,-5.6568,-7.8076}};uint8_t* a=all(0xA0*3);for(int i=0;i<3;i++){I(a+0xA0*i+0x20,hg&&i?1:0);F(a+0xA0*i+0x38,ax[hg][i]);}list(0x850,a,0xA0*3);
 const char* c1[]={"throttle","steer","brake","park","tip","outlet","attach"};const char* c2[]={"throttle","steer","handbrake","dump","outlet","attach"};int nc=hg?7:6;uint8_t* c=all(0xB0*nc);for(int i=0;i<nc;i++)S(c+0xB0*i,hg?c1[i]:c2[i]);list(0x7F0,c,0xB0*nc);Put(k);}
static double Cl(double v,double a,double b){return v<a?a:v>b?b:v;}
static void Step(M& k,const float* row,bool wanted){const double dt=1/60.;float q[16];memcpy(q,row,64);if(k.k&&!strncmp(k.k->n,"mod_",4)){bool hg=k.k->st=='H';const float* r=row+20;double sg=getenv("FB_FLIP")?-1:1;q[0]=r[0];q[1]=(float)(-sg*r[1]);q[2]=r[hg?4:3];q[4]=r[2];q[5]=hg?r[3]:0;}uint8_t& st=k.p[B->engineState];k.p[B->engineWanted]=wanted;
 if(!wanted)st=0;else if(st==0){st=1;k.starting=k.k?k.k->start:1;}else if(st==1&&(k.starting-=dt)<=0)st=2;
 if(st!=2)q[0]=q[2]=q[3]=q[12]=q[13]=0;                        // exe+0x457F30; steer, brake and park pass
 bool rest=row[15]==1;for(int i=0;i<15;i++)rest&=row[i]==0;k.asleep=rest&&fabs(k.v)<.01&&!wanted;if(!k.k||k.asleep)return;
 if((k.k->st=='H'&&k.n.rfind("hauler",0)==0)||k.n.rfind("mod_",0)==0){k.bed=Cl(k.bed+Cl(q[2],-1,1)*14.3*dt,0,56);}
 double d=q[0],turn=0;if(k.k->st=='T'){d=(q[12]+q[13])/2;turn=(q[13]-q[12])/2;}
 if(d!=0||turn!=0)k.p[0x5B9]=1;bool hold=q[4]>.5||q[5]>.5||!k.p[0x5B9]; double want=hold?0:Cl(d,-1,1)*k.k->vmax;
 k.v+=Cl(want-k.v,-.08,.04);
 double tg=-Cl(q[1],-1,1)*k.k->max*PI/180;if(k.k->st!='T'){double step=(k.k->st=='W'?2.0:.6)*dt;double dg=Cl(tg-k.g,-step,step);if(k.k->st=='W'||st==2)k.g+=dg;}
 double w=k.k->st=='H'?k.v*sin(k.g)/(k.k->lf*cos(k.g)+k.k->lr):k.k->st=='W'?k.v*tan(k.g)/k.k->lf:turn*.56;
 double ax=k.x-sin(k.h)*k.k->fo,az=k.z-cos(k.h)*k.k->fo;ax+=sin(k.h)*k.v*dt;az+=cos(k.h)*k.v*dt;k.h+=w*dt;k.x=ax+sin(k.h)*k.k->fo;k.z=az+cos(k.h)*k.k->fo;Put(k);}
static void (*tickFn)(uintptr_t);static std::vector<uint8_t> runFlag,sleepFlag;
static void ResetPart(uintptr_t site){if(tickFn)tickFn(site);std::fill(runFlag.begin(),runFlag.end(),(uint8_t)0);}   // exe+0xEE84C0: ML_TICK first, then the reset
int main(int c,char** a){ char d[MAX_PATH];GetModuleFileNameA(0,d,MAX_PATH);std::string s=d;s=s.substr(0,s.rfind('\\')+1);
 HMODULE L=LoadLibraryA((s+"version.dll").c_str());((void(*)(void*))GetProcAddress(L,"SetGameFn"))((void*)&ResetPart);HMODULE F=LoadLibraryA((s+std::string(a[2])+"\\fleet_board.dll").c_str());
 if(!L||!F){printf("load failed %lu\n",GetLastError());return 1;}
 tickFn=(void(*)(uintptr_t))((void*(*)())GetProcAddress(L,"TickFn"))();auto hook=(void(*)(uintptr_t))((void*(*)())GetProcAddress(L,"HookFn"))();
 AddVectoredExceptionHandler(1,Veh); const char* id=getenv("FB_BUILD");if(!id||!*id)id="5c25db8fe242"; B=fb::FindBuild(id);
 if(!B){ // a build the board does not know: no site it could read without being noticed
  trap=(uint8_t*)VirtualAlloc(0,0x40000,MEM_RESERVE,PAGE_NOACCESS); printf("hook %s, tick %s\n",hook?"IN":"none",tickFn?"given":"none");
  for(int t=0;t<60*atoi(a[1]);t++){if(tickFn)tickFn((uintptr_t)trap);Sleep(16);if(t%60==0){printf("alive %d touched %ld\n",t,touched);fflush(stdout);}} TerminateProcess(GetCurrentProcess(),0);}
 {const fb::Frames q[]={B->hauler,B->largeLoader,B->compactor,B->truck,B->hooklift,B->dozer};for(int i=0;i<6;i++){KS[i].f=q[i].front;KS[i].r=q[i].rear;KS[i].at=i==1||i==2?q[i].rear:q[i].front;}}
 for(auto& v:vt)v=nullptr; vt[B->posSlot]=(void*)&Pos;
 std::vector<M> ms;auto add=[&](const char* n,double x,double z){M k;k.p=(uint8_t*)calloc(1,0x2400);k.n=n;k.x=x;k.z=z;*(void***)k.p=vt;for(auto& q:KS){std::string u=q.n;if(k.n.rfind(u,0)==0&&(k.n.size()==u.size()||isdigit((unsigned char)k.n[u.size()+1])))k.k=&q;}struct{const char*p;uint64_t n;}q{_strdup(n),strlen(n)};memcpy(k.p+8,&q,16);Put(k);ms.push_back(k);};
 add("truck",-30,-60);add("walker",50,0);add("walker_2",0,40);add("walker_3",0,60);add("hauler_2",0,0);add("dozer_2",-60,0);add("compactor_2",40,-60);add("hooklift",70,-60);add("large_loader_2",100,-60);add("hooklift_tipper",0,-100);add("hauler_l60d",90,-90);add("mod_l60d",-40,40);add("mod_t370",-40,-90);
 {auto* at=(uint8_t*)GetModuleHandleA(0)+0x1E434E0;auto* pg=(uint8_t*)VirtualAlloc((void*)((uintptr_t)at&~0xFFFFull),0x20000,MEM_COMMIT|MEM_RESERVE,PAGE_READWRITE);if(!pg){printf("no room for the mods' class\n");return 1;}memcpy(at,vt,sizeof vt);for(auto& m:ms)if(m.n.rfind("mod_",0)==0)Build1(m);}

 int fig=1,seat=1,pl=0,dead=-1; size_t n=ms.size(); auto site=(uint8_t*)calloc(1,0x25000);auto list=(uintptr_t*)calloc(n,8);for(size_t i=0;i<n;i++)list[i]=(uintptr_t)ms[i].p;auto ctl=(uint8_t*)calloc(n,0xE4);
 auto put=[&](int o,uint64_t v){memcpy(site+o,&v,8);};put(B->machines,(uint64_t)list);put(B->machines+8,(uint64_t)(list+n));put(B->ctl,(uint64_t)ctl);put(B->ctl+8,(uint64_t)(ctl+0xE4*n));put(B->figures,fig);memcpy(site+B->player,&pl,4);memcpy(site+B->seat,&seat,4);
 static std::vector<int> owner(n+8,0); {bool bad=getenv("FB_OWNERS")&&!strcmp(getenv("FB_OWNERS"),"bad");owner[2]=1;put(B->player+4,(uint64_t)owner.data());put(B->player+12,(uint64_t)(owner.data()+n+(bad?3:0)));}if(getenv("FB_PLAYER")){pl=atoi(getenv("FB_PLAYER"));memcpy(site+B->player,&pl,4);}
 runFlag.assign(n,0);sleepFlag.assign(n,0);put(B->run,(uint64_t)runFlag.data());put(B->run+8,(uint64_t)(runFlag.data()+n));put(B->asleep,(uint64_t)sleepFlag.data());put(B->asleep+8,(uint64_t)(sleepFlag.data()+n));
 // mockgrid: 1024 x 1024 cells of 0.25 m, a hill, a pond, some ore, three grade sticks
 const int W=1024; auto cells=(uint8_t*)VirtualAlloc(0,W*W*32,MEM_COMMIT|MEM_RESERVE,PAGE_READWRITE); auto surf=(float*)calloc(W*W,4),wat=(float*)calloc(W*W,4);
 for(int j=0;j<W;j++)for(int i=0;i<W;i++){int k=j*W+i; double r=hypot(i-W/2,j-W/2)/4; surf[k]=getenv("FB_FLAT")?0.f:(float)(12*exp(-r*r/200)); wat[k]=r>150?1.5f:0; cells[k*32+12]=(i>720&&j<240)?1:0; *(float*)(cells+k*32+16)=5;}
 {uint8_t* g=site+B->grid; uint32_t w=W; float c=.25f; int o=-W/2; memcpy(g+B->gW,&w,4);memcpy(g+B->gH,&w,4);memcpy(g+B->gCell,&c,4);memcpy(g+B->gOX,&o,4);memcpy(g+B->gOZ,&o,4);
 put(B->grid+B->gCells,(uint64_t)cells);put(B->grid+B->gCells+8,(uint64_t)(cells+W*W*32));put(B->grid+B->gSurface,(uint64_t)surf);put(B->grid+B->gSurface+8,(uint64_t)(surf+W*W));put(B->grid+B->gWater,(uint64_t)wat);put(B->grid+B->gWater+8,(uint64_t)(wat+W*W));
 static uint8_t mt[2*0x170]; const char* nm[2]={"topsoil","rusty_ore"}; for(int i=0;i<2;i++){uint64_t q[2]={(uint64_t)nm[i],strlen(nm[i])};memcpy(mt+i*0x170,q,16);} put(B->materials,(uint64_t)mt);put(B->materials+8,(uint64_t)(mt+sizeof mt));
 static float st[18]={-20,-20,3,3,0,0, 10,-5,5,5,0,0, -5,-12,4,4,0,0}; int one=1; memcpy(site+B->sticks,&one,4); put(B->sticks+8,(uint64_t)st);put(B->sticks+16,(uint64_t)(st+18));}
 for(int t=0;t<60*atoi(a[1]);t++){memcpy(site+B->tick,&t,4);
  FILE* f=fopen((s+"cmd.txt").c_str(),"r"); if(f){char w[16];double x=0,z=0;if(fscanf(f,"%15s %lf %lf",w,&x,&z)>=1){if(!strcmp(w,"me")){ms[1].x=x;ms[1].z=z;Put(ms[1]);if(x==0&&z==0){double Z[3]={};memcpy(ms[1].p+B->figurePos,Z,24);}}if(!strcmp(w,"guest")){ms[2].x=x;ms[2].z=z;Put(ms[2]);}if(!strcmp(w,"own"))owner[(int)x]=(int)z;if(!strcmp(w,"gone"))VirtualFree(cells,0,MEM_RELEASE);if(!strcmp(w,"dig"))for(int i=0;i<600;i++)surf[W/2*W+i]-=3;if(!strcmp(w,"dead"))dead=(int)x;if(!strcmp(w,"seat")){seat=(int)x;memcpy(site+B->seat,&seat,4);}}fclose(f);remove((s+"cmd.txt").c_str());}
  for(size_t i=0;i<n;i++){memset(ctl+0xE4*i,0,0xE4);((float*)(ctl+0xE4*i))[15]=1;}   // each frame: clear, then fill the seated one
  if(ms[seat].k)((float*)(ctl+0xE4*seat))[1]=.06f;
  if(hook)hook((uintptr_t)site);else ResetPart((uintptr_t)site);
  for(size_t i=0;i<n;i++){Step(ms[i],(float*)(ctl+0xE4*i),((int)i==seat||runFlag[i])&&(int)i!=dead);sleepFlag[i]=ms[i].asleep;}
  if(t%15==0){f=fopen((s+"ctl.tmp").c_str(),"w");for(size_t i=0;i<n;i++)if(ms[i].k){float* k=(float*)(ctl+0xE4*i);fprintf(f,"%s %.2f %.2f %.3f %.2f %d %.2f %.2f %.2f %.2f %.2f\n",ms[i].n.c_str(),ms[i].x,ms[i].z,ms[i].h,ms[i].v,ms[i].p[B->engineState],k[0],k[1],k[4],k[12],k[13]);}fclose(f);MoveFileExA((s+"ctl.tmp").c_str(),(s+"ctl.txt").c_str(),MOVEFILE_REPLACE_EXISTING);}
  Sleep(16);} TerminateProcess(GetCurrentProcess(),0);}
