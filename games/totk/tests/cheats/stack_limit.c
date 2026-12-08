/* Exact1.4.3 quantity capacity and saved IntArray writes. No game process executes. */
#include <TargetConditionals.h>
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <stdatomic.h>
#include <sys/mman.h>
#include <libkern/OSCacheControl.h>
#include "runtime.h"
#include "common/cheats.h"
static _Atomic int requested[CHEAT_COUNT],available[CHEAT_COUNT],effective[CHEAT_COUNT];
static void refresh(int k){atomic_store(&effective[k],atomic_load(&available[k])?atomic_load(&requested[k]):0);}
int runtime_cheat_value(int k){return atomic_load(&effective[k]);}
int runtime_cheat_enabled(int k){return runtime_cheat_value(k)>0;}
int runtime_cheat_available(int k){return atomic_load(&available[k]);}
void runtime_cheat_available_set(int k,int v){atomic_store(&available[k],v);refresh(k);}
void runtime_cheat_set(int k,int v){atomic_store(&requested[k],v);refresh(k);}
const _Atomic int *runtime_cheat_switch(int k){return &effective[k];}
void *runtime_hle_wrap_named(void *f,const char *n){(void)n;return f;}
static uint32_t branch(uint64_t pc,uint64_t to){int64_t d=(int64_t)(to-pc);assert(!(d&3)&&d>=-0x8000000&&d<0x8000000);return 0x14000000|((d>>2)&0x3ffffff);}
#include "v143/cheats_patch_v143.h"
#include "v143/cheats_stack_limit_v143.h"
#include "v143/cheats_pickup_multiplier_v143.h"
#include "v143/cheats_pickup_full_v143.h"
typedef struct{uint64_t x16,x17,nzcv,cap;int reason;} State;
extern int stack_limit_capacity(void*,int,int,int,int,State*);
extern void stack_limit_write(void*,void*,void*,int,int,int);
extern int stack_limit_multiply(void*,int,int,int,State*);
static unsigned checks;
#define CHECK(x) do{checks++;if(!(x)){fprintf(stderr,"failed line %d: %s\n",__LINE__,#x);abort();}}while(0)
static void word(Module *m,uint64_t at,uint32_t v){memcpy(m->base+at,&v,4);}
static void pointer(void *p,unsigned at,const void *v){memcpy((uint8_t*)p+at,&v,8);}
static void integer(void *p,unsigned at,int32_t v){memcpy((uint8_t*)p+at,&v,4);}
static int32_t number(const void *p,unsigned at){int32_t v;memcpy(&v,(const uint8_t*)p+at,4);return v;}
static void resume(Module *m,uint64_t at,unsigned offset){word(m,at,0xf94003fe|((offset/8)<<10));word(m,at+4,0xd65f03c0);}
static void seal(Module *m){sys_icache_invalidate(m->base,m->size);pthread_jit_write_protect_np(1);}
/* A real native IntArray write queue: handle member22344481 -> saved field2a952a60.
   The original16fdcc setter performs both hash lookups, the type/dimension bounds, exclusive queue
   allocation and actual1700c0 STRW. Its native save record is16bytes: signed value,index,fieldHash. */
