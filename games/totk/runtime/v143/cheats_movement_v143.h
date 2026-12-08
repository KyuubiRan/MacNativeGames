/* Native Player effect view, exact TOTK1.4.3 / BID277178B7DBA1B6D4.
   Effect::collect builds a temporary0x254-byte view of72 native equipment/food effects. AllSpeed=27 selects the
   Player ConditionParam SpeedUp curve [1,1.1,1.2,1.3]. SwimSpeedUp=8 selects [1,1.3,1.6,2].
   Slip immunity uses the native NoSlip=55 armor set effect. NotSlippy=41 supplies graded resistance.
   CookingTable gives ResistHot/Burn/Cold two tiers and the other food effects three tiers.
   Player's AttackUp curve is [1,1.2,1.3,1.5], and DefenseUp is [0,4,12,24].
   Override only the Player's returned view. Food type/strength/timer, equipment, other effects and physics stay
   native. Preserve stronger existing effects when adding a tier.
   Primary local RomFS evidence: Pack/Actor/Player.pack.zs ->
   Component/ConditionParam/Player.game__component__ConditionParam.bgyml (SpeedUp and SwimSpeedUp curves), and
   GameParameter/SeriesArmorEffectParamList/Default.game__equipment__SeriesArmorEffectParamList.bgyml
   (SeriesName=NotSlippy -> ArmorEffectType=NoSlip). Native enum table at364eb78 has SwimSpeedUp8,
   AllSpeed27, NotSlippy41, NoBurning53, NoFallDamage54, NoSlip55.
   The Zora armor ArmorParam grants ClimbWaterfall11, read by the original waterfall interaction.
   Native series bonuses: Goron=NoBurning53, Rito=ResistFreeze6, Rubber=ResitLightning5 (original enum spelling).
   Fall immunity uses NoFallDamage54, the native FallResist and Diving series bonus.
   Included after cheats_patch_v143.h. */
#include "../common/cheats.h"
#if !TARGET_OS_IPHONE
enum{CHEATS_MOVEMENT_VIEW_SIZE=0x254,CHEATS_MOVEMENT_LIGHTNING_IMMUNE=5,CHEATS_MOVEMENT_FREEZE_IMMUNE=6,
     CHEATS_MOVEMENT_SWIM_SPEED=8,CHEATS_MOVEMENT_CLIMB_WATERFALL=11,
     CHEATS_MOVEMENT_ALL_SPEED=27,
     CHEATS_MOVEMENT_NO_BURNING=53,CHEATS_MOVEMENT_NO_FALL_DAMAGE=54,CHEATS_MOVEMENT_NO_SLIP=55};
