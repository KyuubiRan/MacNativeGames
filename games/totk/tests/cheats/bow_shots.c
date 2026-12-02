#include <TargetConditionals.h>
#include <assert.h>
#include <libkern/OSCacheControl.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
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
extern void read_bow_schema(void *patch,void *row,const void *record,void *heap,const void *resolver,uint32_t field);
extern void store_held_bow(void *patch,void *data,uint32_t type,const void *handle,uint32_t field,
                           const void *gear,int category);
__asm__(".text\n"
        ".p2align 2\n"
        "_apply_bow:\n"
        "stp x20, x30, [sp, #-16]!\n"
        "mov x20, x1\n"
        "fmov s0, #2.0\n"
        "blr x0\n"
        "ldp x20, x30, [sp], #16\n"
        "ret\n"
        "_read_bow_schema:\n"
        "sub sp, sp, #0x40\n"
        "stp x29, x30, [sp, #0x30]\n"
        "add x29, sp, #0x30\n"
        "stur w5, [x29, #-0x24]\n"
        "mov x16, x0\n"
        "mov x0, x1\n"
        "mov x1, x2\n"
        "mov x2, x3\n"
        "mov x3, x4\n"
        "blr x16\n"
        "ldp x29, x30, [sp, #0x30]\n"
        "add sp, sp, #0x40\n"
        "ret\n"
        "_store_held_bow:\n"
        "stp x22, x23, [sp, #-0x20]!\n"
        "str x30, [sp, #0x10]\n"
        "mov x16, x0\n"
        "mov x0, x1\n"
        "mov w1, w2\n"
        "mov x2, x3\n"
        "mov w3, w4\n"
        "mov x22, x5\n"
        "mov w23, w6\n"
        "blr x16\n"
        "ldr x30, [sp, #0x10]\n"
        "ldp x22, x23, [sp], #0x20\n"
        "ret\n");

static void put(void *base,size_t offset,uint32_t word) {
    memcpy((uint8_t *)base+offset,&word,sizeof word);
}

static void put_pointer(void *base,size_t offset,const void *pointer) {
    memcpy((uint8_t *)base+offset,&pointer,sizeof pointer);
}

