#include <TargetConditionals.h>
#include <assert.h>
#include <libkern/OSCacheControl.h>
#include <pthread.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include "runtime.h"

void *runtime_hle_wrap_named(void *fn,const char *name) {
    (void)name;
    return fn;
}

static uint32_t branch(uint64_t from,uint64_t to) {
    int64_t delta=(int64_t)to-(int64_t)from;
    assert(!(delta&3)&&delta>=-0x8000000&&delta<0x8000000);
    return 0x14000000u|((delta>>2)&0x03ffffffu);
}

static unsigned pickup_word(const void *base,size_t offset) {
    unsigned value;
    memcpy(&value,(const uint8_t *)base+offset,sizeof value);
    return value;
}

#include "cheats_patch_v143.h"
#include "inventory_bow_v143.h"

extern void apply_bow(void *patch,void *bow);
__asm__(".text\n"
        ".p2align 2\n"
        "_apply_bow:\n"
        "stp x20, x30, [sp, #-16]!\n"
        "mov x20, x1\n"
        "fmov s0, #2.0\n"
        "blr x0\n"
        "ldp x20, x30, [sp], #16\n"
        "ret\n");

static void put(void *base,size_t offset,uint32_t word) {
    memcpy((uint8_t *)base+offset,&word,sizeof word);
}

static void load(FILE *input,const Module *m,size_t offset,size_t size) {
    assert(!fseek(input,(long)offset,SEEK_SET));
    assert(fread(m->base+offset,1,size,input)==size);
}

static int32_t effect_parameter;
static uint32_t effect_type;
static void capture_parameter(void *req,const void *key,const int32_t *value) {
    (void)req;(void)key;
    effect_parameter=*value;
}
static void capture_enum(void *data,uint32_t value,const void *effect,uint32_t field) {
    (void)data;(void)effect;(void)field;
    effect_type=value;
}

int main(int argc,char **argv) {
    assert(argc==2);
    FILE *input=fopen(argv[1],"rb");
    assert(input);
    Module image={.name="bow-shots-fixture",.file_size=0x5000000,.size=0x5008000,
                  .runtime_code_off=0x5004000,.text_end=0x2bb9c00,.patch_off=0x4800000};
    image.base=mmap(NULL,image.size,PROT_READ|PROT_WRITE|PROT_EXEC,MAP_PRIVATE|MAP_ANON|MAP_JIT,-1,0);
    assert(image.base!=MAP_FAILED);

    pthread_jit_write_protect_np(0);
    static const size_t callSites[]={0x20c3b20,0x1b2cea0,0x20a607c,0x20af794,0x20b1924,
                                     0x20a8920,0x20ab974,0x209f340,0x209a844};
    for(unsigned i=0;i<sizeof callSites/sizeof *callSites;i++)load(input,&image,callSites[i],4);
    load(input,&image,0xd4b8c4,0x20);
    load(input,&image,0xd4bba0,0xac);
    load(input,&image,0x2d022fc,4);
    load(input,&image,0x2d0154c,4);
    fclose(input);

    assert(!cheat_hook_call(&image,0xd4b8c4,0xb944fa88,NULL,NULL,0));
    put(image.base,0x209a844,0xd503201f);
    assert(!inventory_bow_install(&image)&&!cheatStubTop&&pickup_word(image.base,0xd4b8c4)==0xb944fa88);
    put(image.base,0x209a844,0x97835673);
    assert(inventory_bow_install(&image)&&inventory_bow_supported);

    /* Stop after the native effect switch, before it needs world services. */
    put(image.base,0xd4b8e4,0xd65f03c0);
    /* Stand-ins for the unmodified native lookups. Keep the mapper's displaced frame prologue. */
    put(image.base,0x20c3b24,0x528000e0); /* mov w0, #7 */
    put(image.base,0x20c3b28,0xa8c27bfd); /* ldp x29, x30, [sp], #32 */
    put(image.base,0x20c3b2c,0xd65f03c0);
    put(image.base,0x1b07ef4,0x1e2e1000); /* fmov s0, #1.0 */
    put(image.base,0x1b07ef8,0xd65f03c0);
    sys_icache_invalidate(image.base,image.size);
    pthread_jit_write_protect_np(1);

    uint32_t jump=pickup_word(image.base,0x1b2cea0);
    int64_t displacement=(int32_t)(jump<<6)>>4;
    float (*spread)(const void *)=(void *)(image.base+(0x1b2cea0+displacement));
    int (*index)(uint32_t)=(void *)(image.base+0x20c3b20);
    inventory_bow_native_parameter=capture_parameter;
    inventory_bow_native_enum=capture_enum;
    assert(index(0x12345678)==7&&index(bow_legacy_three_way)==0);
    assert(inventory_bow_stored_shots(bow_legacy_three_way)==3);
    int32_t normal=7;
    inventory_bow_spawn_parameter(NULL,NULL,&normal,0x12345678);
    assert(effect_parameter==7);

    uint8_t bow[0x660];
    const int modifiers[]={0,1,2,3,4,7,9};
    for(int shots=1;shots<=GE_BOW_MAX_SHOTS;shots++){
        for(size_t i=0;i<sizeof modifiers/sizeof *modifiers;i++){
            int modifier=modifiers[i],effective=modifier==GE_BOW_FIVE_WAY?5:shots;
            uint32_t raw=inventory_bow_pack(modifier,shots);
            assert(inventory_bow_stored_shots(raw)==(unsigned)shots&&index(raw)==modifier);
            inventory_bow_spawn_parameter(NULL,NULL,&normal,raw);
            memset(bow,0,sizeof bow);
            bow[0x654]=0x06;
            put(bow,0x4f8,(uint32_t)effect_parameter);
            put(bow,0x4fc,10007);
            put(bow,0x644,30);
            apply_bow(image.base+0xd4b8c4,bow);
            assert(pickup_word(bow,0x4f8)==(unsigned)modifier&&pickup_word(bow,0x4fc)==10007);
            assert(pickup_word(bow,0x650)==(unsigned)effective&&inventory_bow_live_shots(bow)==(unsigned)shots);
            assert((bow[0x654]&7)==(0x06|(effective>1)));
            assert(pickup_word(bow,0x644)==(modifier==1||modifier==2?10037:30));
            assert(spread(bow)==(modifier==GE_BOW_FIVE_WAY?1.0f:3.0f));
            inventory_bow_writeback(NULL,0,NULL,0,bow);
            assert(effect_type==raw);
            inventory_bow_copy_type=raw;
            inventory_bow_copy_effect(NULL,1,NULL,0,GE_BOW);
            assert(effect_type==raw);
            inventory_bow_copy_effect(NULL,1,NULL,0,GE_WEAPON);
            assert(effect_type==1);
            inventory_bow_copy_type=0;
        }
    }

    put(bow,0x4f8,0);
    put(bow,0x650,1); /* the value already loaded from the unmodified actor parameters */
    bow[0x654]=0x36;
    apply_bow(image.base+0xd4b8c4,bow);
    assert(!inventory_bow_live_shots(bow)&&pickup_word(bow,0x650)==1&&bow[0x654]==6&&spread(bow)==1.0f);
    inventory_bow_writeback(NULL,0x12345678,NULL,0,bow);
    assert(effect_type==0x12345678);
    assert(!munmap(image.base,image.size));
    puts("pass: bow count transport, native effects, writeback, copy, and reset");
    return 0;
}
