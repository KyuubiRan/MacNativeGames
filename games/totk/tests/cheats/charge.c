/* Actual patched BLs and complete original melee charge-rate calculation; no game entry or saves. */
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
static int wanted[CHEAT_COUNT],available[CHEAT_COUNT];
int runtime_cheat_enabled(int i){return available[i]&&wanted[i];}
void runtime_cheat_available_set(int i,int v){available[i]=v;}
void *runtime_hle_wrap_named(void *p,const char *name){(void)name;return p;}
static uint32_t branch(uint64_t pc,uint64_t to){int64_t d=(int64_t)(to-pc);assert(!(d&3)&&d>=-0x8000000&&d<0x8000000);return 0x14000000|((d>>2)&0x3ffffff);}
#include "v143/cheats_patch_v143.h"
#include "v143/cheats_charge_v143.h"
static unsigned checks,reads,types;
#define CHECK(x) do{checks++;if(!(x)){fprintf(stderr,"failed line %d: %s\n",__LINE__,#x);abort();}}while(0)
static float weaponRate;
static int weaponType;
static uint8_t equipment[8];
static float native_weapon_rate(void *p){CHECK(p==equipment);reads++;return weaponRate;}
static int native_weapon_type(void *p,void *zero){CHECK(p==equipment&&!zero);types++;return weaponType;}
static void ptr(void *p,unsigned at,const void *v){memcpy((uint8_t *)p+at,&v,8);}
static void word(void *p,unsigned at,uint32_t v){memcpy((uint8_t *)p+at,&v,4);}
static void target(void *p,unsigned at,void *fn){word(p,at,0x58000050);word(p,at+4,0xd61f0200);ptr(p,at+8,fn);}
int main(int argc,char **argv){
 CHECK(argc==2);FILE *f=fopen(argv[1],"rb");CHECK(f);fseek(f,0,SEEK_END);size_t size=ftell(f);rewind(f);void *input=malloc(size);CHECK(input&&fread(input,1,size,f)==size);fclose(f);
 Module m={.name="offline-charge",.file_size=0x5000000,.size=0x5004000,.text_end=0x2bb9c00,.patch_off=0x4800000};CHECK(size<m.patch_off);
 m.base=mmap(NULL,m.size,PROT_READ|PROT_WRITE|PROT_EXEC,MAP_PRIVATE|MAP_ANON|MAP_JIT,-1,0);CHECK(m.base!=MAP_FAILED);pthread_jit_write_protect_np(0);memcpy(m.base,input,size);
 cheats_charge_install(&m);CHECK(available[CHEAT_FAST_CHARGE]);
 CHECK(!memcmp(m.base+0x23bbdfc,(uint8_t *)input+0x23bbdfc,16)); /* bow charge stays separate */
 const unsigned sites[]={0x4cfbfc,0x277d85c};
 for(unsigned i=0;i<2;i++){word(m.base,sites[i]-4,0xa9bf7bfd);word(m.base,sites[i]+4,0xa8c17bfd);word(m.base,sites[i]+8,0xd65f03c0);}
 /* Bind only weapon services. The full native factor function and original Condition getter execute. */
 target(m.base,0x1b7a46c,(void *)native_weapon_rate);target(m.base,0x1b6fbb4,(void *)native_weapon_type);
 sys_icache_invalidate(m.base,m.size);pthread_jit_write_protect_np(1);
 uint8_t actor[0x230]={0},components[0x3b0]={0},condition[0x160]={0},data[0xdc]={0};
 ptr(actor,0x228,components);ptr(components,0x230,equipment);ptr(components,0x1a8,condition);ptr(condition,0x158,data);
 const float rates[]={0.0f,0.5f,1.0f,1.5f,2.0f,3.0f,INFINITY,NAN};
 for(unsigned path=0;path<2;path++)for(int enabled=0;enabled<3;enabled++)for(int player=0;player<2;player++)
 for(unsigned r=0;r<sizeof rates/sizeof *rates;r++)for(int type=1;type<=4;type++)for(int bonus=1;bonus<=2;bonus++){
  weaponRate=rates[r];weaponType=type;wanted[CHEAT_FAST_CHARGE]=enabled==1;ptr(components,0x3a8,player?actor:NULL);
  float scalar=(float)bonus;memcpy(data+0xd8,&scalar,4);
  float native=weaponRate>1.0f?weaponRate:weaponRate*(type==2?1.0f:scalar);
  float expected=enabled==1&&player&&native>0.0f&&native<2.0f?2.0f:native;
  unsigned before=reads,typeBefore=types;float got=((float(*)(void *))(m.base+sites[path]-4))(actor);
  CHECK((isnan(expected)&&isnan(got))||got==expected);CHECK(reads==before+1);CHECK(types==typeBefore+(weaponRate>1.0f?0:1));
  /* Native scheduler thresholds consume the same accelerated rate and never alter release/stamina logic. */
  if(got>0.0f&&isfinite(got)){CHECK(30.0f/got==30.0f/expected);CHECK(90.0f/got==90.0f/expected);}
 }
 pthread_jit_write_protect_np(0);
 const unsigned corrupts[]={0x4cfbfc,0x277d85c,0x1cfdd40,0x1cfdd58,0x1cfdda8,0x1b3e6e4,0x336828,0x277d88c};
 for(unsigned i=0;i<sizeof corrupts/sizeof *corrupts;i++){
  memset(m.base,0,m.size);memcpy(m.base,input,size);cheatStubTop=0;available[CHEAT_FAST_CHARGE]=0;word(m.base,corrupts[i],0xd503201f);
  cheats_charge_install(&m);CHECK(!available[CHEAT_FAST_CHARGE]);
  for(unsigned j=0;j<2;j++)if(corrupts[i]!=sites[j])CHECK(*(uint32_t *)(m.base+sites[j])==*(uint32_t *)((uint8_t *)input+sites[j]));
 }
 memset(m.base,0,m.size);memcpy(m.base,input,size);cheatStubTop=m.patch_off;cheats_charge_install(&m);CHECK(!available[CHEAT_FAST_CHARGE]);
 for(unsigned j=0;j<2;j++)CHECK(*(uint32_t *)(m.base+sites[j])==*(uint32_t *)((uint8_t *)input+sites[j]));
 free(input);munmap(m.base,m.size);printf("PASS: %u native ARM64 melee charge assertions (both installed calls,complete original rate calculation,weapon and condition bonuses,Player/NPC,off/on/off,stronger/zero/NaN rates,signature/allocation rejection,bow unchanged). No gameplay.\n",checks);return 0;
}
