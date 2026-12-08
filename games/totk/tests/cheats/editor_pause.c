#include <TargetConditionals.h>
#include <assert.h>
#include <libkern/OSCacheControl.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include "runtime.h"

#define TOTK_GAME_V143 1

static uint64_t now=1000000000;
static int saving;

uint64_t runtime_now_ns(void) { return now; }
int runtime_fs_save_busy(void) { return saving; }
int runtime_pickup_available(void) { return 1; }
void *runtime_hle_wrap_named(void *fn,const char *name) { (void)name;return fn; }

static uint32_t branch(uint64_t from,uint64_t to) {
    return 0x14000000u|(((uint32_t)((int64_t)to-(int64_t)from)>>2)&0x03ffffffu);
}
static uintptr_t pickup_ptr(const void *base,size_t offset) {
    uintptr_t value;
    memcpy(&value,(const uint8_t *)base+offset,sizeof value);
    return value;
}
static unsigned pickup_word(const void *base,size_t offset) {
    unsigned value;
    memcpy(&value,(const uint8_t *)base+offset,sizeof value);
    return value;
}
static int cheat_stack_limit_for(int limit) { return limit; }

#include "v143/cheats_patch_v143.h"
#include "v143/game_editors_v143.h"

static uint8_t actor[0x5b8], components[0x3b0], player[0x20], holder[0x30];
static uint8_t pouch[0x1fcbe], database[0x68], arrow_info[0x160];
static uint8_t screen;
static uintptr_t live_pouch=(uintptr_t)pouch, live_data=1;
static void *data=(void *)1, *pouch_root=pouch, *database_root=database;
static int quantity=10, queued_quantity, writes;
static InventoryHandle arrows;
static GameEditorSnapshot observed;

static void put_pointer(void *base,size_t offset,const void *value) {
    memcpy((uint8_t *)base+offset,&value,sizeof value);
}
static void put_word(void *base,size_t offset,uint32_t value) {
    memcpy((uint8_t *)base+offset,&value,sizeof value);
}

static void *list(void *manager,uint64_t category) {
    assert(manager==pouch&&screen==1);
    return category==GE_ARROW?&arrows:NULL;
}
static int count(void *manager,uint64_t category) {
    assert(manager==pouch);
    return category==GE_ARROW?1:0;
}
static int entry(void *store,InventoryHandle *out,const void *root,uint32_t field,int index) {
    assert(store==data&&root==&arrows&&field==inventory_content&&index==0);
    *out=(InventoryHandle){{1,0}};
    return 1;
}
static int name(void *store,const char **out,const void *item,uint32_t field) {
    assert(store==data&&((const InventoryHandle *)item)->words[0]==1&&field==inventory_name);
    *out="NormalArrow";
    return 1;
}
static int read_int(void *store,int32_t *out,const void *item,uint32_t field) {
    assert(store==data);
    if(item==&arrows){
        assert(field==inventory_equip_index);
        *out=-1;
    }else{
        assert(((const InventoryHandle *)item)->words[0]==1&&field==inventory_stock);
        *out=quantity;
    }
    return 1;
}
static void write_int(void *store,int32_t value,const void *item,uint32_t field) {
    assert(store==data&&((const InventoryHandle *)item)->words[0]==1&&field==inventory_stock);
    queued_quantity=value;
    ++writes;
}
static void *info(void *table,const char **name) {
    assert(table==arrow_info&&!strcmp(*name,"NormalArrow"));
    return arrow_info;
}
static int outside_shrine(void) { return 0; }

