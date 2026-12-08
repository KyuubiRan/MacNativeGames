/* TOTK 1.4.3, build 277178B7DBA1B6D4. Pouch content is owned by GameData.
   These calls use its typed accessors and PouchMgr's add, remove, and equip paths. */
#pragma once
#include "../common/game_editors.h"
#include <math.h>

typedef struct { uint64_t words[2]; } InventoryHandle;
typedef struct {
    void *pouch, *data, *database;
    unsigned profile;
} InventoryContext;
typedef struct {
    uint32_t effect;
    int32_t heal, level, seconds, price;
    char ingredients[GE_MAX_INGREDIENTS][GE_NAME];
} InventoryMeal;
typedef struct {
    InventoryHandle entry, effect, attachment;
    InventoryMeal meal;
    int32_t serial, extraLife;
    unsigned char valid;
    uint32_t effectType;
    GameEditorItem item;
} InventorySlot;

typedef struct {
    InventoryContext context;
    GameEditorItem item;
    int64_t total;
    uint32_t fields;
    int active, key, refresh;
} InventoryVerification;

typedef enum {
    INVENTORY_GEAR_IDLE, INVENTORY_GEAR_DETACH, INVENTORY_GEAR_WRITE,
    INVENTORY_GEAR_ROLLBACK, INVENTORY_GEAR_RESTORE, INVENTORY_GEAR_EQUIP
} InventoryGearPhase;

typedef struct {
    InventoryContext context;
    const void *player, *owner, *holder;
    InventorySlot original, desired;
    uint64_t epoch, generation, identity, deadline, observed;
    uint32_t changed;
    InventoryGearPhase phase;
    GameEditorStatus result;
} InventoryGearEdit;

static InventoryVerification inventory_verification;
static InventoryGearEdit inventory_gear_edit;
static uint8_t *inventory_image;
static void **inventory_pouch, **inventory_data, **inventory_database, **inventory_cooking;
static const uint32_t inventory_content=0x4290322e, inventory_name=0x25efa387;
static const uint32_t inventory_stock=0x22344481, inventory_life=0x0355c603;
static const uint32_t inventory_effect=0xecff4f2a, inventory_type=0x746585e5, inventory_value=0x446d8c20;
static const uint32_t inventory_fuse=0x42a18401, inventory_serial=0x559d3210, inventory_valid=0xe1754905;
static const uint32_t inventory_extra_life=0x054dedbe, inventory_equip_index=0x90b81999;
static const uint32_t inventory_materials=0x238b281b, inventory_heal=0x515632a9;
static const uint32_t inventory_food_level=0x195a67f5, inventory_food_time=0xaa1f82b8, inventory_food_price=0x439cc54e;
static const uint32_t inventory_have_master_sword=0x3f48a65f;
static int (*inventory_read_root_bool)(void *,uint8_t *,uint32_t);
static void (*inventory_write_root_bool)(void *,int,uint32_t,int);
static void *(*inventory_list)(void *,uint64_t);
static int (*inventory_count)(void *,uint64_t);
static int (*inventory_entry)(void *,InventoryHandle *,const void *,uint32_t,int);
static int (*inventory_child)(void *,InventoryHandle *,const void *,uint32_t);
static int (*inventory_read_name)(void *,const char **,const void *,uint32_t);
static int (*inventory_read_scene_name)(void *,const char **,uint32_t);
static int (*inventory_read_ingredient)(void *,const char **,const void *,uint32_t,int);
static int (*inventory_read_int)(void *,int32_t *,const void *,uint32_t);
static int (*inventory_read_bool)(void *,unsigned char *,const void *,uint32_t);
/* GameData publishes these queued mutations to typed readers on its next update. */
static void (*inventory_write_name)(void *,const char **,const void *,uint32_t);
static void (*inventory_write_int)(void *,int32_t,const void *,uint32_t);
static void (*inventory_write_enum)(void *,uint32_t,const void *,uint32_t);
static void (*inventory_write_bool)(void *,int,const void *,uint32_t);
static void *(*inventory_pouch_info)(void *,const char **);
static void *(*inventory_actor_info)(void *,const char **);
static void *(*inventory_attachment_info)(void *,const char **);
static uint32_t (*inventory_hash)(const char *,uint32_t);
static int (*inventory_modifier_index)(uint32_t);
static int (*inventory_has_room)(void *,const char **,int,int *,int);
/* Darwin packs 32-bit stack arguments. The original AArch64 ABI reserves 8 bytes for each. */
static int (*inventory_add_native)(void *,const char **,const char **,uint64_t,int,int,uint64_t,int,
                                   int64_t,int64_t,int64_t,int64_t,int64_t,int64_t,int *,int64_t);
static void (*inventory_remove_native)(void *,uint64_t,int,int,int,uint64_t);
static int (*inventory_equip_native)(void *,uint64_t,int,int);
static int (*inventory_unequip_native)(void *,uint64_t,int,int,int,int);
static int (*inventory_link_ready)(const void *);
static void *(*inventory_link_actor)(const void *,const void *,int);
static void (*inventory_cook_calculate)(void *,const void *,const unsigned char *,void *);
static void (*inventory_cook_prepare_extra)(void *);
static int (*inventory_cook_add)(void *,const void *);
static void (*inventory_cook_cleanup)(void *,const void *);
static int (*inventory_recipe_size)(const void *);
static int (*inventory_recipe_element)(const void *,const char **,int);
static int (*inventory_small_dungeon)(void);
static int (*inventory_root_handle)(void *,InventoryHandle *,uint32_t);
static int (*inventory_read_key_count)(void *,int32_t *,const void *,uint32_t);

enum { INVENTORY_POWER=11, INVENTORY_POWER_SLOT=0x10000, INVENTORY_SMALL_KEY_SLOT=0x20000 };
static const char *const inventory_category_names[]={
    "Weapon","Bow","Arrow","Shield","Armor","Material","Food","SpecialParts","KeyItem",NULL,NULL,"SpecialPower"
};
static const char *const inventory_modifier_names[]={
    "None","AttackUp","AttackUpPlus","DurabilityUp","DurabilityUpPlus","FinishBlow","LongThrow",
    "RapidFire","ThreeWayZoom","FiveWay","GuardUp","GuardUpPlus"
};

static int inventory_context(InventoryContext *ctx) {
    if(!inventory_image||!*inventory_pouch||!*inventory_data||!*inventory_database)return 0;
    *ctx=(InventoryContext){*inventory_pouch,*inventory_data,*inventory_database,0};
    memcpy(&ctx->profile,(const uint8_t *)ctx->pouch+0x188,sizeof ctx->profile);
    if(ctx->profile>=2)ctx->profile=0;
    return 1;
}

static int inventory_name_valid(const char name[GE_NAME],int emptyOK) {
    const char *end=memchr(name,0,GE_NAME);
    if(!end||(!*name&&!emptyOK))return 0;
    for(const char *p=name;p<end;p++){
        unsigned char c=(unsigned char)*p;
        if((c<'A'||c>'Z')&&(c<'a'||c>'z')&&(c<'0'||c>'9')&&c!='_')return 0;
    }
    return 1;
}

static int inventory_copy_name(char out[GE_NAME],const char *name) {
    if(!name)return 0;
    size_t length=strnlen(name,GE_NAME);
    if(length==GE_NAME)return 0;
    memcpy(out,name,length+1);
    return 1;
}

static void *inventory_info(const InventoryContext *ctx,const char *actor,int category) {
    void *table=*(void **)((uint8_t *)ctx->database+0x60);
    const uint8_t *row=table?inventory_pouch_info(table,&actor):NULL;
    if(!row)return NULL;
    const char *type=*(const char *const *)(row+0x80);
    return type&&!strcmp(type,inventory_category_names[category])?(void *)row:NULL;
}

static int inventory_protected(const char *actor) {
    static const char *const names[]={"Obj_AutoBuilder","Obj_OneTouchBond","Obj_ReverseRecorder","Obj_Tooreroof",
        "Obj_UltraHand","Obj_Camera","Obj_DRStone_Get","Obj_Album","Parasail","Weapon_Sword_070_Broken"};
    if(!strncmp(actor,"Obj_SageSoul_",13)||!strncmp(actor,"Obj_SageSoulPlus_",17))return 1;
    for(size_t i=0;i<sizeof names/sizeof names[0];i++)if(!strcmp(actor,names[i]))return 1;
    return 0;
}

