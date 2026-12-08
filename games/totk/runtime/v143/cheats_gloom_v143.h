/* TOTK1.4.3 / BID277178B7DBA1B6D4. Player Gloom heart loss only.
   Life4400b0 separates ordinary damage(+1a8/+1230 -> currentHP1830) from broken
   hearts1848 / lost maximum1838. HardMiasma28 sets Life23c.bit6; FullMiasma49
   selects the full conversion ratio at441488 inside the same hard-Gloom branch.
   Merely zeroing the reference cheat's4414fc/441520 amounts would leave440eac
   clearing ordinary enemy damage, accidentally providing combat invulnerability.
   Instead retain ordinary damage at440394 and reject hard/soft heart-loss admission.
   Natural recovery at440590 and existing lost/broken hearts remain native. No buffs,
   equipment, attack attributes, shared damage calculator or health values are rewritten. */
#include "../common/cheats.h"
#if !TARGET_OS_IPHONE
static const struct{uint64_t site;uint32_t expected;uint64_t taken,enabled;} cheat_gloom_sites[]={
    {0x440394,0x373058ca,0x440eac,0x440398}, /* retain accepted HP damage instead of converting it */
    {0x441484,0x363787c8,0x44057c,0x44057c}, /* skip HardMiasma / FullMiasma heart conversion */
    {0x44058c,0x37107bc8,0x441504,0x440590}, /* skip terrain heart loss; retain recovery-bit3 test */
};
static const struct{uint64_t site;uint32_t expected;} cheat_gloom_guards[]={
    {0x44016c,0xf9400e74},{0x440170,0xf9411688}, /* native Life.owner actor and its components */
    {0x44037c,0xb4003a2c},{0x440380,0xb9523268},{0x440384,0xb941aa69},{0x44038c,0x3700438a},
    {0x440390,0xb940032a},{0x440398,0xf94c226a},{0x44039c,0x0b090109},{0x4403a0,0xb918ea69},
    {0x4403b0,0x4b080128},{0x440424,0x4b08014d},{0x44042c,0x1a8bb1ab},{0x440438,0x6b0c015f},{0x440440,0x880c7d2b},
    {0x440eac,0x79447a6a},{0x440eb0,0x3637a74a},{0x440eb4,0x2a1f03e9},{0x440eb8,0xb901aa7f},{0x440ebc,0x17fffd37},
    {0x440568,0xf940ca68},{0x440578,0x37007840},{0x441480,0x79447a68},{0x441488,0x39475a68},
    {0x441494,0x360812c8},{0x44149c,0xb941aa68},{0x4414fc,0x1a89c115},{0x441500,0x14000009},
    {0x44057c,0xf94c8660},{0x440580,0xf940ac08},{0x440588,0xb9401d08},{0x440590,0x361fec88},
    {0x44059c,0xf94c2668},{0x4405c4,0x4b0c014c}, /* broken-heart recovery remains native */
    {0x441504,0xb9400329},{0x441514,0x945bf3ce},{0x44151c,0x5280003a},{0x441520,0x52800095},
    {0x44153c,0xb918f275},{0x44155c,0xb8408d09},{0x441648,0x945d7f00},{0x4416fc,0xf94c2668},
    {0x44172c,0xaa1303e0},{0x441734,0x945d7eb5},
    {0x1ba1248,0xf94c2408},{0x1ba1250,0xb9596809},{0x1ba128c,0x880b7d0a}, /* broken hearts */
    {0x1ba1208,0xf94c1c08},{0x1ba123c,0x880b7d0a}, /* maximum loss */
    {0x1ba1588,0xf94c1808},{0x1ba15ac,0xb940096b},{0x1ba15cc,0x880b7d0a}, /* ordinary native HP clamp */
};
static uint32_t cheat_gloom_cbz(unsigned reg,unsigned from,unsigned to,int wide){
    return (wide?0xb4000000u:0x34000000u)|(((to-from)/4)<<5)|reg;
}
static void cheats_gloom_install(Module *m){
    if(getenv("TOTK_EXPORT_IOS"))return;
    unsigned count=sizeof cheat_gloom_sites/sizeof*cheat_gloom_sites;
    int valid=1;
    for(unsigned i=0;i<count;i++){
        uint32_t word=0;if(cheat_gloom_sites[i].site+4<=m->text_end)memcpy(&word,m->base+cheat_gloom_sites[i].site,4);
        if(word!=cheat_gloom_sites[i].expected)valid=0;
    }
    for(unsigned i=0;i<sizeof cheat_gloom_guards/sizeof*cheat_gloom_guards;i++){
        uint32_t word=0;if(cheat_gloom_guards[i].site+4<=m->text_end)memcpy(&word,m->base+cheat_gloom_guards[i].site,4);
        if(word!=cheat_gloom_guards[i].expected)valid=0;
    }
    uint64_t stubs=valid?cheat_reserve_stub(m,count*96):UINT64_MAX;
    if(stubs!=UINT64_MAX)for(unsigned i=0;i<count;i++){
        uint64_t stub=stubs+i*96;
        uint32_t code[24];for(unsigned j=0;j<24;j++)code[j]=0xd503201f;
        code[0]=0xa9bf47f0;code[1]=0x580002b0;code[2]=0x88dffe10; /* save scratch; acquire effective flag */
        code[3]=cheat_gloom_cbz(16,12,64,0);
        code[4]=0xf9400e70;code[5]=cheat_gloom_cbz(16,20,64,1); /* Life.owner +18 */
        code[6]=0xf9411610;code[7]=cheat_gloom_cbz(16,28,64,1); /* actor.components +228 */
        code[8]=0xf941d610;code[9]=cheat_gloom_cbz(16,36,64,1); /* require actual Player +3a8 */
        code[10]=0xa8c147f0;code[11]=branch(stub+44,cheat_gloom_sites[i].enabled);
        code[16]=0xa8c147f0;
        code[17]=(cheat_gloom_sites[i].expected&~0x7ffe0u)|(3u<<5); /* exact original bit-test, local taken branch+12 */
        code[18]=branch(stub+72,cheat_gloom_sites[i].site+4);
        code[20]=branch(stub+80,cheat_gloom_sites[i].taken);
        uint64_t flag=(uintptr_t)runtime_cheat_switch(CHEAT_GLOOM_IMMUNITY);memcpy(code+22,&flag,8);
        memcpy(m->base+stub,code,sizeof code);
        uint32_t jump=branch(cheat_gloom_sites[i].site,stub);memcpy(m->base+cheat_gloom_sites[i].site,&jump,4);
    }
    runtime_cheat_available_set(CHEAT_GLOOM_IMMUNITY,stubs!=UINT64_MAX);
    fprintf(stderr,"[cheats] 1.4.3 Player Gloom immunity=%d (terrain,hard/full Gloom; enemy HP damage remains native)\n",stubs!=UINT64_MAX);
}
#endif
