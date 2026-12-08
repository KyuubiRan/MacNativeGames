/* Installed Player calc call veneer plus request-policy fixtures; no game entry executes. */
#include <TargetConditionals.h>
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <sys/mman.h>
#include <libkern/OSCacheControl.h>
#include "../../runtime/common/pickup_assist.h"
#include "../../runtime/runtime.h"
static uint64_t now,heldSince,autoResume;
static unsigned quickDrops;
static int settings[PICKUP_SETTING_COUNT]={1,100,50,0,0},gameInput=1,available;
uint64_t runtime_now_ns(void){return now;}
uint64_t runtime_pickup_hold_started(void){return heldSince;}
uint64_t runtime_pickup_auto_resume_time(void){return autoResume;}
void runtime_pickup_drop_committed(void){quickDrops++;autoResume=now+3000000000ULL;}
int runtime_pickup_setting(int i){return settings[i];}
int runtime_gamepad_game_input(void){return gameInput;}
void runtime_pickup_available_set(int v){available=v;}
void *runtime_hle_wrap_named(void*f,const char*n){(void)n;return f;}
static uint32_t branch(uint64_t pc,uint64_t to){int64_t d=(int64_t)(to-pc);assert(!(d&3)&&d>=-0x8000000&&d<0x8000000);return 0x14000000|((d>>2)&0x3ffffff);}
#include "../../runtime/v143/cheats_patch_v143.h"
#include "../../runtime/v143/pickup_assist_v143.h"
static unsigned checks,updates,requests,lookups;
#define CHECK(x) do{checks++;if(!(x)){fprintf(stderr,"failed line %d: %s\n",__LINE__,#x);abort();}}while(0)
static void pointer(void*b,size_t o,void*p){memcpy((char*)b+o,&p,8);}
static void word(void*b,size_t o,unsigned n){memcpy((char*)b+o,&n,4);}
static void half(void*b,size_t o,uint16_t n){memcpy((char*)b+o,&n,2);}
static void *slot,*expectedReceiver,*expectedTarget;
static unsigned char row[0x88],root[0x68],inventory[0x1cf0];static uintptr_t rootPointer,inventoryPointer;
static const char *itemCategory="Material";
static const char *ordinaryItem="Item_Material_Test";
static void *current(void*r,void*p,int a,int b){CHECK(r==expectedReceiver&&!p&&a==-1&&b==-1);return &slot;}
static void *info(void*t,const void*n){lookups++;CHECK(t==(void*)123);CHECK(n==(char*)expectedTarget+0x18);pointer(row,0x80,(void*)itemCategory);return row;}
static int capacityAllowed=1;
static int capacity(void *manager,const void *name,int quantity,void *error,int flags){
 CHECK(manager==inventory&&name&&*(const char *const *)name&&quantity==1&&!error&&flags==0);
 return capacityAllowed;
}
static unsigned promptState=2;
static void update(void*p){updates++;word(p,0x118c,promptState);}
static void request(void*r,unsigned action,void*context){CHECK(r==expectedReceiver&&action==9&&!context);CHECK(!(pickup_half(r,0x194)&0x80));requests++;half(r,0x194,pickup_half(r,0x194)|0x180);}
static void consume(void*r){half(r,0x194,pickup_half(r,0x194)&~0x180u);}
static int spawnResult;
static int spawn(uintptr_t manager,uintptr_t name,uintptr_t pose,uintptr_t context,
                 uintptr_t a4,uintptr_t a5,uintptr_t a6,uintptr_t a7,uintptr_t a8,uintptr_t a9,uintptr_t a10){
 CHECK(manager==10&&name==20&&pose==30&&context==40);
 CHECK(!(a4|a5|a6|a7|a8|a9|a10));
 return spawnResult;
}
int main(int argc,char**argv){
 const unsigned allowedCategories[]={2,5,6,7,9,10},blockedCategories[]={0,1,3,4,8,11,12,UINT32_MAX};
 for(unsigned i=0;i<sizeof allowedCategories/sizeof *allowedCategories;i++)CHECK(pickup_category_allowed(allowedCategories[i]));
 for(unsigned i=0;i<sizeof blockedCategories/sizeof *blockedCategories;i++)CHECK(!pickup_category_allowed(blockedCategories[i]));
 CHECK(argc==2);FILE*f=fopen(argv[1],"rb");CHECK(f);fseek(f,0,SEEK_END);size_t size=ftell(f);rewind(f);void*input=malloc(size);CHECK(input);CHECK(fread(input,1,size,f)==size);fclose(f);
 Module m={.file_size=0x5000000,.size=0x5004000,.text_end=0x2bb9c00,.patch_off=0x4800000};
 m.base=mmap(NULL,m.size,PROT_READ|PROT_WRITE|PROT_EXEC,MAP_PRIVATE|MAP_ANON|MAP_JIT,-1,0);CHECK(m.base!=MAP_FAILED);pthread_jit_write_protect_np(0);memcpy(m.base,input,size);
 const uint64_t callSite=0x446078,quickDropSite=0x20a7488;
 patch_pickup_assist(&m);CHECK(available);CHECK(pickup_word(m.base,callSite)!=0x9401b47f);
 CHECK(pickup_word(m.base,quickDropSite)!=0x9793c87a);
 CHECK(!memcmp(m.base+0x366d448,(char*)input+0x366d448,8)); /* the lifecycle vtable is no longer patched */
 /* Execute the actual patched BL in a tiny frame fixture, replacing its surrounding game code with an ABI prologue
    and epilogue. Substitute only the original Player interaction update after checking its real signatures. */
 word(m.base,callSite-4,0xa9bf7bfd);word(m.base,callSite+4,0xa8c17bfd);word(m.base,callSite+8,0xd65f03c0);
 word(m.base,quickDropSite-4,0xa9bf7bfd);word(m.base,quickDropSite+4,0xa8c17bfd);word(m.base,quickDropSite+8,0xd65f03c0);
 word(m.base,0x4b3274,0x58000050);word(m.base,0x4b3278,0xd61f0200);pointer(m.base,0x4b327c,(void*)update);
 sys_icache_invalidate(m.base,m.size);pthread_jit_write_protect_np(1);
 pickupCurrent=current;pickupRequest=request;pickupItemInfo=info;rootPointer=(uintptr_t)root;pointer(root,0x60,(void*)123);pickupItemRoot=&rootPointer;
 inventoryPointer=(uintptr_t)inventory;pickupInventoryRoot=&inventoryPointer;pickupCapacity=capacity;
 unsigned char player[0x1190]={0},actor[0x5b0]={0},components[0x3b0]={0},receiver[0x198]={0},target[0x5b0]={0},nextTarget[0x5b0]={0},client[0x38]={0};
 unsigned char actions[0x200]={0},action[0x50]={0};
 pointer(player,0x18,actor);pointer(actor,0x228,components);pointer(components,0x3a8,player);pointer(components,0x128,receiver);pointer(receiver,0x18,actor);word(player,0x118c,0);
 pointer(components,0x158,actions);pointer(actions,0x1f0,action);word(action,0x28,0x12);
 pointer(client,8,target);word(client,0x20,0x233);word(client,0x34,9);word(target,0x5a8,0x32);word(nextTarget,0x5a8,0x32);slot=client;
 pointer(target,0x18,(void*)ordinaryItem);pointer(nextTarget,0x18,(void*)ordinaryItem);
 expectedReceiver=receiver;expectedTarget=target;
 #define CALL() ((void(*)(void*))(m.base+callSite-4))(player)
 #define EXPECT(delta) do{unsigned before=requests,u=updates;consume(receiver);CALL();CHECK(updates==u+1);CHECK(requests==before+(delta));}while(0)
 /* Actual captured meat and natural mushroom layout: Catch9, flags0x32, components/pouch absent. */
 heldSince=1000000000;now=heldSince+99999999;EXPECT(0);now++;EXPECT(1);CHECK(updates==2);consume(receiver);
 now+=49999999;EXPECT(0);now++;EXPECT(1);
 now+=50000000;unsigned queued=requests;pickup_tick(receiver);CHECK(requests==queued); /* native same-frame request flag */
 half(receiver,0x194,0x100);CALL();CHECK(requests==queued+1); /* bit100 is not the request gate (bit80) */
 consume(receiver);slot=NULL;EXPECT(0);now+=1000000000;EXPECT(0);slot=client;pointer(client,8,nextTarget);expectedTarget=nextTarget;EXPECT(1);consume(receiver);
 heldSince=0;now+=50000000;EXPECT(0);heldSince=now;now+=99999999;EXPECT(0);now++;EXPECT(1);consume(receiver);
 /* Auto pickup requires no button/hold and continues after walking into a new eligible prompt. */
 settings[0]=0;settings[3]=1;heldSince=0;now+=50000000;EXPECT(1);consume(receiver);now+=49999999;EXPECT(0);now++;EXPECT(1);consume(receiver);
 /* Native interaction suppression must also cover automatic/held requests. Rejected attacks
    consume no repeat interval; a finished attack can collect on the next simulation update. */
 now+=50000000;word(action,0x28,0x81);EXPECT(0);
 word(action,0x28,0x11c);word(action,0x4c,0x83);EXPECT(0);
 word(action,0x4c,0x12);EXPECT(1);consume(receiver);
 word(action,0x28,0x12);now+=50000000;
 capacityAllowed=0;now+=50000000;EXPECT(0);
 capacityAllowed=1;EXPECT(1);consume(receiver); /* no repeat delay consumed by a rejected capacity check */
 slot=NULL;now+=50000000;EXPECT(0);slot=client;EXPECT(1);consume(receiver);
 /* The automatic cap includes height, applies exactly at the boundary and leaves explicit hold available. */
 float position[3]={0,1.01f,0};
 memcpy(nextTarget+0x2b4,position,sizeof position);
 settings[PICKUP_AUTO_RANGE_M]=1;
 now+=50000000;EXPECT(0);
 position[1]=1;
 memcpy(nextTarget+0x2b4,position,sizeof position);
 EXPECT(1);
 position[1]=1.01f;
 memcpy(nextTarget+0x2b4,position,sizeof position);
 settings[PICKUP_HOLD_ENABLED]=1;heldSince=now;
 now+=99999999;EXPECT(0);now++;EXPECT(1);
 settings[PICKUP_HOLD_ENABLED]=0;heldSince=0;
 settings[PICKUP_AUTO_RANGE_M]=PICKUP_AUTO_RANGE_MAX_M;
 position[1]=100.01f;
 memcpy(nextTarget+0x2b4,position,sizeof position);
 now+=50000000;EXPECT(0);
 position[1]=100;
 memcpy(nextTarget+0x2b4,position,sizeof position);
 EXPECT(1);
 settings[PICKUP_AUTO_RANGE_M]=PICKUP_AUTO_RANGE_NATIVE;
 now+=50000000;EXPECT(1);
 /* The native prompt can already be Catch while the held actors still exist. Do not queue an assisted request
    before their Put callback reaches the cooldown. Neither held list may be active; no pause is started by carrying. */
 for(unsigned count=1;count<=5;count++){
  word(inventory,0x1ad8,count);now+=10000000000ULL;EXPECT(0);CHECK(autoResume==0);
  word(inventory,0x1ad8,0);word(inventory,0x1ce8,count);now+=10000000000ULL;EXPECT(0);CHECK(autoResume==0);
  word(inventory,0x1ce8,0);EXPECT(1);
 }
 /* Held-material release pauses only auto mode. At exactly three seconds it resumes; another release extends
    the pause. With both switches on, no A hold still means no request before the automatic deadline. */
 settings[0]=1;heldSince=0;autoResume=now+3000000000ULL;
 now+=50000000;EXPECT(0);now=autoResume-1;EXPECT(0);now++;EXPECT(1);
 autoResume=now+3000000000ULL;now+=1000000000;autoResume=now+3000000000ULL;
 now=autoResume-1;EXPECT(0);now++;EXPECT(1);
 /* A new manual hold follows its own threshold and shared interval during auto's pause; letting go stops it.
    Toggling off hold does not turn the physical A state into an automatic bypass. */
 autoResume=now+3000000000ULL;heldSince=now;
 now+=99999999;EXPECT(0);now++;EXPECT(1);
 now+=49999999;EXPECT(0);now++;EXPECT(1);
 heldSince=0;now+=50000000;EXPECT(0);
 settings[0]=0;heldSince=now-1000000000ULL;now+=50000000;EXPECT(0);settings[0]=1;EXPECT(1);
 /* Auto -> manual -> auto uses a single repeat clock. The still-held A bypasses only the three-second pause,
    never the interval; automatic resumption cannot submit a second request immediately after a manual one. */
 now++;EXPECT(0);now+=49999999;EXPECT(1);
 autoResume=now+10000000;heldSince=0;now=autoResume;EXPECT(0);now+=40000000;EXPECT(1);
 autoResume=now+3000000000ULL;settings[3]=0;heldSince=now-1000000000ULL;now+=50000000;EXPECT(1);autoResume=0;settings[3]=1;settings[0]=0;heldSince=0;
 /* Captured weapon/bow/shield8, investigation10, NPC1 and carryable rock4 must not even look up item stock. */
 const unsigned excludedActions[]={8,10,1,4,0,11,64,UINT32_MAX};
 for(unsigned i=0;i<sizeof excludedActions/sizeof *excludedActions;i++){word(client,0x34,excludedActions[i]);unsigned before=lookups;now+=50000000;EXPECT(0);CHECK(lookups==before);}
 word(client,0x34,9);
 const char*blocked[]={"Weapon","Bow","Shield","Armor","KeyItem","SpecialPower","Unknown",NULL};
 for(unsigned i=0;i<sizeof blocked/sizeof *blocked;i++){itemCategory=blocked[i];now+=50000000;EXPECT(0);}
 const char*allowed[]={"Material","Food","Arrow","SpecialParts","Rupee","Grain"};
 for(unsigned i=0;i<sizeof allowed/sizeof *allowed;i++){itemCategory=allowed[i];now+=50000000;EXPECT(1);consume(receiver);}
 itemCategory="Material";word(target,0x5a8,0);word(nextTarget,0x5a8,0);now+=50000000;EXPECT(0);word(nextTarget,0x5a8,0x32);
 /* Live Large Poe: Catch9, client flags203, actor flags10, KeyItem, no PouchContent. All three exact IDs are allowed,
    while similarly named/other KeyItems and mismatched equipment categories remain manual. */
 itemCategory="KeyItem";word(client,0x20,0x203);word(nextTarget,0x5a8,0x10);
 const char *poes[]={"MinusRupee_00","MinusRupee_01","MinusRupee_02"};
 for(unsigned i=0;i<sizeof poes/sizeof *poes;i++){pointer(nextTarget,0x18,(void*)poes[i]);now+=50000000;EXPECT(1);}
 const char *notPoes[]={"MinusRupee_03","MinusRupee_001","MinusRupee_01_Bundle","Obj_DefeatHonor_00",NULL};
 for(unsigned i=0;i<sizeof notPoes/sizeof *notPoes;i++){pointer(nextTarget,0x18,(void*)notPoes[i]);now+=50000000;EXPECT(0);}
 pointer(nextTarget,0x18,(void*)poes[0]);itemCategory="Weapon";now+=50000000;EXPECT(0);
 pointer(nextTarget,0x18,(void*)ordinaryItem);itemCategory="Material";word(nextTarget,0x5a8,0x32);
 word(client,0x20,0x232);EXPECT(0);word(client,0x20,0x233);pointer(client,8,NULL);EXPECT(0);pointer(client,8,nextTarget);
 promptState=6;EXPECT(0);promptState=2;
 gameInput=0;EXPECT(0);gameInput=1;word(actor,0x5ac,0x40);EXPECT(0);word(actor,0x5ac,0);settings[3]=0;EXPECT(0);
 settings[0]=1;heldSince=now;now+=100000000;EXPECT(1);consume(receiver);
 /* Invalid/stale owners cannot submit a request, but the original update always executes. */
 for(int mode=0;mode<4;mode++){
  pointer(components,0x3a8,mode==0?NULL:player);pointer(actor,0x228,mode==1?NULL:components);pointer(receiver,0x18,mode==2?NULL:actor);pointer(player,0x18,mode==3?NULL:actor);
  now+=50000000;EXPECT(0);
 }
 pointer(player,0x18,actor);pointer(receiver,0x18,actor);pointer(actor,0x228,components);pointer(components,0x3a8,player);
 /* One initialization, then repeated simulation frames: pickups must continue without a lifecycle callback.
    Capsules use the captured flags0x30 and SpecialParts category; monster/player drops use Material. */
 settings[0]=0;settings[3]=1;heldSince=0;itemCategory="SpecialParts";word(nextTarget,0x5a8,0x30);
 for(unsigned frame=0;frame<120;frame++){now+=50000000;word(player,0x118c,0);EXPECT(1);CHECK(pickup_word(player,0x118c)==2);}
 settings[0]=1;settings[3]=0;itemCategory="Material";word(nextTarget,0x5a8,0x32);
 /* All supported timing endpoints and an ordinary manual press with the feature off retain normal input data. */
 for(int h=50;h<=300;h+=250)for(int interval=20;interval<=100;interval+=80){
  settings[1]=h;settings[2]=interval;heldSince=now+1000000000;now=heldSince+(uint64_t)h*1000000-1;EXPECT(0);now++;EXPECT(1);consume(receiver);now+=(uint64_t)interval*1000000-1;EXPECT(0);now++;EXPECT(1);consume(receiver);
 }
 settings[0]=0;settings[3]=0;now+=1000000000;EXPECT(0);CHECK(pickup_ptr(client,8)==(uintptr_t)nextTarget);
 /* The shortcut's native success bit controls the same auto pickup deadline as placing held items. */
 pickupWorldSpawn=spawn;
 int (*quickDrop)(uintptr_t,uintptr_t,uintptr_t,uintptr_t)=(void *)(m.base+quickDropSite-4);
 settings[PICKUP_AUTO_ENABLED]=1;autoResume=0;spawnResult=2;
 CHECK(quickDrop(10,20,30,40)==2);CHECK(quickDrops==0&&autoResume==0);EXPECT(1);
 spawnResult=3;now+=50000000;
 CHECK(quickDrop(10,20,30,40)==3);CHECK(quickDrops==1&&autoResume==now+3000000000ULL);EXPECT(0);
 now+=1000000000;spawnResult=1;
 CHECK(quickDrop(10,20,30,40)==1);CHECK(quickDrops==2&&autoResume==now+3000000000ULL);
 now=autoResume-1;EXPECT(0);now++;EXPECT(1);
 pthread_jit_write_protect_np(0);
 /* An original-call, native-update signature or arena mismatch leaves the game's call instruction intact. */
 for(int bad=0;bad<3;bad++){
  memset(m.base,0,m.size);memcpy(m.base,input,size);cheatStubTop=0;available=0;
  if(bad==0)word(m.base,0x4b3274,0xd503201f);
  if(bad==1)word(m.base,callSite,0xd503201f);
  if(bad==2)cheatStubTop=m.patch_off;
  patch_pickup_assist(&m);CHECK(!available);CHECK(pickup_word(m.base,callSite)==(bad==1?0xd503201f:0x9401b47f));
 }
 memset(m.base,0,m.size);memcpy(m.base,input,size);cheatStubTop=0;available=0;
 word(m.base,quickDropSite-4,0xd503201f);
 patch_pickup_assist(&m);CHECK(available);CHECK(pickup_word(m.base,quickDropSite)==0x9793c87a);
 CHECK(!cheat_hook_call(&m,0,0xd503201f,NULL,NULL,0));
 free(input);munmap(m.base,m.size);printf("PASS: %u native pickup assertions (installed Player calc BL, original update before checks on 120 successive frame fixtures, capsule/material pickup, exclusions, pending flags, timing, guards). No gameplay.\n",checks);return 0;
}
