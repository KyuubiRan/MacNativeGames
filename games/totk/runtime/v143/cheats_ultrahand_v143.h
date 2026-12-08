/* Manual Ultrahand assemblies up to42 actors, exact TOTK1.4.3 BID277178B7DBA1B6D4.
   Quantity-check semantics independently reconstructed from the original NSO. Reference author's older1.2.1
   Ultrahand42 (NOT reused offsets or plugin code): https://gamebanana.com/mods/709856 .
   This deliberately keeps the native <=21 snapshot/blueprint capture check. The actual assembly-member pool has
   64 entries; the capture format and its inline21-element arrays do not. Large manual builds are not captured.
   Included after cheats_patch_v143.h; no executable writes on live toggles. */
#include "../common/cheats.h"
#if !TARGET_OS_IPHONE
/* Once a larger assembly may exist, retain the42 cleanup ceiling for the rest of this process. Disabling the
   switch immediately restores the21 admission ceiling, without tearing existing assemblies apart. A cold start
   with this feature never enabled preserves native21 admission/cleanup behavior. */
static _Atomic int cheats_ultrahand_retain;
static void cheats_ultrahand_install(Module *m){
    if(getenv("TOTK_EXPORT_IOS"))return;
    static const struct{uint64_t site;uint32_t expected,replacement;} guards[]={
        {0x1c09fbc,0x7100591f,0x7100ad1f}, /* sum(existing,candidate) <22 -> <43 */
        {0x1d6712c,0x7100591f,0x7100ad1f}, /* second manual merge validation path */
        {0x272584,0x7100591f,0x7100ad1f},  /* receiver group count>=22 auto-detach -> >=43 */
        {0x1915668,0x7100591f,0x7100ad1f}, /* global bond cleanup starts at43 rather than22 */
        {0x1915d90,0x51005515,0x4b150115}, /* excess=count-base chosen once by the global CMP veneer */
    };
    /* Original contexts tie the immediates to member counts / bond cleanup rather than unrelated enums. */
    static const struct{uint64_t site;uint32_t expected;} context[]={
        {0x1c09fb8,0x0b000108}, {0x1c09fc0,0x540000eb},
        {0x1d67128,0x0b190008}, {0x1d67130,0x540000ea},
        {0x272580,0xb9405908}, {0x272588,0x54fffd0b},
        {0x1915664,0xb941ca68}, {0x191566c,0x5400388a},
        {0x1915d8c,0xb981ce76}, {0x1915d94,0x52800039},
        /* x21 is saved by this native function and restored on its non-cleanup exit. It is dead between the
           global count CMP and excess SUB, so safely carry the chosen21/42 base across a concurrent toggle. */
        {0x1915624,0xa90857f6}, {0x191568c,0xa94857f6},
        {0x1915d7c,0xf940e26a}, {0x1915d80,0x9106e269},
        {0x1915d84,0xeb09015f}, {0x1915d88,0x54ffc740},
        {0x1915670,0xaa1403e0}, {0x1915674,0x944a88ff},
        /* Assembly-group constructor: backing pointer=group+0x678; packed count0/capacity64 at+0x58,
           pointer at+0x60. The native64 actor-pointer slots occupy +0x678..+0x877. No resize is needed. */
        {0xa2ddd4,0xb119e349}, {0xa2ddd8,0xa906a348}, {0xa2dddc,0x54000060},
        {0xa2dde0,0xd2c00808}, {0xa2dde4,0xa905a748},
        /* Keep the native snapshot count limit and its caller's failure exit, so no >21 assembly is fed into
           the fixed0x1a20 capture/serialization record or the manager's inline21 reference/part/edge arrays. */
        {0x191373c,0x940bc067}, {0x1913740,0x7100541f}, {0x1913744,0x5400586d},
        {0x9a36c4,0x943dbff4}, {0x9a36c8,0x36003fc0},
    };
    int valid=1;
    for(unsigned i=0;i<sizeof guards/sizeof guards[0];i++){
        uint32_t word=0;if(guards[i].site+4<=m->text_end)memcpy(&word,m->base+guards[i].site,4);
        if(word!=guards[i].expected)valid=0;
    }
    for(unsigned i=0;i<sizeof context/sizeof context[0];i++){
        uint32_t word=0;if(context[i].site+4<=m->text_end)memcpy(&word,m->base+context[i].site,4);
        if(word!=context[i].expected)valid=0;
    }
    /* Reserve the whole group before mutating any site; a mismatch/exhausted arena leaves every word untouched. */
    uint64_t stubs=valid?cheat_reserve_stub(m,5*96):UINT64_MAX;
    if(stubs!=UINT64_MAX)for(unsigned i=0;i<5;i++){
        uint64_t stub=stubs+i*96,site=guards[i].site;
        uint32_t code[24];for(unsigned j=0;j<24;j++)code[j]=0xd503201f;
        code[0]=0xa9bf47f0;code[1]=0x58000270;code[2]=0x88dffe10; /* saved x16/x17, flag pointer at+80 */
        code[3]=i<2?0x340001b0:0x340000b0; /* disabled: admission->original; cleanup->retention check */
        code[4]=0x58000251;             /* ldr x17,retention pointer at+88 */
        code[5]=0x52800030;             /* mov w16,#1 */
        code[6]=0x889ffe30;             /* stlr w16,[x17], preserve NZCV */
        code[7]=branch(stub+28,stub+48);
        if(i>=2){
            code[8]=0x580001d0;code[9]=0x88dffe10; /* acquire retention latch */
            code[10]=0x340000d0;         /* cbz w16,original at+64 */
        }
        code[12]=0xa8c147f0;code[13]=guards[i].replacement;code[14]=branch(stub+56,site+4);
        code[16]=0xa8c147f0;code[17]=i==4?guards[i].replacement:guards[i].expected;code[18]=branch(stub+72,site+4);
        if(i==3){
            /* Original cleanup overwrites w21 at its SUB; its entry value is otherwise dead on both successors.
               Select threshold/base as a pair once. SUB must not reread a newly changed switch and turn a count
               between22 and42 into a negative excess after an off->on transition. */
            code[13]=0x52800555;code[14]=guards[i].replacement;code[15]=branch(stub+60,site+4); /* base42 */
            code[17]=0x528002b5;code[18]=guards[i].expected;code[19]=branch(stub+76,site+4);    /* base21 */
        }
        uint64_t flag=(uintptr_t)runtime_cheat_switch(CHEAT_ULTRAHAND);memcpy(code+20,&flag,8);
        uint64_t retained=(uintptr_t)&cheats_ultrahand_retain;memcpy(code+22,&retained,8);
        memcpy(m->base+stub,code,sizeof code);uint32_t jump=branch(site,stub);memcpy(m->base+site,&jump,4);
    }
    runtime_cheat_available_set(CHEAT_ULTRAHAND,stubs!=UINT64_MAX);
    fprintf(stderr,"[cheats] 1.4.3 manual Ultrahand42=%d (native64-member capacity; snapshots retain21; default off)\n",stubs!=UINT64_MAX);
}
#endif