static int inventory_master_sword(const char *actor) {
    return !strcmp(actor,"Weapon_Sword_070");
}

static int inventory_unique_sword(const char *actor) {
    return inventory_master_sword(actor)||!strcmp(actor,"Weapon_Sword_077");
}

static const char *inventory_deal(const void *info) {
    const char *deal=*(const char *const *)((const uint8_t *)info+0x90);
    return deal?deal:"None";
}

static int inventory_resident(const void *info) {
    const char *bundle=*(const char *const *)((const uint8_t *)info+0x28);
    if(bundle&&*bundle)return 0;
    const char *deal=inventory_deal(info);
    static const char *const nonresident[]={"NotPushToPouch","SmallKey","HeartContainer","StaminaContainer",
        "EnergyContainer","ZonauBattery","BrokenMasterSword","ItemBox","DailyChallenge"};
    for(size_t i=0;i<sizeof nonresident/sizeof nonresident[0];i++)if(!strcmp(deal,nonresident[i]))return 0;
    return 1;
}

static int inventory_equipment(int category) {
    return category==GE_WEAPON||category==GE_BOW||category==GE_SHIELD;
}

static int32_t inventory_positive_field(const void *row,size_t offset) {
    int32_t value=0;
    if(row)memcpy(&value,(const uint8_t *)row+offset,sizeof value);
    return value>0?value:0;
}

static int inventory_stack_maximum(const void *info,int category) {
    if(category!=GE_ARROW&&category!=GE_MATERIAL&&category!=GE_FOOD&&category!=GE_DEVICE&&category!=GE_KEY)return 1;
    if(!((const uint8_t *)info)[0x15d])return 1;
    int limit=!strcmp(inventory_deal(info),"MinusRupee")?999999:999;
    return cheat_stack_limit_for(limit);
}

static int32_t inventory_actor_life(const InventoryContext *ctx,const char *actor) {
    void *table=*(void **)((uint8_t *)ctx->database+8);
    const uint8_t *row=table?inventory_actor_info(table,&actor):NULL;
    return inventory_positive_field(row,0x78);
}

static int32_t inventory_max_life(const InventoryContext *ctx,const GameEditorItem *item) {
    int64_t life=inventory_actor_life(ctx,item->actor);
    if((item->modifier==3||item->modifier==4)&&item->modifierValue>0)life+=item->modifierValue;
    return life>INT32_MAX?INT32_MAX:(int32_t)life;
}

static int inventory_active(const InventoryContext *ctx,const void *list,int cat,int index) {
    int32_t equipped=-1;
    if(cat==GE_ARMOR){
        InventoryHandle armor={0};
        static const uint32_t parts[]={0x05777012,0xedb97ebf,0xce4fb6d2};
        if(!(inventory_child(ctx->data,&armor,list,0x07d8b094)&1))return 0;
        for(size_t i=0;i<sizeof parts/sizeof parts[0];i++){
            if((inventory_read_int(ctx->data,&equipped,&armor,parts[i])&1)&&equipped==index)return 1;
        }
        return 0;
    }
    return (inventory_equipment(cat)||cat==GE_ARROW)&&
        (inventory_read_int(ctx->data,&equipped,list,inventory_equip_index)&1)&&equipped==index;
}

static uint64_t inventory_id(const InventorySlot *slot) {
    /* Include the actual container address and the editable values, even when the slot index is reused. */
    uint64_t key=UINT64_C(14695981039346656037);
    const unsigned char *bytes=(const unsigned char *)slot;
    size_t size=offsetof(InventorySlot,item)+offsetof(GameEditorItem,identity);
    for(size_t i=0;i<size;i++)key=(key^bytes[i])*UINT64_C(1099511628211);
    return key?key:1;
}

static int inventory_meal(const InventoryContext *ctx,InventorySlot *slot) {
    InventoryMeal *meal=&slot->meal;
    if(!(inventory_child(ctx->data,&slot->effect,&slot->entry,inventory_effect)&1)||
       !(inventory_read_enum(ctx->data,&meal->effect,&slot->effect,inventory_type)&1)||
       !(inventory_read_int(ctx->data,&meal->level,&slot->effect,inventory_food_level)&1)||
       !(inventory_read_int(ctx->data,&meal->seconds,&slot->effect,inventory_food_time)&1)||
       !(inventory_read_int(ctx->data,&meal->heal,&slot->entry,inventory_heal)&1)||
       !(inventory_read_int(ctx->data,&meal->price,&slot->entry,inventory_food_price)&1))return 0;
    for(int i=0;i<GE_MAX_INGREDIENTS;i++){
        const char *name=NULL;
        if(!(inventory_read_ingredient(ctx->data,&name,&slot->entry,inventory_materials,i)&1)||
           !inventory_copy_name(meal->ingredients[i],name))return 0;
    }
    return 1;
}

static int inventory_slot(const InventoryContext *ctx,const void *list,int category,int index,InventorySlot *slot) {
    memset(slot,0,sizeof *slot);
    GameEditorItem *row=&slot->item;
    const char *actor=NULL;
    if(!(inventory_entry(ctx->data,&slot->entry,list,inventory_content,index)&1)||
       !(inventory_read_name(ctx->data,&actor,&slot->entry,inventory_name)&1)||
       !actor||!*actor||!inventory_copy_name(row->actor,actor))return 0;
    row->category=category==INVENTORY_POWER?GE_KEY:category;
    row->slot=category==INVENTORY_POWER?INVENTORY_POWER_SLOT+index:index;
    row->quantity=1;
    row->maximum=1;
    if(inventory_active(ctx,list,category,index))row->fields|=GE_ITEM_EQUIPPED;
    const uint8_t *info=inventory_info(ctx,actor,category);
    if(category==INVENTORY_POWER||!info||!inventory_resident(info)||inventory_protected(actor))row->fields|=GE_ITEM_PROTECTED;
    if(info){
        row->maximum=inventory_stack_maximum(info,category);
        if(category==GE_ARMOR){
            memcpy(&row->armorStars,info+0xec,sizeof row->armorStars);
            if(row->armorStars>=1&&row->armorStars<=5){
                --row->armorStars;
                row->fields|=GE_ARMOR_STARS;
            }
        }
    }
    if(!inventory_equipment(category)&&category!=GE_ARMOR){
        int32_t quantity;
        if(inventory_read_int(ctx->data,&quantity,&slot->entry,inventory_stock)&1){
            if(row->maximum>1){
                if(quantity<=0)return 0;
                row->fields|=GE_QUANTITY;
            }
            if(quantity>0)row->quantity=quantity;
        }
    }
    if(inventory_equipment(category)){
        if((inventory_read_int(ctx->data,&row->durability,&slot->entry,inventory_life)&1)&&row->durability>=0){
            row->fields|=GE_DURABILITY;
        }
        if((inventory_child(ctx->data,&slot->effect,&slot->entry,inventory_effect)&1)&&
           (inventory_read_enum(ctx->data,&slot->effectType,&slot->effect,inventory_type)&1)&&
           (inventory_read_int(ctx->data,&row->modifierValue,&slot->effect,inventory_value)&1)){
            row->modifier=inventory_modifier_index(slot->effectType);
            if(category==GE_BOW&&row->modifier==8){
                /* Previous editor builds exposed the unused ThreeWayZoom effect as a custom modifier. */
                row->modifier=0;
            }
            if(!row->modifier)row->modifierValue=0;
            if((unsigned)row->modifier<sizeof inventory_modifier_names/sizeof inventory_modifier_names[0])row->fields|=GE_MODIFIER;
            if(category==GE_BOW&&info&&atomic_load_explicit(&inventory_bow_schema_ready,memory_order_acquire)&&
               (unsigned)row->modifier<16&&(BOW_MODIFIERS&(1u<<row->modifier))){
                row->fields|=GE_BOW_SHOTS;
                row->bowBaseShots=inventory_positive_field(info,0x104);
                if(!row->bowBaseShots)row->bowBaseShots=1;
                row->bow=inventory_bow_unpack(slot->effectType);
            }
        }
        if((category==GE_WEAPON||category==GE_SHIELD)&&
           (inventory_child(ctx->data,&slot->attachment,&slot->entry,inventory_fuse)&1)){
            const char *name=NULL;
            if((inventory_read_name(ctx->data,&name,&slot->attachment,inventory_name)&1)&&
               inventory_copy_name(row->fuse,name)&&(inventory_read_int(ctx->data,&row->fuseDurability,&slot->attachment,inventory_life)&1)&&
               (inventory_read_int(ctx->data,&slot->serial,&slot->attachment,inventory_serial)&1)&&
               (inventory_read_bool(ctx->data,&slot->valid,&slot->attachment,inventory_valid)&1)&&
               (inventory_read_int(ctx->data,&slot->extraLife,&slot->entry,inventory_extra_life)&1)){
                row->fields|=GE_FUSE;
                if(*row->fuse&&inventory_actor_life(ctx,row->fuse)>0)row->fields|=GE_FUSE_DURABILITY;
            }
        }
        row->durabilityMax=inventory_max_life(ctx,row);
        if(row->durability>row->durabilityMax)row->durabilityMax=row->durability;
    }
    if(!(row->fields&GE_ITEM_PROTECTED)&&
       ((inventory_equipment(category)&&!inventory_unique_sword(actor))||
        (category==GE_FOOD&&row->maximum==1&&inventory_meal(ctx,slot)))){
        row->fields|=GE_ITEM_COPYABLE;
    }
    row->identity=inventory_id(slot);
    return 1;
}

