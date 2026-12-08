/* Zonai device use-time damage, TOTK1.4.3 BID277178B7DBA1B6D4.
   The published one-site duration code provided an initial site, checked against this exact original NSO:
   https://github.com/Arch9SK7/MyNXCheats/blob/main/The%20Legend%20Of%20Zelda%20Tears%20Of%20The%20Kingdom/0100F2C0115B6000/cheats/277178B7DBA1B6D4.txt
   Native SpecialParts damage calculator: suppress its use-time multiplier and the wing deferred-use catch-up.
   Player shields keep their native rocket propulsion and spring bounce. The rocket uses the separate
   ExecutePlayerFloating path, identified with dt12345's Infinite Rocket Shield and checked against 1.4.3:
   https://gamebanana.com/mods/557157 */
#include "../common/cheats.h"
#include "../keyboard_map.h"
#if !TARGET_OS_IPHONE
typedef struct {
    const uint8_t *actor;
    uint8_t owns;
    uint8_t padding[7];
} CheatDeviceActor;

static void (*cheat_device_resolve_actor)(const uint8_t *,CheatDeviceActor *);
static void (*cheat_device_release_actor)(CheatDeviceActor *);
static int (*cheat_device_request_death)(const uint8_t *,uint32_t,uint32_t);
static void (*cheat_device_tick_timer)(float *);
static void (*cheat_device_mark_spent)(void *,uint32_t);
static void (*cheat_device_send_damage)(void *,const void *);
static void (*cheat_device_finish_consumption)(const uint8_t *,const void *,uint32_t);
static int (*cheat_device_has_trait)(const uint8_t *,uint32_t,uint32_t);

static uint32_t cheat_device_u32(const uint8_t *object,unsigned offset){
    uint32_t value;
    memcpy(&value,object+offset,sizeof value);
    return value;
}

static const uint8_t *cheat_device_ptr(const uint8_t *object,unsigned offset){
    const uint8_t *value=NULL;
    if(object)memcpy(&value,object+offset,sizeof value);
    return value;
}

static int cheat_device_is_player(const uint8_t *actor){
    return cheat_device_ptr(cheat_device_ptr(actor,0x228),0x3a8)!=NULL;
}

static int cheat_device_player_shield(const uint8_t *attachment){
    if(!attachment||cheat_device_u32(attachment,0x420)!=4||!(attachment[0x428]&4))return 0;
    CheatDeviceActor shield={0},wearer={0};
    cheat_device_resolve_actor(attachment+0x2f0,&shield);
    const uint8_t *equipment=cheat_device_ptr(cheat_device_ptr(shield.actor,0x228),0x208);
    if(equipment)cheat_device_resolve_actor(equipment+0x20,&wearer);
    int player=cheat_device_is_player(wearer.actor);
    cheat_device_release_actor(&wearer);
    cheat_device_release_actor(&shield);
    return player;
}

static int cheat_device_player_infinite(const uint8_t *actor){
    return runtime_cheat_enabled(CHEAT_DEVICE_LIFETIME)&&cheat_device_is_player(actor);
}

static void cheat_device_rocket_tick(float *timer,const uint8_t *motion,const uint8_t *player){
    if(cheat_device_u32(motion,0x20)==1&&cheat_device_player_infinite(player)){
        RuntimeGamepadState pad={0};
        runtime_gameplay_input_read(&pad);
        /* Let the original expiry branch run on the next update when the shield is lowered. */
        if(!(pad.buttons&(1ull<<KEYMAP_ZL)))*timer=0.0f;
    }else{
        cheat_device_tick_timer(timer);
    }
}

/* The startup call sites are already past the native slot 4 / RocketBooster17 guard. */
static void cheat_device_rocket_mark(void *equipment,uint32_t slot,const uint8_t *player){
    if(!cheat_device_player_infinite(player))cheat_device_mark_spent(equipment,slot);
}

static void cheat_device_rocket_damage(void *messenger,const void *message,const uint8_t *player){
    if(!cheat_device_player_infinite(player))cheat_device_send_damage(messenger,message);
}

static void cheat_device_rocket_end(const uint8_t *equipment,const void *params,uint32_t slot,const uint8_t *motion){
    /* The shield can change during flight. The native query checks the currently equipped attachment. */
    if(cheat_device_u32(motion,0x20)!=1||!cheat_device_player_infinite(cheat_device_ptr(equipment,0x18))||
       !(cheat_device_has_trait(equipment,slot,17)&1)){
        cheat_device_finish_consumption(equipment,params,slot);
    }
}

/* ExecuteActorSpringPistonSpringMotion requests death once the original bounce and animation
   have run. Rearm the same motion fields reset by its initializer, plus the attachment's
   one-use latch. The separate spring impulse timer and animation both run normally. */
