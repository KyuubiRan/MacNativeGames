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
   AllSpeed27, NotSlippy41, VisualizeLife47, NoBurning53, NoFallDamage54, NoSlip55.
   Native series bonuses: Goron=NoBurning53, Rito=ResistFreeze6, Rubber=ResitLightning5 (original enum spelling).
   No ambient ResistHot/ResistCold substitution. This never enables54 or alters physics/gravity.
   VisualizeLife47 still produces Condition.state18.bit5 (336178..3361a0), but no143 armor currently supplies it.
   UIEnemyInfoScreen retains its numeric path: 7b8ba8 reads the native display bool; 7b8ea8 gates the native
   T_CurrentLife_00/T_MaxLife_00 writers at7b8f20/7b8f70. A second guarded veneer enables this existing path
   with EnemyInfo on, preserving native enemy selection, distance, death and screen-visibility rules.
   Included after cheats_patch_v143.h. */
#include "cheats.h"
#if !TARGET_OS_IPHONE
enum{CHEATS_MOVEMENT_VIEW_SIZE=0x254,CHEATS_MOVEMENT_LIGHTNING_IMMUNE=5,CHEATS_MOVEMENT_FREEZE_IMMUNE=6,
     CHEATS_MOVEMENT_SWIM_SPEED=8,CHEATS_MOVEMENT_ALL_SPEED=27,CHEATS_MOVEMENT_VISUALIZE_LIFE=47,
     CHEATS_MOVEMENT_NO_BURNING=53,CHEATS_MOVEMENT_NO_SLIP=55};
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
    int info=runtime_cheat_enabled(CHEAT_ENEMY_INFO),fire=runtime_cheat_enabled(CHEAT_FIRE_IMMUNITY);
    int freeze=runtime_cheat_enabled(CHEAT_FREEZE_IMMUNITY),electric=runtime_cheat_enabled(CHEAT_ELECTRIC_IMMUNITY);
    if((!level&&!swim&&!slip&&!info&&!fire&&!freeze&&!electric)||!effect||!view)return;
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
    if(info)cheats_movement_effect(view,CHEATS_MOVEMENT_VISUALIZE_LIFE,1);
    if(fire)cheats_movement_effect(view,CHEATS_MOVEMENT_NO_BURNING,1);
    if(freeze)cheats_movement_effect(view,CHEATS_MOVEMENT_FREEZE_IMMUNE,1);
    if(electric)cheats_movement_effect(view,CHEATS_MOVEMENT_LIGHTNING_IMMUNE,1);
}
static void cheats_movement_install(Module *m){
    if(getenv("TOTK_EXPORT_IOS"))return;
    /* All displaced epilogue words are inventoried so build-time mods cannot split this relocated window. */
    static const struct{uint64_t site;uint32_t expected;unsigned displaced;} epilogue[]={
        {0x306594,0x910a43ff,1},{0x306598,0xa9434ff4,1},{0x30659c,0xa94257f6,1},
        {0x3065a0,0xa9415ffc,1},{0x3065a4,0xa8c47bfd,1},{0x3065a8,0xd65f03c0,1},
    };
    static const struct{uint64_t site;uint32_t expected;unsigned displaced;} ui_sites[]={
        {0x7b8ba8,0x39639129,1}, /* ldrb w9,[x9,#8e4], existing EnemyInfo numeric-display bool */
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
        /* VisualizeLife47 active/strength -> derived Condition state18.bit5. */
        {0x336178,0xb9418a89},{0x33617c,0x39461288},{0x336180,0x7100013f},{0x336184,0x1a9fd7e9},
        {0x336188,0x7100011f},{0x33618c,0x531b6929},{0x336190,0x1a8903e8},{0x336194,0xb9401a69},
        {0x336198,0x121a7929},{0x33619c,0x2a090108},{0x3361a0,0xb9001a68},
        /* Exact native UI screen path; current/max life text already exists in1.4.3. */
        {0x7b8b98,0xf9452129},{0x7b8ba4,0xf9400129},{0x7b8bac,0xb90017e9},
        {0x7b8ea8,0x34000729},{0x7b8f14,0x91221c21},{0x7b8f20,0x9411bf22},
        {0x7b8f64,0x912a4c21},{0x7b8f70,0x9411bf0e},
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
    for(unsigned i=0;i<sizeof ui_sites/sizeof *ui_sites;i++){
        uint32_t word=0;if(ui_sites[i].site+4<=m->text_end)memcpy(&word,m->base+ui_sites[i].site,4);
        if(word!=ui_sites[i].expected)valid=0;
    }
    if(m->file_size<0x364ee8c||memcmp(m->base+0x364ebdd," SwimSpeedUp",13)||
       memcmp(m->base+0x364edb0," NotSlippy",11)||memcmp(m->base+0x364ecf2," AllSpeed",10)||
       memcmp(m->base+0x364ee76," NoFallDamage",14)||memcmp(m->base+0x364ee84," NoSlip",8)||
       memcmp(m->base+0x364edfd," VisualizeLife",sizeof " VisualizeLife")||
       memcmp(m->base+0x364ee6b," NoBurning",sizeof " NoBurning")||
       memcmp(m->base+0x364ebb0," ResitLightning",sizeof " ResitLightning")||
       memcmp(m->base+0x364ebc0," ResistFreeze",sizeof " ResistFreeze")||
       memcmp(m->base+0x2c0d887,"T_CurrentLife_00",sizeof "T_CurrentLife_00")||
       memcmp(m->base+0x2c26a93,"T_MaxLife_00",sizeof "T_MaxLife_00"))valid=0;
    /* Preflight the entire group, including both stub regions, before writing either native site. */
    uint64_t stub=valid?cheat_reserve_stub(m,416):UINT64_MAX;
    static const int kinds[]={CHEAT_MOVE_SPEED,CHEAT_SWIM_SPEED,CHEAT_SLIP_PROOF,CHEAT_ENEMY_INFO,
                              CHEAT_FIRE_IMMUNITY,CHEAT_FREEZE_IMMUNITY,CHEAT_ELECTRIC_IMMUNITY};
    if(stub!=UINT64_MAX){
        uint32_t code[80];for(unsigned i=0;i<80;i++)code[i]=0xd503201f;
        code[0]=0xa9bf47f0;unsigned pc=1;
        for(unsigned i=0;i<sizeof kinds/sizeof *kinds;i++){
            unsigned reg=i?17:16,literal=64+i*2;
            code[pc]=0x58000000u|((literal-pc)<<5)|reg;pc++;
            code[pc++]=0x88dffc00u|(reg<<5)|reg; /* LDAR Wreg,[Xreg] */
            if(i)code[pc++]=0x2a110210; /* ORR w16,w16,w17, no NZCV writes */
            uint64_t flag=(uintptr_t)runtime_cheat_switch(kinds[i]);memcpy(code+literal,&flag,8);
        }
        code[pc]=0x34000010u|((48-pc)<<5);pc++; /* alloff -> scratch-pop and original epilogue at+192 */
        code[pc++]=0xa8c147f0;
        code[pc++]=0xaa1403e0;code[pc++]=0xaa1303e1; /* callback(effect=x20,view=x19) before restore */
        for(unsigned i=0;i<5;i++)code[pc++]=epilogue[i].expected;
        code[pc]=0x58000010u|((78-pc)<<5);pc++;code[pc++]=0xd61f0200; /* exact unwind, tail callback */
        code[48]=0xa8c147f0;
        for(unsigned i=0;i<6;i++)code[49+i]=epilogue[i].expected;
        uint64_t callback=(uintptr_t)runtime_hle_wrap_named((void *)cheats_movement_apply,"Player native movement effects");
        memcpy(code+78,&callback,8);
        uint64_t ui_stub=stub+sizeof code,flag=(uintptr_t)runtime_cheat_switch(CHEAT_ENEMY_INFO);
        uint32_t ui_code[24];for(unsigned i=0;i<24;i++)ui_code[i]=0xd503201f;
        ui_code[0]=0xa9bf47f0;ui_code[1]=0x580002b0;ui_code[2]=0x88dffe10;ui_code[3]=0x340001b0;
        ui_code[4]=0xa8c147f0;ui_code[5]=0x52800029; /* on: native UI bool w9=1, no global-data write */
        ui_code[6]=branch(ui_stub+24,ui_sites[0].site+4);
        ui_code[16]=0xa8c147f0;ui_code[17]=ui_sites[0].expected;ui_code[18]=branch(ui_stub+72,ui_sites[0].site+4);
        memcpy(ui_code+22,&flag,8);memcpy(m->base+ui_stub,ui_code,sizeof ui_code);
        memcpy(m->base+stub,code,sizeof code);uint32_t jump=branch(epilogue[0].site,stub);memcpy(m->base+epilogue[0].site,&jump,4);
        jump=branch(ui_sites[0].site,ui_stub);memcpy(m->base+ui_sites[0].site,&jump,4);
    }
    for(unsigned i=0;i<sizeof kinds/sizeof *kinds;i++)runtime_cheat_available_set(kinds[i],stub!=UINT64_MAX);
    fprintf(stderr,"[cheats] 1.4.3 Player native movement/swim/slip,enemy life info,fire/freeze/electric immunity=%d (food and other effects preserved; default off)\n",stub!=UINT64_MAX);
}
#endif
