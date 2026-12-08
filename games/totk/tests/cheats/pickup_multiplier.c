/* Native ARM64 world-pickup call/credit/capacity fixtures. No game entry or filesystem/save services run. */
#include <TargetConditionals.h>
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <stdatomic.h>
#include <sys/mman.h>
#include <libkern/OSCacheControl.h>
#include "runtime.h"
#include "common/cheats.h"
static _Atomic int values[CHEAT_COUNT],available[CHEAT_COUNT];
int runtime_cheat_available(int k){return available[k];}
void runtime_cheat_available_set(int k,int on){available[k]=!!on;}
int runtime_cheat_value(int k){return available[k]?values[k]:0;}
int runtime_cheat_enabled(int k){return runtime_cheat_value(k)!=0;}
void runtime_cheat_set(int k,int v){values[k]=v;}
const _Atomic int *runtime_cheat_switch(int k){return &values[k];}
void *runtime_hle_wrap_named(void *p,const char *n){(void)n;return p;}
static uint32_t branch(uint64_t pc,uint64_t to){int64_t d=(int64_t)(to-pc);assert(!(d&3)&&d>=-0x8000000&&d<0x8000000);return 0x14000000|((d>>2)&0x3ffffff);}
#include "v143/cheats_patch_v143.h"
#include "v143/cheats_stack_limit_v143.h"
#include "v143/cheats_pickup_multiplier_v143.h"
#include "v143/cheats_pickup_full_v143.h"
extern int pickup_multiplier_call(void *,void *,uintptr_t,uintptr_t,uintptr_t);
extern int pickup_multiplier_cap(void *,int,int,int);
extern int pickup_multiplier_bundle_call(void *,void *,const void *,int,const uint64_t *);
extern int pickup_full_query(void *,void *,const void *,int,int *,int);
static unsigned checks,pushes,credits,notifications,capChecks;
#define CHECK(x) do{checks++;if(!(x)){fprintf(stderr,"failed line %d: %s\n",__LINE__,#x);abort();}}while(0)
static Module module;
static uint8_t root[0x68],row[0x88],actor[0x30],component[0x40];
static uintptr_t rootPointer;
static int stock,lastQuantity,highCap,freeSlot=1,kind,bundleCount=5,nest,fullGate,admissionError=-1;
static uintptr_t seen[4];
static const char *actorName="Item_Mushroom_A",*rowCategory="Material";
static const char *bundleName="MinusRupee_00";
static const void *capacityName;
static const uint64_t stackFields[]={0x0123456789abcdefULL,0x55555555ffffffffULL,0x66666666fffffffeULL,
 0x77777777fffffffdULL,0x88888888fffffffcULL,0x99999999fffffffbULL,0x123456789abcdef0ULL,0xaabbccddeeff0001ULL};
