/* Exercise the installed call veneer and real pickup callback on synthetic actor/input structures. No game runs. */
#include <TargetConditionals.h>
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <sys/mman.h>
#include <libkern/OSCacheControl.h>
#include "../../runtime/runtime.h"
#define GAME_ACTOR_NAME 0x218
static uint64_t now,heldSince;
static int settings[]={1,100,50},gameInput=1,available;
uint64_t runtime_now_ns(void){return now;}
uint64_t runtime_pickup_hold_started(void){return heldSince;}
int runtime_pickup_setting(int i){return settings[i];}
int runtime_gamepad_game_input(void){return gameInput;}
void runtime_pickup_available_set(int v){available=v;}
void *runtime_hle_wrap_named(void*f,const char*n){(void)n;return f;}
static uint32_t branch(uint64_t pc,uint64_t to){int64_t d=(int64_t)(to-pc);assert(!(d&3)&&d>=-0x8000000&&d<0x8000000);return 0x14000000|((d>>2)&0x3ffffff);}
#include "../../runtime/pickup_assist_v143.h"
extern void pickup_fixture_category(void);
extern int pickup_fixture_call(void*,unsigned,void*,void*);
static unsigned checks;
#define CHECK(x) do{checks++;if(!(x)){fprintf(stderr,"failed line %d: %s\n",__LINE__,#x);abort();}}while(0)
static void pointer(void*b,size_t o,void*p){memcpy((char*)b+o,&p,8);}
static void word(void*b,size_t o,unsigned n){memcpy((char*)b+o,&n,4);}
static void *slot,*expectedReceiver;
static void *current(void*r,void*p,int a,int b){CHECK(r==expectedReceiver&&!p&&a==-1&&b==-1);return &slot;}
int main(int argc,char**argv){
 CHECK(argc==2);FILE*f=fopen(argv[1],"rb");CHECK(f);fseek(f,0,SEEK_END);size_t size=ftell(f);rewind(f);void*input=malloc(size);CHECK(input);CHECK(fread(input,1,size,f)==size);fclose(f);
 Module m={.file_size=0x5000000,.size=0x5004000,.text_end=0x2bb9c00,.patch_off=0x4800000};
 m.base=mmap(NULL,m.size,PROT_READ|PROT_WRITE|PROT_EXEC,MAP_PRIVATE|MAP_ANON|MAP_JIT,-1,0);CHECK(m.base!=MAP_FAILED);pthread_jit_write_protect_np(0);memcpy(m.base,input,size);
 const uint64_t site=0x23fae68;const uint32_t original=0x97df44f4;
 patch_pickup_assist(&m,site,original);CHECK(available);CHECK(*(uint32_t*)(m.base+site)!=original);
 /* Isolate the patched BL while preserving a real caller's LR and the original x21 actor argument. */
 word(m.base,site-4,0xa9bf7bfd);word(m.base,site+4,0xa8c17bfd);word(m.base,site+8,0xd65f03c0);
 sys_icache_invalidate(m.base,m.size);pthread_jit_write_protect_np(1);
 pickupCurrent=current;pickupCategoryMethod=(void*)pickup_fixture_category;
 unsigned char player[0x1190]={0},actor[0x5b0]={0},components[0x3b0]={0},target[0x5b0]={0},targetComponents[0x210]={0},client[0x38]={0},nextTarget[0x5b0]={0},nextClient[0x38]={0};
 uint64_t edge=0,nativeHeld=0;unsigned category=5;int receiver;
 pointer(player,0x38,&edge);pointer(player,0x48,&nativeHeld);pointer(actor,0x228,components);pointer(components,0x128,&receiver);expectedReceiver=&receiver;
 pointer(target,0x228,targetComponents);pointer(targetComponents,0x208,&category);pointer(client,8,target);word(client,0x20,1);word(client,0x34,7);word(player,0x118c,2);slot=client;
 #define CALL() pickup_fixture_call(player,4,actor,m.base+site-4)
 heldSince=1000000000;now=heldSince+99999999;CHECK(!CALL());now++;CHECK(CALL()); /* DoAction7 != pickup-state2; nativeHeld remains0. */
 now+=20000000;CHECK(!CALL());now+=30000000;CHECK(CALL());
 slot=NULL;now+=50000000;CHECK(!CALL());now+=1000000000;CHECK(!CALL());
 pointer(nextTarget,0x228,targetComponents);pointer(nextClient,8,nextTarget);word(nextClient,0x20,1);word(nextClient,0x34,7);
 slot=nextClient;CHECK(CALL());slot=client; /* walk to a different object/client without releasing A */
 heldSince=0;now+=50000000;CHECK(!CALL());heldSince=now;now+=99999999;CHECK(!CALL());now++;CHECK(CALL());
 const unsigned allowedCategories[]={2,5,6,7,9,10},blockedCategories[]={0,1,3,4,8,11,12,UINT32_MAX};
 for(unsigned i=0;i<sizeof allowedCategories/sizeof *allowedCategories;i++){category=allowedCategories[i];now+=50000000;CHECK(CALL());}
 for(unsigned i=0;i<sizeof blockedCategories/sizeof *blockedCategories;i++){category=blockedCategories[i];now+=50000000;CHECK(!CALL());}
 category=5;settings[0]=0;CHECK(!CALL());settings[0]=1;gameInput=0;CHECK(!CALL());gameInput=1;
 word(actor,0x5ac,0x40);CHECK(!CALL());word(actor,0x5ac,0);word(player,0x118c,11);CHECK(!CALL());word(player,0x118c,2);
 word(client,0x20,0);CHECK(!CALL());word(client,0x20,1);pointer(client,8,NULL);CHECK(!CALL());pointer(client,8,target);
 /* Loose arrows follow the native non-pouch flag path; unrelated flagged objects stay blocked. */
 pointer(targetComponents,0x208,NULL);pointer(target,GAME_ACTOR_NAME,"Obj_ArrowNormal_A_01");word(target,0x5a8,0x10);word(client,0x34,9);CHECK(CALL());
 now+=50000000;pointer(target,GAME_ACTOR_NAME,"Weapon_Sword_168");CHECK(!CALL());pointer(target,GAME_ACTOR_NAME,"Obj_ArrowNormal_A_01");word(target,0x5a8,0);CHECK(!CALL());
 pointer(targetComponents,0x208,&category);word(client,0x34,7);
 /* The original manual A edge always forwards, including menus, equipment and a disabled toggle. Other keys do too. */
 settings[0]=0;heldSince=0;word(actor,0x5ac,0x40);category=0;edge=1ull<<4;CHECK(CALL());edge=1ull<<3;CHECK(pickup_fixture_call(player,3,actor,m.base+site-4));CHECK(!CALL());edge=0;
 /* Range endpoints: 50/300ms hold and 20/100ms interval, measured from the continuous hold and last successful pickup. */
 settings[0]=1;word(actor,0x5ac,0);category=5;
 for(int h=50;h<=300;h+=250)for(int interval=20;interval<=100;interval+=80){
  settings[1]=h;settings[2]=interval;heldSince=now+1000000000;now=heldSince+(uint64_t)h*1000000-1;CHECK(!CALL());now++;CHECK(CALL());now+=(uint64_t)interval*1000000-1;CHECK(!CALL());now++;CHECK(CALL());
 }
 pthread_jit_write_protect_np(0);memset(m.base,0,m.size);memcpy(m.base,input,size);available=0;word(m.base,site,0xd503201f);patch_pickup_assist(&m,site,original);CHECK(!available&&*(uint32_t*)(m.base+site)==0xd503201f);
 memcpy(m.base,input,size);available=0;word(m.base,0x1bcc238,0xd503201f);patch_pickup_assist(&m,site,original);CHECK(!available&&*(uint32_t*)(m.base+site)==original);
 memcpy(m.base,input,size);available=0;word(m.base,0x5000000-128,0xd503201f);patch_pickup_assist(&m,site,original);CHECK(!available&&*(uint32_t*)(m.base+site)==original);
 free(input);munmap(m.base,m.size);printf("PASS: %u native pickup assertions (real veneer, continuous A across targets, categories/arrows, pause/capture/release, timing bounds, original manual edges, instruction guards). No gameplay.\n",checks);return 0;
}