static int inventory_small_key(const InventoryContext *ctx,InventorySlot *slot,uint32_t *field) {
    /* The native shrine HUD selects a child of SmallKeyNum with the current shrine name.
       Only the five original shrine counters in the v143 GameData schema are writable. */
    static const uint32_t fields[]={0x26563256,0x6c371a21,0x4bd81b26,0xf60779d7,0xd7f2ce06};
    if(!(inventory_small_dungeon()&1))return 0;
    const char *name=NULL;
    if(!(inventory_read_scene_name(ctx->data,&name,0x1d6189da)&1)||!name||!*name)return 0;
    uint32_t key=inventory_hash(name,0);
    size_t i=0;
    for(;i<sizeof fields/sizeof fields[0];i++)if(key==fields[i])break;
    if(i==sizeof fields/sizeof fields[0])return 0;
    memset(slot,0,sizeof *slot);
    int32_t quantity=-1;
    if(!(inventory_root_handle(ctx->data,&slot->entry,0x7dea66e3)&1)||
       !(inventory_read_key_count(ctx->data,&quantity,&slot->entry,key)&1)||quantity<0)return 0;
    slot->item=(GameEditorItem){.actor="KeySmall",.category=GE_KEY,.slot=INVENTORY_SMALL_KEY_SLOT+(int)i,
        .quantity=quantity,.maximum=INT32_MAX,.fields=GE_QUANTITY};
    slot->item.identity=inventory_id(slot);
    *field=key;
    return 1;
}

static size_t inventory_editor_read(void *player,GameEditorItem *rows,size_t max) {
    InventoryContext ctx;
    if(!player||!rows||!inventory_context(&ctx))return 0;
    size_t found=0;
    for(int cat=GE_WEAPON;cat<=INVENTORY_POWER&&found<max;cat++){
        if(!inventory_category_names[cat])continue;
        const void *list=inventory_list(ctx.pouch,(unsigned)cat);
        int limit=inventory_count(ctx.pouch,(unsigned)cat);
        if(!list||limit<0||limit>GE_MAX_ITEMS)continue;
        for(int index=0;index<limit&&found<max;index++){
            InventorySlot slot;
            if(inventory_slot(&ctx,list,cat,index,&slot))rows[found++]=slot.item;
        }
    }
    if(found<max){
        InventorySlot key;
        uint32_t field;
        if(inventory_small_key(&ctx,&key,&field)&&key.item.quantity>0)rows[found++]=key.item;
    }
    return found;
}

static int64_t inventory_actor_stock(const InventoryContext *ctx,int category,const char *actor) {
    const void *list=inventory_list(ctx->pouch,(unsigned)category);
    int limit=inventory_count(ctx->pouch,(unsigned)category);
    if(!list||limit<0||limit>GE_MAX_ITEMS)return -1;
    const void *info=inventory_info(ctx,actor,category);
    int stack=info&&inventory_stack_maximum(info,category)>1;
    int64_t total=0;
    for(int index=0;index<limit;index++){
        InventoryHandle entry={0};
        const char *name=NULL;
        if(!(inventory_entry(ctx->data,&entry,list,inventory_content,index)&1)||
           !(inventory_read_name(ctx->data,&name,&entry,inventory_name)&1)||!name||strcmp(name,actor))continue;
        int32_t quantity=1;
        if(stack){
            if(!(inventory_read_int(ctx->data,&quantity,&entry,inventory_stock)&1)||quantity<0)return -1;
        }
        total+=quantity;
    }
    return total;
}

static int inventory_items_match(const GameEditorItem *seen,const GameEditorItem *wanted,uint32_t fields) {
    return (!(fields&GE_QUANTITY)||seen->quantity==wanted->quantity)&&
        (!(fields&GE_DURABILITY)||seen->durability==wanted->durability)&&
        (!(fields&GE_MODIFIER)||(seen->modifier==wanted->modifier&&seen->modifierValue==wanted->modifierValue))&&
        (!(fields&GE_BOW_SHOTS)||editor_bow_equal(seen->bow,wanted->bow))&&
        (!(fields&GE_FUSE)||!strcmp(seen->fuse,wanted->fuse))&&
        (!(fields&(GE_FUSE|GE_FUSE_DURABILITY))||seen->fuseDurability==wanted->fuseDurability)&&
        (!(fields&GE_ARMOR_STARS)||seen->armorStars==wanted->armorStars);
}

static int inventory_verification_observed(const InventoryContext *ctx) {
    InventoryVerification *pending=&inventory_verification;
    const GameEditorItem *wanted=&pending->item;
    if(!pending->active||ctx->pouch!=pending->context.pouch||ctx->data!=pending->context.data||
       ctx->profile!=pending->context.profile)return 0;
    if(pending->key){
        InventorySlot key;
        uint32_t field;
        if(!inventory_small_key(ctx,&key,&field)||key.item.slot!=wanted->slot||key.item.quantity!=wanted->quantity)return 0;
    }else{
        if(pending->total>=0&&inventory_actor_stock(ctx,wanted->category,wanted->actor)!=pending->total)return 0;
        if(pending->total>=0&&wanted->category==GE_WEAPON&&inventory_master_sword(wanted->actor)){
            uint8_t owned=0;
            if(!(inventory_read_root_bool(ctx->data,&owned,inventory_have_master_sword)&1)||
               !!owned!=(pending->total>0))return 0;
        }
        if(pending->fields){
            InventorySlot slot;
            const void *list=inventory_list(ctx->pouch,(unsigned)wanted->category);
            if(!list||!inventory_slot(ctx,list,wanted->category,wanted->slot,&slot)||strcmp(slot.item.actor,wanted->actor))return 0;
            const GameEditorItem *seen=&slot.item;
            if(!inventory_items_match(seen,wanted,pending->fields))return 0;
            if(pending->refresh&&(seen->fields&GE_ITEM_EQUIPPED)){
                inventory_equip_native(ctx->pouch,(unsigned)seen->category,seen->slot,(int)ctx->profile);
            }
        }
    }
    pending->active=0;
    return 1;
}

static GameEditorStatus inventory_verify(const InventoryContext *ctx,const GameEditorItem *item,int64_t total,
                                         uint32_t fields,int refresh) {
    inventory_verification=(InventoryVerification){.context=*ctx,.item=*item,.total=total,.fields=fields,
        .active=1,.key=item->category==GE_KEY&&item->slot>=INVENTORY_SMALL_KEY_SLOT,.refresh=refresh};
    return inventory_verification_observed(ctx)?GE_OK:GE_PENDING;
}

static int inventory_modifier_category(int category,int modifier,int value) {
    static const unsigned weapon=0x007f,shield=0x0c19;
    unsigned allowed=category==GE_WEAPON?weapon:category==GE_BOW?BOW_MODIFIERS:shield;
    return (unsigned)modifier<12&&(allowed&(1u<<modifier))&&value>=0&&(!value||modifier);
}

static int inventory_ref_actor(const char *path,char next[GE_NAME]) {
    if(!path||!*path)return 0;
    const char *actor=strrchr(path,'/');
    actor=actor?actor+1:path;
    size_t size=strcspn(actor,".");
    if(!size||size>=GE_NAME)return 0;
    memcpy(next,actor,size);
    next[size]=0;
    return inventory_name_valid(next,0);
}

