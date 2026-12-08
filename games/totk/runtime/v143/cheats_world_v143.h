/* Live switches for equipment wear, player perception and ambient temperature, game 1.4.3 only.
   Durability/perception sites were independently checked in the player's verified NSO against the restore words in
   Arch9SK7/MyNXCheats, BID 277178B7DBA1B6D4:
   https://github.com/Arch9SK7/MyNXCheats/blob/main/The%20Legend%20Of%20Zelda%20Tears%20Of%20The%20Kingdom/0100F2C0115B6000/cheats/277178B7DBA1B6D4.txt
   No game bytes or external cheat program are loaded. These veneers keep every original instruction when off.
   Included after cheats_patch_v143.h. */
#include "../common/cheats.h"
#if !TARGET_OS_IPHONE
static uint32_t cheats_world_cbz(unsigned reg, uint64_t pc, uint64_t target, int wide) {
    return (wide ? 0xb4000000u : 0x34000000u) | (((uint32_t)((int64_t)(target-pc) >> 2) & 0x7ffffu) << 5) | reg;
}
/* actor_kind: 0 equipment-only native site, 1 x21 is the Player actor, 2 [x19] is the candidate actor.
   The latter check runs before the native epilogue restores x19. All tested sites use no x16/x17 or SP in their
   payload, except the epilogue AFTER the scratch pair has been popped. CBZ/LDAR/B leave NZCV and SIMD untouched. */