static uint64_t call_target(const Module *m,uint64_t address) {
    return address+((int32_t)(pickup_word(m->base,address)<<6)>>4);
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

static const uint32_t native_types[]={0xb6eede09,0xa9384c6c,0xdad10617,0xd5cad39b,0xb2c943ee,0xd0efac53,
    0x9659c804,0x7d505bc4,0x54535b3c,0x934069cd,0x37eae30f,0x0b3c94e5};

static void parse_native_types(void *row,const void *record,void *heap,const void *resolver) {
    assert(record==native_types&&heap==NULL&&resolver==NULL);
    void *values=malloc(sizeof native_types);
    assert(values);
    memcpy(values,native_types,sizeof native_types);
    put(row,0x38,sizeof native_types/sizeof *native_types);
    put_pointer(row,0x40,values);
}

static void *alloc_native_types(void *heap,size_t size,int alignment,int flags) {
    assert(!heap&&alignment==8&&!flags);
    return malloc(size);
}

static void free_native_types(void *values,void *heap) {
    assert(!heap);
    free(values);
}

static void verify_native_save_queue(Module *image) {
    const uint32_t key=0x746585e5, member=0xd59aeed5;
    const uint32_t members[]={key,member}, arrays[]={member,1};
    uint8_t data[0x2e8]={0}, entries[0xa0]={0}, schema[0x18]={0}, handle[0x10]={0}, vtable[0x28]={0};
    uint32_t queue[6]={0}, saved[]={native_types[0],0x12345678};
    put_pointer(schema,8,members);
    put(schema,0x14,1);
    put_pointer(handle,0,schema);
    put(handle,8,1);
    handle[0xc]=1;
    put_pointer(entries,0x50,vtable);
    put(entries,0x60,1);
    put(entries,0x70,2);
    put_pointer(entries,0x78,saved);
    put_pointer(vtable,0x20,image->base+0x170d68);
    put(data,0x2b0,2);
    put_pointer(data,0x2b8,entries);
    put_pointer(data,0x2c0,arrays);
    put(data,0x2cc,1);
    put(data,0x2d0,2);
    put_pointer(data,0x2d8,queue);
    /* The actual setter queues the raw value. The game then consults the field's allowed values. */
    GameEditorBow settings={GE_BOW_SPREAD,GE_BOW_MAX_SHOTS,GE_BOW_MAX_ANGLE};
    uint32_t type=inventory_bow_pack(2,settings);
    inventory_bow_native_enum(data,type,handle,key);
    assert((pickup_word(data,0x2e0)&0xfffff)==1);
    assert(queue[0]==type&&queue[1]==1&&queue[2]==member&&queue[3]==0);

    inventory_bow_native_read_array=parse_native_types;
    inventory_bow_game_alloc=alloc_native_types;
    inventory_bow_game_free=free_native_types;
    uint8_t parsed[0x48]={0};
    void *veneer=image->base+call_target(image,0x78feac);
    for(int bow=0;bow<=1;bow++){
        read_bow_schema(veneer,parsed,native_types,NULL,NULL,bow?member:0x12345678);
        uint32_t count=pickup_word(parsed,0x38),*values;
        memcpy(&values,parsed+0x40,sizeof values);
        assert(!memcmp(values,native_types,sizeof native_types));
        assert(count==sizeof native_types/sizeof *native_types+(bow?7*GE_BOW_MAX_SHOTS*(GE_BOW_MAX_ANGLE+2):0));
        assert(atomic_load(&inventory_bow_schema_ready)==bow);
        /* The original EnumArray parser publishes these two temporary fields at +0x40 and +0x48. */
        put(entries,0x90,count);
        put_pointer(entries,0x98,values);
        int (*compare)(void *,int *,uint32_t,uint32_t,int)=(void *)(image->base+0x2aa6b58);
        /* The unknown existing value is deliberately absent, so lookup depends on the new value. */
        int order=0;
        assert(compare(data,&order,queue[0],queue[2],(int)queue[1])==1&&order==(bow?-1:1));
        if(bow){
            /* The attached bow has a stock AttackUpPlus ordinal and a custom shot count.
               The held-equipment writeback must queue the original packed type again. */
            uint8_t held[0x660]={0};
            put(held,0x654,inventory_bow_payload(settings)|BOW_SCATTER_FLAG);
            put(held,0x4f8,2);
            put(data,0x2e0,0);
            store_held_bow(image->base+call_target(image,0x282ac0),data,native_types[2],handle,key,held,GE_BOW);
            assert((pickup_word(data,0x2e0)&0xfffff)==1&&queue[0]==type&&queue[1]==1&&queue[2]==member);
            order=0;
            assert(compare(data,&order,queue[0],queue[2],(int)queue[1])==1&&order==-1);
        }
        free(values);
    }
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
    static const size_t callSites[]={0x20c3b20,0xdcdc30,0x20a607c,0x20af794,0x20b1924,
                                     0x20a8920,0x20ab974,0x209f340,0x209a844,0x78feac,0x282ac0,
                                     0x1b0808c,0x1b0810c,0x1b07f78,0x1b07ef4};
    for(unsigned i=0;i<sizeof callSites/sizeof *callSites;i++)load(input,&image,callSites[i],4);
    load(input,&image,0xd4b8c4,0x20);
    load(input,&image,0xd4bba0,0xac);
    load(input,&image,0x2d022fc,4);
    load(input,&image,0x2d0154c,4);
    load(input,&image,0x170210,0x1e8);
    load(input,&image,0x170ac4,0x2ac);
    load(input,&image,0x2aa6b58,0x188);
    fclose(input);

    assert(!cheat_hook_call(&image,0xd4b8c4,0xb944fa88,NULL,NULL,0));
    put(image.base,0x209a844,0xd503201f);
    assert(!inventory_bow_install(&image)&&!cheatStubTop&&pickup_word(image.base,0xd4b8c4)==0xb944fa88);
    put(image.base,0x209a844,0x97835673);
    assert(inventory_bow_install(&image)&&inventory_bow_supported);
    assert(pickup_word(image.base,0xdcdc30)==0xb906567f);

    /* Stop after the native effect switch, before it needs world services. */
    put(image.base,0xd4b8e4,0xd65f03c0);
    /* Stand-ins for the unmodified native lookups. Keep the mapper's displaced frame prologue. */
    put(image.base,0x20c3b24,0x528000e0); /* mov w0, #7 */
    put(image.base,0x20c3b28,0xa8c27bfd); /* ldp x29, x30, [sp], #32 */
    put(image.base,0x20c3b2c,0xd65f03c0);
    const size_t getters[]={0x1b0808c,0x1b0810c,0x1b07f78,0x1b07ef4};
    for(unsigned i=0;i<sizeof getters/sizeof *getters;i++){
        put(image.base,getters[i]+4,i?0x1e2e1000:0x52800040); /* float 1.0 or int 2 */
        put(image.base,getters[i]+8,0xa8c27bfd);
        put(image.base,getters[i]+12,0xd65f03c0);
    }
    sys_icache_invalidate(image.base,image.size);
    pthread_jit_write_protect_np(1);

    float (*spread)(const void *)=(void *)(image.base+0x1b07ef4);
    int (*rapid)(const void *)=(void *)(image.base+0x1b0808c);
    float (*rapid_interval)(const void *)=(void *)(image.base+0x1b0810c);
    float (*shot_interval)(const void *)=(void *)(image.base+0x1b07f78);
    int (*index)(uint32_t)=(void *)(image.base+0x20c3b20);
    verify_native_save_queue(&image);
    inventory_bow_native_parameter=capture_parameter;
    inventory_bow_native_enum=capture_enum;
    assert(index(0x12345678)==7&&index(bow_legacy_three_way)==0);
    GameEditorBow legacy={GE_BOW_SPREAD,3,GE_BOW_DEFAULT_ANGLE};
    assert(editor_bow_equal(inventory_bow_unpack(bow_legacy_three_way),legacy));
    assert(editor_bow_equal(inventory_bow_unpack(0x4d4e4232),legacy)&&index(0x4d4e4232)==2);
    assert(inventory_bow_pack(2,legacy)==0x4d4e4232);
    assert(!inventory_bow_unpack(inventory_bow_pack(0,(GameEditorBow){GE_BOW_RAPID,GE_BOW_MAX_SHOTS+1,0})).count);
    assert(!inventory_bow_valid((GameEditorBow){GE_BOW_SPREAD,2,GE_BOW_MAX_ANGLE+1}));
    int32_t normal=7;
    inventory_bow_spawn_parameter(NULL,NULL,&normal,0x12345678);
    assert(effect_parameter==7);

    uint8_t bow[0x660];
    const int modifiers[]={0,1,2,3,4,7,9};
    const int angles[]={0,3,8,18,25,45,90,135,GE_BOW_MAX_ANGLE};
    for(int mode=GE_BOW_RAPID;mode<=GE_BOW_SPREAD;mode++){
        for(int shots=1;shots<=GE_BOW_MAX_SHOTS;shots++){
            for(size_t i=0;i<sizeof modifiers/sizeof *modifiers;i++){
                int modifier=modifiers[i],effective=modifier==GE_BOW_FIVE_WAY?5:shots;
                int angle=mode==GE_BOW_SPREAD?angles[shots-1]:0;
                GameEditorBow settings={mode,shots,angle};
                uint32_t raw=inventory_bow_pack(modifier,settings);
                assert(editor_bow_equal(inventory_bow_unpack(raw),settings)&&index(raw)==modifier);
                inventory_bow_spawn_parameter(NULL,NULL,&normal,raw);
                assert(effect_parameter==inventory_bow_spawn_modifier(raw));
                memset(bow,0,sizeof bow);
                bow[0x654]=0x06;
                put(bow,0x4f8,(uint32_t)effect_parameter);
                put(bow,0x4fc,10007);
                put(bow,0x644,30);
                apply_bow(image.base+0xd4b8c4,bow);
                assert(pickup_word(bow,0x4f8)==(unsigned)modifier&&pickup_word(bow,0x4fc)==10007);
                assert(editor_bow_equal(inventory_bow_live_settings(bow),settings));
                int five=modifier==GE_BOW_FIVE_WAY;
                assert(pickup_word(bow,0x650)==(unsigned)(five||mode==GE_BOW_SPREAD?effective:0));
                unsigned flag=effective<=1?0:five||mode==GE_BOW_SPREAD?BOW_SCATTER_FLAG:BOW_RAPID_FLAG;
                assert((bow[0x654]&7)==(4|flag));
                assert(inventory_bow_effective_shots(bow)==(unsigned)effective);
                assert(pickup_word(bow,0x644)==(modifier==1||modifier==2?10037:30));
                assert(spread(bow)==(!five&&mode==GE_BOW_SPREAD?(float)angle:1.0f));
                assert(rapid(bow)==(mode==GE_BOW_RAPID?shots:2));
                assert(rapid_interval(bow)==(mode==GE_BOW_RAPID?4.0f:1.0f));
                assert(shot_interval(bow)==(!five&&mode==GE_BOW_SPREAD?2.0f:1.0f));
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
    }

    put(bow,0x4f8,0);
    put(bow,0x650,0); /* the native single-shot branch does not require a positive count */
    put(bow,0x654,0x1904);
    apply_bow(image.base+0xd4b8c4,bow);
    assert(!inventory_bow_live_settings(bow).count&&inventory_bow_effective_shots(bow)==1&&bow[0x654]==4&&spread(bow)==1.0f);
    bow[0x654]|=BOW_RAPID_FLAG;
    assert(inventory_bow_effective_shots(bow)==2&&rapid_interval(bow)==1.0f);
    inventory_bow_writeback(NULL,0x12345678,NULL,0,bow);
    assert(effect_type==0x12345678);
    void *heldWriteback=image.base+call_target(&image,0x282ac0);
    store_held_bow(heldWriteback,NULL,native_types[0],NULL,0,bow,GE_BOW);
    assert(effect_type==native_types[0]); /* A bow reset writes the native enum again. */
    store_held_bow(heldWriteback,NULL,native_types[3],NULL,0,NULL,GE_SHIELD);
    assert(effect_type==native_types[3]); /* Other gear keeps its existing writeback. */
    assert(!munmap(image.base,image.size));
    puts("pass: bow modes, native parameters, save writeback, copy, and reset");
    return 0;
}
