#include <TargetConditionals.h>
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <stdatomic.h>
#include <math.h>
#include <sys/mman.h>
#include <libkern/OSCacheControl.h>
#include "runtime.h"
#include "common/cheats.h"
static _Atomic int requested[CHEAT_COUNT],available[CHEAT_COUNT],effective[CHEAT_COUNT];
static void refresh(int k){atomic_store(&effective[k],atomic_load(&requested[k])&&atomic_load(&available[k]));}
int runtime_cheat_available(int k){return atomic_load(&available[k]);}
void runtime_cheat_available_set(int k,int v){atomic_store(&available[k],v);refresh(k);}
int runtime_cheat_enabled(int k){return atomic_load(&effective[k]);}
void runtime_cheat_set(int k,int v){atomic_store(&requested[k],v);refresh(k);}
const _Atomic int *runtime_cheat_switch(int k){return &effective[k];}
void *runtime_hle_wrap_named(void*f,const char*n){(void)n;return f;}
static uint32_t branch(uint64_t pc,uint64_t to){int64_t d=(int64_t)(to-pc);assert(!(d&3)&&d>=-0x8000000&&d<0x8000000);return 0x14000000|((d>>2)&0x3ffffff);}
#include "v143/cheats_patch_v143.h"
#include "v143/cheats_devices_v143.h"
typedef struct{uint64_t x16,x17,nzcv,x19,x21;} Registers;
extern int devices_call(void*,void*,void*,Registers*,int,float,float,float);
extern float devices_deferred(void*,void*,Registers*,int);
extern int devices_hit(void*,int*,int);
extern int devices_spring_end(void*,const uint8_t*,uint8_t*,uint8_t*);
extern void devices_rocket_call(void*,void*,uintptr_t,uint32_t,void*,void*);
static unsigned tests;
#define CHECK(x) do{tests++;if(!(x)){fprintf(stderr,"failed line %d: %s\n",__LINE__,#x);abort();}}while(0)
static void word(Module*m,uint64_t at,uint32_t v){memcpy(m->base+at,&v,4);}
static void seal(Module*m){sys_icache_invalidate(m->base,m->size);pthread_jit_write_protect_np(1);}
static void pointer(uint8_t *object,unsigned offset,const void *target){memcpy(object+offset,&target,sizeof target);}
static unsigned deaths,claims,releases;
static unsigned ticks,spentFlags,damageMessages,consumptions,rocketTraits;
static uint64_t buttons;
void runtime_gameplay_input_read(RuntimeGamepadState *sample){*sample=(RuntimeGamepadState){.buttons=buttons};}
static void mock_tick(float *timer){++ticks;--*timer;}
static void mock_spent(void *equipment,uint32_t slot){CHECK(equipment&&slot==4);++spentFlags;}
static void mock_rocket_damage(void *messenger,const void *message){CHECK(messenger&&message);++damageMessages;}
static void mock_consumption(const uint8_t *equipment,const void *params,uint32_t slot){
    CHECK(equipment&&params&&slot==4);
    ++consumptions;
}
static int mock_trait(const uint8_t *equipment,uint32_t slot,uint32_t tag){
    CHECK(equipment&&slot==4&&tag==17);
    return rocketTraits;
}
static void mock_resolve(const uint8_t *link,CheatDeviceActor *actor){
    memcpy(&actor->actor,link,sizeof actor->actor);
    actor->owns=actor->actor!=NULL;
    claims+=actor->owns;
}
static void mock_release(CheatDeviceActor *actor){releases+=actor->owns;}
static int mock_death(const uint8_t *actor,uint32_t reason,uint32_t detail){
    CHECK(actor&&reason==0x10&&detail==0);
    ++deaths;
    return 73;
}
static void spring_cases(Module *module){
    uint8_t source[0x230]={0},sourceComponents[0x128]={0},attachment[0x5b4]={0},motion[0x60]={0};
    uint8_t shield[0x230]={0},shieldComponents[0x210]={0},equipment[0x38]={0};
    uint8_t wearer[0x230]={0},wearerComponents[0x3b0]={0};
    pointer(source,0x228,sourceComponents);
    pointer(sourceComponents,0x120,attachment);
    pointer(shield,0x228,shieldComponents);
    pointer(shieldComponents,0x208,equipment);
    pointer(wearer,0x228,wearerComponents);
    const uint64_t paths[]={0x221b0a4,0x221b194};
    for(unsigned i=0;i<sizeof paths/sizeof *paths;i++)for(int mode=0;mode<6;mode++){
        runtime_cheat_set(CHEAT_DEVICE_LIFETIME,mode!=0);
        pointer(attachment,0x2f0,mode==4?NULL:shield);
        pointer(equipment,0x20,mode==5?NULL:wearer);
        pointer(wearerComponents,0x3a8,mode==2?NULL:wearerComponents);
        attachment[0x420]=4;
        attachment[0x428]=mode==3?8:4;
        for(int uses=0;uses<3;uses++){
            attachment[0x5b3]=1;
            motion[0x58]=0x3f;
            memset(motion+0x20,0x55,24);
            deaths=claims=releases=0;
            int end=devices_spring_end(module->base+paths[i],source,motion,attachment);
            CHECK(claims==releases);
            CHECK(motion[0x20]==0x55&&motion[0x28]==0x55);
            CHECK(attachment[0x428]==(mode==3?8:4));
            if(mode==1){
                CHECK(end==0&&deaths==0&&releases==2);
                CHECK(motion[0x58]==0x33&&attachment[0x5b3]==0);
                CHECK(cheat_device_u32(motion,0x2c)==0&&cheat_device_u32(motion,0x30)==0&&cheat_device_u32(motion,0x34)==0);
            }else{
                CHECK(end==73&&deaths==1);
                CHECK(motion[0x58]==0x3f&&attachment[0x5b3]==1);
                CHECK(cheat_device_u32(motion,0x2c)==0x55555555);
            }
        }
    }
}
static void rocket_cases(Module *m){
    uint8_t wearer[0x230]={0},wearerComponents[0x3b0]={0},equipment[0x20]={0},motion[0x38]={0};
    pointer(wearer,0x228,wearerComponents);
    pointer(equipment,0x18,wearer);
    for(unsigned pass=0;pass<3;pass++)for(unsigned mode=0;mode<5;mode++){
        runtime_cheat_set(CHEAT_DEVICE_LIFETIME,pass==1);
        pointer(wearerComponents,0x3a8,mode==2?NULL:wearerComponents);
        motion[0x20]=mode==3?0:1;
        buttons=mode==1?0:1ull<<KEYMAP_ZL;
        rocketTraits=mode!=4;
        ticks=spentFlags=damageMessages=consumptions=0;
        float timer=60;
        float expected=59;
        if(pass==1&&mode!=2&&mode!=3)expected=mode==1?0:60;
        devices_rocket_call(m->base+0x23ee2a8,&timer,0,0,motion,wearer);
        CHECK(timer==expected&&ticks==(expected==59));
        if(mode!=3){
            devices_rocket_call(m->base+0x23edfc0,equipment,4,0,motion,wearer);
            devices_rocket_call(m->base+0x23ee024,equipment,(uintptr_t)motion,0,motion,wearer);
            CHECK(spentFlags==(pass!=1||mode==2));
            CHECK(damageMessages==spentFlags);
        }
        devices_rocket_call(m->base+0x23ee56c,equipment,(uintptr_t)motion,4,motion,wearer);
        CHECK(consumptions==(pass!=1||mode>=2));
    }
    /* Repeated held samples never reach the 60-frame deadline; release ends the active timer. */
    runtime_cheat_set(CHEAT_DEVICE_LIFETIME,1);
    rocketTraits=1;
    float timer=60;
    buttons=1ull<<KEYMAP_ZL;
    for(unsigned frame=0;frame<240;frame++)devices_rocket_call(m->base+0x23ee2a8,&timer,0,0,motion,wearer);
    CHECK(timer==60);
    buttons=0;
    devices_rocket_call(m->base+0x23ee2a8,&timer,0,0,motion,wearer);
    CHECK(timer==0);
}
int main(int argc,char**argv){
 CHECK(argc==2);FILE*f=fopen(argv[1],"rb");CHECK(f);fseek(f,0,SEEK_END);size_t size=ftell(f);rewind(f);void*input=malloc(size);CHECK(input);CHECK(fread(input,1,size,f)==size);fclose(f);
 Module m={.name="offline-device-lifetime",.file_size=0x5000000,.size=0x5004000,.text_end=0x2bb9c00,.patch_off=0x4800000};CHECK(size<m.patch_off);
 m.base=mmap(NULL,m.size,PROT_READ|PROT_WRITE|PROT_EXEC,MAP_PRIVATE|MAP_ANON|MAP_JIT,-1,0);CHECK(m.base!=MAP_FAILED);pthread_jit_write_protect_np(0);memcpy(m.base,input,size);
 cheats_devices_install(&m);CHECK(runtime_cheat_available(CHEAT_DEVICE_LIFETIME));CHECK(!runtime_cheat_enabled(CHEAT_DEVICE_LIFETIME));
 /* Actual native arithmetic and stores through the fractional remainder; skip the unrelated BB publication calls. */
 word(&m,0x1ccc754,0xd65f03c0);word(&m,0x1ccc84c,0xd65f03c0);
 word(&m,0x1ccc4dc,0xd65f03c0); /* native hit addition stops before unrelated BB publication */
 word(&m,0x221b0a8,0xd61f0280);word(&m,0x221b198,0xd61f0280);
 word(&m,0x23ee2ac,0xd61f02e0);word(&m,0x23edfc4,0xd61f02e0);
 word(&m,0x23ee028,0xd61f02e0);word(&m,0x23ee570,0xd61f02e0);
 seal(&m);
 cheat_device_resolve_actor=mock_resolve;cheat_device_release_actor=mock_release;cheat_device_request_death=mock_death;
 cheat_device_tick_timer=mock_tick;cheat_device_mark_spent=mock_spent;cheat_device_send_damage=mock_rocket_damage;
 cheat_device_finish_consumption=mock_consumption;cheat_device_has_trait=mock_trait;
 spring_cases(&m);
 rocket_cases(&m);
 unsigned char state[0x20]={0};int damage=0;
 const float deltas[]={0,0.25f,1,2,20},speeds[]={0,1,3,30},rates[]={0,0.5f,1,2},carries[]={0,0.125f,0.875f};
 for(int pass=0;pass<3;pass++)for(int cond=0;cond<2;cond++)for(unsigned d=0;d<sizeof deltas/sizeof *deltas;d++)for(unsigned s=0;s<sizeof speeds/sizeof *speeds;s++)for(unsigned r=0;r<sizeof rates/sizeof *rates;r++)for(unsigned c=0;c<sizeof carries/sizeof *carries;c++){
  runtime_cheat_set(CHEAT_DEVICE_LIFETIME,pass==1);damage=0;memcpy(state+0x14,&carries[c],4);Registers regs;
  float time=speeds[s]*(deltas[d]*rates[r]);float expected=fmaf(time,pass==1?0.0f:cond?0.75f:1.0f,carries[c]);int want=(int)expected;
  int got=devices_call(m.base+0x1ccc704,&damage,state,&regs,cond,deltas[d],speeds[s],rates[r]);float carry;memcpy(&carry,state+0x14,4);
  CHECK(got==want);CHECK(damage==want);CHECK(carry==expected-(float)want);
  CHECK(regs.x16==0x1234);CHECK(regs.x17==0x5678);CHECK(regs.x19==(uintptr_t)&damage);CHECK(regs.x21==(uintptr_t)state);CHECK(regs.nzcv==(cond?0x20000000u:0x60000000u));
 }
 /* The native hit branch adds its full integer damage even when duration is enabled. Also stress a nonzero incoming
    output on the usage path: the hook only removes new time damage and retains the original integer and carry math.
    Vanilla subtracts the TOTAL output from the fractional accumulator, so do not invent a different carry rule here. */
 for(int pass=0;pass<3;pass++)for(int initial=1;initial<=7;initial+=6){
  runtime_cheat_set(CHEAT_DEVICE_LIFETIME,pass==1);damage=initial;
  CHECK(devices_hit(m.base+0x1ccc4cc,&damage,5)==initial+5);CHECK(damage==initial+5);
  float fraction=0.25f;memcpy(state+0x14,&fraction,4);damage=initial;Registers regs;
  float added=pass==1?0.0f:3.0f;int want=initial+(int)(added+fraction);
  CHECK(devices_call(m.base+0x1ccc704,&damage,state,&regs,0,1,3,1)==want);CHECK(damage==want);
  float carry;memcpy(&carry,state+0x14,4);CHECK(carry==added+fraction-(float)want);
 }
 /* The wing catch-up path can add a lump of missed use time after normal simulation is suspended. Freeze both paths,
    including a non-zero preexisting fractional remainder, then let the real normal arithmetic consume it. */
 const int missed[]={0,1,75,2250};
 for(int pass=0;pass<3;pass++)for(unsigned i=0;i<sizeof missed/sizeof *missed;i++){
  runtime_cheat_set(CHEAT_DEVICE_LIFETIME,pass==1);float fraction=0.25f;memcpy(state+0x14,&fraction,4);Registers regs;
  float got=devices_deferred(m.base+0x1ccc83c,state,&regs,missed[i]);float want=(pass==1?0.0f:(float)missed[i])+fraction;
  CHECK(got==want);CHECK(regs.x16==0x1234);CHECK(regs.x17==0x5678);CHECK(regs.nzcv==(missed[i]?0x20000000u:0x60000000u));
  damage=0;devices_call(m.base+0x1ccc704,&damage,state,&regs,0,0,1,1);CHECK(damage==(int)want);
 }
 pthread_jit_write_protect_np(0);
 /* Exact hit/punch, world cleanup, and energy instructions are outside both mutation sites. */
 CHECK(!memcmp(m.base+0x1ccc4c8,(char*)input+0x1ccc4c8,0x14));
 CHECK(!memcmp(m.base+0x1ccc4e0,(char*)input+0x1ccc4e0,0x5c));
 CHECK(!memcmp(m.base+0x782500,(char*)input+0x782500,0x80));
 static const uint64_t corrupts[]={0x1ccc718,0x1ccc83c,0x1ccc544,0x1ccc3c8,0x1ccc2f0,0x1ccc728,0x1ccc834,0x221b0a4,0x221b194,0x25de9b4,0x221b41c,0x23ee2a8,0x23edfc0,0x23ee024,0x23ee56c,0x23edf80};
 const uint64_t sites[]={0x1ccc718,0x1ccc83c,0x221b0a4,0x221b194,0x23ee2a8,0x23edfc0,0x23ee024,0x23ee56c};
 const uint32_t originals[]={0x1e201c42,0x1e220000,0x97dce038,0x97dcdffc,0x97770963,0x97de199d,0x9400019e,0x97de1797};
 for(unsigned b=0;b<sizeof corrupts/sizeof *corrupts;b++){
  memset(m.base,0,m.size);memcpy(m.base,input,size);cheatStubTop=0;runtime_cheat_available_set(CHEAT_DEVICE_LIFETIME,0);runtime_cheat_set(CHEAT_DEVICE_LIFETIME,1);word(&m,corrupts[b],0xd503201f);
  cheats_devices_install(&m);CHECK(!runtime_cheat_available(CHEAT_DEVICE_LIFETIME));CHECK(!runtime_cheat_enabled(CHEAT_DEVICE_LIFETIME));
  for(unsigned i=0;i<sizeof sites/sizeof *sites;i++)CHECK(*(uint32_t*)(m.base+sites[i])==(corrupts[b]==sites[i]?0xd503201fu:originals[i]));
 }
 memset(m.base,0,m.size);memcpy(m.base,input,size);cheatStubTop=m.patch_off;cheats_devices_install(&m);CHECK(!runtime_cheat_available(CHEAT_DEVICE_LIFETIME));for(unsigned i=0;i<sizeof sites/sizeof *sites;i++)CHECK(*(uint32_t*)(m.base+sites[i])==originals[i]);
 CHECK(!cheat_hook_call(&m,0,0xd503201f,NULL,NULL,0));free(input);munmap(m.base,m.size);
 printf("PASS: %u native ARM64 device lifetime assertions (off/on/off, normal and deferred use, damage/energy exclusion, player spring rearm and rocket hold/release, whole-group guards). No gameplay.\n",tests);return 0;
}
