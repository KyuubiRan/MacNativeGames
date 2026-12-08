#include <TargetConditionals.h>
#include <assert.h>
#include <stdint.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <sys/mman.h>
#include <libkern/OSCacheControl.h>
#include "runtime.h"
static _Atomic uint32_t scales[RUNTIME_TURN_COUNT]={0x3f800000,0x3f800000};
static int cameraAvailable;
const _Atomic uint32_t *runtime_turn_sensitivity_word(int source){return &scales[source];}
void runtime_turn_sensitivity_available_set(int value){cameraAvailable=value;}
void *runtime_hle_wrap_named(void *f,const char *name){(void)name;return f;}
_Noreturn void runtime_fail(const char *s){fprintf(stderr,"%s\n",s);abort();}
static uint32_t branch(uint64_t pc,uint64_t to){int64_t d=(int64_t)to-(int64_t)pc;assert(!(d&3)&&d>=-0x8000000&&d<0x8000000);return 0x14000000|((d>>2)&0x3ffffff);}
#include "v143/cheats_patch_v143.h"
#include "v143/camera_sensitivity_v143.h"
static unsigned tests;
#define CHECK(x) do{tests++;if(!(x)){fprintf(stderr,"failed line%d: %s\n",__LINE__,#x);abort();}}while(0)
typedef struct{uint64_t x16,x17,nzcv,stack;uint8_t q31[16];float s8,s9,s10;} State;
extern float camera_sensitivity_call(void*,void*,void*,State*,int,int,float);
static uint32_t bits(float v){uint32_t b;memcpy(&b,&v,4);return b;}
static void number(void *p,unsigned offset,float value){memcpy((uint8_t*)p+offset,&value,4);}
static void word(Module *m,uint64_t at,uint32_t value){memcpy(m->base+at,&value,4);}
static void scale(int source,int tenths){atomic_store(&scales[source],bits(tenths/10.0f));}
static void seal(Module*m){sys_icache_invalidate(m->base,m->size);pthread_jit_write_protect_np(1);}
static void unseal(void){pthread_jit_write_protect_np(0);}
static void state_check(const State *state,int flags){
    CHECK(state->x16==0x1234&&state->x17==0x5678&&state->stack==0);
    CHECK(state->nzcv==(flags?0x20000000u:0x60000000u));
    for(unsigned i=0;i<16;i++)CHECK(state->q31[i]==0xa5);
}
static void close_enough(float actual,float expected){CHECK(fabsf(actual-expected)<=2e-6f*fmaxf(1,fabsf(expected)));}
int main(int argc,char **argv){
    CHECK(argc==2);FILE *f=fopen(argv[1],"rb");CHECK(f);fseek(f,0,SEEK_END);size_t size=ftell(f);rewind(f);
    uint8_t *image=malloc(size);CHECK(image);CHECK(fread(image,1,size,f)==size);fclose(f);
    Module m={.name="offline-camera",.file_size=0x5000000,.size=0x5004000,.text_end=0x2bb9c00,.patch_off=0x4800000};
    m.base=mmap(NULL,m.size,PROT_READ|PROT_WRITE|PROT_EXEC,MAP_PRIVATE|MAP_ANON|MAP_JIT,-1,0);CHECK(m.base!=MAP_FAILED);
    unseal();memcpy(m.base,image,size);camera_sensitivity_install(&m);CHECK(cameraAvailable);
    /* Execute the patched original loads for all46x46 independent selections; never scale raw input storage. */
    for(unsigned i=0;i<9;i++)word(&m,camera_sensitivity_sites[i].site+4,0xd65f03c0);
    seal(&m);uint8_t context[0xca0]={0},prior[sizeof context],frame[0x190]={0};State state;
    const uint32_t values[]={0x00000000,0x80000000,0x3f800000,0xbf400000,0x40000000,0x7fc12345,0x7fa12345,0x7f800000,0xff800000};
    for(int stick=5;stick<=50;stick++)for(int gyro=5;gyro<=50;gyro++){
        scale(RUNTIME_TURN_STICK,stick);scale(RUNTIME_TURN_GYRO,gyro);
        for(unsigned i=0;i<9;i++){
            const CameraSensitivitySite *site=camera_sensitivity_sites+i;
            int selected=site->source==RUNTIME_TURN_STICK?stick:gyro;
            float value=1.75f;number(context,0,value);number(context,0xc9c,value);memcpy(prior,context,sizeof prior);
            float result=camera_sensitivity_call(m.base+site->site,context,frame,&state,site->dest,stick&1,0.25f);
            close_enough(result,value*(selected/10.0f));state_check(&state,stick&1);
            CHECK(!memcmp(context,prior,sizeof prior));CHECK(state.s9==0.25f&&state.s10==0.25f);
            if(site->dest!=8)CHECK(state.s8==0.25f);
        }
    }
    scale(0,10);scale(1,10);
    for(unsigned i=0;i<9;i++)for(unsigned j=0;j<sizeof values/sizeof*values;j++){
        memcpy(context,values+j,4);memcpy(context+0xc9c,values+j,4);
        float result=camera_sensitivity_call(m.base+camera_sensitivity_sites[i].site,context,frame,&state,camera_sensitivity_sites[i].dest,0,0.25f);
        CHECK(bits(result)==values[j]);state_check(&state,0);
    }
    /* Restore native downstream gyro math, ending before external angle wrapping/camera methods. */
    unseal();
    for(unsigned i=0;i<9;i++)memcpy(m.base+camera_sensitivity_sites[i].site+4,image+camera_sensitivity_sites[i].site+4,4);
    word(&m,0x23beaf8,0xd65f03c0);word(&m,0x23bed5c,0xd65f03c0);
    word(&m,0x23c0b00,0x1e2041c0);word(&m,0x23c0b04,0xd65f03c0); /* fmov s0,s14;ret */
    word(&m,0x23c0c60,0xd65f03c0);
    word(&m,0x23d3158,0x1e2041e0);word(&m,0x23d315c,0xd65f03c0); /* fmov s0,s15;ret */
    word(&m,0x23d32cc,0xd65f03c0);
    /* Run the original horizontal helper's loaded option and ratio multiply, omitting only parameter lookup. */
    word(&m,0x191b88,branch(0x191b88,0x191c14));word(&m,0x191c1c,0xd65f03c0);seal(&m);
    for(int level=5;level<=50;level++)for(int ratio=5;ratio<=20;ratio+=5){
        scale(0,level);scale(1,50);number(context,0xc9c,1.75f);number(frame,0x184,ratio/10.0f);
        float result=camera_sensitivity_call(m.base+0x191b84,context,frame,&state,0,0,0.25f);
        close_enough(result,1.75f*(level/10.0f)*(ratio/10.0f));state_check(&state,0);
    }
    for(int level=5;level<=50;level++)for(int fps=30;fps<=120;fps*=2)for(int sign=-1;sign<=1;sign++){
        scale(0,50);scale(1,level);float native=1.3f,delta=sign*0.2f*30/fps,multiplier=level/10.0f,ratio=30.0f/fps;
        memset(context,0,sizeof context);number(context,0,native);number(context,0x154,0.4f);number(context,0x158,-0.3f);
        number(context,0x164,0.2f);number(context,0x1b0,1.5f);number(context,0x1ac,-0.5f);number(frame,8,ratio);
        memcpy(prior,context,sizeof prior);
        for(unsigned i=3;i<9;i++){
            float result=camera_sensitivity_call(m.base+camera_sensitivity_sites[i].site,context,frame,&state,0,0,delta);
            float expected=i==3?0.4f+delta*(native*multiplier):i==4?-0.3f+delta*(native*multiplier):
                i==5?delta*(native*multiplier)/2:i==7?delta*(native*multiplier)*ratio/2:0.2f+delta*(native*multiplier);
            close_enough(result,expected);CHECK(!memcmp(context,prior,sizeof prior));
        }
    }
    /* Every context/site mismatch and arena failure refuses the whole group before modifying any site. */
    unseal();unsigned guards=sizeof camera_sensitivity_guards/sizeof*camera_sensitivity_guards;
    for(unsigned bad=0;bad<guards+10;bad++){
        memset(m.base,0,m.size);memcpy(m.base,image,size);cheatStubTop=0;
        uint64_t at=bad<guards?camera_sensitivity_guards[bad].site:bad<guards+9?camera_sensitivity_sites[bad-guards].site:0;
        if(at)word(&m,at,0xd503201f);else cheatStubTop=m.patch_off;
        camera_sensitivity_install(&m);CHECK(!cameraAvailable);
        for(unsigned i=0;i<9;i++)CHECK(*(uint32_t*)(m.base+camera_sensitivity_sites[i].site)==
            (at==camera_sensitivity_sites[i].site?0xd503201fu:camera_sensitivity_sites[i].expected));
    }
    CHECK(!cheat_hook_call(&m,0,0xd503201f,NULL,NULL,0));free(image);munmap(m.base,m.size);
    printf("PASS: %u native ARM64 camera assertions (nine original loads,46x46 independent settings,1x bit identity,register/stack/NZCV preservation,native gyro turn math at30/60/120FPS,whole-group guards). No gameplay.\n",tests);
    return 0;
}
