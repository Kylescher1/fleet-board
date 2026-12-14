// a stand-in for the mod loader's version.dll
#include "modloader.h"
#include <cstdio>
#include <cstdarg>
#include <cstring>
#include <cstdlib>
#include "../src/builds.h"
static const char* Id(){const char* e=getenv("FB_BUILD");return e&&*e?e:"5c25db8fe242";}
static MLApi api; static void* tickFn;
static void Log(const char* m,const char* f,...){va_list a;va_start(a,f);printf("  [log] %s: ",m);vprintf(f,a);printf("\n");va_end(a);fflush(stdout);}
static int Sub(const char*,int e,void* f){if(e==ML_TICK&&!getenv("FB_NOTICK")){tickFn=f;return 1;}return 0;}
static int Zero(const char*,const char*){return 0;}
static int KeyName(const char*,const char*,char* o,int n){snprintf(o,n,"F5");return 1;}
static int Setting(const char*,const char* k,char* o,int n){if(!strcmp(k,"port")){snprintf(o,n,"%s",getenv("FB_PORT")?getenv("FB_PORT"):"8791");return 1;}return 0;}
static int SetS(const char*,const char*,const char*){return 1;}
static void Toast(const char*){}
static uintptr_t Ctl(uintptr_t){return 0;}
static int PP(uintptr_t,double x[3]){x[0]=x[1]=x[2]=0;return 1;}   // as the real one answers on foot
static int Sess(int*p){if(p)*p=getenv("FB_PLAYER")?atoi(getenv("FB_PLAYER")):0;return getenv("FB_SESSION")?1:0;}
static int Sim(uintptr_t,uintptr_t){return getenv("FB_NOTICK")?-2:0;}   // -2: what 2.4.0 says of every machine on a build it does not know
static uint8_t img[4096]; static void* hookFn; static void* gameFn; static void* ownFn[2]; static void Springs(uintptr_t){}
// the step's one call of the reset function: as the real loader does, *orig is the game's function
static int Hook(const char* m,uint32_t site,uint32_t target,void* fn,void** orig){Log(m,"HookCall asked for exe+0x%X",site);const fb::Build* b=fb::FindBuild(Id());if(b&&b->tickFn&&target==b->tickFn)for(int i=0;i<2;i++)if(site==b->tickCall[i]){*orig=(void*)&Springs;ownFn[i]=fn;Log(m,"hooked the tick call exe+0x%X",site);return 1;}if(!b||site!=b->resetCall||target!=b->resetFn){Log(m,"HookCall refused: 0x%X is not that call",site);return 0;}*orig=gameFn;hookFn=fn;Log(m,"hooked exe+0x%X",site);return 1;}
extern "C" __declspec(dllexport) void SetGameFn(void* f){gameFn=f;}
extern "C" __declspec(dllexport) void* HookFn(){return hookFn;}
extern "C" __declspec(dllexport) const MLApi* ModLoaderApi(int){api.version=5;api.loader_version="fake";api.Log=Log;api.Subscribe=Sub;api.KeyHeld=Zero;api.KeyPressed=Zero;api.KeyName=KeyName;api.Setting=Setting;api.SetSetting=SetS;api.Toast=Toast;api.Controlled=Ctl;api.PlayerPos=PP;api.game_id=Id();api.Session=Sess;api.HookCall=Hook;api.Simulator=Sim;return &api;}
extern "C" __declspec(dllexport) void* TickFn(){return tickFn?tickFn:ownFn[0];}