static GameEditorStatus inventory_armor_edit(const InventoryContext *ctx,const InventorySlot *slot,const GameEditorItem *wanted) {
    const GameEditorItem *old=&slot->item;
    if(!inventory_name_valid(wanted->actor,0)||wanted->armorStars<0||wanted->armorStars>4)return GE_INVALID;
    if(!strcmp(old->actor,wanted->actor))return old->armorStars==wanted->armorStars?GE_OK:GE_INVALID;
    const uint8_t *target=inventory_info(ctx,wanted->actor,GE_ARMOR);
    int32_t stars=-1;
    if(target)memcpy(&stars,target+0xec,sizeof stars);
    if(stars-1!=wanted->armorStars||wanted->armorStars==old->armorStars)return GE_INVALID;
    --stars;
    const char *lower=stars>old->armorStars?old->actor:wanted->actor;
    const char *upper=stars>old->armorStars?wanted->actor:old->actor;
    const uint8_t *rank=inventory_info(ctx,lower,GE_ARMOR);
    int steps=abs(stars-old->armorStars);
    size_t lowerLength=strlen(lower);
    int swapped=lowerLength>=2&&!strcmp(lower+lowerLength-2,"_B");
    char next[GE_NAME];
    while(rank&&steps--){
        if(!inventory_ref_actor(*(const char *const *)(rank+0x18),next))return GE_INVALID;
        rank=inventory_info(ctx,next,GE_ARMOR);
        if(rank&&swapped){
            char other[GE_NAME];
            if(!inventory_ref_actor(*(const char *const *)(rank+0x10),other))return GE_INVALID;
            size_t length=strlen(other);
            if(length<2||strcmp(other+length-2,"_B"))return GE_INVALID;
            memcpy(next,other,length+1);
            if(!steps)rank=inventory_info(ctx,next,GE_ARMOR);
        }
    }
    if(!rank||strcmp(next,upper))return GE_INVALID;
    if(inventory_actor_stock(ctx,GE_ARMOR,wanted->actor)!=0)return GE_FULL;
    const char *name=wanted->actor;
    GameEditorItem value=*old;
    memcpy(value.actor,wanted->actor,sizeof value.actor);
    value.armorStars=stars;
    inventory_write_name(ctx->data,&name,&slot->entry,inventory_name);
    return inventory_verify(ctx,&value,-1,GE_ARMOR_STARS,old->fields&GE_ITEM_EQUIPPED);
}

static const void *inventory_attachment(const InventoryContext *ctx,const char *actor) {
    void *table=*(void **)((uint8_t *)ctx->database+0x68);
    return table&&*actor?inventory_attachment_info(table,&actor):NULL;
}

static int32_t inventory_fuse_life(const InventoryContext *ctx,const char *actor) {
    if(!*actor)return 0;
    if(!inventory_attachment(ctx,actor)||inventory_protected(actor)||inventory_unique_sword(actor))return -1;
    /* A non-physical material has no durability counter. */
    return inventory_actor_life(ctx,actor);
}

static int inventory_modifier_fits(const InventoryContext *ctx,const GameEditorItem *item) {
    const uint8_t *info=inventory_info(ctx,item->actor,item->category);
    if(!info)return 0;
    int64_t other=0;
    if(item->modifier==3||item->modifier==4){
        /* Both the normal maximum and MaxRecordExtraLife are added in W registers before the life meter. */
        other=(int64_t)inventory_actor_life(ctx,item->actor)+inventory_positive_field(info,0x134);
    }else if(item->modifier==1||item->modifier==2||item->modifier==10||item->modifier==11){
        other=inventory_positive_field(info,0x12c);
        const void *attached=inventory_attachment(ctx,item->fuse);
        if(attached){
            int32_t damage=inventory_positive_field(attached,0x40);
            int32_t bash=inventory_positive_field(attached,0x48);
            float multiplier;
            size_t offset=item->category==GE_SHIELD?0x100:0xfc;
            memcpy(&multiplier,info+offset,sizeof multiplier);
            if(!isfinite(multiplier))return 0;
            double fused=(damage>bash?damage:bash)*fmax(1.0,(double)multiplier);
            if(fused>INT32_MAX)return 0;
            other+=(int64_t)ceil(fused)+inventory_positive_field(info,0xf8);
        }
    }
    return (int64_t)item->modifierValue+other<=INT32_MAX;
}

static void inventory_write_equipment(const InventoryContext *ctx,const InventorySlot *slot,const InventorySlot *value,
                                      uint32_t changed) {
    void *data=ctx->data;
    const GameEditorItem *item=&value->item;
    if(changed&GE_DURABILITY)inventory_write_int(data,item->durability,&slot->entry,inventory_life);
    if(changed&(GE_MODIFIER|GE_BOW_SHOTS))inventory_write_enum(data,value->effectType,&slot->effect,inventory_type);
    if(changed&GE_MODIFIER)inventory_write_int(data,item->modifierValue,&slot->effect,inventory_value);
    if(changed&GE_FUSE){
        const char *name=item->fuse;
        inventory_write_name(data,&name,&slot->attachment,inventory_name);
        inventory_write_int(data,value->serial,&slot->attachment,inventory_serial);
        inventory_write_bool(data,value->valid,&slot->attachment,inventory_valid);
        inventory_write_int(data,value->extraLife,&slot->entry,inventory_extra_life);
    }
    if(changed&(GE_FUSE|GE_FUSE_DURABILITY))inventory_write_int(data,item->fuseDurability,&slot->attachment,inventory_life);
}

static int inventory_prepare_equipment(const InventoryContext *ctx,const InventorySlot *slot,
                                       const GameEditorCommand *cmd,InventorySlot *prepared) {
    const GameEditorItem *old=&slot->item;
    const GameEditorItem *wanted=&cmd->replacement;
    const uint32_t changed=cmd->changed;
    *prepared=*slot;
    GameEditorItem *value=&prepared->item;
    if(changed&GE_MODIFIER){
        if(!inventory_modifier_category(value->category,wanted->modifier,wanted->modifierValue))return 0;
        value->modifier=wanted->modifier;
        value->modifierValue=wanted->modifierValue;
    }
    if(changed&GE_BOW_SHOTS){
        if(value->category!=GE_BOW||!inventory_bow_valid(wanted->bow))return 0;
        value->bow=wanted->bow;
    }
    if(changed&(GE_MODIFIER|GE_BOW_SHOTS)){
        prepared->effectType=value->bow.count?inventory_bow_pack(value->modifier,value->bow):
            inventory_hash(inventory_modifier_names[value->modifier],0);
    }
    if(changed&(GE_FUSE|GE_FUSE_DURABILITY)){
        if(changed&GE_FUSE){
            if(!inventory_name_valid(wanted->fuse,1))return 0;
            memcpy(value->fuse,wanted->fuse,sizeof value->fuse);
        }
        int32_t defaultLife=inventory_fuse_life(ctx,value->fuse);
        if(defaultLife<0)return 0;
        if(strcmp(old->fuse,value->fuse)){
            prepared->serial=-1;
            prepared->valid=0;
            prepared->extraLife=0;
            if(value->category==GE_WEAPON&&*value->fuse)
                prepared->extraLife=inventory_positive_field(inventory_info(ctx,value->actor,GE_WEAPON),0x134);
            value->fuseDurability=defaultLife;
        }
        if(changed&GE_FUSE_DURABILITY){
            if(defaultLife>0?wanted->fuseDurability<1:wanted->fuseDurability!=0)return 0;
            value->fuseDurability=wanted->fuseDurability;
        }
    }
    if(changed&GE_DURABILITY){
        if(wanted->durability<1)return 0;
        value->durability=wanted->durability;
    }
    if((changed&(GE_DURABILITY|GE_FUSE))&&prepared->extraLife>0&&
       (int64_t)value->durability+prepared->extraLife>INT32_MAX)return 0;
    if((changed&(GE_MODIFIER|GE_FUSE))&&value->modifierValue>0&&!inventory_modifier_fits(ctx,value))return 0;
    return 1;
}

static void *inventory_gear_holder(const void *owner) {
    const void *components=owner?(const void *)pickup_ptr(owner,0x228):NULL;
    return components?(void *)pickup_ptr(components,0x230):NULL;
}

