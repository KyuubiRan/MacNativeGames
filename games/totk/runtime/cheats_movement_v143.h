/* Native Player movement-effect view, exact TOTK1.4.3 / BID277178B7DBA1B6D4.
   Effect::collect builds a temporary0x254-byte view of72 native equipment/food effects. AllSpeed=27 selects the
   Player ConditionParam SpeedUp curve [1,1.1,1.2,1.3]. SwimSpeedUp=8 selects [1,1.3,1.6,2].
   Slip immunity uses the native NoSlip=55 armor set effect; graded NotSlippy=41 resistance stays native.
   Override only the Player's returned view. Food type/strength/timer, equipment, other effects and physics stay
   native. Stronger existing speed effects are preserved; disabling restores the next native collection.
   Primary local RomFS evidence: Pack/Actor/Player.pack.zs ->
   Component/ConditionParam/Player.game__component__ConditionParam.bgyml (SpeedUp and SwimSpeedUp curves), and
   GameParameter/SeriesArmorEffectParamList/Default.game__equipment__SeriesArmorEffectParamList.bgyml
   (SeriesName=NotSlippy -> ArmorEffectType=NoSlip). Native enum table at364eb78 has SwimSpeedUp8,
   AllSpeed27, NotSlippy41, NoFallDamage54, NoSlip55. This never enables54 or alters physics/gravity.
   Included after cheats_patch_v143.h. */
