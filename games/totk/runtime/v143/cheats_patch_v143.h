#include "../common/cheats.h"
#if !TARGET_OS_IPHONE
static uint64_t cheatStubTop;
static uint64_t cheat_reserve_stub(Module *m,unsigned bytes){
    if(!bytes||bytes>4096)return UINT64_MAX;
    if(!cheatStubTop)cheatStubTop=m->runtime_code_off?m->size:(((m->file_size+0x3fff)&~0x3fffULL)-128)&~15ULL;
    uint64_t size=(bytes+15u)&~15u;
    uint64_t floor=m->runtime_code_off?m->runtime_code_off:m->patch_off;
    if(cheatStubTop<size||cheatStubTop-size<floor)return UINT64_MAX;
    uint64_t stub=cheatStubTop-size;
    for(uint64_t i=0;i<size;i++)if(m->base[stub+i])return UINT64_MAX;
    cheatStubTop=stub;return stub;
}
static void cheat_write_veneer(Module *m,uint64_t stub,void *callback,const uint32_t *prefix,unsigned count){
    uint32_t code[8];for(unsigned i=0;i<8;i++)code[i]=0xd503201f;
    if(count)memcpy(code,prefix,count*4);
    code[count]=0x58000010u|((6u-count)<<5); /* ldr x16, literal at +24 */
    code[count+1]=0xd61f0200u;              /* br x16; retain the original LR */
    uint64_t hook=(uintptr_t)runtime_hle_wrap_named(callback,"TOTK 1.4.3 cheat");
    memcpy(code+6,&hook,8);memcpy(m->base+stub,code,sizeof code);
}
static int cheat_hook_call(Module *m,uint64_t site,uint32_t expected,void *callback,const uint32_t *prefix,unsigned count){
    if(count>4||(!prefix&&count)||site+4>m->text_end||(expected&0x7c000000)!=0x14000000)return 0;
    uint32_t got;memcpy(&got,m->base+site,4);if(got!=expected)return 0;
    uint64_t stub=cheat_reserve_stub(m,32);if(stub==UINT64_MAX)return 0;
    cheat_write_veneer(m,stub,callback,prefix,count);
    uint32_t call=branch(site,stub)|(expected&0x80000000u);memcpy(m->base+site,&call,4);
    return 1;
}
#endif