static const struct {
    int cheat;
    unsigned type;
} cheatsMovementEffects[]={
    {CHEAT_MOVE_SPEED,CHEATS_MOVEMENT_ALL_SPEED},
    {CHEAT_SWIM_SPEED,CHEATS_MOVEMENT_SWIM_SPEED},
    {CHEAT_SLIP_PROOF,CHEATS_MOVEMENT_NO_SLIP},
    {CHEAT_FIRE_IMMUNITY,CHEATS_MOVEMENT_NO_BURNING},
    {CHEAT_FREEZE_IMMUNITY,CHEATS_MOVEMENT_FREEZE_IMMUNE},
    {CHEAT_ELECTRIC_IMMUNITY,CHEATS_MOVEMENT_LIGHTNING_IMMUNE},
    {CHEAT_FALL_IMMUNITY,CHEATS_MOVEMENT_NO_FALL_DAMAGE},
    {CHEAT_WATERFALL,CHEATS_MOVEMENT_CLIMB_WATERFALL},
    {CHEAT_BUFF_HEAT_RESIST,1},{CHEAT_BUFF_FLAME_GUARD,2},{CHEAT_BUFF_COLD_RESIST,3},
    {CHEAT_BUFF_SHOCK_RESIST,4},{CHEAT_BUFF_ATTACK,14},{CHEAT_BUFF_COLD_ATTACK,15},
    {CHEAT_BUFF_HEAT_ATTACK,16},{CHEAT_BUFF_STORM_ATTACK,17},{CHEAT_BUFF_QUIETNESS,20},
    {CHEAT_BUFF_DEFENSE,26},{CHEAT_BUFF_GLOOM_RESIST,28},{CHEAT_BUFF_SLIP_RESIST,41},{CHEAT_BUFF_GLOW,43}
};
enum {CHEATS_MOVEMENT_EFFECT_COUNT=sizeof cheatsMovementEffects/sizeof *cheatsMovementEffects};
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
    if(!effect||!view)return;
    /* Respect the native component's all-effects suppression gate (collect's first early return). */
    if(((const uint8_t *)effect)[0x1a8])return;
    uintptr_t actor=cheats_movement_ptr(effect,0x18);
    uintptr_t components=actor?cheats_movement_ptr((void *)actor,0x228):0;
    if(!components||!cheats_movement_ptr((void *)components,0x3a8)||
       cheats_movement_ptr((void *)components,0x160)!=(uintptr_t)effect)return;
    for(unsigned i=0;i<CHEATS_MOVEMENT_EFFECT_COUNT;i++){
        int cheat=cheatsMovementEffects[i].cheat;
        int level=runtime_cheat_value(cheat);
        if(level<=0)continue;
        int maximum=cheat_buff_max_level(cheat);
        if(!maximum)maximum=1;
        if(level>maximum)level=maximum;
        cheats_movement_effect(view,cheatsMovementEffects[i].type,(unsigned)level);
    }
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
        /* The Player interaction reads ClimbWaterfall11 then checks native waterfall eligibility. */
        {0x4b35c4,0xf940b100},{0x4b35cc,0x97f94b81},{0x4b35d0,0xb9426fe8},{0x4b35d4,0x375811e8},
        {0x4b3818,0x94037996},{0x4b381c,0x3607ede0},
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
       memcmp(m->base+0x364ec0b," ClimbWaterfall",sizeof " ClimbWaterfall")||
       memcmp(m->base+0x364edb0," NotSlippy",11)||memcmp(m->base+0x364ecf2," AllSpeed",10)||
       memcmp(m->base+0x364ee76," NoFallDamage",14)||memcmp(m->base+0x364ee84," NoSlip",8)||
       memcmp(m->base+0x364ee6b," NoBurning",sizeof " NoBurning")||
       memcmp(m->base+0x364ebb0," ResitLightning",sizeof " ResitLightning")||
       memcmp(m->base+0x364ebc0," ResistFreeze",sizeof " ResistFreeze"))valid=0;
    static const struct {unsigned offset;const char *name;} buffNames[]={
        {0x364eb7d," ResistHot"},{0x364eb88," ResistBurn"},{0x364eb94," ResistCold"},
        {0x364eba0," ResistElectric"},{0x364ec46," AttackUp"},{0x364ec50," AttackUpCold"},
        {0x364ec5e," AttackUpHot"},{0x364ec6b," AttackUpThunderstorm"},{0x364ec9d," QuietnessUp"},
        {0x364ece7," DefenseUp"},{0x364ecfc," MiasmaGuard"},{0x364edb0," NotSlippy"},{0x364edc9," LightEmission"}
    };
    for(unsigned i=0;i<sizeof buffNames/sizeof *buffNames;i++){
        size_t size=strlen(buffNames[i].name)+1;
        if(buffNames[i].offset+size>m->file_size||memcmp(m->base+buffNames[i].offset,buffNames[i].name,size))valid=0;
    }
    /* Leave room for every flag check, both epilogues and aligned pointer literals. */
    enum{off_epilogue=(3*CHEATS_MOVEMENT_EFFECT_COUNT+17)&~1,
         flag_literals=off_epilogue+8,callback_literal=flag_literals+2*CHEATS_MOVEMENT_EFFECT_COUNT};
    uint32_t code[callback_literal+2];
    uint64_t stub=valid?cheat_reserve_stub(m,sizeof code):UINT64_MAX;
    if(stub!=UINT64_MAX){
        for(unsigned i=0;i<sizeof code/sizeof *code;i++)code[i]=0xd503201f;
        code[0]=0xa9bf47f0;unsigned pc=1;
        for(unsigned i=0;i<CHEATS_MOVEMENT_EFFECT_COUNT;i++){
            unsigned reg=i?17:16,literal=flag_literals+i*2;
            code[pc]=0x58000000u|((literal-pc)<<5)|reg;pc++;
            code[pc++]=0x88dffc00u|(reg<<5)|reg; /* LDAR Wreg,[Xreg] */
            if(i)code[pc++]=0x2a110210; /* ORR w16,w16,w17, no NZCV writes */
            uint64_t flag=(uintptr_t)runtime_cheat_switch(cheatsMovementEffects[i].cheat);memcpy(code+literal,&flag,8);
        }
        code[pc]=0x34000010u|((off_epilogue-pc)<<5);pc++; /* all off -> original epilogue */
        code[pc++]=0xa8c147f0;
        code[pc++]=0xaa1403e0;code[pc++]=0xaa1303e1; /* callback(effect=x20,view=x19) before restore */
        for(unsigned i=0;i<5;i++)code[pc++]=epilogue[i].expected;
        code[pc]=0x58000010u|((callback_literal-pc)<<5);pc++;code[pc++]=0xd61f0200; /* exact unwind, tail callback */
        code[off_epilogue]=0xa8c147f0;
        for(unsigned i=0;i<6;i++)code[off_epilogue+1+i]=epilogue[i].expected;
        uint64_t callback=(uintptr_t)runtime_hle_wrap_named((void *)cheats_movement_apply,"Player native buff effects");
        memcpy(code+callback_literal,&callback,8);
        memcpy(m->base+stub,code,sizeof code);uint32_t jump=branch(epilogue[0].site,stub);memcpy(m->base+epilogue[0].site,&jump,4);
    }
    for(unsigned i=0;i<CHEATS_MOVEMENT_EFFECT_COUNT;i++)runtime_cheat_available_set(cheatsMovementEffects[i].cheat,stub!=UINT64_MAX);
    fprintf(stderr,"[cheats] 1.4.3 Player native tiered buffs, movement and immunity effects=%d (default off)\n",stub!=UINT64_MAX);
}
#endif