static const void *inventory_held_gear(const void *holder,int category) {
    /* These are the same links read by EquipmentHolder's pouch writeback. */
    const uint8_t *link=(const uint8_t *)holder+(category==GE_WEAPON?0x20:category==GE_BOW?0x68:0x80);
    if(!(inventory_link_ready(link)&1))return NULL;
    return inventory_link_actor(link,(const void *)pickup_ptr(holder,0x18),0);
}

static int inventory_gear_matches(const InventorySlot *seen,const InventorySlot *target,uint32_t changed) {
    return inventory_items_match(&seen->item,&target->item,changed)&&
        (!(changed&(GE_MODIFIER|GE_BOW_SHOTS))||seen->effectType==target->effectType)&&
        (!(changed&GE_FUSE)||(seen->serial==target->serial&&seen->valid==target->valid&&seen->extraLife==target->extraLife));
}

static int inventory_held_matches(const void *actor,const GameEditorItem *wanted,uint32_t changed) {
    if(!actor)return 0;
    const char *name=(const char *)pickup_ptr(actor,0x218);
    if(!name||strcmp(name,wanted->actor))return 0;
    if(!(changed&(GE_DURABILITY|GE_MODIFIER|GE_BOW_SHOTS)))return 1;
    const void *components=(const void *)pickup_ptr(actor,0x228);
    if(!components)return 0;
    if(changed&GE_DURABILITY){
        const void *life=(const void *)pickup_ptr(components,0x2f8);
        const void *base=life?(const void *)pickup_ptr(life,0x1830):NULL;
        if(!base||pickup_word(base,8)!=(uint32_t)wanted->durability)return 0;
    }
    if(changed&(GE_MODIFIER|GE_BOW_SHOTS)){
        const void *gear=(const void *)pickup_ptr(components,0x208);
        if(!gear)return 0;
        if((changed&GE_MODIFIER)&&(pickup_word(gear,0x4f8)!=(uint32_t)wanted->modifier||
           pickup_word(gear,0x4fc)!=(uint32_t)wanted->modifierValue))return 0;
        if(changed&GE_BOW_SHOTS){
            unsigned count=(unsigned)(wanted->bow.count?wanted->bow.count:wanted->bowBaseShots);
            if(wanted->modifier==GE_BOW_FIVE_WAY)count=5;
            if(!editor_bow_equal(inventory_bow_live_settings(gear),wanted->bow)||
               (count&&inventory_bow_effective_shots(gear)!=count))return 0;
        }
    }
    return 1;
}

static int inventory_restore_equipped_bow(void *player) {
    InventoryContext ctx;
    if(!atomic_load_explicit(&inventory_bow_schema_ready,memory_order_acquire)||!inventory_context(&ctx))return 0;
    const void *owner=(const void *)pickup_ptr(player,0x18);
    void *holder=inventory_gear_holder(owner);
    if(!holder||(uintptr_t)holder!=pickup_ptr(ctx.pouch,0x480)||
       pickup_word(ctx.pouch,0x188)!=ctx.profile||pickup_word(ctx.pouch,0x478)==UINT32_MAX)return 0;

    const void *list=inventory_list(ctx.pouch,GE_BOW);
    int32_t selected;
    if(!list||!(inventory_read_int(ctx.data,&selected,list,inventory_equip_index)&1))return 0;
    if(selected==-1)return 1;
    InventorySlot slot;
    if(selected<0||selected>=inventory_count(ctx.pouch,GE_BOW)||!inventory_slot(&ctx,list,GE_BOW,selected,&slot))return 0;
    if(!slot.item.bow.count)return 1;

    /* The initial held actor may have been built without the pouch's modifier. Reuse the normal
       equip path once the loaded player and selected bow are both available. */
    const void *held=inventory_held_gear(holder,GE_BOW);
    if(!inventory_held_matches(held,&slot.item,0))return 0;
    return inventory_held_matches(held,&slot.item,GE_BOW_SHOTS)||
        (inventory_equip_native(ctx.pouch,GE_BOW,selected,(int)ctx.profile)&1);
}

static int inventory_editor_in_flight(void) {
    return inventory_gear_edit.phase!=INVENTORY_GEAR_IDLE;
}

static void inventory_gear_step(InventoryGearEdit *edit,InventoryGearPhase phase,uint64_t now) {
    edit->phase=phase;
    edit->deadline=now+1500000000ULL;
    edit->observed=0;
}

static void inventory_gear_finish(InventoryGearEdit *edit,GameEditorStatus result) {
    edit->phase=INVENTORY_GEAR_IDLE;
    edit->result=result;
}

static void inventory_editor_service(void *player,int writable,uint64_t save_epoch) {
    InventoryGearEdit *edit=&inventory_gear_edit;
    if(!inventory_editor_in_flight())return;
    InventoryContext ctx;
    const void *owner=player==edit->player?(const void *)pickup_ptr(player,0x18):NULL;
    if(save_epoch!=edit->epoch||!owner||owner!=edit->owner||!inventory_context(&ctx)||
       ctx.data!=edit->context.data||ctx.pouch!=edit->context.pouch||ctx.database!=edit->context.database||
       pickup_word(ctx.pouch,0x188)!=edit->context.profile||inventory_gear_holder(owner)!=edit->holder){
        inventory_gear_finish(edit,GE_STALE);
        return;
    }
    const GameEditorItem *original=&edit->original.item;
    const GameEditorItem *desired=&edit->desired.item;
    unsigned category=(unsigned)original->category;
    int index=original->slot;
    const void *list=inventory_list(ctx.pouch,category);
    int limit=inventory_count(ctx.pouch,category);
    int32_t selected;
    InventorySlot slot;
    if(!list||index>=limit||limit>GE_MAX_ITEMS||
       !(inventory_read_int(ctx.data,&selected,list,inventory_equip_index)&1)||
       (selected!=-1&&selected!=index)||!inventory_slot(&ctx,list,(int)category,index,&slot)||
       strcmp(slot.item.actor,original->actor)||memcmp(&slot.entry,&edit->original.entry,sizeof slot.entry)){
        inventory_gear_finish(edit,GE_STALE);
        return;
    }

    const void *held=inventory_held_gear(edit->holder,(int)category);
    uint64_t now=runtime_now_ns();
    int detached=selected==-1&&!held;
    switch(edit->phase){
        case INVENTORY_GEAR_DETACH:{
            /* A stale actor can still publish its original values even after the unequip is queued. */
            if(detached&&writable){
                GameEditorCommand requested={.changed=edit->changed,.replacement=*desired};
                if(!inventory_items_match(&slot.item,original,GE_DURABILITY|GE_MODIFIER|GE_FUSE|GE_BOW_SHOTS)||
                   !inventory_prepare_equipment(&ctx,&slot,&requested,&edit->desired)){
                    edit->result=GE_STALE;
                    inventory_gear_step(edit,INVENTORY_GEAR_RESTORE,now);
                    break;
                }
                edit->original=slot;
                inventory_write_equipment(&ctx,&slot,&edit->desired,edit->changed);
                inventory_gear_step(edit,INVENTORY_GEAR_WRITE,now);
            }else if(now>=edit->deadline){
                edit->result=GE_FAILED;
                inventory_gear_step(edit,INVENTORY_GEAR_RESTORE,now);
            }
            break;
        }
        case INVENTORY_GEAR_WRITE:
            if(!detached){
                inventory_gear_finish(edit,GE_STALE);
            }else if(inventory_gear_matches(&slot,&edit->desired,edit->changed)){
                edit->result=GE_OK;
                inventory_gear_step(edit,INVENTORY_GEAR_RESTORE,now);
            }else if(writable&&now>=edit->deadline){
                inventory_write_equipment(&ctx,&slot,&edit->original,edit->changed);
                edit->result=GE_FAILED;
                inventory_gear_step(edit,INVENTORY_GEAR_ROLLBACK,now);
            }
            break;
        case INVENTORY_GEAR_ROLLBACK:
            if(!detached)inventory_gear_finish(edit,GE_STALE);
            else if(inventory_gear_matches(&slot,&edit->original,edit->changed)||now>=edit->deadline){
                inventory_gear_step(edit,INVENTORY_GEAR_RESTORE,now);
            }
            break;
        case INVENTORY_GEAR_RESTORE:
            if(!writable)break;
            if(selected==index&&inventory_held_matches(held,original,0)){
                inventory_gear_finish(edit,edit->result==GE_OK?GE_STALE:edit->result);
            }else if((!held||now>=edit->deadline)&&
                     (inventory_equip_native(ctx.pouch,category,index,(int)ctx.profile)&1)){
                inventory_gear_step(edit,INVENTORY_GEAR_EQUIP,now);
            }else if(now>=edit->deadline){
                inventory_gear_finish(edit,GE_FAILED);
            }
            break;
        case INVENTORY_GEAR_EQUIP:{
            uint32_t fields=edit->result==GE_OK?edit->changed:0;
            if(fields&&(desired->fields&GE_BOW_SHOTS))fields|=GE_BOW_SHOTS;
            /* Let normal held-actor writeback run before acknowledging the edit. */
            if(selected==index&&inventory_held_matches(held,desired,fields)&&
               inventory_items_match(&slot.item,desired,fields)){
                if(!edit->observed)edit->observed=now;
                if(now-edit->observed>=100000000ULL){
                    inventory_gear_finish(edit,edit->result);
                    break;
                }
            }else edit->observed=0;
            if(now>=edit->deadline)inventory_gear_finish(edit,GE_FAILED);
            break;
        }
        case INVENTORY_GEAR_IDLE:
            break;
    }
}

