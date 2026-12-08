/* 1.4.3 Player free flight. Maintain an independent anchor and publish it with Actor::forceSetMatrix, the same
   physics-aware transform used by native teleports. This bypasses collision displacement without changing global
   collision masks or retaining pointers to old rigid bodies. Native DebugMove's two velocity-reset services prevent
   accumulated falling/impulses. Off immediately stops applying overrides; scene teleports rebase the anchor.
   Input is the already merged gameplay sample, never another HID read. A ascends, B descends; left stick follows
   the main camera yaw. Speed1..50 is2..100 metres/second, independent of render rate. */
#include "../common/cheats.h"
#include <math.h>
#if !TARGET_OS_IPHONE
extern vr_cam_state g_vr_cam;
static void (*noclipNativeUpdate)(void *);
static void (*noclipForceMatrix)(void *,const float *,uint32_t);
static void (*noclipStopController)(void *,float);
static void (*noclipStopBody)(void *,const float *,int);
static struct{uintptr_t player,actor;uint64_t at;float xyz[3];int active;} noclipState;
static uintptr_t noclip_ptr(const void *p,size_t off){uintptr_t v;memcpy(&v,(const uint8_t *)p+off,8);return v;}
static unsigned noclip_word(const void *p,size_t off){unsigned v;memcpy(&v,(const uint8_t *)p+off,4);return v;}
static int noclip_xyz(const float p[3]){
    return isfinite(p[0])&&isfinite(p[1])&&isfinite(p[2])&&fabsf(p[0])<100000&&fabsf(p[1])<100000&&fabsf(p[2])<100000;
}
static int noclip_step(float xyz[3],const RuntimeGamepadState *pad,const float right[2],float dt,int speed){
    if(!noclip_xyz(xyz)||!isfinite(dt)||dt<=0||dt>0.25f)return 0;
    if(speed<1)speed=1;if(speed>50)speed=50;
    float x=fmaxf(-1,fminf(1,pad->lx/32767.0f)),z=fmaxf(-1,fminf(1,pad->ly/32767.0f));
    float n=sqrtf(x*x+z*z);if(n<0.15f){x=0;z=0;}else{float amount=fminf(1,(n-0.15f)/0.85f);x=x/n*amount;z=z/n*amount;}
    float y=(float)!!(pad->buttons&1)-(float)!!(pad->buttons&2);
    float dx=right[0]*x+right[1]*z,dz=right[1]*x-right[0]*z;
    n=sqrtf(dx*dx+y*y+dz*dz);if(n>1){dx/=n;y/=n;dz/=n;}
    float distance=2.0f*speed*dt;
    float next[3]={xyz[0]+dx*distance,xyz[1]+y*distance,xyz[2]+dz*distance};
    if(!noclip_xyz(next))return 0;
    memcpy(xyz,next,sizeof next);return 1;
}
static void noclip_player_update(void *player){
    /* Detect an external teleport before this update's own collision/gravity resolution. Read only the current
       parameter's freshly resolved actor, never a retained actor pointer from an older scene. */
    uintptr_t beforeActor=0;float beforeXYZ[3];
    if(noclipState.active&&runtime_cheat_enabled(CHEAT_NOCLIP)&&player&&noclipState.player==(uintptr_t)player){
        uintptr_t currentActor=noclip_ptr(player,0x18);
        if(currentActor&&currentActor==noclipState.actor){
            memcpy(beforeXYZ,(const uint8_t *)currentActor+0x2b4,sizeof beforeXYZ);
            if(noclip_xyz(beforeXYZ))beforeActor=currentActor;
        }
    }
    noclipNativeUpdate(player); /* keep the exact original simulation call before applying the free-flight pose */
    if(!runtime_cheat_enabled(CHEAT_NOCLIP)){noclipState.active=0;return;}
    uintptr_t actor=player?noclip_ptr(player,0x18):0;
    uintptr_t components=actor?noclip_ptr((void *)actor,0x228):0;
    uintptr_t physics=components?noclip_ptr((void *)components,0x50):0;
    uintptr_t physActor=physics?noclip_ptr((void *)physics,0x20):0;
    uintptr_t bodies=physActor?noclip_ptr((void *)physActor,0x10):0;
    if(!components||noclip_ptr((void *)components,0x3a8)!=(uintptr_t)player||!bodies||
       !noclip_ptr((void *)bodies,8)||!noclip_ptr((void *)bodies,0x18)||
       !noclip_ptr((void *)noclip_ptr((void *)bodies,0x18),0)||(noclip_word((void *)actor,0x5ac)&0x40)){
        noclipState.active=0;return;
    }
    float current[3],rot[9];memcpy(current,(const uint8_t *)actor+0x2b4,sizeof current);
    memcpy(rot,(const uint8_t *)actor+0x2c0,sizeof rot);
    if(!noclip_xyz(current)){noclipState.active=0;return;}
    for(unsigned i=0;i<9;i++)if(!isfinite(rot[i])||fabsf(rot[i])>2){noclipState.active=0;return;}
    uint64_t now=runtime_now_ns();float dt=0;
    const float *observed=beforeActor==actor?beforeXYZ:current;
    float drift=0;for(unsigned i=0;i<3;i++){float d=observed[i]-noclipState.xyz[i];drift+=d*d;}
    if(!noclipState.active||noclipState.player!=(uintptr_t)player||noclipState.actor!=actor||
       now<noclipState.at||now-noclipState.at>250000000ULL||drift>625){
        memcpy(noclipState.xyz,current,sizeof current);
    }else dt=(float)(now-noclipState.at)*1.0e-9f;
    noclipState.active=1;noclipState.player=(uintptr_t)player;noclipState.actor=actor;noclipState.at=now;
    float right[2]={rot[0],rot[6]};
    uintptr_t camera=__atomic_load_n(&g_vr_cam.cam,__ATOMIC_ACQUIRE);
    if(camera){float matrix[12];memcpy(matrix,(void *)(camera+8),sizeof matrix);
        if(isfinite(matrix[0])&&isfinite(matrix[2])&&matrix[0]*matrix[0]+matrix[2]*matrix[2]>0.01f){right[0]=matrix[0];right[1]=matrix[2];}}
    float length=sqrtf(right[0]*right[0]+right[1]*right[1]);
    if(!isfinite(length)||length<0.01f){right[0]=1;right[1]=0;}else{right[0]/=length;right[1]/=length;}
    RuntimeGamepadState pad={0};
    if(runtime_gamepad_game_input())runtime_gameplay_input_read(&pad);
    if(pad.connected)noclip_step(noclipState.xyz,&pad,right,dt,runtime_cheat_value(CHEAT_NOCLIP_SPEED));
    float pose[12];for(unsigned row=0;row<3;row++){
        for(unsigned col=0;col<3;col++)pose[row*4+col]=rot[row*3+col];pose[row*4+3]=noclipState.xyz[row];
    }
    static const float zero[3]={0,0,0};
    noclipStopController(player,0);noclipStopBody(player,zero,0);noclipForceMatrix((void *)actor,pose,0);
}
static void cheats_noclip_install(Module *m){
    if(getenv("TOTK_EXPORT_IOS"))return;
    const uint64_t noclipSites[]={0x446080};
    static const struct{uint64_t site;uint32_t word;} guards[]={
        {0x44607c,0xaa1303e0},{0x446080,0x940018f8},{0x446084,0xaa1303e0},
        {0x44c460,0xa9be7bfd}, /* original Player update remains native */
        {0x45ce70,0xa9bc7bfd},{0x45ce84,0xf9411408},{0x45ce98,0xf9402916},
        {0x45cf08,0xbd02f2a0},{0x45cfb8,0xaa1403e1},{0x45cfcc,0x17f7f521},
        {0x23ea1bc,0xaa1403e0},{0x23ea1c0,0x97e4574c},{0x23ea1f8,0xaa1403e1},
        {0x23ea1fc,0x979fa65d},{0x23ea204,0xaa1303e0},{0x23ea208,0x97df88fc},
        {0x1bcc5f8,0xf9400c08},{0x1bcc604,0xf9402908},{0x1bcc610,0xf9400508},
        {0xbd3b7c,0xf9400c08},{0xbd3ba4,0xf9402908},{0xbd3bb8,0xf9400d08},{0xbd3bbc,0xf9400100},
    };
    int ok=1;for(unsigned i=0;i<sizeof guards/sizeof *guards;i++){
        uint32_t word=0;if(guards[i].site+4<=m->text_end)memcpy(&word,m->base+guards[i].site,4);
        if(word!=guards[i].word)ok=0;
    }
    noclipNativeUpdate=(void *)(m->base+0x44c460);noclipForceMatrix=(void *)(m->base+0x45ce70);
    noclipStopController=(void *)(m->base+0x1bcc5f8);noclipStopBody=(void *)(m->base+0xbd3b70);
    if(ok)ok=cheat_hook_call(m,noclipSites[0],0x940018f8,(void *)noclip_player_update,NULL,0);
    runtime_cheat_available_set(CHEAT_NOCLIP,ok);runtime_cheat_available_set(CHEAT_NOCLIP_SPEED,ok);
    fprintf(stderr,"[cheats] 1.4.3 Player noclip/free flight=%d (speed1..50; native force transform and velocity resets; default off)\n",ok);
}
#endif
