/* Installed Player-frame BL with simulated collision/gravity boundaries; no game world or input is controlled. */
#include <TargetConditionals.h>
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <stdatomic.h>
#include <sys/mman.h>
#include <libkern/OSCacheControl.h>
#include "runtime.h"
#include "common/cheats.h"
#include "../../zeldaVR/runtime/vr_camera.h"
vr_cam_state g_vr_cam;
static int available[CHEAT_COUNT],wanted[CHEAT_COUNT],capture;
int runtime_cheat_enabled(int i){return available[i]&&wanted[i];}
int runtime_cheat_value(int i){return available[i]?wanted[i]:0;}
void runtime_cheat_available_set(int i,int value){available[i]=value;}
static uint64_t clockValue;
uint64_t runtime_now_ns(void){return clockValue;}
int runtime_gamepad_game_input(void){return !capture;}
static RuntimeGamepadState input;
void runtime_gameplay_input_read(RuntimeGamepadState *out){*out=input;}
void *runtime_hle_wrap_named(void *p,const char *name){(void)name;return p;}
static uint32_t branch(uint64_t pc,uint64_t to){int64_t d=(int64_t)(to-pc);assert(!(d&3)&&d>=-0x8000000&&d<0x8000000);return 0x14000000|((d>>2)&0x3ffffff);}
#include "v143/cheats_patch_v143.h"
#include "v143/cheats_noclip_v143.h"
static unsigned checks,updates,warps,stops,bodyStops,phase;
#define CHECK(x) do{checks++;if(!(x)){fprintf(stderr,"failed line %d: %s\n",__LINE__,#x);abort();}}while(0)
static uint8_t actor[0x5b0],player[0x20],components[0x3b0],physics[0x28],physActor[0x18],bodies[0x20],bodyList[8],camera[0x38];
static float gravity;static int wall;
static void ptr(void *p,unsigned at,const void *v){memcpy((uint8_t *)p+at,&v,8);}
static void word(void *p,unsigned at,uint32_t v){memcpy((uint8_t *)p+at,&v,4);}
static float position(unsigned axis){float v;memcpy(&v,actor+0x2b4+axis*4,4);return v;}
static void set_position(unsigned axis,float value){memcpy(actor+0x2b4+axis*4,&value,4);}
static void update(void *p){
 CHECK(p==player);updates++;phase=1;
 set_position(1,position(1)-gravity);
 if(wall&&position(0)>0)set_position(0,0); /* normal character collision cannot cross this wall */
}
static void stop_controller(void *p,float rate){CHECK(phase==1&&p==player&&rate==0);phase=2;stops++;}
static void stop_body(void *p,const float *v,int flags){CHECK(phase==2&&p==player&&!flags&&!v[0]&&!v[1]&&!v[2]);phase=3;bodyStops++;}
static void warp(void *a,const float *m,uint32_t flags){
 CHECK(phase==3&&a==actor&&!flags);phase=4;warps++;
 for(unsigned r=0;r<3;r++){for(unsigned c=0;c<3;c++)CHECK(m[r*4+c]==(r==c?1.0f:0.0f));set_position(r,m[r*4+3]);}
}
static void setup(void){
 memset(actor,0,sizeof actor);memset(player,0,sizeof player);memset(components,0,sizeof components);
 ptr(player,0x18,actor);ptr(actor,0x228,components);ptr(components,0x3a8,player);ptr(components,0x50,physics);
 ptr(physics,0x20,physActor);ptr(physActor,0x10,bodies);ptr(bodies,8,bodyList);ptr(bodies,0x18,bodyList);ptr(bodyList,0,bodyList);
 const float rot[9]={1,0,0,0,1,0,0,0,1};memcpy(actor+0x2c0,rot,sizeof rot);
 set_position(0,-1);set_position(1,100);set_position(2,0);
 noclipState.active=0;clockValue=1000000000;capture=0;input=(RuntimeGamepadState){.connected=1};gravity=0;wall=0;
 wanted[CHEAT_NOCLIP]=1;wanted[CHEAT_NOCLIP_SPEED]=10;g_vr_cam.cam=0;
}
int main(int argc,char **argv){
 CHECK(argc==2);FILE *f=fopen(argv[1],"rb");CHECK(f);fseek(f,0,SEEK_END);size_t size=ftell(f);rewind(f);void *image=malloc(size);CHECK(image&&fread(image,1,size,f)==size);fclose(f);
 Module m={.file_size=0x5000000,.size=0x5004000,.text_end=0x2bb9c00,.patch_off=0x4800000};CHECK(size<m.patch_off);
 m.base=mmap(NULL,m.size,PROT_READ|PROT_WRITE|PROT_EXEC,MAP_PRIVATE|MAP_ANON|MAP_JIT,-1,0);CHECK(m.base!=MAP_FAILED);
 pthread_jit_write_protect_np(0);memcpy(m.base,image,size);cheats_noclip_install(&m);CHECK(available[CHEAT_NOCLIP]&&available[CHEAT_NOCLIP_SPEED]);
 /* Run the actual patched BL. Only its original service and the three native physics boundaries are substitutes. */
 word(m.base,0x44607c,0xa9bf7bfd);word(m.base,0x446084,0xa8c17bfd);word(m.base,0x446088,0xd65f03c0);
 word(m.base,0x44c460,0x58000050);word(m.base,0x44c464,0xd61f0200);ptr(m.base,0x44c468,(void *)update);
 noclipStopController=stop_controller;noclipStopBody=stop_body;noclipForceMatrix=warp;
 sys_icache_invalidate(m.base,m.size);pthread_jit_write_protect_np(1);
 void (*tick)(void *)=(void *)(m.base+0x44607c);
 /* Identical travel at30/60/120Hz, all50 speeds. Original collision/gravity run every frame; independent anchor wins. */
 const unsigned fps[]={30,60,120};
 for(unsigned mode=0;mode<3;mode++)for(int speed=1;speed<=50;speed++){
  setup();wanted[CHEAT_NOCLIP_SPEED]=speed;tick(player);input.lx=32767;gravity=0.1f;wall=1;
  uint64_t start=clockValue;
  for(unsigned frame=1;frame<=fps[mode];frame++){clockValue=start+(uint64_t)frame*1000000000ULL/fps[mode];tick(player);}
  CHECK(fabsf(position(0)-(-1+2.0f*speed))<0.001f);CHECK(fabsf(position(1)-100)<0.001f);
 }
 /* At maximum speed the collision result can be farther than25m from the free-flight anchor. It must not be
    mistaken for a scene teleport: the pre-update actor remains at the previous forced pose. */
 setup();wanted[CHEAT_NOCLIP_SPEED]=50;tick(player);input.lx=32767;wall=1;gravity=5;
 for(unsigned frame=0;frame<40;frame++){clockValue+=25000000;tick(player);}
 CHECK(fabsf(position(0)-99)<0.001f);CHECK(fabsf(position(1)-100)<0.001f);
 setup();tick(player);input.buttons=1;clockValue+=100000000;tick(player);CHECK(fabsf(position(1)-102)<0.0001f);
 input.buttons=2;clockValue+=100000000;tick(player);CHECK(fabsf(position(1)-100)<0.0001f);
 input.buttons=3;clockValue+=100000000;tick(player);CHECK(fabsf(position(1)-100)<0.0001f);
 /* Camera-relative forward/right, diagonal normalization, dead zone and input capture. */
 const float cam[12]={0,0,1,0,0,1,0,0,-1,0,0,0};memcpy(camera+8,cam,sizeof cam);g_vr_cam.cam=(uintptr_t)camera;
 input.buttons=0;input.ly=32767;clockValue+=100000000;tick(player);CHECK(fabsf(position(0)-1)<0.0001f);
 float before[3]={position(0),position(1),position(2)};input.lx=32767;input.buttons=1;clockValue+=100000000;tick(player);
 float delta=0;for(unsigned i=0;i<3;i++){float d=position(i)-before[i];delta+=d*d;}CHECK(fabsf(sqrtf(delta)-2)<0.0001f);
 before[0]=position(0);before[1]=position(1);before[2]=position(2);capture=1;clockValue+=100000000;tick(player);
 for(unsigned i=0;i<3;i++)CHECK(position(i)==before[i]);capture=0;input=(RuntimeGamepadState){.connected=1,.lx=100};clockValue+=100000000;tick(player);
 for(unsigned i=0;i<3;i++)CHECK(position(i)==before[i]);
 /* Native teleports and long pause gaps rebase instead of snapping back; toggle-off resumes normal simulation. */
 set_position(0,1000);clockValue+=16000000;tick(player);CHECK(position(0)==1000);
 set_position(1,200);clockValue+=1000000000;tick(player);CHECK(position(1)==200);
 unsigned count=warps;wanted[CHEAT_NOCLIP]=0;gravity=1;clockValue+=16000000;tick(player);CHECK(warps==count&&position(1)==199&&!noclipState.active);
 wanted[CHEAT_NOCLIP]=1;gravity=0;clockValue+=16000000;tick(player);CHECK(position(1)==199);
 /* Actor/player replacement must resolve the current parameter again; stale saved identities are comparisons,
    never memory to read. A deliberately invalid old identity would fault if the retained pointer were touched. */
 for(unsigned identity=0;identity<2;identity++){
  setup();tick(player);set_position(0,800);
  if(identity==0)noclipState.actor=1;else noclipState.player=1;
  count=warps;clockValue+=16000000;tick(player);CHECK(warps==count+1);CHECK(position(0)==800);
  CHECK(noclipState.actor==(uintptr_t)actor&&noclipState.player==(uintptr_t)player);
 }
 /* NPC/foreign components, events, missing physics and invalid matrices are never moved. */
 for(unsigned mode=0;mode<5;mode++){
  setup();if(mode==0)ptr(components,0x3a8,NULL);if(mode==1)ptr(components,0x3a8,actor);
  if(mode==2)ptr(components,0x50,NULL);if(mode==3)word(actor,0x5ac,0x40);if(mode==4){float invalid=NAN;memcpy(actor+0x2c0,&invalid,4);}
  count=warps;tick(player);CHECK(warps==count&&!noclipState.active);
 }
 float xyz[3]={0},right[2]={1,0};input=(RuntimeGamepadState){.connected=1,.lx=32767};
 CHECK(!noclip_step(xyz,&input,right,-1,3)&&!noclip_step(xyz,&input,right,NAN,3)&&!noclip_step(xyz,&input,right,1,3));
 xyz[0]=99999.0f;CHECK(!noclip_step(xyz,&input,right,0.25f,50)&&xyz[0]==99999.0f);xyz[0]=0;
 CHECK(noclip_step(xyz,&input,right,0.1f,0)&&fabsf(xyz[0]-0.2f)<0.0001f);xyz[0]=0;
 CHECK(noclip_step(xyz,&input,right,0.1f,99)&&fabsf(xyz[0]-10)<0.0001f);
 pthread_jit_write_protect_np(0);const unsigned corrupts[]={0x446080,0x44c460,0x45ce84,0x45cf08,0xbd3bbc,0x1bcc610};
 for(unsigned i=0;i<sizeof corrupts/sizeof *corrupts;i++){
  memset(m.base,0,m.size);memcpy(m.base,image,size);cheatStubTop=0;word(m.base,corrupts[i],0xd503201f);cheats_noclip_install(&m);
  CHECK(!available[CHEAT_NOCLIP]&&!available[CHEAT_NOCLIP_SPEED]);if(corrupts[i]!=0x446080)CHECK(*(uint32_t *)(m.base+0x446080)==0x940018f8);
 }
 memset(m.base,0,m.size);memcpy(m.base,image,size);cheatStubTop=m.patch_off;cheats_noclip_install(&m);CHECK(!available[CHEAT_NOCLIP]);
 CHECK(updates>=warps&&stops==warps&&bodyStops==warps);
 free(image);munmap(m.base,m.size);printf("PASS: %u native noclip assertions (installed frame BL,original-update ordering,force-pose collision/gravity boundaries,speed1..50 at30/60/120Hz,fast wall/gravity rebase,camera/A/B/diagonal/deadzone,capture,pause/scene rebase,off restoration,Player-only,guards). No gameplay.\n",checks);return 0;
}