static GameEditorStatus inventory_editor_poll(void *player,const GameEditorCommand *cmd) {
    const InventoryGearEdit *edit=&inventory_gear_edit;
    if(cmd->kind==GE_ITEM_EDIT&&edit->identity&&cmd->item.identity==edit->identity&&
       cmd->generation==edit->generation)return inventory_editor_in_flight()?GE_PENDING:edit->result;
    InventoryContext ctx;
    return player&&inventory_context(&ctx)&&inventory_verification_observed(&ctx)?GE_OK:GE_PENDING;
}

static GameEditorStatus inventory_edit_equipment(const InventoryContext *ctx,const InventorySlot *slot,
                                                 const GameEditorCommand *cmd,void *player,uint64_t save_epoch) {
    InventorySlot desired;
    if(!inventory_prepare_equipment(ctx,slot,cmd,&desired))return GE_INVALID;
    if(inventory_gear_matches(slot,&desired,cmd->changed))return GE_OK;
    const GameEditorItem *item=&slot->item;
    if(!(item->fields&GE_ITEM_EQUIPPED)){
        inventory_write_equipment(ctx,slot,&desired,cmd->changed);
        return inventory_verify(ctx,&desired.item,-1,cmd->changed,0);
    }

    const void *owner=(const void *)pickup_ptr(player,0x18);
    const void *holder=inventory_gear_holder(owner);
    const void *list=inventory_list(ctx->pouch,(unsigned)item->category);
    if(!holder||pickup_word(ctx->pouch,0x188)!=ctx->profile||pickup_word(ctx->pouch,0x478)==UINT32_MAX)return GE_BUSY;
    if(!list||!inventory_active(ctx,list,item->category,item->slot))return GE_STALE;
    /* Use the pouch context-menu unequip, leaving the slot and its contents intact. */
    if(!(inventory_unequip_native(ctx->pouch,(unsigned)item->category,item->slot,-1,0,1)&1))return GE_FAILED;
    inventory_gear_edit=(InventoryGearEdit){.context=*ctx,.player=player,.owner=owner,.holder=holder,
        .original=*slot,.desired=desired,.epoch=save_epoch,.generation=cmd->generation,.identity=item->identity,
        .changed=cmd->changed,.result=GE_FAILED};
    inventory_gear_step(&inventory_gear_edit,INVENTORY_GEAR_DETACH,runtime_now_ns());
    return GE_PENDING;
}

typedef struct InventoryRecipeLink {
    struct InventoryRecipeLink *previous, *next;
} InventoryRecipeLink;
typedef struct { const char *name; InventoryRecipeLink link; } InventoryRecipeNode;
typedef struct {
    const char *name;
    float heal;
    int32_t effect;
    float level;
    int32_t seconds, price, reserved;
} InventoryCookedFood;

enum { INVENTORY_COOK_RESULT_SIZE=0xcab0, INVENTORY_COOK_RESULT_TREE=0xca10 };
_Static_assert(sizeof(InventoryCookedFood)==0x20,"native cooked food layout");

static void inventory_recipe_list(InventoryRecipeLink *root,InventoryRecipeNode nodes[GE_MAX_INGREDIENTS],
                                  const char *names[GE_MAX_INGREDIENTS],int count) {
    root->previous=root->next=root;
    for(int i=0;i<count;i++){
        nodes[i]=(InventoryRecipeNode){names[i],{root->previous,root}};
        root->previous->next=&nodes[i].link;
        root->previous=&nodes[i].link;
    }
}

static void inventory_store_pointer(uint8_t *bytes,size_t offset,void *value) {
    memcpy(bytes+offset,&value,sizeof value);
}

static void inventory_cooking_init(uint8_t *result) {
    const char *none=(const char *)(inventory_image+0x2c9e70d);
    memcpy(result,&none,sizeof none);
    inventory_store_pointer(result,0x20,result+0x20);
    inventory_store_pointer(result,0x28,result+0x20);
    inventory_store_pointer(result,0x38,result+0x4c);
    inventory_store_pointer(result,0x40,result+0x4c);
    const int32_t capacity=GE_MAX_INGREDIENTS;
    memcpy(result+0x48,&capacity,sizeof capacity);
    for(size_t offset=0x4c;offset<0xac;offset+=0x18)inventory_store_pointer(result,offset,result+offset+0x18);
    inventory_cook_prepare_extra(result+0x118);
    uint8_t *tree=result+INVENTORY_COOK_RESULT_TREE;
    inventory_store_pointer(tree,8,tree+0x20);
    inventory_store_pointer(tree,0x10,tree+0x20);
    const uint64_t treeCapacity=UINT64_C(4)<<32;
    memcpy(tree+0x18,&treeCapacity,sizeof treeCapacity);
    for(size_t offset=0x20;offset<0x80;offset+=0x20)inventory_store_pointer(tree,offset,tree+offset+0x20);
}

static void inventory_cooking_release(uint8_t *result) {
    void *tree=NULL;
    memcpy(&tree,result+INVENTORY_COOK_RESULT_TREE,sizeof tree);
    if(tree){
        /* OneShotCooking's native destruct callback for the result's ordered map. */
        const void *cleanup[]={inventory_image+0x3681768,result+INVENTORY_COOK_RESULT_TREE,inventory_image+0x1c5aa38,NULL};
        inventory_cook_cleanup(tree,cleanup);
    }
    free(result);
}

static GameEditorStatus inventory_cook_recipe(const InventoryContext *ctx,const GameEditorCommand *cmd,const void *info) {
    const uint8_t *recipe=(const uint8_t *)info+0xa8;
    const int ready=(recipe[0xc]&~8)==0xc0?inventory_recipe_size(recipe):0;
    if(ready<0||ready>GE_MAX_INGREDIENTS)return GE_INVALID;
    const char *ingredients[GE_MAX_INGREDIENTS]={0};
    char originals[GE_MAX_INGREDIENTS][GE_NAME];
    int count=0;
    for(int i=0;i<(ready?ready:GE_MAX_INGREDIENTS);i++){
        const char *ingredient=cmd->ingredients[i];
        if(ready){
            const char *path="";
            if(!(inventory_recipe_element(recipe,&path,i)&1)||!path||!*path)continue;
            if(!inventory_ref_actor(path,originals[i]))return GE_INVALID;
            ingredient=originals[i];
        }
        if(!inventory_name_valid(ingredient,1))return GE_INVALID;
        if(!*ingredient)continue;
        if(!inventory_info(ctx,ingredient,GE_MATERIAL))return GE_INVALID;
        ingredients[count++]=ingredient;
    }
    if(!count)return GE_INVALID;
    if(!*inventory_cooking)return GE_UNAVAILABLE;
    uint8_t *result=calloc(1,INVENTORY_COOK_RESULT_SIZE);
    if(!result)return GE_FAILED;
    inventory_cooking_init(result);
    InventoryRecipeLink list;
    InventoryRecipeNode nodes[GE_MAX_INGREDIENTS];
    inventory_recipe_list(&list,nodes,ingredients,count);
    const unsigned char flags=0;
    inventory_cook_calculate(*inventory_cooking,&list,&flags,result);
    const char *actor=NULL;
    memcpy(&actor,result,sizeof actor);
    GameEditorStatus status=GE_INVALID;
    const void *cooked=actor&&*actor?inventory_info(ctx,actor,GE_FOOD):NULL;
    if(cooked&&(ready||!strcmp(actor,cmd->replacement.actor))){
        int64_t before=inventory_actor_stock(ctx,GE_FOOD,actor);
        if(before<0)status=GE_UNAVAILABLE;
        else if(!(inventory_cook_add(ctx->pouch,result)&1))status=GE_FULL;
        else{
            GameEditorItem cookedItem={.category=GE_FOOD};
            if(inventory_copy_name(cookedItem.actor,actor))status=inventory_verify(ctx,&cookedItem,before+1,0,0);
        }
    }
    inventory_cooking_release(result);
    return status;
}