static void pointer(void *p,size_t off,const void *v){uintptr_t q=(uintptr_t)v;memcpy((uint8_t *)p+off,&q,8);}
static void word(uint64_t at,uint32_t v){memcpy(module.base+at,&v,4);}
static void target(uint64_t at,void *fn){word(at,0x58000050);word(at+4,0xd61f0200);pointer(module.base,at+8,fn);}
static void stop(uint64_t at){word(at,0xf94023fe);word(at+4,0xd65f03c0);} /* ldr x30,[sp,#64];ret */
static void *native_info(void *table,const void *name){CHECK(table==(void *)0x1234);CHECK(name==actor+0x18);return row;}
static int native_capacity(void *manager,const void *name,int quantity,void *error,int flags){
 CHECK(manager==(void *)0x9876&&name==capacityName&&(flags==0||flags==1));CHECK(quantity>0);capChecks++;
 int result=admissionError<0&&freeSlot?pickup_multiplier_cap(module.base+0x20ae914,stock,flags?quantity:1,highCap):0;
 if(error)*(int *)error=result?-1:admissionError>=0?admissionError:freeSlot?1:4;
 return result;
}
static int native_delta(void *data,int quantity,void *entry,uint32_t field){
 CHECK(data==(void *)0x4567&&entry==(void *)0x5678&&field==0x22344481);credits++;lastQuantity=quantity;
 seen[0]=(uintptr_t)data;seen[1]=(uintptr_t)quantity;seen[2]=(uintptr_t)entry;seen[3]=field;stock+=quantity;return 37;
}
static int native_write(void *data,int quantity,void *entry,uint32_t field){
 CHECK(data==(void *)0x4567&&entry==(void *)0x5678&&field==0x22344481);credits++;lastQuantity=quantity;
 seen[0]=(uintptr_t)data;seen[1]=(uintptr_t)quantity;seen[2]=(uintptr_t)entry;seen[3]=field;stock=quantity;return 37;
}
static int native_read(void *data,int *out,void *entry,uint32_t field){
 CHECK(data==(void *)0x4567&&entry==(void *)0x5678&&field==0x22344481);*out=stock;return 1;
}
static int native_bundle(void *manager,const void *name,const void *metadata,uint64_t category,int quantity,int flags,
 uint64_t reason,int extra,uint64_t a,uint64_t b,uint64_t c,uint64_t d,uint64_t e,uint64_t f,uint64_t g,uint64_t h){
 CHECK(manager==(void *)0x9876&&name==&bundleName&&metadata==(void *)0x3456&&category==8&&flags==1&&reason==0&&extra==0);
 const uint64_t got[]={a,b,c,d,e,f,g,h};CHECK(!memcmp(got,stackFields,sizeof got));
 /* The native generic Add's write veneer is tested separately. Compose its real callback with the world
    bundle and native capacity here, preserving the positive request and all eight native stack slots. */
 uint8_t frame[0x110]={0};memcpy(frame+0x108,&stock,4);memcpy(frame+0x9c,&quantity,4);
 cheat_stack_existing((void *)0x4567,0,(void *)0x5678,0x22344481,frame,highCap?999999:999);
 lastQuantity=quantity;
 return 53;
}
static int native_push(void *c,int a,int b,int d){
 CHECK(c==component);CHECK((a==0&&b==1&&d==0)||(a==0&&b==0&&d==0)||(a==1&&b==0&&d==0));pushes++;
 if(fullGate&&!a){int reason=-1;if(!pickup_full_query(module.base+0x427eb8,(void *)0x9876,actor+0x18,1,&reason,0))return 0;CHECK(reason==-1);}
 int result=0;
 if(nest){
  /* Nested excluded world target clears its own context, then restores the enclosing ordinary-item context. */
  nest=0;const char *saved=rowCategory;rowCategory="KeyItem";pointer(row,0x80,rowCategory);
  CHECK(pickup_multiplier_call(module.base+0x42b7fc,component,0,0,0)==221);rowCategory=saved;pointer(row,0x80,rowCategory);
 }
 if(kind==8){capacityName=&bundleName;result=pickup_multiplier_bundle_call(module.base+0x209dcfc,(void *)0x9876,&bundleName,bundleCount,stackFields);capacityName=actor+0x18;}
 else {
  static const uint64_t sites[]={0x209e708,0x209e11c,0x209e818,0x209e230,0x209e630,0x209edb4,0x209f068,0x209eadc};
  result=pickup_multiplier_call(module.base+sites[kind],(void *)0x4567,1,(uintptr_t)0x5678,0x22344481);
 }
 CHECK(result==(kind==8?53:37));notifications++;return 221;
}
static void setup_rows(const char *category,const char *name){
 rowCategory=category;actorName=name;pointer(row,0x80,category);pointer(actor,0x18,name);
 capacityName=actor+0x18;
 pointer(component,0x18,actor);pointer(component,0x38,(void *)0x9876);pointer(root,0x60,(void *)0x1234);
 rootPointer=(uintptr_t)root;pickupMultiplierRoot=&rootPointer;
}
static void reset_image(const void *input,size_t bytes){
 memset(module.base,0,module.size);memcpy(module.base,input,bytes);cheatStubTop=0;
 runtime_cheat_available_set(CHEAT_PICKUP_MULTIPLIER,0);cheats_pickup_multiplier_install(&module);
}
int main(int argc,char **argv){
 CHECK(argc==2);FILE *file=fopen(argv[1],"rb");CHECK(file);fseek(file,0,SEEK_END);size_t bytes=ftell(file);rewind(file);
 void *input=malloc(bytes);CHECK(input&&fread(input,1,bytes,file)==bytes);fclose(file);
 module=(Module){.name="offline-pickup-multiplier",.file_size=0x5000000,.size=0x5004000,.text_end=0x2bb9c00,.patch_off=0x4800000};
 CHECK(bytes<module.patch_off);module.base=mmap(NULL,module.size,PROT_READ|PROT_WRITE|PROT_EXEC,MAP_PRIVATE|MAP_ANON|MAP_JIT,-1,0);CHECK(module.base!=MAP_FAILED);
 pthread_jit_write_protect_np(0);reset_image(input,bytes);CHECK(runtime_cheat_available(CHEAT_PICKUP_MULTIPLIER));
 cheats_stack_limit_install(&module);CHECK(runtime_cheat_available(CHEAT_STACK_LIMIT));
 cheats_pickup_full_install(&module);CHECK(runtime_cheat_available(CHEAT_PICKUP_FULL));
 /* The original event-only push stays untouched. Installed world calls, direct credit calls and bundle prefix run. */
 CHECK(*(uint32_t *)(module.base+0x25602c0)==0x97d9de89);
 static const uint64_t stops[]={0x42b80c,0x1bd84e0,0x25602c4,0x209e70c,0x209e120,0x209e81c,0x209e234,
 0x209e634,0x209edb8,0x209f06c,0x209eae0,0x209dd00};
 for(unsigned i=0;i<sizeof stops/sizeof *stops;i++)stop(stops[i]);
 /* Keep the real Player capacity-result TBZ and supply isolated native success/failure returns. */
 word(0x427ec0,0x52800020);stop(0x427ec4);word(0x427f30,0x52800000);stop(0x427f34);
 const uint64_t fullStops[]={0x1b2770c,0x1bd7d3c,0x1bd81ec,0x1bd83bc,0x1bda17c};
 for(unsigned i=0;i<sizeof fullStops/sizeof *fullStops;i++)stop(fullStops[i]);
 target(0x1bd7ce4,(void *)native_push);target(0x2a9f6f8,(void *)native_delta);target(0x16fdcc,(void *)native_write);target(0x20986b0,(void *)native_bundle);
 /* Stop the real capacity B.GE in its success/failure arms. No policy arithmetic is copied into the mock. */
 word(0x20ae950,0x52800020);word(0x20ae954,0xd65f03c0);word(0x20aec50,0x52800000);word(0x20aec54,0xd65f03c0);
 pickupMultiplierCapacity=native_capacity;pickupMultiplierInfo=native_info;pickupMultiplierRead=native_read;
 sys_icache_invalidate(module.base,module.size);pthread_jit_write_protect_np(1);
 const char *categories[]={"Material","SpecialParts","Arrow","KeyItem"};
 const char *names[]={"Item_Mushroom_A","SpObj_Cart_Capsule_A_01","NormalArrow","MinusRupee_00"};
 for(unsigned level=0;level<=5;level++)for(kind=0;kind<8;kind++){
  setup_rows(categories[kind/2],names[kind/2]);runtime_cheat_set(CHEAT_PICKUP_MULTIPLIER,(int)level);highCap=kind/2==3;
  for(unsigned autoPath=0;autoPath<2;autoPath++){
   stock=(kind&1)?0:5;int before=stock;unsigned notificationsBefore=notifications;
   CHECK(pickup_multiplier_call(module.base+(autoPath?0x1bd84cc:0x42b7fc),component,0,0,0)==221);
   CHECK(lastQuantity==(1<<level));CHECK(stock==((kind&1)?1<<level:before+(1<<level)));CHECK(notifications==notificationsBefore+1);
   CHECK(!pickupMultiplierScope.level);
  }
 }
 /* Natural plants and monster drops share the native Material credit; exact IDs are resolved by the RSDB row. */
 const char *materials[]={"Item_Mushroom_A","Item_Fruit_A","Item_Meat_01","Item_Enemy_77","BombFruit","Item_Ore_A"};
 kind=0;highCap=0;runtime_cheat_set(CHEAT_PICKUP_MULTIPLIER,5);
 for(unsigned i=0;i<sizeof materials/sizeof *materials;i++){
  setup_rows("Material",materials[i]);stock=998;CHECK(pickup_multiplier_call(module.base+0x42b7fc,component,0,0,0)==221);CHECK(stock==999&&lastQuantity==1);
  stock=980;CHECK(pickup_multiplier_call(module.base+0x42b7fc,component,0,0,0)==221);CHECK(stock==999&&lastQuantity==19);
 }
 /* Bundles preserve all native metadata slots and their original 5/20/3 quantities before the multiplier. */
 kind=8;const char *bundleNames[]={"MinusRupee_01","MinusRupee_02","SpObj_Cart_Capsule_A_01_Bundle_A"};
 const int bundleCounts[]={5,20,3};
 for(unsigned i=0;i<3;i++)for(unsigned level=0;level<=5;level++){
  setup_rows(i<2?"KeyItem":"SpecialParts",bundleNames[i]);highCap=i<2;bundleCount=bundleCounts[i];stock=0;
  runtime_cheat_set(CHEAT_PICKUP_MULTIPLIER,(int)level);CHECK(pickup_multiplier_call(module.base+0x42b7fc,component,0,0,0)==221);
  CHECK(lastQuantity==bundleCount*(1<<level)&&stock==lastQuantity);
 }
 setup_rows("KeyItem","MinusRupee_02");highCap=1;bundleCount=20;stock=999990;runtime_cheat_set(CHEAT_PICKUP_MULTIPLIER,5);
 CHECK(pickup_multiplier_call(module.base+0x42b7fc,component,0,0,0)==221);CHECK(stock==999999&&lastQuantity==9);
 /* Unknown, equipment, quest, food and currency rows remain untouched; an exact Poe ID alone is insufficient. */
 const char *excluded[]={"Weapon","Bow","Shield","Armor","Food","KeyItem","Rupee","Grain","SpecialPower","Unknown"};kind=0;highCap=0;
 for(unsigned i=0;i<sizeof excluded/sizeof *excluded;i++){
  setup_rows(excluded[i],"MinusRupee_00x");stock=7;CHECK(pickup_multiplier_call(module.base+0x42b7fc,component,0,0,0)==221);CHECK(stock==8&&lastQuantity==1);
 }
 setup_rows("Weapon","MinusRupee_00");stock=7;CHECK(pickup_multiplier_call(module.base+0x42b7fc,component,0,0,0)==221);CHECK(stock==8);
 setup_rows("Material","Item_Fruit_A");stock=7;
 CHECK(pickup_multiplier_call(module.base+0x25602b4,component,0,0,0)==221);CHECK(stock==8&&lastQuantity==1); /* real unhooked event call */
 unsigned capBefore=capChecks;
 CHECK(pickup_multiplier_call(module.base+0x209e708,(void *)0x4567,1,0x5678,0x22344481)==37);CHECK(stock==9&&capChecks==capBefore); /* no scope: reward/shop/etc */
 pickupMultiplierScope=(PickupMultiplierScope){(void *)0x9876,actor+0x18,5};
 CHECK(pickup_multiplier_quantity(-1)==-1);CHECK(pickup_multiplier_quantity(0)==0);CHECK(pickup_multiplier_quantity(2147483647)==2147483647);
 stock=0;CHECK(pickup_multiplier_quantity(999999)==999);highCap=1;CHECK(pickup_multiplier_quantity(999999)==999999);
 highCap=0;freeSlot=0;CHECK(pickup_multiplier_quantity(1)==1);freeSlot=1;pickupMultiplierScope=(PickupMultiplierScope){0};
 /* Nested excluded pickup must not inherit the outer scope or destroy it on return. */
 stock=0;kind=0;nest=1;CHECK(pickup_multiplier_call(module.base+0x42b7fc,component,0,0,0)==221);CHECK(stock==33&&!pickupMultiplierScope.level);
 runtime_cheat_set(CHEAT_PICKUP_MULTIPLIER,0);stock=0;CHECK(pickup_multiplier_call(module.base+0x42b7fc,component,0,0,0)==221);CHECK(stock==1);
 /* At a full stack, native admission succeeds only with the separate toggle. The actual credit callback
    receives zero, while the original world acquisition still completes once and discards the actor. */
 kind=0;highCap=0;fullGate=1;
 const uint64_t fullSites[]={0x427eb8,0x1b27708,0x1bd7d38,0x1bd81e8,0x1bd83b8,0x1bda178};
 for(unsigned site=0;site<sizeof fullSites/sizeof *fullSites;site++)for(unsigned enabled=0;enabled<2;enabled++){
  setup_rows("Material","Item_Mushroom_A");stock=999;runtime_cheat_set(CHEAT_PICKUP_FULL,enabled);int reason=123;
  CHECK(pickup_full_query(module.base+fullSites[site],(void *)0x9876,actor+0x18,1,&reason,0)==(int)enabled);
  CHECK(reason==(enabled?-1:1)&&stock==999);
 }
 for(unsigned enabled=0;enabled<2;enabled++)for(unsigned level=0;level<=5;level++){
  setup_rows("Material","Item_Enemy_77");stock=999;runtime_cheat_set(CHEAT_PICKUP_FULL,enabled);runtime_cheat_set(CHEAT_PICKUP_MULTIPLIER,level);
  unsigned notices=notifications;
  CHECK(pickup_multiplier_call(module.base+0x42b7fc,component,0,0,0)==(enabled?221:0));CHECK(stock==999);
  CHECK(notifications==notices+enabled);if(enabled)CHECK(lastQuantity==0);
 }
 runtime_cheat_set(CHEAT_PICKUP_FULL,1);runtime_cheat_set(CHEAT_PICKUP_MULTIPLIER,0);
 for(unsigned i=0;i<8;i++){
  const char *cats[]={"Material","Arrow","SpecialParts","KeyItem","Weapon","Shield","Food","KeyItem"};
  setup_rows(cats[i],i==3?"MinusRupee_00":i==7?"MinusRupee_00x":"Item_Mushroom_A");highCap=i==3;stock=highCap?999999:999;
  int reason=123;CHECK(pickup_full_query(module.base+0x427eb8,(void *)0x9876,actor+0x18,1,&reason,0)==(int)(i<4));CHECK(reason==(i<4?-1:1));
 }
 setup_rows("Material","Item_Fruit_A");highCap=0;stock=999;
 const int blocked[]={0,2,3,4,5,7,8};
 for(unsigned i=0;i<sizeof blocked/sizeof *blocked;i++){
  admissionError=blocked[i];int reason=123;
  CHECK(!pickup_full_query(module.base+0x427eb8,(void *)0x9876,actor+0x18,1,&reason,0)&&reason==admissionError);
 }
 admissionError=-1;fullGate=0;runtime_cheat_set(CHEAT_PICKUP_FULL,0);
 /* Compose all three settings with the installed widened native capacity block. Cover a saturated bundle,
    native higher Poe limits, INT32_MAX and old saves still above a newly lowered/off ceiling. */
 const int limits[]={999,9999,99999,INT32_MAX};
 const char *joinedCategories[]={"Material","Arrow","SpecialParts","KeyItem"};
 const char *joinedNames[]={"Item_Fruit_A","NormalArrow","SpObj_Cart_Capsule_A_01","MinusRupee_02"};
 for(unsigned limit=0;limit<4;limit++)for(unsigned full=0;full<2;full++)for(unsigned multiplier=0;multiplier<6;multiplier++)for(unsigned type=0;type<4;type++)for(unsigned edge=0;edge<3;edge++){
  kind=type==0?0:type==1?4:type==2?2:8;highCap=type==3;bundleCount=20;fullGate=1;
  runtime_cheat_set(CHEAT_STACK_LIMIT,limit);runtime_cheat_set(CHEAT_PICKUP_FULL,full);runtime_cheat_set(CHEAT_PICKUP_MULTIPLIER,multiplier);
  setup_rows(joinedCategories[type],joinedNames[type]);bundleName="MinusRupee_00";
  int cap=highCap&&limits[limit]<999999?999999:limits[limit];stock=edge==0?cap-1:edge==1?cap:INT32_MAX;
  int before=stock,accepted=before<cap||full;unsigned notices=notifications;
  CHECK(pickup_multiplier_call(module.base+0x42b7fc,component,0,0,0)==(accepted?221:0));
  if(stock!=(before<cap?cap:before))fprintf(stderr,"matrix limit=%u full=%u multiplier=%u type=%u edge=%u before=%d cap=%d got=%d request=%d\n",limit,full,multiplier,type,edge,before,cap,stock,lastQuantity);
  CHECK(stock==(before<cap?cap:before));CHECK(notifications==notices+(unsigned)accepted);
  CHECK(!pickupMultiplierScope.manager&&!pickupMultiplierScope.name);
 }
 fullGate=0;runtime_cheat_set(CHEAT_PICKUP_FULL,0);runtime_cheat_set(CHEAT_STACK_LIMIT,0);
 /* Event-only actor grants never inherit the world multiplier; enabled stack ceilings and S32 overflow
    protection still apply at the four selected native credit instructions, including old over-cap saves. */
 for(unsigned limit=0;limit<4;limit++)for(unsigned edge=0;edge<3;edge++){
  kind=0;highCap=0;runtime_cheat_set(CHEAT_STACK_LIMIT,limit);runtime_cheat_set(CHEAT_PICKUP_MULTIPLIER,5);
  setup_rows("Material","Item_Fruit_A");stock=edge==0?10:edge==1?limits[limit]:INT32_MAX;int before=stock;
  CHECK(pickup_multiplier_call(module.base+0x25602b4,component,1,0,0)==221);
  CHECK(lastQuantity==(before==INT32_MAX||(limit&&before>=limits[limit])?0:1));CHECK(stock==before+lastQuantity);
 }
 runtime_cheat_set(CHEAT_STACK_LIMIT,0);
 pthread_jit_write_protect_np(0);
 /* Coupled guards must reject before any call is patched; failed allocation leaves the selection unavailable. */
 const uint64_t corrupts[]={0x42b808,0x1bd84dc,0x209e708,0x209e11c,0x209e818,0x209e230,0x209f068,0x209eadc,
 0x209dcfc,0x209dce0,0x20ae944,0x25602c0,0x20991d8};
 for(unsigned i=0;i<sizeof corrupts/sizeof *corrupts;i++){
  memset(module.base,0,module.size);memcpy(module.base,input,bytes);cheatStubTop=0;word(corrupts[i],0xd503201f);
  cheats_pickup_multiplier_install(&module);CHECK(!runtime_cheat_available(CHEAT_PICKUP_MULTIPLIER));
  if(corrupts[i]!=0x42b808)CHECK(*(uint32_t *)(module.base+0x42b808)==0x945eb137);
 }
 memset(module.base,0,module.size);memcpy(module.base,input,bytes);cheatStubTop=module.patch_off;cheats_pickup_multiplier_install(&module);CHECK(!runtime_cheat_available(CHEAT_PICKUP_MULTIPLIER));
 const uint64_t corruptFull[]={0x427eb8,0x1b27708,0x1bd7d38,0x1bd81ec,0x1bd83b8,0x1bda17c,0x20aec58};
 for(unsigned i=0;i<sizeof corruptFull/sizeof *corruptFull;i++){
  memset(module.base,0,module.size);memcpy(module.base,input,bytes);cheatStubTop=0;
  runtime_cheat_available_set(CHEAT_PICKUP_MULTIPLIER,1);runtime_cheat_available_set(CHEAT_STACK_LIMIT,1);
  word(corruptFull[i],0xd503201f);cheats_pickup_full_install(&module);CHECK(!runtime_cheat_available(CHEAT_PICKUP_FULL));
  if(corruptFull[i]!=0x427eb8)CHECK(*(uint32_t *)(module.base+0x427eb8)==0x947218e9);
 }
 memset(module.base,0,module.size);memcpy(module.base,input,bytes);cheatStubTop=module.patch_off;
 cheats_pickup_full_install(&module);CHECK(!runtime_cheat_available(CHEAT_PICKUP_FULL));CHECK(*(uint32_t *)(module.base+0x427eb8)==0x947218e9);
 for(unsigned dependency=0;dependency<2;dependency++){
  cheatStubTop=0;runtime_cheat_available_set(CHEAT_PICKUP_MULTIPLIER,dependency==1);runtime_cheat_available_set(CHEAT_STACK_LIMIT,dependency==0);
  cheats_pickup_full_install(&module);CHECK(!runtime_cheat_available(CHEAT_PICKUP_FULL));CHECK(*(uint32_t *)(module.base+0x427eb8)==0x947218e9);
 }
 free(input);munmap(module.base,module.size);
 printf("PASS: %u native ARM64 pickup assertions; multiplier off/2/4/8/16/32, full-stack six native admission calls + real Player result branch, zero credit and one world completion, only ordinary count-full reason bypass, other failures/gear/quests excluded, bundle fields, native capacity arithmetic, nested restoration and whole-group guards. No gameplay.\n",checks);return 0;
}