static int cheat_device_spring_end(const uint8_t *actor,uint32_t reason,uint32_t detail,
                                   uint8_t *motion,uint8_t *attachment){
    if(runtime_cheat_enabled(CHEAT_DEVICE_LIFETIME)&&
       cheat_device_ptr(cheat_device_ptr(actor,0x228),0x120)==attachment&&
       cheat_device_player_shield(attachment)){
        memset(motion+0x2c,0,3*sizeof(uint32_t));
        motion[0x58]&=(uint8_t)~0x0c;
        attachment[0x5b3]=0;
        return 0;
    }
    return cheat_device_request_death(actor,reason,detail);
}

static void cheats_devices_install(Module *m){
    if(getenv("TOTK_EXPORT_IOS"))return;
    static const struct{uint64_t site;uint32_t expected,replacement;} sites[]={
        {0x1ccc718,0x1e201c42,0x1e2703e2}, /* fcsel s2,s2,s0,ne -> fmov s2,wzr (use-time multiplier only) */
        {0x1ccc83c,0x1e220000,0x1e2703e0}, /* scvtf s0,w0 -> fmov s0,wzr (wing deferred use-time damage) */
    };
    static const struct{uint64_t site;uint32_t expected;unsigned bridge;} shieldSites[]={
        {0x221b0a4,0x97dce038,0}, /* timed end after triggering on the shield */
        {0x221b194,0x97dcdffc,0}, /* end after original spring animation publication */
        {0x23ee2a8,0x97770963,1}, /* Rocket floating updates the native use timer */
        {0x23edfc0,0x97de199d,2}, /* startup sets the shield's spent flag */
        {0x23ee024,0x9400019e,3}, /* startup sends the one-shot damage message */
        {0x23ee56c,0x97de1797,4}, /* normal exit requests consumption of the attachment */
    };
    static const struct{uint32_t argument1,argument2;void *callback;const char *name;} bridges[]={
        {0xaa1303e3,0xaa1503e4,(void*)cheat_device_spring_end,"Player spring shield rearm"}, /* x3=motion, x4=attachment */
        {0xaa1303e1,0xaa1403e2,(void*)cheat_device_rocket_tick,"Player rocket shield timer"}, /* x1=motion, x2=player */
        {0xaa1403e2,0xd503201f,(void*)cheat_device_rocket_mark,"Player rocket shield spent flag"}, /* x2=player */
        {0xaa1403e2,0xd503201f,(void*)cheat_device_rocket_damage,"Player rocket shield launch damage"},
        {0xaa1503e3,0xd503201f,(void*)cheat_device_rocket_end,"Player rocket shield consumption"}, /* x3=motion */
    };
    static const struct{uint64_t site;uint32_t expected;} guards[]={
        /* This calculator resolves SpecialPartsParam by its native type, then reads its consumption speed. */
        {0x1ccc0c8,0xf9400416},{0x1ccc0cc,0xaa0003f5},
        {0x1ccc3c4,0xf00078e8},{0x1ccc3c8,0x9115a108},
        {0x1ccc3e8,0xf00078e8},{0x1ccc3ec,0x9115a108},
        {0x1ccc2f0,0xbd407740},{0x1ccc2f4,0x5e21d800},
        {0x1ccc544,0x97ee5536},{0x1ccc550,0x97f11a75},
        {0x1ccc708,0x1e2d1002},{0x1ccc70c,0x7100033f},{0x1ccc710,0x1e200821},{0x1ccc714,0x1e2e1000},
        {0x1ccc71c,0xbd400fe0},{0x1ccc720,0x1e210800},{0x1ccc724,0xbd4016a1},{0x1ccc728,0x1f020400},
        {0x1ccc72c,0x1e380008},{0x1ccc730,0xbd0016a0},{0x1ccc738,0x0b080128},
        /* Catch-up only adds rounded missed use time into the same fractional use-damage accumulator. */
        {0x1ccc834,0x940000d0},{0x1ccc838,0x340000a0},
        {0x1ccc840,0xbd4016a1},{0x1ccc844,0x1e202820},{0x1ccc848,0xbd0016a0},
        {0x9fb7e4,0xf9411408},{0x9fb7ec,0xf9409100}, /* Actor -> Attachment */
        {0x1953184,0xf9411408},{0x195318c,0xf940e500}, /* Life death request */
        {0x25de9b4,0xb9442908},{0x25de9b8,0x121e0114}, /* native QueryAttachmentIsAttachShield */
        {0x221b070,0x39416268},{0x221b074,0x3950a2a9},{0x221b078,0x36100e69},
        {0x221b09c,0x52800201},{0x221b0a0,0xaa1f03e2},{0x221b0a8,0xbd402e60},
        {0x221b17c,0x39416268},{0x221b18c,0x52800201},{0x221b190,0xaa1f03e2},
        {0x221b19c,0x910bc2a0},{0x221b1d4,0x91008000}, /* native attachment and equipment owner links */
        {0x221b41c,0x3916ceb7},{0x221a4ec,0xf802c27f},{0x221a4f4,0x121c7508},
        {0x1afc00,0xaa0803f3},{0x1afc04,0xb9401008},{0xc7b9ec,0x39402008},
        /* Trace ExecutePlayerFloating's Shield4 / RocketBooster17 dispatch and 60-frame timer. */
        {0x23edf74,0x52800222},{0x23edf7c,0x52800081},{0x23edf80,0x97837788},
        {0x23edf88,0x37000060},{0x23edf94,0xb90022c8},{0x23edf98,0xd2a84e08},
        {0x23edfb0,0xf90016c8},{0x23ee010,0x52800168},{0x23ee014,0x72ad6a28},
        {0x23ee29c,0xbc428c00},{0x23ee2a4,0x54000a49},{0x23ee300,0x978376a8},
        {0x23ee3ec,0xb94adac8},{0x23ee568,0x52800082},{0x23ee578,0x97de043f},
        {0x1b7464c,0x32080129},{0x1b74428,0x2a0c0129}, /* queued consumption flags */
        {0x4da718,0xf9400c15},{0x23ee5dc,0xb0004240},{0x23ee5e0,0x912a4c00},
    };
    int valid=1;
    for(unsigned i=0;i<sizeof sites/sizeof *sites;i++){
        uint32_t got=0;if(sites[i].site+4<=m->text_end)memcpy(&got,m->base+sites[i].site,4);
        if(got!=sites[i].expected)valid=0;
    }
    for(unsigned i=0;i<sizeof guards/sizeof *guards;i++){
        uint32_t got=0;if(guards[i].site+4<=m->text_end)memcpy(&got,m->base+guards[i].site,4);
        if(got!=guards[i].expected)valid=0;
    }
    for(unsigned i=0;i<sizeof shieldSites/sizeof *shieldSites;i++){
        uint32_t got=0;
        if(shieldSites[i].site+4<=m->text_end)memcpy(&got,m->base+shieldSites[i].site,4);
        if(got!=shieldSites[i].expected)valid=0;
    }
    uint64_t stubs=valid?cheat_reserve_stub(m,2*64+(unsigned)(sizeof bridges/sizeof *bridges)*32):UINT64_MAX;
    if(stubs!=UINT64_MAX)for(unsigned i=0;i<2;i++){
        uint64_t stub=stubs+i*64,site=sites[i].site;
        uint32_t code[16];for(unsigned j=0;j<16;j++)code[j]=0xd503201f;
        code[0]=0xa9bf47f0; /* stp x16,x17,[sp,#-16]! */
        code[1]=0x58000170; /* ldr x16,flag literal at+48 */
        code[2]=0x88dffe10; /* ldar w16,[x16] */
        code[3]=0x34000090; /* cbz w16,original at+28 */
        code[4]=0xa8c147f0;code[5]=sites[i].replacement;code[6]=branch(stub+24,site+4);
        code[7]=0xa8c147f0;code[8]=sites[i].expected;code[9]=branch(stub+36,site+4);
        uint64_t flag=(uintptr_t)runtime_cheat_switch(CHEAT_DEVICE_LIFETIME);memcpy(code+12,&flag,8);
        memcpy(m->base+stub,code,sizeof code);uint32_t jump=branch(site,stub);memcpy(m->base+site,&jump,4);
    }
    if(stubs!=UINT64_MAX){
        uint64_t shieldStubs=stubs+2*64;
        cheat_device_resolve_actor=(void*)(m->base+shieldStubs+16);
        cheat_device_release_actor=(void*)(m->base+0xc7b9ec);
        cheat_device_request_death=(void*)(m->base+0x1953184);
        cheat_device_tick_timer=(void*)(m->base+0x1b0834);
        cheat_device_mark_spent=(void*)(m->base+0x1b74634);
        cheat_device_send_damage=(void*)(m->base+0x23ee69c);
        cheat_device_finish_consumption=(void*)(m->base+0x1b743c8);
        cheat_device_has_trait=(void*)(m->base+0x4cbda0);
        for(unsigned i=0;i<sizeof bridges/sizeof *bridges;i++){
            uint64_t stub=shieldStubs+i*32;
            uint32_t code[8]={
                bridges[i].argument1,bridges[i].argument2,
                0x58000090, /* ldr x16, callback at +24 */
                0xd61f0200, /* br x16, retaining the call site's LR */
            };
            if(i==0){
                code[4]=0xaa0103e8; /* ScopedActor resolver uses x8 for output */
                code[5]=branch(stub+20,0x1afbe4);
            }
            uintptr_t callback=(uintptr_t)runtime_hle_wrap_named(bridges[i].callback,bridges[i].name);
            memcpy(code+6,&callback,8);
            memcpy(m->base+stub,code,sizeof code);
        }
        for(unsigned i=0;i<sizeof shieldSites/sizeof *shieldSites;i++){
            uint32_t call=branch(shieldSites[i].site,shieldStubs+shieldSites[i].bridge*32)|0x80000000u;
            memcpy(m->base+shieldSites[i].site,&call,4);
        }
    }
    runtime_cheat_available_set(CHEAT_DEVICE_LIFETIME,stubs!=UINT64_MAX);
    fprintf(stderr,"[cheats] 1.4.3 Zonai device use-time unlimited=%d (normal/deferred use time and Player rocket/spring shields)\n",stubs!=UINT64_MAX);
}
#endif