static GameEditorStatus inventory_copy_food(const InventoryContext *ctx,const InventorySlot *slot) {
    const InventoryMeal *original=&slot->meal;
    InventoryCookedFood meal={.name=slot->item.actor,.heal=(float)original->heal,.level=(float)original->level,
        .seconds=original->seconds,.price=original->price};
    const char *const *effectNames=(const char *const *)(inventory_image+0x364efb0);
    if(original->effect!=0xb6eede09){
        int effect=0;
        for(;effect<72;effect++)if(effectNames[effect]&&inventory_hash(effectNames[effect],0)==original->effect)break;
        if(effect==72)return GE_UNAVAILABLE;
        meal.effect=effect;
    }
    if((double)meal.heal!=original->heal||(double)meal.level!=original->level)return GE_INVALID;
    const char *ingredients[GE_MAX_INGREDIENTS];
    for(int i=0;i<GE_MAX_INGREDIENTS;i++){
        const char *name=original->ingredients[i];
        ingredients[i]=*name?name:(const char *)(inventory_image+0x2c9e70d);
    }
    struct {InventoryCookedFood food;InventoryRecipeLink list;} result={.food=meal};
    InventoryRecipeNode nodes[GE_MAX_INGREDIENTS];
    inventory_recipe_list(&result.list,nodes,ingredients,GE_MAX_INGREDIENTS);
    int64_t before=inventory_actor_stock(ctx,GE_FOOD,meal.name);
    if(before<0)return GE_UNAVAILABLE;
    if(!(inventory_cook_add(ctx->pouch,&result)&1))return GE_FULL;
    return inventory_verify(ctx,&slot->item,before+1,0,0);
}

static GameEditorStatus inventory_add(const InventoryContext *ctx,const GameEditorItem *item,int copy) {
    int category=item->category;
    if((unsigned)category>GE_KEY||!inventory_name_valid(item->actor,0))return GE_INVALID;
    const void *info=inventory_info(ctx,item->actor,category);
    if(!info)return GE_INVALID;
    if(inventory_protected(item->actor)||!inventory_resident(info))return GE_PROTECTED;
    int maximum=inventory_stack_maximum(info,category);
    if(item->quantity<1||(maximum==1&&item->quantity!=1))return GE_INVALID;
    int64_t old=inventory_actor_stock(ctx,category,item->actor);
    if(old<0)return GE_UNAVAILABLE;
    int unique=category==GE_WEAPON&&inventory_unique_sword(item->actor);
    if((maximum>1&&old+item->quantity>maximum)||
       (old>0&&(unique||category==GE_ARMOR||(category==GE_KEY&&maximum==1))))return GE_FULL;
    int master=unique&&inventory_master_sword(item->actor);
    uint8_t master_owned=0;
    if(master&&(ctx->profile||!(inventory_read_root_bool(ctx->data,&master_owned,inventory_have_master_sword)&1)))
        return GE_UNAVAILABLE;
    const char *name=item->actor;
    int reason=0;
    if(!(inventory_has_room(ctx->pouch,&name,item->quantity,&reason,1)&1))return GE_FULL;
    const char *fuse=copy?item->fuse:"";
    int slot=-1;
    int64_t life=copy&&(item->fields&GE_DURABILITY)?item->durability:-1;
    int64_t modifier=copy&&(item->fields&GE_MODIFIER)?item->modifier:0;
    int64_t modifierValue=copy&&(item->fields&GE_MODIFIER)?item->modifierValue:0;
    int64_t fuseLife=copy&&*fuse?item->fuseDurability:-1;
    /* The load reconciliation at 0xd610f4 requires the sword's native ownership bit. */
    uint32_t previousBowType=inventory_bow_copy_type;
    inventory_bow_copy_type=copy&&category==GE_BOW&&item->bow.count?inventory_bow_pack((int)modifier,item->bow):0;
    int added=inventory_add_native(ctx->pouch,&name,&fuse,(unsigned)category,item->quantity,!unique,9,0,
                                  modifier,modifierValue,life,fuseLife,-1,-1,&slot,1);
    inventory_bow_copy_type=previousBowType;
    if(!(added&1))return GE_FAILED;
    if(master&&!master_owned)inventory_write_root_bool(ctx->data,1,inventory_have_master_sword,-1);
    GameEditorItem value=*item;
    value.slot=slot;
    uint32_t fields=copy&&slot>=0?item->fields&(GE_DURABILITY|GE_MODIFIER|GE_FUSE|GE_FUSE_DURABILITY|GE_BOW_SHOTS):0;
    return inventory_verify(ctx,&value,old+item->quantity,fields,0);
}

static GameEditorStatus inventory_remove(const InventoryContext *ctx,const GameEditorItem *item) {
    int64_t old=inventory_actor_stock(ctx,item->category,item->actor);
    if(old<item->quantity)return GE_STALE;
    int master=item->category==GE_WEAPON&&inventory_master_sword(item->actor);
    uint8_t master_owned=0;
    if(master&&(ctx->profile||!(inventory_read_root_bool(ctx->data,&master_owned,inventory_have_master_sword)&1)))
        return GE_UNAVAILABLE;
    inventory_remove_native(ctx->pouch,(unsigned)item->category,item->slot,item->quantity,1,10);
    if(master&&master_owned&&old==item->quantity)inventory_write_root_bool(ctx->data,0,inventory_have_master_sword,-1);
    return inventory_verify(ctx,item,old-item->quantity,0,0);
}

static GameEditorStatus inventory_apply_small_key(const InventoryContext *ctx,const GameEditorCommand *cmd) {
    InventorySlot key;
    uint32_t field=0;
    if(!inventory_small_key(ctx,&key,&field))return GE_UNAVAILABLE;
    int32_t desired=0;
    if(cmd->kind==GE_ITEM_ADD){
        int32_t extra=cmd->replacement.quantity;
        if(extra<1)return GE_INVALID;
        if(extra>INT32_MAX-key.item.quantity)return GE_FULL;
        desired=key.item.quantity+extra;
    }else{
        if(cmd->item.slot!=key.item.slot||cmd->item.identity!=key.item.identity)return GE_STALE;
        if(cmd->kind==GE_ITEM_EDIT){
            if(cmd->changed!=GE_QUANTITY||cmd->replacement.quantity<0)return GE_INVALID;
            desired=cmd->replacement.quantity;
        }else if(cmd->kind!=GE_ITEM_DELETE)return GE_INVALID;
    }
    if(desired==key.item.quantity)return GE_OK;
    inventory_write_int(ctx->data,desired,&key.entry,field);
    key.item.quantity=desired;
    return inventory_verify(ctx,&key.item,-1,GE_QUANTITY,0);
}

