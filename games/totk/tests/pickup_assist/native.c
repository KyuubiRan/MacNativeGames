/* Real virtual dispatch plus native request-policy fixtures; cases mirror captured1.4.3 actors with no PouchContent. */
#include <TargetConditionals.h>
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <sys/mman.h>
#include <libkern/OSCacheControl.h>
#include "../../runtime/runtime.h"
static uint64_t now,heldSince;
static int settings[]={1,100,50,0},gameInput=1,available;
uint64_t runtime_now_ns(void){return now;}
uint64_t runtime_pickup_hold_started(void){return heldSince;}
int runtime_pickup_setting(int i){return settings[i];}
int runtime_gamepad_game_input(void){return gameInput;}
void runtime_pickup_available_set(int v){available=v;}
void *runtime_hle_wrap_named(void*f,const char*n){(void)n;return f;}
static uint32_t branch(uint64_t pc,uint64_t to){int64_t d=(int64_t)(to-pc);assert(!(d&3)&&d>=-0x8000000&&d<0x8000000);return 0x14000000|((d>>2)&0x3ffffff);}
#include "../../runtime/cheats_patch_v143.h"
#include "../../runtime/pickup_assist_v143.h"
static unsigned checks,prepares,requests,lookups;
#define CHECK(x) do{checks++;if(!(x)){fprintf(stderr,"failed line %d: %s\n",__LINE__,#x);abort();}}while(0)
static void pointer(void*b,size_t o,void*p){memcpy((char*)b+o,&p,8);}
static void word(void*b,size_t o,unsigned n){memcpy((char*)b+o,&n,4);}
static void half(void*b,size_t o,uint16_t n){memcpy((char*)b+o,&n,2);}
static void *slot,*expectedReceiver,*expectedTarget;
static unsigned char row[0x88],root[0x68];static uintptr_t rootPointer;
static const char *itemCategory="Material";
static void *current(void*r,void*p,int a,int b){CHECK(r==expectedReceiver&&!p&&a==-1&&b==-1);return &slot;}
static void *info(void*t,const void*n){lookups++;CHECK(t==(void*)123);CHECK(n==(char*)expectedTarget+0x18);pointer(row,0x80,(void*)itemCategory);return row;}
static void prepare(void*r){prepares++;half(r,0x194,pickup_half(r,0x194)&~0x2f8u);}
static void request(void*r,unsigned action,void*context){CHECK(r==expectedReceiver&&action==9&&!context);CHECK(!(pickup_half(r,0x194)&0x80));requests++;half(r,0x194,pickup_half(r,0x194)|0x180);}
static void consume(void*r){half(r,0x194,pickup_half(r,0x194)&~0x180u);}
int main(int argc,char**argv){
 CHECK(argc==2);FILE*f=fopen(argv[1],"rb");CHECK(f);fseek(f,0,SEEK_END);size_t size=ftell(f);rewind(f);void*input=malloc(size);CHECK(input);CHECK(fread(input,1,size,f)==size);fclose(f);
 Module m={.file_size=0x5000000,.size=0x5004000,.text_end=0x2bb9c00,.patch_off=0x4800000};
 m.base=mmap(NULL,m.size,PROT_READ|PROT_WRITE|PROT_EXEC,MAP_PRIVATE|MAP_ANON|MAP_JIT,-1,0);CHECK(m.base!=MAP_FAILED);pthread_jit_write_protect_np(0);memcpy(m.base,input,size);
 const uint64_t pointerSlot=0x366d448;void*original=m.base+0x1b26550;pointer(m.base,pointerSlot,original); /* loader applies this relocation before native patches */
 patch_pickup_assist(&m);CHECK(available);CHECK(pickup_ptr(m.base,pointerSlot)!=(uintptr_t)original);
 /* Substitute only the unmodified native method's body after verifying all real signatures; replay the installed
    Player-only virtual dispatcher, host callback and request policy. No whole-game function executes. */
 word(m.base,0x1b26550,0x58000050);word(m.base,0x1b26554,0xd61f0200);pointer(m.base,0x1b26558,(void*)prepare);
 sys_icache_invalidate(m.base,m.size);pthread_jit_write_protect_np(1);
 pickupCurrent=current;pickupRequest=request;pickupItemInfo=info;rootPointer=(uintptr_t)root;pointer(root,0x60,(void*)123);pickupItemRoot=&rootPointer;
 unsigned char player[0x1190]={0},actor[0x5b0]={0},components[0x3b0]={0},receiver[0x198]={0},target[0x5b0]={0},nextTarget[0x5b0]={0},client[0x38]={0};
 pointer(actor,0x228,components);pointer(components,0x3a8,player);pointer(components,0x128,receiver);pointer(receiver,0x18,actor);word(player,0x118c,2);
 pointer(client,8,target);word(client,0x20,0x233);word(client,0x34,9);word(target,0x5a8,0x32);word(nextTarget,0x5a8,0x32);slot=client;
 expectedReceiver=receiver;expectedTarget=target;
 #define CALL() ((void(*)(void*))(uintptr_t)pickup_ptr(m.base,pointerSlot))(receiver)
 #define EXPECT(delta) do{unsigned before=requests;CALL();CHECK(requests==before+(delta));}while(0)
 /* Actual captured meat and natural mushroom layout: Catch9, flags0x32, components/pouch absent. */
 heldSince=1000000000;now=heldSince+99999999;EXPECT(0);now++;EXPECT(1);CHECK(prepares==2);consume(receiver);
 now+=49999999;EXPECT(0);now++;EXPECT(1);
 now+=50000000;unsigned queued=requests;pickup_tick(receiver);CHECK(requests==queued); /* native same-frame request flag */
 half(receiver,0x194,0x100);EXPECT(1); /* position-valid bit100 is not the native request gate (bit80) */
 consume(receiver);slot=NULL;EXPECT(0);now+=1000000000;EXPECT(0);slot=client;pointer(client,8,nextTarget);expectedTarget=nextTarget;EXPECT(1);consume(receiver);
 heldSince=0;now+=50000000;EXPECT(0);heldSince=now;now+=99999999;EXPECT(0);now++;EXPECT(1);consume(receiver);
 /* Auto pickup requires no button/hold and continues after walking into a new eligible prompt. */
 settings[0]=0;settings[3]=1;heldSince=0;now+=50000000;EXPECT(1);consume(receiver);now+=49999999;EXPECT(0);now++;EXPECT(1);consume(receiver);
 slot=NULL;now+=50000000;EXPECT(0);slot=client;EXPECT(1);consume(receiver);
 /* Captured weapon/bow/shield8, investigation10, NPC1 and carryable rock4 must not even look up item stock. */
 const unsigned excludedActions[]={8,10,1,4,0,11,64,UINT32_MAX};
 for(unsigned i=0;i<sizeof excludedActions/sizeof *excludedActions;i++){word(client,0x34,excludedActions[i]);unsigned before=lookups;now+=50000000;EXPECT(0);CHECK(lookups==before);}
 word(client,0x34,9);
 const char*blocked[]={"Weapon","Bow","Shield","Armor","KeyItem","SpecialPower","Unknown",NULL};
 for(unsigned i=0;i<sizeof blocked/sizeof *blocked;i++){itemCategory=blocked[i];now+=50000000;EXPECT(0);}
 const char*allowed[]={"Material","Food","Arrow","SpecialParts","Rupee","Grain"};
 for(unsigned i=0;i<sizeof allowed/sizeof *allowed;i++){itemCategory=allowed[i];now+=50000000;EXPECT(1);consume(receiver);}
 itemCategory="Material";word(target,0x5a8,0);word(nextTarget,0x5a8,0);now+=50000000;EXPECT(0);word(nextTarget,0x5a8,0x32);
 word(client,0x20,0x232);EXPECT(0);word(client,0x20,0x233);pointer(client,8,NULL);EXPECT(0);pointer(client,8,nextTarget);
 word(player,0x118c,6);EXPECT(0);word(player,0x118c,2);
 gameInput=0;EXPECT(0);gameInput=1;word(actor,0x5ac,0x40);EXPECT(0);word(actor,0x5ac,0);settings[3]=0;EXPECT(0);
 settings[0]=1;heldSince=now;now+=100000000;EXPECT(1);consume(receiver);
 /* The native vtable dispatcher goes directly to original prepare for non-Player/null-owner/null-components. */
 for(int mode=0;mode<3;mode++){
  pointer(components,0x3a8,mode==0?NULL:player);pointer(actor,0x228,mode==1?NULL:components);pointer(receiver,0x18,mode==2?NULL:actor);
  unsigned p=prepares;now+=50000000;EXPECT(0);CHECK(prepares==p+1);
 }
 pointer(receiver,0x18,actor);pointer(actor,0x228,components);pointer(components,0x3a8,player);
 /* All supported timing endpoints and an ordinary manual press with the feature off retain normal input data. */
 for(int h=50;h<=300;h+=250)for(int interval=20;interval<=100;interval+=80){
  settings[1]=h;settings[2]=interval;heldSince=now+1000000000;now=heldSince+(uint64_t)h*1000000-1;EXPECT(0);now++;EXPECT(1);consume(receiver);now+=(uint64_t)interval*1000000-1;EXPECT(0);now++;EXPECT(1);consume(receiver);
 }
 settings[0]=0;settings[3]=0;now+=1000000000;EXPECT(0);CHECK(pickup_ptr(client,8)==(uintptr_t)nextTarget);
 pthread_jit_write_protect_np(0);
 /* An instruction, pointer relocation or occupied arena mismatch leaves both the vtable and original text intact. */
 for(int bad=0;bad<3;bad++){
  memset(m.base,0,m.size);memcpy(m.base,input,size);pointer(m.base,pointerSlot,original);cheatStubTop=0;available=0;
  if(bad==0)word(m.base,0x1b26550,0xd503201f);
  if(bad==1)pointer(m.base,pointerSlot,NULL);
  if(bad==2)cheatStubTop=m.patch_off;
  patch_pickup_assist(&m);CHECK(!available);CHECK(pickup_ptr(m.base,pointerSlot)==(bad==1?0:(uintptr_t)original));
 }
 CHECK(!cheat_hook_call(&m,0,0xd503201f,NULL,NULL,0));
 free(input);munmap(m.base,m.size);printf("PASS: %u native pickup assertions (real per-frame virtual dispatch, captured pouch-less meat/mushrooms, hold/auto across targets, all equipment/investigation/NPC/carry exclusions, native requests/pending flags, timing, guards). No gameplay.\n",checks);return 0;
}