static unsigned char data[0x200],array[128],vtable[64],structDesc[32],handle[16],queue[1024];
static uint32_t memberTable[2]={0x22344481,0x2a952a60},arrayTable[2]={0x2a952a60,1};
static void save_setup(Module *m){
    memset(data,0,sizeof data);memset(array,0,sizeof array);memset(vtable,0,sizeof vtable);memset(structDesc,0,sizeof structDesc);memset(handle,0,sizeof handle);memset(queue,0,sizeof queue);
    pointer(structDesc,8,memberTable);integer(structDesc,0x14,1);pointer(handle,0,structDesc);handle[0xc]=1;
    pointer(data,0x140,arrayTable);integer(data,0x14c,1);integer(data,0x130,2);pointer(data,0x138,array);
    pointer(array,64,vtable);integer(array,64+0x10,1);integer(array,64+0x20,1);
    pointer(vtable,0x20,(void*)0x12345678);pointer(m->base,0x3989530,(void*)0x12345678);
    integer(data,0x150,64);pointer(data,0x158,queue);
}
static void clear_save_queue(void){memset(queue,0x55,sizeof queue);integer(data,0x160,0);}
static void saved_count(int expected){
    CHECK((number(data,0x160)&0xfffff)==1);CHECK(number(queue,0)==expected);CHECK(number(queue,4)==0);CHECK((uint32_t)number(queue,8)==0x2a952a60);
    /* Signed queue-field byte round-trip preserves the high positive boundary; adjacent records stay intact. */
    int32_t reread=0;memcpy(&reread,queue,4);CHECK(reread==expected);CHECK(queue[16]==0x55);
}
static int clamp_sum(int stock,int request,int cap){int ceiling=cap>stock?cap:stock;int64_t v=(int64_t)stock+request;return v>ceiling?ceiling:v<INT32_MIN?INT32_MIN:(int)v;}
int main(int argc,char **argv){
    CHECK(argc==2);FILE *f=fopen(argv[1],"rb");CHECK(f);fseek(f,0,SEEK_END);size_t size=ftell(f);rewind(f);
    void *input=malloc(size);CHECK(input);CHECK(fread(input,1,size,f)==size);fclose(f);
    Module m={.name="offline-stack-limit",.file_size=0x5000000,.size=0x5004000,.text_end=0x2bb9c00,.patch_off=0x4800000};CHECK(size<m.patch_off);
    m.base=mmap(NULL,m.size,PROT_READ|PROT_WRITE|PROT_EXEC,MAP_PRIVATE|MAP_ANON|MAP_JIT,-1,0);CHECK(m.base!=MAP_FAILED);
    pthread_jit_write_protect_np(0);memcpy(m.base,input,size);
    /* Baseline original capacity: native999/999999 and native reason1 are actually executed. */
    resume(&m,0x20aeb94,64);seal(&m);
    for(int high=0;high<2;high++)for(int flags=0;flags<2;flags++){
        int cap=high?999999:999;const int stocks[]={0,cap-1,cap,cap+1};
        for(unsigned i=0;i<sizeof stocks/sizeof*stocks;i++)for(int q=0;q<=3;q++){
            State state;int admitted=stocks[i]+((flags&1)?q-1:0)<cap;
            CHECK(stack_limit_capacity(m.base+0x20ae914,stocks[i],q,flags,high,&state)==admitted);CHECK(state.reason==(admitted?-1:1));
        }
    }
    pthread_jit_write_protect_np(0);memcpy(m.base+0x20aeb94,(uint8_t*)input+0x20aeb94,8);
    /* Required real installation order: multiplier must see the original cap instructions. */
    cheats_pickup_multiplier_install(&m);CHECK(runtime_cheat_available(CHEAT_PICKUP_MULTIPLIER));
    cheats_stack_limit_install(&m);CHECK(runtime_cheat_available(CHEAT_STACK_LIMIT));CHECK(!runtime_cheat_enabled(CHEAT_STACK_LIMIT));
    cheats_pickup_full_install(&m);CHECK(runtime_cheat_available(CHEAT_PICKUP_FULL));
    const uint64_t unchanged[]={0x2099888,0x209d1bc,0x2099c3c,0x20ae964,0x16fdcc};
    for(unsigned i=0;i<sizeof unchanged/sizeof*unchanged;i++)CHECK(!memcmp(m.base+unchanged[i],(uint8_t*)input+unchanged[i],16)); /* currency,slot guard,global setter */
    save_setup(&m);resume(&m,0x20aeb94,64);
    resume(&m,0x209a31c,736);resume(&m,0x209a430,736);
    word(&m,0x20995bc,0x2a0403e0);resume(&m,0x20995c0,64);
    word(&m,0x20aeb7c,0x2a0203e0);resume(&m,0x20aeb80,64);seal(&m);
    const int requests[]={INT32_MIN,-1,0,1,2,5,20,999,9999,99999,999999,INT32_MAX};
    for(int level=0;level<=3;level++)for(int high=0;high<2;high++)for(int flags=0;flags<2;flags++){
        runtime_cheat_set(CHEAT_STACK_LIMIT,level);int nativeCap=high?999999:999,cap=cheat_stack_limit_for(nativeCap);
        CHECK(cap==(level==3?INT32_MAX:high?999999:level==2?99999:level==1?9999:999));
        const int stocks[]={0,1,998,999,1000,cap-1,cap,INT32_MAX-1,INT32_MAX};
        for(unsigned s=0;s<sizeof stocks/sizeof*stocks;s++)for(unsigned q=0;q<sizeof requests/sizeof*requests;q++){
            State state;int64_t sum=(int64_t)stocks[s]+((flags&1)?(int64_t)requests[q]-1:0);int admitted=sum<cap;
            CHECK(stack_limit_capacity(m.base+0x20ae914,stocks[s],requests[q],flags,high,&state)==admitted);
            CHECK(state.reason==(admitted?-1:1));CHECK(state.cap==(unsigned)cap);CHECK(state.x16==0x1234&&state.x17==0x5678);
        }
    }
    /* Actual generic count preparation + installed host callback + actual native S32 save queue. */
    for(unsigned phase=0;phase<6;phase++)for(int high=0;high<2;high++){
        int level=phase<4?(int)phase:phase==4?1:0;runtime_cheat_set(CHEAT_STACK_LIMIT,level);
        runtime_cheat_set(CHEAT_PICKUP_FULL,phase==5); /* full bundle at native cap with expanded limit disabled */
        int nativeCap=high?999999:999,cap=cheat_stack_limit_for(nativeCap);
        const int stocks[]={0,cap-1,cap,99999,1000000,INT32_MAX-1,INT32_MAX};
        for(unsigned q=0;q<sizeof requests/sizeof*requests;q++){
            if(requests[q]>=0){clear_save_queue();stack_limit_write(m.base+0x209a2fc,data,handle,requests[q],0,nativeCap);saved_count(requests[q]<cap?requests[q]:cap);}
            for(unsigned s=0;s<sizeof stocks/sizeof*stocks;s++){
                clear_save_queue();stack_limit_write(m.base+0x209a408,data,handle,requests[q],stocks[s],nativeCap);saved_count(clamp_sum(stocks[s],requests[q],cap));
            }
        }
    }
    /* Both native bundle multiplication veneers saturate before recursive Add/query; including the
       world's1/5/20 Poe bundles, arrow5/10 and capsule/material bundles, negative sentinels, and overflow. */
    const int bundles[]={-1,0,1,2,3,5,10,20,100,INT32_MAX};
    for(unsigned path=0;path<2;path++)for(unsigned b=0;b<sizeof bundles/sizeof*bundles;b++)for(unsigned q=0;q<sizeof requests/sizeof*requests;q++)for(unsigned seed=0;seed<2;seed++){
        int64_t product=(int64_t)bundles[b]*requests[q];int expected=product>INT32_MAX?INT32_MAX:product<INT32_MIN?INT32_MIN:(int)product;
        State state;CHECK(stack_limit_multiply(m.base+(path?0x20aeb78:0x20995b8),bundles[b],requests[q],seed,&state)==expected);
        CHECK(state.x16==0x1234&&state.x17==0x5678);CHECK(state.nzcv==(seed?0x20000000ULL:0x60000000ULL));
    }
    pthread_jit_write_protect_np(0);unsigned n=sizeof cheat_stack_sites/sizeof*cheat_stack_sites,g=sizeof cheat_stack_guards/sizeof*cheat_stack_guards;
    for(unsigned bad=0;bad<n+g;bad++){
        memset(m.base,0,m.size);memcpy(m.base,input,size);cheatStubTop=0;
        uint64_t at=bad<n?cheat_stack_sites[bad].site:cheat_stack_guards[bad-n].site;word(&m,at,0xd503201f);
        runtime_cheat_available_set(CHEAT_STACK_LIMIT,0);runtime_cheat_set(CHEAT_STACK_LIMIT,3);cheats_stack_limit_install(&m);
        CHECK(!runtime_cheat_available(CHEAT_STACK_LIMIT));CHECK(!runtime_cheat_enabled(CHEAT_STACK_LIMIT));
        for(unsigned i=0;i<n;i++)CHECK(*(uint32_t*)(m.base+cheat_stack_sites[i].site)==(at==cheat_stack_sites[i].site?0xd503201fu:cheat_stack_sites[i].expected));
    }
    memset(m.base,0,m.size);memcpy(m.base,input,size);cheatStubTop=m.patch_off;cheats_stack_limit_install(&m);CHECK(!runtime_cheat_available(CHEAT_STACK_LIMIT));
    for(unsigned i=0;i<n;i++)CHECK(*(uint32_t*)(m.base+cheat_stack_sites[i].site)==cheat_stack_sites[i].expected);
    CHECK(!cheat_hook_call(&m,0,0,NULL,NULL,0));free(input);munmap(m.base,m.size);
    printf("PASS: %u native ARM64 stack-limit assertions (native+expanded capacity,actual signed32 save queue,near/full/overflow,over-cap lowering/off,bundle multiplication,both pickup features co-install,currency/slot/global-setter unchanged,all guards). No gameplay.\n",checks);return 0;
}
