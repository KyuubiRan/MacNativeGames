/* Replay the standalone and both actual inline A-place routes. No game entry or live inventory executes. */
#include <TargetConditionals.h>
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdatomic.h>
#include <sys/mman.h>
#include <libkern/OSCacheControl.h>
#include "../../runtime/runtime.h"
#include "../../runtime/common/cheats.h"
static int available[CHEAT_COUNT],wanted[CHEAT_COUNT];
int runtime_cheat_available(int i){return available[i];}
void runtime_cheat_available_set(int i,int v){available[i]=v;}
int runtime_cheat_enabled(int i){return available[i]&&wanted[i];}
void *runtime_hle_wrap_named(void*f,const char*n){(void)n;return f;}
static uint32_t branch(uint64_t pc,uint64_t to){int64_t d=(int64_t)(to-pc);assert(!(d&3)&&d>=-0x8000000&&d<0x8000000);return 0x14000000|((d>>2)&0x3ffffff);}
static uint64_t now,resume;
static unsigned releases,debited,synced,checks;
void runtime_pickup_drop_committed(void){releases++;resume=now+3000000000ULL;}
#include "../../runtime/v143/cheats_patch_v143.h"
#include "../../runtime/v143/cheats_items_v143.h"
#define CHECK(x) do{checks++;if(!(x)){fprintf(stderr,"failed line %d: %s\n",__LINE__,#x);abort();}}while(0)
static void pointer(void*p,size_t at,const void*v){memcpy((char*)p+at,&v,8);}
static void word(void*p,size_t at,uint32_t v){memcpy((char*)p+at,&v,4);}
static unsigned char info[0x88],root[0x68];static uintptr_t rootPointer;
static void *expectedManager;
static const char *itemCategory="Material";
static void *lookup(void*t,const void*n){CHECK(t==(void*)123&&n);pointer(info,0x80,itemCategory);return info;}
static void remove_name(void*m,const void*n,int count,int flags,uint64_t reason,int update){
 CHECK(m==expectedManager&&n&&count==1&&flags==0&&reason==3&&update==0);debited++;
}
static void sync_category(void*m,int category){CHECK(m==expectedManager&&category==5);synced++;}
extern int drop_inline(void*,void*);
extern int drop_inline_single(void*,void*,void*);
int main(int argc,char**argv){
 CHECK(argc==2);FILE*f=fopen(argv[1],"rb");CHECK(f);fseek(f,0,SEEK_END);size_t size=ftell(f);rewind(f);void*input=malloc(size);CHECK(input);CHECK(fread(input,1,size,f)==size);fclose(f);
 Module m={.file_size=0x5000000,.size=0x5004000,.text_end=0x2bb9c00,.patch_off=0x4800000};
 m.base=mmap(NULL,m.size,PROT_READ|PROT_WRITE|PROT_EXEC,MAP_PRIVATE|MAP_ANON|MAP_JIT,-1,0);CHECK(m.base!=MAP_FAILED);pthread_jit_write_protect_np(0);memcpy(m.base,input,size);
 cheats_items_install(&m);CHECK(available[CHEAT_ITEMS]);CHECK(*(uint32_t*)(m.base+0x20b0854)!=0x97ffabc0);
 /* Keep every original loop instruction. Substitute inventory synchronisation after checking its call site,
    so the test never enters unrelated game services or changes real inventory. */
 word(m.base,0x9243b8,0x58000050);word(m.base,0x9243bc,0xd61f0200);pointer(m.base,0x9243c0,(void*)sync_category);
 /* Stop the inline fixtures only after their real debit loops. All preparation, reason3 arguments, list traversal,
    patched calls and (batch route) native category synchronisation remain original. The remaining caller code frees
    actual held actors, so it is deliberately outside this inventory-only fixture. */
 word(m.base,0x899900,0xf94007fe);word(m.base,0x899904,0xd65f03c0); /* ldr x30,[sp,#8];ret */
 word(m.base,0x899a44,0xf94007fe);word(m.base,0x899a48,0xd65f03c0);
 sys_icache_invalidate(m.base,m.size);pthread_jit_write_protect_np(1);
 cheatItemsRemoveName=remove_name;cheatItemsPouchInfo=lookup;rootPointer=(uintptr_t)root;pointer(root,0x60,(void*)123);cheatItemsPouchRoot=&rootPointer;
 unsigned char manager[0x1d00]={0},nodes[5][0x60];char names[5][32];expectedManager=manager;
 int(*place)(void*)=(void*)(m.base+0x20b07fc);
 for(unsigned route=0;route<3;route++)for(int category=0;category<2;category++)for(int infinite=0;infinite<2;infinite++)for(unsigned count=1;count<=5;count++){
  itemCategory=category?"SpecialParts":"Material";
  wanted[CHEAT_ITEMS]=infinite;releases=debited=synced=0;resume=0;now=1000000000ULL;
  for(unsigned i=0;i<count;i++){
   memset(nodes[i],0,sizeof nodes[i]);snprintf(names[i],sizeof names[i],category?"SpObj_Fan_Capsule_%c":"Item_Mushroom_%c",'A'+i);
   pointer(nodes[i],0,names[i]);word(nodes[i],8,(uint32_t)strlen(names[i])+1);
   pointer(nodes[i],0x58,i+1<count?(void*)(nodes[i+1]+0x50):(void*)(manager+0x1ac8));
  }
  pointer(manager,0x1ad0,nodes[0]+0x50);
  /* Menu selection and carrying do not execute the physical-place loop. Waiting longer than three seconds here
     must not consume any of the grace period that begins only when A actually releases the objects. */
  now+=60000000000ULL;CHECK(resume==0&&releases==0);
  if(route==0)CHECK(place(manager)==1);
  else if(route==1)CHECK(drop_inline(m.base+0x899890,manager)==1);
  else for(unsigned i=0;i<count;i++)CHECK(drop_inline_single(m.base+0x899a18,manager,nodes[i])==1);
  CHECK(releases==count&&debited==(infinite?0:count)&&synced==(route==2?0:1));
  CHECK(resume==now+3000000000ULL);
  now+=2000000000ULL;
  if(route==0)CHECK(place(manager)==1);
  else if(route==1)CHECK(drop_inline(m.base+0x899890,manager)==1);
  else for(unsigned i=0;i<count;i++)CHECK(drop_inline_single(m.base+0x899a18,manager,nodes[i])==1);
  CHECK(releases==2*count&&resume==now+3000000000ULL);
 }
 pointer(manager,0x1ad0,manager+0x1ac8);unsigned prior=releases;uint64_t previous=resume;
 CHECK(place(manager)==1);CHECK(releases==prior&&resume==previous); /* empty held list does not start a pause */
 CHECK(drop_inline(m.base+0x899890,manager)==1);CHECK(releases==prior&&resume==previous);
 CHECK(!memcmp(m.base+0x20b0638,(char*)input+0x20b0638,0xb4)); /* cancel remains untouched */
 pthread_jit_write_protect_np(0);
 memset(m.base,0,m.size);memcpy(m.base,input,size);cheatStubTop=0;memset(available,0,sizeof available);
 word(m.base,0x20b0844,0xd503201f);cheats_items_install(&m);CHECK(!available[CHEAT_ITEMS]);CHECK(*(uint32_t*)(m.base+0x20b0854)==0x97ffabc0);
 CHECK(*(uint32_t*)(m.base+0x8998dc)==0x9460079e);CHECK(*(uint32_t*)(m.base+0x899a40)==0x94600745);
 memset(m.base,0,m.size);memcpy(m.base,input,size);cheatStubTop=0;memset(available,0,sizeof available);
 word(m.base,0x8998dc,0xd503201f);cheats_items_install(&m);CHECK(!available[CHEAT_ITEMS]);CHECK(*(uint32_t*)(m.base+0x20b0854)==0x97ffabc0);CHECK(*(uint32_t*)(m.base+0x899a40)==0x94600745);
 free(input);munmap(m.base,m.size);printf("PASS: %u held-drop assertions (standalone and both actual inline A-place routes,1-5 materials/capsules,carrying delay,each physical release,repeat grace,empty list,cancel isolation,infinite-items off/on,context guards). No gameplay.\n",checks);return 0;
}