int main(int argc,char **argv) {
    assert(argc==2);
    (void)cheat_hook_call;
    (void)game_editors_install;
    Module image={.size=0x3808000,.text_end=0x2bb9c00,.runtime_code_off=0x3804000};
    image.base=mmap(NULL,image.size,PROT_READ|PROT_WRITE|PROT_EXEC,MAP_PRIVATE|MAP_ANON|MAP_JIT,-1,0);
    assert(image.base!=MAP_FAILED);
    FILE *input=fopen(argv[1],"rb");
    assert(input);
    pthread_jit_write_protect_np(0);
    size_t slot=0x372f400;
    assert(!fseek(input,(long)slot,SEEK_SET)&&fread(image.base+slot,1,8,input)==8);
    uint64_t method=pickup_ptr(image.base,slot);
    assert(method==0x216fd7c);
    assert(!fseek(input,(long)method,SEEK_SET)&&fread(image.base+method,1,4,input)==4);
    fclose(input);
    assert(!game_editors_pouch_install(&image)); /* Requires the real pointer after relocation. */
    put_pointer(image.base,slot,image.base+method);
    assert(game_editors_pouch_install(&image));
    /* First original instruction, native update witness, restore frame, return. */
    const uint32_t tail[]={0x52800028,0x39000008,0x910283ff,0xd65f03c0};
    memcpy(image.base+method+4,tail,sizeof tail);
    sys_icache_invalidate(image.base,image.size);
    pthread_jit_write_protect_np(1);
    void (*pouch_update)(void *)=(void *)pickup_ptr(image.base,slot);

    put_pointer(holder,0x18,actor);
    put_pointer(player,0x18,actor);
    put_pointer(actor,0x228,components);
    put_pointer(components,0x230,holder);
    put_pointer(components,0x3a8,player);
    put_pointer(pouch,0x480,holder);
    put_pointer(database,0x60,arrow_info);
    put_pointer(arrow_info,0x80,"Arrow");
    arrow_info[0x15d]=1;
    inventory_image=image.base;
    inventory_pouch=&pouch_root;
    inventory_database=&database_root;
    inventory_data=&data;
    inventory_list=list;
    inventory_count=count;
    inventory_entry=entry;
    inventory_read_name=name;
    inventory_read_int=read_int;
    inventory_write_int=write_int;
    inventory_pouch_info=info;
    inventory_small_dungeon=outside_shrine;
    editors_save_root=&live_data;
    editors_pouch_root=&live_pouch;
    atomic_store(&editors_support,GE_READY_ITEMS);

    put_word(actor,0x5ac,0x40);
    runtime_editors_open(GE_EDITOR_ITEMS);
    game_editors_tick(player);
    runtime_editors_snapshot(&observed);
    assert(observed.count==0&&observed.ready==0);

    put_word(pouch,0x478,UINT32_MAX);
    pouch_update(&screen);
    runtime_editors_snapshot(&observed);
    assert(screen==1&&observed.ready==0);
    put_word(pouch,0x478,0);
    pouch_update(&screen);
    runtime_editors_snapshot(&observed);
    assert(observed.ready==GE_READY_ITEMS&&observed.count==1&&observed.items[0].quantity==10);
    assert(observed.blocked==GE_EDIT_OPEN);
    GameEditorCommand command={.kind=GE_ITEM_EDIT,.generation=observed.generation,.changed=GE_QUANTITY,
        .item=observed.items[0],.replacement={.quantity=30}};
    uint64_t id=0;
    assert(runtime_editors_submit(&command,&id)==GE_PENDING&&id);
    pouch_update(&screen);
    assert(writes==1&&queued_quantity==30&&quantity==10);
    now+=1100000000; /* A transition can stop menu frames before native verification. */
    runtime_editors_snapshot(&observed);
    assert(observed.resultID!=id&&observed.ready==0);
    quantity=queued_quantity;
    pouch_update(&screen);
    runtime_editors_snapshot(&observed);
    assert(observed.resultID==id&&observed.result==GE_OK&&observed.items[0].quantity==30);
    assert(pouch[0x1fcbd]==1&&writes==1&&observed.generation==command.generation);

    now+=125000000;
    put_word(pouch,0x1ad8,1);
    pouch_update(&screen);
    runtime_editors_snapshot(&observed);
    assert(observed.blocked==GE_EDIT_HOLDING&&observed.count==1&&observed.ready==0);
    assert(runtime_editors_submit(&command,&id)==GE_UNAVAILABLE);
    put_word(pouch,0x1ad8,0);
    saving=1;
    now+=125000000;
    pouch_update(&screen);
    runtime_editors_snapshot(&observed);
    assert(observed.blocked==GE_EDIT_SAVING&&observed.ready==0);
    saving=0;
    now+=125000000;
    put_word(actor,0x5ac,0);
    game_editors_tick(player);
    runtime_editors_snapshot(&observed);
    assert(observed.blocked==GE_EDIT_OPEN&&observed.ready==GE_READY_ITEMS);
    puts("pass: paused pouch opens, applies, confirms and requests native refresh; save and carry guards");
    return 0;
}
