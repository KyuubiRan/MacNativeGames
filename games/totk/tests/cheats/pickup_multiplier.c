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
#include "cheats.h"
static int values[CHEAT_COUNT],available[CHEAT_COUNT];
int runtime_cheat_available(int k){return available[k];}
void runtime_cheat_available_set(int k,int on){available[k]=!!on;}
int runtime_cheat_value(int k){return available[k]?values[k]:0;}
int runtime_cheat_enabled(int k){return runtime_cheat_value(k)!=0;}
void runtime_cheat_set(int k,int v){values[k]=v;}
void *runtime_hle_wrap_named(void *p,const char *n){(void)n;return p;}
static uint32_t branch(uint64_t pc,uint64_t to){int64_t d=(int64_t)(to-pc);assert(!(d&3)&&d>=-0x8000000&&d<0x8000000);return 0x14000000|((d>>2)&0x3ffffff);}
#include "cheats_patch_v143.h"
#include "cheats_pickup_multiplier_v143.h"
extern int pickup_multiplier_call(void *,void *,uintptr_t,uintptr_t,uintptr_t);
extern int pickup_multiplier_cap(void *,int,int,int);
extern int pickup_multiplier_bundle_call(void *,void *,const void *,int,const uint64_t *);
static unsigned checks,pushes,credits,notifications,capChecks;
#define CHECK(x) do{checks++;if(!(x)){fprintf(stderr,"failed line %d: %s\n",__LINE__,#x);abort();}}while(0)
static Module module;
static uint8_t root[0x68],row[0x88],actor[0x30],component[0x40];
static uintptr_t rootPointer;
static int stock,lastQuantity,highCap,freeSlot=1,kind,bundleCount=5,nest;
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
 CHECK(manager==(void *)0x9876&&name==capacityName&&!error&&flags==1);CHECK(quantity>0&&quantity<=999999);capChecks++;
 if(!freeSlot)return 0;
 return pickup_multiplier_cap(module.base+0x20ae914,stock,quantity,highCap);
}
static int native_delta(void *data,int quantity,void *entry,uint32_t field){
 CHECK(data==(void *)0x4567&&entry==(void *)0x5678&&field==0x22344881);credits++;lastQuantity=quantity;
 seen[0]=(uintptr_t)data;seen[1]=(uintptr_t)quantity;seen[2]=(uintptr_t)entry;seen[3]=field;stock+=quantity;return 37;
}
static int native_write(void *data,int quantity,void *entry,uint32_t field){
 int before=stock;int result=native_delta(data,quantity,entry,field);stock=quantity;(void)before;return result;
}
static int native_bundle(void *manager,const void *name,const void *metadata,uint64_t category,int quantity,int flags,
 uint64_t reason,int extra,uint64_t a,uint64_t b,uint64_t c,uint64_t d,uint64_t e,uint64_t f,uint64_t g,uint64_t h){
 CHECK(manager==(void *)0x9876&&name==&bundleName&&metadata==(void *)0x3456&&category==8&&flags==1&&reason==0&&extra==0);
 const uint64_t got[]={a,b,c,d,e,f,g,h};CHECK(!memcmp(got,stackFields,sizeof got));
 credits++;lastQuantity=quantity;stock+=quantity;return 53;
}
static int native_push(void *c,int a,int b,int d){
 CHECK(c==component);CHECK((a==0&&b==1&&d==0)||(a==0&&b==0&&d==0)||(a==1&&b==0&&d==0));pushes++;
 int result=0;
 if(nest){
  /* Nested excluded world target clears its own context, then restores the enclosing ordinary-item context. */
  nest=0;const char *saved=rowCategory;rowCategory="KeyItem";pointer(row,0x80,rowCategory);
  CHECK(pickup_multiplier_call(module.base+0x42b7fc,component,0,0,0)==221);rowCategory=saved;pointer(row,0x80,rowCategory);
 }
 if(kind==8){capacityName=&bundleName;result=pickup_multiplier_bundle_call(module.base+0x209dcfc,(void *)0x9876,&bundleName,bundleCount,stackFields);capacityName=actor+0x18;}
 else {
  static const uint64_t sites[]={0x209e708,0x209e11c,0x209e818,0x209e230,0x209e630,0x209edb4,0x209f068,0x209eadc};
  result=pickup_multiplier_call(module.base+sites[kind],(void *)0x4567,1,(uintptr_t)0x5678,0x22344881);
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
 /* The original event-only push stays untouched. Installed world calls, direct credit calls and bundle prefix run. */
 CHECK(*(uint32_t *)(module.base+0x25602c0)==0x97d9de89);
 static const uint64_t stops[]={0x42b80c,0x1bd84e0,0x25602c4,0x209e70c,0x209e120,0x209e81c,0x209e234,
 0x209e634,0x209edb8,0x209f06c,0x209eae0,0x209dd00};
 for(unsigned i=0;i<sizeof stops/sizeof *stops;i++)stop(stops[i]);
 target(0x1bd7ce4,(void *)native_push);target(0x2a9f6f8,(void *)native_delta);target(0x16fdcc,(void *)native_write);target(0x20986b0,(void *)native_bundle);
 /* Stop the real capacity B.GE in its success/failure arms. No policy arithmetic is copied into the mock. */
 word(0x20ae950,0x52800020);word(0x20ae954,0xd65f03c0);word(0x20aec50,0x52800000);word(0x20aec54,0xd65f03c0);
 pickupMultiplierCapacity=native_capacity;pickupMultiplierInfo=native_info;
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
 CHECK(pickup_multiplier_call(module.base+0x209e708,(void *)0x4567,1,0x5678,0x22344881)==37);CHECK(stock==9&&capChecks==capBefore); /* no scope: reward/shop/etc */
 pickupMultiplierScope=(PickupMultiplierScope){(void *)0x9876,actor+0x18,5};
 CHECK(pickup_multiplier_quantity(-1)==-1);CHECK(pickup_multiplier_quantity(0)==0);CHECK(pickup_multiplier_quantity(2147483647)==2147483647);
 stock=0;CHECK(pickup_multiplier_quantity(999999)==999);highCap=1;CHECK(pickup_multiplier_quantity(999999)==999999);
 highCap=0;freeSlot=0;CHECK(pickup_multiplier_quantity(1)==1);freeSlot=1;pickupMultiplierScope=(PickupMultiplierScope){0};
 /* Nested excluded pickup must not inherit the outer scope or destroy it on return. */
 stock=0;kind=0;nest=1;CHECK(pickup_multiplier_call(module.base+0x42b7fc,component,0,0,0)==221);CHECK(stock==33&&!pickupMultiplierScope.level);
 runtime_cheat_set(CHEAT_PICKUP_MULTIPLIER,0);stock=0;CHECK(pickup_multiplier_call(module.base+0x42b7fc,component,0,0,0)==221);CHECK(stock==1);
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
 free(input);munmap(module.base,module.size);
 printf("PASS: %u native ARM64 pickup multiplier assertions; off/2/4/8/16/32, material/arrow/capsule/Poe new+existing credits, bundles+8 stack fields, actual native capacity arithmetic, overflow/full/near-cap, world vs event scope, exclusions, nested restoration, once-only notifications and whole-group guards. No gameplay.\n",checks);return 0;
}