#include "cheats.h"
#if !TARGET_OS_IPHONE
enum{CHEATS_MOVEMENT_VIEW_SIZE=0x254,CHEATS_MOVEMENT_SWIM_SPEED=8,CHEATS_MOVEMENT_ALL_SPEED=27,CHEATS_MOVEMENT_NO_SLIP=55};
static uintptr_t cheats_movement_ptr(const void *p,unsigned offset){
    uintptr_t value;memcpy(&value,(const uint8_t *)p+offset,8);return value;
}
static void cheats_movement_effect(void *view,unsigned type,unsigned requested){
    uint8_t *entry=(uint8_t *)view+4+type*8;
    unsigned native;memcpy(&native,entry+4,4);
    if(native<requested)memcpy(entry+4,&requested,4);
    entry[0]=1;
    uint32_t mask;uint8_t *word=(uint8_t *)view+0x244+(type/32)*4;
    memcpy(&mask,word,4);mask|=1u<<(type%32);memcpy(word,&mask,4);
}
static void cheats_movement_apply(void *effect,void *view){
    int level=atomic_load_explicit(runtime_cheat_switch(CHEAT_MOVE_SPEED),memory_order_acquire);
    int swim=atomic_load_explicit(runtime_cheat_switch(CHEAT_SWIM_SPEED),memory_order_acquire);
    int slip=runtime_cheat_enabled(CHEAT_SLIP_PROOF);
    if((!level&&!swim&&!slip)||!effect||!view)return;
    /* Respect the native component's all-effects suppression gate (collect's first early return). */
    if(((const uint8_t *)effect)[0x1a8])return;
    uintptr_t actor=cheats_movement_ptr(effect,0x18);
    uintptr_t components=actor?cheats_movement_ptr((void *)actor,0x228):0;
    if(!components||!cheats_movement_ptr((void *)components,0x3a8)||
       cheats_movement_ptr((void *)components,0x160)!=(uintptr_t)effect)return;
    if(level>3)level=3;
    if(level>0)cheats_movement_effect(view,CHEATS_MOVEMENT_ALL_SPEED,(unsigned)level);
    if(swim>3)swim=3;
    if(swim>0)cheats_movement_effect(view,CHEATS_MOVEMENT_SWIM_SPEED,(unsigned)swim);
    if(slip)cheats_movement_effect(view,CHEATS_MOVEMENT_NO_SLIP,1);
}
static void cheats_movement_install(Module *m){
    if(getenv("TOTK_EXPORT_IOS"))return;
    /* All displaced epilogue words are inventoried so build-time mods cannot split this relocated window. */
    static const struct{uint64_t site;uint32_t expected;unsigned displaced;} epilogue[]={
        {0x306594,0x910a43ff,1},{0x306598,0xa9434ff4,1},{0x30659c,0xa94257f6,1},
        {0x3065a0,0xa9415ffc,1},{0x3065a4,0xa8c47bfd,1},{0x3065a8,0xd65f03c0,1},
    };
    static const struct{uint64_t site;uint32_t expected;} context[]={
        {0x3063e8,0xaa0003f4}, /* x20=source Effect component */
        {0x3063ec,0x52804a82}, /* memset output size0x254 */
        {0x3063f0,0xaa0803e0},{0x3063f8,0xaa0803f3}, /* x19=x8, indirect result pointer */
        {0x306400,0x3946a288},{0x306404,0x35000c88}, /* native all-effects suppression gate */
        {0x306410,0xf9400e88},{0x306418,0xf9411508}, /* Effect.owner actor -> actor.components */
        {0x1952768,0xf9411408},{0x1952770,0xf940b100}, /* native Effect component slot160 */
        {0x194f72c,0xf9411408},{0x194f734,0xf941d500}, /* native Player component slot3a8 */
        {0x306414,0x91091275}, /* result mask base+0x244 */
        {0x3064d4,0xf101211f},{0x3067c4,0x91001269},{0x3067f0,0x7101211f}, /*72 entries at+4,stride8 */
        {0x306808,0xb940050a},{0x306810,0xb9000509}, /* native level read/write entry+4 */
        /* Native aggregation publishes only the derived mask/levels; the source food fields are separate. */
        {0x26c5bc,0x94026785},{0x26c5d8,0x91091288},{0x26c5e0,0xf8024269},
        {0x26c670,0xb940efe9},{0x26c674,0x2913a668}, /* AllSpeed27 -> native derived level+a0 */
    };
    int valid=1;
    for(unsigned i=0;i<sizeof epilogue/sizeof *epilogue;i++){
        uint32_t word=0;if(epilogue[i].site+4<=m->text_end)memcpy(&word,m->base+epilogue[i].site,4);
        if(word!=epilogue[i].expected)valid=0;
    }
    for(unsigned i=0;i<sizeof context/sizeof *context;i++){
        uint32_t word=0;if(context[i].site+4<=m->text_end)memcpy(&word,m->base+context[i].site,4);
        if(word!=context[i].expected)valid=0;
    }
    if(m->file_size<0x364ee8c||memcmp(m->base+0x364ebdd," SwimSpeedUp",13)||
       memcmp(m->base+0x364edb0," NotSlippy",11)||memcmp(m->base+0x364ecf2," AllSpeed",10)||
       memcmp(m->base+0x364ee76," NoFallDamage",14)||memcmp(m->base+0x364ee84," NoSlip",8))valid=0;
    uint64_t stub=valid?cheat_reserve_stub(m,160):UINT64_MAX;
    if(stub!=UINT64_MAX){
        uint32_t code[40];for(unsigned i=0;i<40;i++)code[i]=0xd503201f;
        code[0]=0xa9bf47f0;code[1]=0x580003f0;code[2]=0x88dffe10;
        code[3]=0x580003f1;code[4]=0x88dffe31;code[5]=0x2a110210;
        code[6]=0x580003d1;code[7]=0x88dffe31;code[8]=0x2a110210; /* LDAR three effective values; ORR no flags */
        code[9]=0x340001f0;             /* cbz w16,original epilogue at+96 */
        code[10]=0xa8c147f0;
        code[11]=0xaa1403e0;code[12]=0xaa1303e1; /* callback(effect=x20,view=x19), before restoring callee registers */
        for(unsigned i=0;i<5;i++)code[13+i]=epilogue[i].expected;
        code[18]=0x58000290;code[19]=0xd61f0200; /* tail-call wrapped callback after exact native unwind */
        code[24]=0xa8c147f0;             /* restore the scratch pair before SP-relative original epilogue */
        for(unsigned i=0;i<6;i++)code[25+i]=epilogue[i].expected;
        /* Original path begins at+96 with scratch-pop; its six native words occupy+100..+120. */
        uint64_t speed=(uintptr_t)runtime_cheat_switch(CHEAT_MOVE_SPEED),slip=(uintptr_t)runtime_cheat_switch(CHEAT_SLIP_PROOF);
        uint64_t swim=(uintptr_t)runtime_cheat_switch(CHEAT_SWIM_SPEED);
        uint64_t callback=(uintptr_t)runtime_hle_wrap_named((void *)cheats_movement_apply,"Player native movement effects");
        memcpy(code+32,&speed,8);memcpy(code+34,&swim,8);memcpy(code+36,&slip,8);memcpy(code+38,&callback,8);
        memcpy(m->base+stub,code,sizeof code);uint32_t jump=branch(epilogue[0].site,stub);memcpy(m->base+epilogue[0].site,&jump,4);
    }
    runtime_cheat_available_set(CHEAT_MOVE_SPEED,stub!=UINT64_MAX);
    runtime_cheat_available_set(CHEAT_SLIP_PROOF,stub!=UINT64_MAX);
    runtime_cheat_available_set(CHEAT_SWIM_SPEED,stub!=UINT64_MAX);
    fprintf(stderr,"[cheats] 1.4.3 Player native movement/swim speed and slip immunity=%d (food and other effects preserved; default off)\n",stub!=UINT64_MAX);
}
#endif
