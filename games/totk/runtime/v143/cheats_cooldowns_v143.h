/* Cooldown hooks for TOTK 1.4.3 / BID 277178B7DBA1B6D4. */
#include "../common/cheats.h"
#if !TARGET_OS_IPHONE && defined(TOTK_GAME_V143)
static const int32_t *(*dragonOriginalInterval)(void *);
static const int32_t *cheats_dragon_interval(void *parameter) {
    /* One game minute is about one real second at the normal world clock. */
    static const int32_t interval=1;
    return runtime_cheat_enabled(CHEAT_DRAGON_COOLDOWN)?&interval:dragonOriginalInterval(parameter);
}
static void cheats_dragon_cooldown_install(Module *m) {
    if (getenv("TOTK_EXPORT_IOS")) return;
    /* Shared Dragon ItemDropSetting interval. Native update normalizes an existing
       future timestamp and retains its own short hit/drop lockout and persistence. */
    static const struct {uint64_t site;uint32_t expected;} guards[]={
        {0xc3ea34,0xa9be7bfd},{0xc3ea40,0x39427008},{0xc3ea58,0x91026260},
        {0x1c6a7c0,0xd10203ff},{0x1c6a804,0x9100a274},{0x1c6a80c,0x97bb3552},
        {0x1c6a814,0x540003e9},{0x1c6a848,0x1e212000},{0x1c6a84c,0x540009cc},
        {0x1c6a8a8,0x9400020d},{0x1c6a8ac,0x3607fb60},
        {0x1c6a990,0xbd400000},{0x1c6a9c8,0xf9001660},{0x1c6a9d0,0x94154dcb},
        {0x1c6aa70,0xbd400000},{0x1c6aaa8,0xf9001660},{0x1c6aab0,0x94154d93},
        {0x1c64fd4,0x97bf6698},{0xe38f88,0x52804b08},{0xe38f8c,0x29137c08}
    };
    static const struct {uint64_t site;uint32_t expected;} calls[]={
        {0xc3e7c4,0x9400009c},{0xc3e984,0x9400002c},
        {0x1c6a834,0x97bf5080},{0x1c6a988,0x97bf502b},{0x1c6aa68,0x97bf4ff3},
        {0x1c6aabc,0x97bf4fde},{0x1c6aadc,0x97bf4fd6},
        {0x1c6bcb8,0x97bf4b5f},{0x1c6bcd8,0x97bf4b57}
    };
    int valid=1;
    for (unsigned i=0;i<sizeof guards/sizeof *guards;i++) {
        uint32_t word=0;
        if (guards[i].site+4<=m->text_end) memcpy(&word,m->base+guards[i].site,4);
        if (word!=guards[i].expected) valid=0;
    }
    for (unsigned i=0;i<sizeof calls/sizeof *calls;i++) {
        uint32_t word=0;
        if (calls[i].site+4<=m->text_end) memcpy(&word,m->base+calls[i].site,4);
        if (word!=calls[i].expected) valid=0;
    }
    uint64_t stub=valid?cheat_reserve_stub(m,32*(sizeof calls/sizeof *calls)):UINT64_MAX;
    if (stub!=UINT64_MAX) {
        dragonOriginalInterval=(void *)(m->base+0xc3ea34);
        for (unsigned i=0;i<sizeof calls/sizeof *calls;i++) {
            uint64_t target=stub+i*32;
            cheat_write_veneer(m,target,(void *)cheats_dragon_interval,NULL,0);
            uint32_t call=branch(calls[i].site,target)|0x80000000u;
            memcpy(m->base+calls[i].site,&call,sizeof call);
        }
    }
    runtime_cheat_available_set(CHEAT_DRAGON_COOLDOWN,stub!=UINT64_MAX);
    fprintf(stderr,"[cheats] 1.4.3 Dragon material fast recharge=%d (about 1 second, native drops, default off)\n",stub!=UINT64_MAX);
}

static void cheats_master_sword_recharge_install(Module *m) {
    if (getenv("TOTK_EXPORT_IOS")) return;
    /* GameData timer 0x02eaa29d uses frames. Native expiry restores pouch durability,
       updates the sword's availability and publishes the recovered notification. */
    static const struct {uint64_t site;uint32_t expected;} guards[]={
        {0x5b8e68,0xd10143ff},{0x5b8ed8,0x3700006d},{0x5b8edc,0x39408008},
        {0x5b8f18,0x529453b3},{0x5b8f1c,0x72a05d53},{0x5b8f30,0x940000e7},
        {0x5b8f7c,0x1e202008},{0x5b8f80,0x5400150c},
        {0x5b9220,0x1e283800},{0x5b9224,0x2f00e401},{0x5b9228,0x1e202008},
        {0x5b922c,0x1e204c20},{0x5b9230,0x1e202008},{0x5b9234,0xbc1fc3a0},
        {0x5b9238,0x540001c0},{0x5b9244,0x97f59178},{0x5b9270,0x52800020},
        {0x5b9274,0x94685df4},{0x1fd0a44,0xd10203ff},{0x1fd0dd4,0x529a01e2},
        {0x1fd0dd8,0x72b6c662},{0x1fd0ddc,0x2a1f03e1},{0x1fd0de0,0x979a7411},
    };
    int valid=1;
    for (unsigned i=0;i<sizeof guards/sizeof *guards;i++) {
        uint32_t word=0;
        if (guards[i].site+4<=m->text_end) memcpy(&word,m->base+guards[i].site,4);
        if (word!=guards[i].expected) valid=0;
    }
    uint64_t stub=valid?cheat_reserve_stub(m,64):UINT64_MAX;
    if (stub!=UINT64_MAX) {
        uint32_t code[16]={
            0xa9bf47f0, /* save x16/x17 */
            0x58000170, /* flag literal at +48 */
            0x88dffe10, /* LDAR w16,[x16] */
            0x34000090, /* disabled -> original decrement */
            0x1e2703e0, /* fmov s0,wzr -> native expiry */
            0xa8c147f0,
            branch(stub+24,0x5b9224),
            0xa8c147f0,
            0x1e283800, /* fsub s0,s0,s8 */
            branch(stub+36,0x5b9224),
            0xd503201f,0xd503201f,0,0,0xd503201f,0xd503201f
        };
        uint64_t flag=(uintptr_t)runtime_cheat_switch(CHEAT_MASTER_SWORD_RECHARGE);
        memcpy(code+12,&flag,sizeof flag);
        memcpy(m->base+stub,code,sizeof code);
        uint32_t jump=branch(0x5b9220,stub);
        memcpy(m->base+0x5b9220,&jump,sizeof jump);
    }
    runtime_cheat_available_set(CHEAT_MASTER_SWORD_RECHARGE,stub!=UINT64_MAX);
    fprintf(stderr,"[cheats] 1.4.3 Master Sword instant recharge=%d (native recovery, default off)\n",stub!=UINT64_MAX);
}
#endif
