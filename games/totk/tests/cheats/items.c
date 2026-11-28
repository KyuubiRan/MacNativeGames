#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <assert.h>
#include <stdatomic.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>
#include "../../runtime/cheats.h"
#define TARGET_OS_IPHONE 0
typedef struct {uint8_t *base;uint64_t size,text_end;} Module;
static int available[CHEAT_COUNT],wanted[CHEAT_COUNT],hooks,forwards;
static unsigned drops;
void runtime_pickup_drop_committed(void){drops++;}
int runtime_cheat_available(int i){return available[i];}
void runtime_cheat_available_set(int i,int on){available[i]=on;}
int runtime_cheat_enabled(int i){return available[i]&&wanted[i];}
static int cheat_hook_call(Module *m,uint64_t s,uint32_t w,void *f,const uint32_t *p,unsigned n){(void)m;(void)s;(void)w;(void)f;(void)p;assert(n<=4);hooks++;return 1;}
#include "../../runtime/cheats_items_v143.h"
static uintptr_t seen[7];
static void fake_delta(void *d,int n,void *e,uint32_t f){forwards++;seen[0]=(uintptr_t)d;seen[1]=(uintptr_t)n;seen[2]=(uintptr_t)e;seen[3]=f;}
static void fake_scalar(void *d,int n,uint32_t f){fake_delta(d,n,0,f);}
static void fake_remove(void *m,const void *n,int c,int f,uint64_t r,int u){forwards++;seen[0]=(uintptr_t)m;seen[1]=(uintptr_t)n;seen[2]=c;seen[3]=f;seen[4]=r;seen[5]=u;}
static void fake_index(void *m,uint64_t c,int i,int n,int f,uint64_t r,int p){forwards++;seen[0]=(uintptr_t)m;seen[1]=c;seen[2]=i;seen[3]=n;seen[4]=f;seen[5]=r;seen[6]=p;}
static uint8_t fake_info[0x88],fake_root[0x68];
static uintptr_t fake_root_pointer;
static void *fake_info_get(void *table,const void *name){assert(table==(void *)123&&name==(void *)456);return fake_info;}
static void category(const char *s){uintptr_t p=(uintptr_t)s;memcpy(fake_info+0x80,&p,8);}
int main(int argc,char **argv){assert(argc==2);int fd=open(argv[1],O_RDONLY);assert(fd>=0);struct stat st;assert(!fstat(fd,&st));uint8_t *image=mmap(0,st.st_size,PROT_READ|PROT_WRITE,MAP_PRIVATE,fd,0);assert(image!=MAP_FAILED);close(fd);
 Module m={image,st.st_size,0x2bb9c00};cheats_items_install(&m);assert(hooks==14);assert(available[CHEAT_FOOD]&&available[CHEAT_ARROWS]&&available[CHEAT_ITEMS]);
 uint32_t saved;memcpy(&saved,image+0x20b3acc,4);memset(image+0x20b3acc,0,4);available[CHEAT_FOOD]=0;cheats_items_install(&m);assert(!available[CHEAT_FOOD]);memcpy(image+0x20b3acc,&saved,4);available[CHEAT_FOOD]=1;
 cheatItemsCountDelta=fake_delta;cheatItemsScalarDelta=fake_scalar;cheatItemsRemoveName=fake_remove;cheatItemsRemoveIndex=fake_index;cheatItemsPouchInfo=fake_info_get;fake_root_pointer=(uintptr_t)fake_root;cheatItemsPouchRoot=&fake_root_pointer;uintptr_t t=123;memcpy(fake_root+0x60,&t,8);
 int previous=1;cheat_food_delta((void *)11,-1,(void *)22,33,&previous);assert(forwards==1&&previous==1&&seen[0]==11&&seen[1]==(uintptr_t)-1&&seen[2]==22&&seen[3]==33);
 wanted[CHEAT_FOOD]=1;cheat_food_delta((void *)11,-1,(void *)22,33,&previous);assert(forwards==1&&previous==2);previous=5;cheat_food_delta(0,-1,0,0,&previous);assert(forwards==1&&previous==5);cheat_food_delta(0,1,0,0,&previous);assert(forwards==2);cheat_food_scalar(0,-1,0);assert(forwards==2);cheat_food_scalar(0,1,0);assert(forwards==3);
 cheat_arrow_delta(0,-1,0,0);assert(forwards==4);wanted[CHEAT_ARROWS]=1;cheat_arrow_delta(0,-1,0,0);assert(forwards==4);cheat_arrow_delta(0,1,0,0);assert(forwards==5);
 wanted[CHEAT_ITEMS]=1;previous=1;cheat_material_delta(0,-1,0,0,&previous);assert(previous==2&&forwards==5);cheat_material_scalar(0,-1,0);assert(forwards==5);
 category("Material");for(int r=0;r<13;r++){int before=forwards;cheat_items_remove((void *)12,(void *)456,1,1,r,0);assert(forwards==before+!(r==2||r==3||r==11));}
 category("SpecialParts");int before=forwards;cheat_items_remove(0,(void *)456,1,1,2,0);assert(forwards==before);
 const char *blocked[]={"Weapon","Bow","Arrow","Shield","Armor","KeyItem","Food","Unknown"};for(unsigned i=0;i<sizeof blocked/sizeof *blocked;i++){category(blocked[i]);cheat_items_remove(0,(void *)456,1,1,2,0);}assert(forwards==before+8);
 category("Material");wanted[CHEAT_ITEMS]=0;before=forwards;cheat_items_remove((void *)12,(void *)456,3,4,11,5);assert(forwards==before+1&&seen[0]==12&&seen[1]==456&&seen[2]==3&&seen[3]==4&&seen[4]==11&&seen[5]==5);drops=0;
 before=forwards;cheat_items_takeout((void *)12,5,9,3,4,3,7);assert(drops==0&&forwards==before+1&&seen[0]==12&&seen[1]==5&&seen[2]==9&&seen[3]==3&&seen[4]==4&&seen[5]==3&&seen[6]==7);
 wanted[CHEAT_ITEMS]=1;before=forwards;cheat_items_takeout(0,5,9,1,0,3,0);assert(drops==0&&forwards==before);cheat_items_takeout(0,7,9,1,0,3,0);cheat_items_takeout(0,5,9,1,0,5,0);cheat_items_takeout(0,5,9,0,0,3,0);assert(drops==0&&forwards==before+3);
 cheat_items_remove(0,(void*)456,1,0,3,0);assert(drops==1&&forwards==before+3);
 wanted[CHEAT_ITEMS]=0;cheat_items_remove(0,(void*)456,1,0,3,0);assert(drops==2&&forwards==before+4);
 cheat_items_remove(0,(void*)456,0,0,3,0);cheat_items_remove(0,(void*)456,1,0,5,0);assert(drops==2);
 category("SpecialParts");cheat_items_remove(0,(void*)456,1,0,3,0);assert(drops==3);
 for(unsigned i=0;i<sizeof blocked/sizeof *blocked;i++){category(blocked[i]);cheat_items_remove(0,(void*)456,1,0,3,0);}assert(drops==3);
 puts("pass: 14 exact original callsite guards; mismatched group disabled; toggles/off forwarding; negative-only debits; last-item slot preservation; real category/reason filters; guarded takeout commit; purchases/sales/upgrades/events preserved");munmap(image,st.st_size);return 0;}