static int cheats_world_words(Module *m, uint64_t site, const uint32_t *original, unsigned n,
                              const uint32_t *enabled, unsigned nn, int kind, int actor_kind) {
    if (!n || n>3 || !nn || nn>3 || site+n*4>m->text_end || memcmp(m->base+site,original,n*4)) return 0;
    uint64_t stub=cheat_reserve_stub(m,96); if(stub==UINT64_MAX)return 0;
    uint32_t code[24];for(unsigned i=0;i<24;i++)code[i]=0xd503201f;
    code[0]=0xa9bf47f0;                   /* stp x16,x17,[sp,#-16]! */
    code[1]=0x580002b0;                   /* ldr x16,literal at +88 */
    code[2]=0x88dffe10;                   /* ldar w16,[x16] */
    code[3]=cheats_world_cbz(16,stub+12,stub+64,0);
    if(actor_kind){
        code[4]=actor_kind==1?0xaa1503f0:0xf9400270; /* mov x16,x21 / ldr x16,[x19] */
        code[5]=cheats_world_cbz(16,stub+20,stub+64,1);
        code[6]=0xf9411610;               /* ldr x16,[x16,#0x228]: actor's components */
        code[7]=cheats_world_cbz(16,stub+28,stub+64,1);
        code[8]=0xf941d610;               /* ldr x16,[x16,#0x3a8]: Player component */
        code[9]=cheats_world_cbz(16,stub+36,stub+64,1);
    }
    code[10]=0xa8c147f0;                  /* ldp x16,x17,[sp],#16 */
    memcpy(code+11,enabled,nn*4);code[14]=branch(stub+56,site+n*4);
    code[16]=0xa8c147f0;
    memcpy(code+17,original,n*4);code[20]=branch(stub+80,site+n*4);
    uint64_t flag=(uintptr_t)runtime_cheat_switch(kind);memcpy(code+22,&flag,8);
    memcpy(m->base+stub,code,sizeof code);
    uint32_t jump=branch(site,stub);memcpy(m->base+site,&jump,4);
    return 1;
}
static int cheats_world_temperature(Module *m) {
    /* WorldInfo::temperature calc. Its own lock-normal branch writes 20 C to the dry/wet/current temperature
       fields (+0x148,+0x14c,+0x150). Reuse it only for an actor with the Player component; no weather, NPC or
       game-event flags are written. This is ambient hot/cold protection, not invulnerability to lava/direct fire. */
    const uint64_t site=0x1dade0,normal=0x1daffc;
    const uint32_t guard[]={0xb9403008,0xaa0003f3,0x37a810e8};
    const uint32_t normal_guard[]={0xd2a83408,0xf2e83408,0xf900a668,0x52a83408,0xb9015268};
    if(site+4>m->text_end||normal+sizeof normal_guard>m->text_end||
       memcmp(m->base+site-8,guard,sizeof guard)||memcmp(m->base+normal,normal_guard,sizeof normal_guard))return 0;
    uint64_t stub=cheat_reserve_stub(m,112);if(stub==UINT64_MAX)return 0;
    uint32_t code[28];for(unsigned i=0;i<28;i++)code[i]=0xd503201f;
    code[0]=0xa9bf47f0;code[1]=0x580002f0;code[2]=0x88dffe10; /* flag literal +96 */
    code[3]=cheats_world_cbz(16,stub+12,stub+72,0);
    code[4]=0xf9400e70;                  /* ldr x16,[x19,#0x18]: WorldInfo owner */
    code[5]=cheats_world_cbz(16,stub+20,stub+72,1);
    code[6]=0xf9411610;code[7]=cheats_world_cbz(16,stub+28,stub+72,1);
    code[8]=0xf941d610;code[9]=cheats_world_cbz(16,stub+36,stub+72,1);
    code[10]=0xa8c147f0;code[11]=branch(stub+44,normal);
    code[18]=0xa8c147f0;
    code[19]=0x37a80068;                 /* original tbnz w8,#21,local normal-route */
    code[20]=branch(stub+80,site+4);code[22]=branch(stub+88,normal);
    uint64_t flag=(uintptr_t)runtime_cheat_switch(CHEAT_TEMPERATURE);memcpy(code+24,&flag,8);
    memcpy(m->base+stub,code,sizeof code);uint32_t jump=branch(site,stub);memcpy(m->base+site,&jump,4);
    return 1;
}
static void cheats_world_install(Module *m) {
    if(getenv("TOTK_EXPORT_IOS"))return;
    /* Literal guard inventory also reserves the complete epilogue window against build-time mod collisions. */
    static const struct { uint64_t site; uint32_t expected; int kind; } guards[]={
        {0x21eca9c,0x1b09a148,CHEAT_DURABILITY},
        {0x282e58,0xb9400901,CHEAT_DURABILITY},
        {0x2829f4,0xb9400901,CHEAT_DURABILITY},
        {0x4c4d14,0x1e204100,CHEAT_STEALTH},
        {0x4cb9b4,0xa9424ff4,CHEAT_STEALTH},
        {0x4cb9b8,0xa9417bfd,CHEAT_STEALTH},
        {0x4cb9bc,0x1e200c20,CHEAT_STEALTH},
        {0x1dade0,0x37a810e8,CHEAT_TEMPERATURE},
    };
    int valid[CHEAT_COUNT];for(unsigned i=0;i<CHEAT_COUNT;i++)valid[i]=1;
    for(unsigned i=0;i<sizeof guards/sizeof guards[0];i++){
        uint32_t actual=0;
        if(guards[i].site+4<=m->text_end)memcpy(&actual,m->base+guards[i].site,4);
        if(actual!=guards[i].expected)valid[guards[i].kind]=0;
    }
    /* Native equipment wear subtracts (damage * count) from the equipment counter. The two pouch reads restore
       its recorded durability from capacity; this covers weapon/bow/shield inventory synchronisation too. */
    const uint32_t wear[]={0x1b09a148},wear_on[]={0x1b09a3e8};
    const uint32_t life[]={0xb9400901},life_on[]={0xb9401901,0xb9000901};
    int durability=valid[CHEAT_DURABILITY];
    if(durability){
        durability=cheats_world_words(m,0x21eca9c,wear,1,wear_on,1,CHEAT_DURABILITY,0);
        durability&=cheats_world_words(m,0x282e58,life,1,life_on,2,CHEAT_DURABILITY,0);
        durability&=cheats_world_words(m,0x2829f4,life,1,life_on,2,CHEAT_DURABILITY,0);
    }
    runtime_cheat_available_set(CHEAT_DURABILITY,durability);
    /* Player perception emission: x21 is the actor in the first native action. The second context holds its actor
       at [x19]; check it before the epilogue restores x19. Keep the FCSEL condition flags exactly when disabled. */
    const uint32_t perception[]={0x1e204100},perception_on[]={0x1e2703e0};
    const uint32_t epilogue[]={0xa9424ff4,0xa9417bfd,0x1e200c20};
    const uint32_t epilogue_on[]={0xa9424ff4,0xa9417bfd,0x1e2703e0};
    int stealth=valid[CHEAT_STEALTH];
    if(stealth){
        stealth=cheats_world_words(m,0x4c4d14,perception,1,perception_on,1,CHEAT_STEALTH,1);
        stealth&=cheats_world_words(m,0x4cb9b4,epilogue,3,epilogue_on,3,CHEAT_STEALTH,2);
    }
    runtime_cheat_available_set(CHEAT_STEALTH,stealth);
    int temperature=valid[CHEAT_TEMPERATURE]&&cheats_world_temperature(m);runtime_cheat_available_set(CHEAT_TEMPERATURE,temperature);
    fprintf(stderr,"[cheats] 1.4.3 equipment durability=%d, player stealth=%d, ambient temperature=%d (instruction guards; default off)\n",
            durability,stealth,temperature);
}
#endif