static GameEditorStatus inventory_editor_apply(void *player,const GameEditorCommand *cmd,uint64_t save_epoch) {
    InventoryContext ctx;
    if(!player||!inventory_context(&ctx))return GE_UNAVAILABLE;
    if(inventory_editor_in_flight())return GE_BUSY;
    inventory_gear_edit.identity=0;
    inventory_verification.active=0;
    const GameEditorItem *target=cmd->kind==GE_ITEM_ADD?&cmd->replacement:&cmd->item;
    if(target->category==GE_KEY&&inventory_name_valid(target->actor,0)&&!strcmp(target->actor,"KeySmall")){
        return inventory_apply_small_key(&ctx,cmd);
    }
    if(cmd->kind==GE_ITEM_ADD){
        const GameEditorItem *add=&cmd->replacement;
        if(add->category==GE_FOOD&&inventory_name_valid(add->actor,0)){
            const void *info=inventory_info(&ctx,add->actor,GE_FOOD);
            if(!info)return GE_INVALID;
            if(inventory_stack_maximum(info,GE_FOOD)==1){
                if(add->quantity!=1||!inventory_resident(info))return GE_INVALID;
                return inventory_cook_recipe(&ctx,cmd,info);
            }
        }
        return inventory_add(&ctx,add,0);
    }
    const GameEditorItem *requested=&cmd->item;
    int category=requested->category;
    if((unsigned)category>GE_KEY||!inventory_name_valid(requested->actor,0))return GE_INVALID;
    if(inventory_protected(requested->actor))return GE_PROTECTED;
    int limit=inventory_count(ctx.pouch,(unsigned)category);
    const void *list=inventory_list(ctx.pouch,(unsigned)category);
    if(!list||requested->slot<0||requested->slot>=limit||limit>GE_MAX_ITEMS)return GE_STALE;
    InventorySlot slot;
    if(!inventory_slot(&ctx,list,category,requested->slot,&slot)||
       slot.item.identity!=requested->identity||strcmp(slot.item.actor,requested->actor))return GE_STALE;
    const GameEditorItem *item=&slot.item;
    if(item->fields&GE_ITEM_PROTECTED)return GE_PROTECTED;
    switch(cmd->kind){
        case GE_ITEM_DELETE:return inventory_remove(&ctx,item);
        case GE_ITEM_COPY:
            if(!(item->fields&GE_ITEM_COPYABLE))return GE_INVALID;
            if(category==GE_FOOD)return inventory_copy_food(&ctx,&slot);
            return inventory_add(&ctx,item,1);
        case GE_ITEM_EDIT:
            if(!cmd->changed||(cmd->changed&~(GE_QUANTITY|GE_DURABILITY|GE_MODIFIER|GE_FUSE|GE_FUSE_DURABILITY|GE_ARMOR_STARS|GE_BOW_SHOTS))||
               (cmd->changed&~(item->fields|((cmd->changed&GE_FUSE)?GE_FUSE_DURABILITY:0))))return GE_INVALID;
            if(cmd->changed==GE_QUANTITY){
                int32_t target=cmd->replacement.quantity;
                if(target<0)return GE_INVALID;
                if(target==item->quantity)return GE_OK;
                if(!target)return inventory_remove(&ctx,item);
                if(target>item->quantity&&target>item->maximum)return GE_FULL;
                GameEditorItem value=*item;
                value.quantity=target;
                inventory_write_int(ctx.data,target,&slot.entry,inventory_stock);
                return inventory_verify(&ctx,&value,-1,GE_QUANTITY,0);
            }
            if(cmd->changed==GE_ARMOR_STARS)return inventory_armor_edit(&ctx,&slot,&cmd->replacement);
            return inventory_equipment(category)?inventory_edit_equipment(&ctx,&slot,cmd,player,save_epoch):GE_INVALID;
        default:return GE_INVALID;
    }
}

static int inventory_editor_install(Module *m) {
    static const struct {size_t offset;uint32_t first;} guards[]={
        {0x4561c,0x340007a2},{0x2a9b0c4,0x34000a02},
        {0xd61a80,0x51002028},{0xd61d6c,0xd10103ff},{0x282ed8,0x34000563},{0x16fac0,0x340007e3},
        {0x6e76d0,0xd10143ff},{0x19f9d4,0xd10103ff},{0x735698,0xd10103ff},{0x1b02f8,0xd10103ff},
        {0x282280,0xa9bd7bfd},{0x16fdcc,0xd10103ff},{0x170210,0xa9bd7bfd},{0x923d20,0xd10103ff},
        {0x63307c,0xa9be7bfd},{0xae6e04,0xa9be7bfd},{0x6331f4,0xa9be7bfd},{0x7d4310,0x3940000d},
        {0x20c3b20,0xa9be7bfd},{0x20ae25c,0xd10383ff},{0x20986b0,0xa9ba7bfd},
        {0x20aad04,0x71002c3f},{0x20a1128,0xa9be7bfd},{0x20a9a28,0xd10443ff},
        {0x1b2f20,0xa9bd7bfd},{0xa15d14,0xd101c3ff},
        {0x6e8e88,0xd10103ff},{0x1c56e4c,0xd10403ff},{0xb39654,0x528a0c0a},
        {0x20a0144,0xd10283ff},{0x1c5aa3c,0xa9bd7bfd},
        {0x5ff61c,0x34000842},{0x4cb1a0,0xa9be7bfd},{0x3cffe8,0x34000262},{0x2a9df78,0xa9bd7bfd},
        {0x7379e0,0x39403008},{0x1b80e00,0xd10103ff},
    };
    if(m->size<0x3ad66b8)return 0;
    for(size_t i=0;i<sizeof guards/sizeof guards[0];i++){
        if(guards[i].offset+4>m->text_end)return 0;
        uint32_t first;
        memcpy(&first,m->base+guards[i].offset,sizeof first);
        if(first!=guards[i].first)return 0;
    }
    inventory_image=m->base;
    inventory_pouch=(void **)(m->base+0x3a81678);
    inventory_data=(void **)(m->base+0x3ad66b0);
    inventory_database=(void **)(m->base+0x3a6f678);
    inventory_cooking=(void **)(m->base+0x3a5f510);
#define INVENTORY_FUNCTION(name,offset) name=(__typeof__(name))(m->base+(offset))
    INVENTORY_FUNCTION(inventory_read_root_bool,0x4561c);
    INVENTORY_FUNCTION(inventory_write_root_bool,0x2a9b0c4);
    INVENTORY_FUNCTION(inventory_list,0xd61a80);
    INVENTORY_FUNCTION(inventory_count,0xd61d6c);
    INVENTORY_FUNCTION(inventory_entry,0x282ed8);
    INVENTORY_FUNCTION(inventory_child,0x16fac0);
    INVENTORY_FUNCTION(inventory_read_name,0x6e76d0);
    INVENTORY_FUNCTION(inventory_read_scene_name,0x5ff61c);
    INVENTORY_FUNCTION(inventory_read_ingredient,0x6e8e88);
    INVENTORY_FUNCTION(inventory_read_int,0x19f9d4);
    INVENTORY_FUNCTION(inventory_read_enum,0x735698);
    INVENTORY_FUNCTION(inventory_read_bool,0x1b02f8);
    INVENTORY_FUNCTION(inventory_write_name,0x282280);
    INVENTORY_FUNCTION(inventory_write_int,0x16fdcc);
    INVENTORY_FUNCTION(inventory_write_enum,0x170210);
    INVENTORY_FUNCTION(inventory_write_bool,0x923d20);
    INVENTORY_FUNCTION(inventory_pouch_info,0x63307c);
    INVENTORY_FUNCTION(inventory_actor_info,0xae6e04);
    INVENTORY_FUNCTION(inventory_attachment_info,0x6331f4);
    INVENTORY_FUNCTION(inventory_hash,0x7d4310);
    INVENTORY_FUNCTION(inventory_modifier_index,0x20c3b20);
    INVENTORY_FUNCTION(inventory_has_room,0x20ae25c);
    INVENTORY_FUNCTION(inventory_add_native,0x20986b0);
    INVENTORY_FUNCTION(inventory_remove_native,0x20aad04);
    INVENTORY_FUNCTION(inventory_equip_native,0x20a1128);
    INVENTORY_FUNCTION(inventory_unequip_native,0x20a9a28);
    INVENTORY_FUNCTION(inventory_link_ready,0x1b2f20);
    INVENTORY_FUNCTION(inventory_link_actor,0xa15d14);
    INVENTORY_FUNCTION(inventory_cook_calculate,0x1c56e4c);
    INVENTORY_FUNCTION(inventory_cook_prepare_extra,0xb39654);
    INVENTORY_FUNCTION(inventory_cook_add,0x20a0144);
    INVENTORY_FUNCTION(inventory_cook_cleanup,0x1c5aa3c);
    INVENTORY_FUNCTION(inventory_recipe_size,0x7379e0);
    INVENTORY_FUNCTION(inventory_recipe_element,0x1b80e00);
    INVENTORY_FUNCTION(inventory_small_dungeon,0x4cb1a0);
    INVENTORY_FUNCTION(inventory_root_handle,0x3cffe8);
    INVENTORY_FUNCTION(inventory_read_key_count,0x2a9df78);
#undef INVENTORY_FUNCTION
    return 1;
}
