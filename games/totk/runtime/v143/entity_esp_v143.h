#pragma once
#include "../common/entity_esp.h"
#include "live_actors_v143.h"

typedef struct { uint64_t instance; uint32_t placement; } EspLiveIndex;
typedef struct {
    uintptr_t actor;
    uint32_t generation;
    float rangeSquared;
    EspTarget target;
} EspCandidate;

static pthread_mutex_t espLock=PTHREAD_MUTEX_INITIALIZER;
static _Atomic int espEnabled,espAvailable;
static _Atomic int espProgress[ESP_KIND_COUNT];
static EspPlacement *espPlacements;
static EspWatchedActor *espActors;
static EspLiveIndex *espLiveIndex;
static uint8_t *espLiveSeen;
static size_t espPlacementCount,espActorCount,espLiveCount;
static EspFrame espFrame;
static EspTarget espPoseTargets[ESP_LIMIT];
static size_t espPoseCount;
static EspCandidate espCandidates[ESP_LIMIT];
static size_t espCandidateCount;
static uintptr_t espSamplePlayer;
static uint64_t espLastSample,espLastPose,espLastView;
static uint8_t *espImage;
static void **espGameData;
static int (*espReadEnum)(void *,uint32_t *,uint32_t);
static int (*espReadBool)(void *,uint8_t *,uint32_t);
static int (*espReadGuid)(void *,uint8_t *,uint64_t);
static const uint8_t *(*espActorBlackboard)(const uint8_t *);
static int (*espBlackboardBoolIndex)(const uint8_t *,const char *const *,int,int);
typedef struct { char *text; int capacity; } EspSceneName;
static int (*espReadScene)(EspSceneName *);
static void *(*espBancSlot)(void *,int);
static void *(*espBancType)(void);
static void (*espNativeView)(void *,unsigned,const float *,void *,void *);

static uint64_t esp_clock(void) {
    return clock_gettime_nsec_np(CLOCK_UPTIME_RAW);
}

int runtime_esp_available(void) {
    return atomic_load(&espAvailable);
}

int runtime_esp_progress_available(int kind) {
    return kind>=0&&kind<ESP_KIND_COUNT&&atomic_load(&espProgress[kind]);
}

static int esp_actor_compare(const void *a,const void *b) {
    return strcmp(((const EspWatchedActor *)a)->name,((const EspWatchedActor *)b)->name);
}

static int esp_live_compare(const void *a,const void *b) {
    uint64_t left=((const EspLiveIndex *)a)->instance,right=((const EspLiveIndex *)b)->instance;
    return (left>right)-(left<right);
}

static int esp_candidate_compare(const void *a,const void *b) {
    uintptr_t left=((const EspCandidate *)a)->actor,right=((const EspCandidate *)b)->actor;
    return (left>right)-(left<right);
}

void runtime_esp_configure(const EspPlacement *placements,size_t count,
                           const EspWatchedActor *actors,size_t actorCount,float distance,int enabled) {
    size_t liveCount=0;
    for (size_t i=0;i<count;i++) if (placements[i].liveInstance) liveCount++;
    EspPlacement *next=count ? malloc(count*sizeof *next) : NULL;
    EspWatchedActor *watched=actorCount ? malloc(actorCount*sizeof *watched) : NULL;
    EspLiveIndex *index=liveCount ? malloc(liveCount*sizeof *index) : NULL;
    uint8_t *seen=count ? malloc(count) : NULL;
    if ((count&&(!next||!seen))||(actorCount&&!watched)||(liveCount&&!index)) {
        free(next);
        free(watched);
        free(index);
        free(seen);
        return;
    }
    if (count) memcpy(next,placements,count*sizeof *next);
    distance=fminf(fmaxf(distance,1),ESP_MAX_DISTANCE);
    for (size_t i=0;i<count;i++)
        next[i].distance=next[i].distance>0?fminf(fmaxf(next[i].distance,1),ESP_MAX_DISTANCE):distance;
    if (actorCount) {
        memcpy(watched,actors,actorCount*sizeof *watched);
        for (size_t i=0;i<actorCount;i++)
            watched[i].distance=watched[i].distance>0?fminf(fmaxf(watched[i].distance,1),ESP_MAX_DISTANCE):distance;
        qsort(watched,actorCount,sizeof *watched,esp_actor_compare);
    }
    if (liveCount) {
        size_t n=0;
        for (size_t i=0;i<count;i++) if (placements[i].liveInstance)
            index[n++]=(EspLiveIndex){placements[i].liveInstance,(uint32_t)i};
        qsort(index,liveCount,sizeof *index,esp_live_compare);
    }
    pthread_mutex_lock(&espLock);
    free(espPlacements);
    free(espActors);
    free(espLiveIndex);
    free(espLiveSeen);
    espPlacements=next;
    espActors=watched;
    espLiveIndex=index;
    espLiveSeen=seen;
    espPlacementCount=count;
    espActorCount=actorCount;
    espLiveCount=liveCount;
    espLastSample=0;
    espLastPose=0;
    espCandidateCount=0;
    espFrame.count=0;
    atomic_store(&espEnabled,enabled&&(count||actorCount));
    pthread_mutex_unlock(&espLock);
}

int runtime_esp_frame(EspFrame *out) {
    if (!atomic_load(&espEnabled)||!runtime_esp_available()) return 0;
    if (pthread_mutex_trylock(&espLock)) return -1;
    uint64_t now=esp_clock();
    int ready=espLastView&&espLastPose&&now-espLastPose<500000000&&now-espLastView<500000000&&espFrame.count;
    if (ready) memcpy(out,&espFrame,offsetof(EspFrame,targets)+espFrame.count*sizeof *out->targets);
    pthread_mutex_unlock(&espLock);
    return ready;
}

/* The native view-0 setter publishes the world-to-eye matrix and copies the final perspective
   from Projection into the ViewInfo slot. Sample after the setter so aspect and FoV match the game. */
__attribute__((used,noinline)) static void esp_view(void *viewSet,unsigned index,const float *view,void *projection,void *from) {
    espNativeView(viewSet,index,view,projection,from);
    if (!atomic_load(&espEnabled)||index||!viewSet) return;
    uintptr_t slot=pickup_ptr(viewSet,0x18);
    if (!slot) return;
    const float *matrix=(const float *)(slot+0x1a8);
    if (!isfinite(matrix[0])||!isfinite(matrix[5])||matrix[0]<=0||matrix[5]<=0||
        fabsf(matrix[14]+1)>0.002f||fabsf(matrix[15])>0.002f) return;
    if (pthread_mutex_trylock(&espLock)) return;
    memcpy(espFrame.view,(const void *)slot,sizeof espFrame.view);
    memcpy(espFrame.projection,matrix,sizeof espFrame.projection);
    espLastView=esp_clock();
    pthread_mutex_unlock(&espLock);
}

static int esp_progress_state(void *data,const EspPlacement *placement) {
    uint32_t value;
    uint8_t flag=0;
    switch (placement->progress) {
        case ESP_PROGRESS_ENUM:
            if (!espReadEnum||!placement->progressHash||!(espReadEnum(data,&value,placement->progressHash)&1)) return 0;
            if (placement->kind==ESP_SHRINE) {
                if (value==0x62965740) return 4;
                if (value==0x1818ec02||value==0x7e731eee) return 2;
                uint32_t crystalState=0;
                if (placement->crystalHash&&(espReadEnum(data,&crystalState,placement->crystalHash)&1)&&
                    crystalState==0x5d07718e) return 2;
                return value==0x04a35d72||value==0x7698141c ? 1 : 0;
            }
            if (placement->kind==ESP_KOROK) return value==0x62965740 ? 2 : 1;
            if (value==0x1818ec02) return 2;
            return value==0x8a88c430 ? 1 : 0;
        case ESP_PROGRESS_BOOL:
            return espReadBool&&placement->progressHash&&(espReadBool(data,&flag,placement->progressHash)&1)
                ? (flag ? 2 : 1) : 0;
        case ESP_PROGRESS_GUID:
            return espReadGuid&&placement->instance&&(espReadGuid(data,&flag,placement->instance)&1)
                ? (flag ? 2 : 1) : 0;
        default:
            return 0;
    }
}

static float esp_distance_squared(const float *a,const float *b) {
    float x=a[0]-b[0], y=a[1]-b[1], z=a[2]-b[2];
    return x*x+y*y+z*z;
}

static int esp_has_map_fallback(int kind) {
    /* Landmarks retain their authored location while their actor is unloaded.
       Moving, harvested and dropped actors are tracked only while they exist. */
    return kind==ESP_SHRINE||kind==ESP_LIGHTROOT||kind==ESP_DISPENSER||kind==ESP_KOROK;
}

static void esp_placement_basis(const EspPlacement *p,float *basis) {
    float sx=sinf(p->rotation[0]),cx=cosf(p->rotation[0]);
    float sy=sinf(p->rotation[1]),cy=cosf(p->rotation[1]);
    float sz=sinf(p->rotation[2]),cz=cosf(p->rotation[2]);
    const float rotation[9]={
        cz*cy,cz*sy*sx-sz*cx,cz*sy*cx+sz*sx,
        sz*cy,sz*sy*sx+cz*cx,sz*sy*cx-cz*sx,
        -sy,cy*sx,cy*cx
    };
    for (int i=0;i<9;i++) basis[i]=rotation[i]*p->scale[i%3];
}

static EspTarget *esp_add_candidate(const uint8_t *live,uint32_t actor,uint32_t placement,
                                    uint64_t instance,const float *position,float distance,float rangeSquared) {
    if (espCandidateCount>=ESP_LIMIT) return NULL;
    EspCandidate *candidate=&espCandidates[espCandidateCount++];
    candidate->actor=(uintptr_t)live;
    candidate->generation=live?pickup_word(live,0x10):0;
    candidate->rangeSquared=rangeSquared;
    EspTarget *out=&candidate->target;
    *out=(EspTarget){.actor=actor,.placement=placement,.instance=instance,.distance=sqrtf(distance),.fromMap=!live};
    memcpy(out->position,position,sizeof out->position);
    return out;
}

typedef struct {
    const float *player;
    uint32_t sceneHash;
    int map;
} EspLiveSample;

static void esp_live_basis(const uint8_t *actor,float *basis) {
    float scale[3];
    memcpy(basis,actor+GAME_ACTOR_ROT,9*sizeof *basis);
    memcpy(scale,actor+0x2e4,sizeof scale);
    for (int i=0;i<9;i++) {
        float factor=scale[i%3];
        if (isfinite(factor)&&factor>0&&factor<100) basis[i]*=factor;
    }
}

static uint64_t esp_actor_instance(const uint8_t *actor) {
    /* The registry also contains transient and non-Banc actors. Their placement field can
       contain a tagged value instead of a pointer to a map placement. */
    uintptr_t placement=pickup_ptr(actor,0x370);
    if (placement<0x100000000ULL||(placement&7)||placement>UINTPTR_MAX-0x90) return 0;
    uint64_t instance;
    mach_vm_size_t read=0;
    if (mach_vm_read_overwrite(mach_task_self(),placement+0x88,sizeof instance,(uintptr_t)&instance,&read)!=KERN_SUCCESS||
        read!=sizeof instance||instance==UINT64_MAX) return 0;
    return instance;
}

static int esp_live_chest_state(const uint8_t *actor) {
    if (!espActorBlackboard||!espBlackboardBoolIndex) return 0;
    const uint8_t *blackboard=espActorBlackboard(actor);
    if (!blackboard) return 0;
    /* The game's treasure-box logic looks up IsOpened in the actor's bool table.
       This works for spawned chests that have no saved placement or GUID. */
    const char *key="IsOpened";
    int index=espBlackboardBoolIndex(blackboard,&key,0,0);
    const uint8_t *values=(const void *)pickup_ptr(blackboard,0x1a0);
    if (!values||index<0||(uint32_t)index>=pickup_word(blackboard,0x198)) return 0;
    return values[index] ? 2 : 1;
}

static int esp_visit_actor(const uint8_t *actor,void *context) {
    EspLiveSample *sample=context;
    float pos[3];
    memcpy(pos,actor+GAME_ACTOR_POS,sizeof pos);
    float distance=esp_distance_squared(pos,sample->player);
    uint64_t instance=espLiveCount?esp_actor_instance(actor):0;
    EspLiveIndex key={.instance=instance};
    const EspLiveIndex *entry=instance&&espLiveCount
        ? bsearch(&key,espLiveIndex,espLiveCount,sizeof *espLiveIndex,esp_live_compare) : NULL;
    if (entry) {
        while (entry>espLiveIndex&&entry[-1].instance==instance) entry--;
        int matched=0;
        for (;entry<espLiveIndex+espLiveCount&&entry->instance==instance;entry++) {
            const EspPlacement *p=&espPlacements[entry->placement];
            if (p->map!=sample->map||p->sceneHash!=sample->sceneHash) continue;
            matched=1;
            if (espLiveSeen[entry->placement]) continue;
            espLiveSeen[entry->placement]=1;
            float range=p->distance*p->distance;
            if (!(distance<=range)) continue;
            EspTarget *target=esp_add_candidate(actor,p->actor,entry->placement,p->instance,pos,distance,range);
            if (!target) return 0;
            if (p->kind==ESP_KOROK) esp_placement_basis(p,target->basis);
            else esp_live_basis(actor,target->basis);
        }
        if (matched) return espCandidateCount<ESP_LIMIT;
    }

    if (!espActorCount) return 1;
    const char *name=(const void *)pickup_ptr(actor,GAME_ACTOR_NAME);
    if (!name||!*name) return 1;
    size_t length=strnlen(name,ESP_ACTOR_NAME);
    if (length==ESP_ACTOR_NAME) return 1;
    EspWatchedActor keyByName={0};
    memcpy(keyByName.name,name,length);
    const EspWatchedActor *definition=bsearch(&keyByName,espActors,espActorCount,sizeof *espActors,esp_actor_compare);
    if (!definition) return 1;
    float range=definition->distance*definition->distance;
    if (!(distance<=range)) return 1;
    EspTarget *target=esp_add_candidate(actor,definition->actor,UINT32_MAX,instance,pos,distance,range);
    if (target) {
        esp_live_basis(actor,target->basis);
        if (definition->kind==ESP_CHEST) target->state=esp_live_chest_state(actor);
    }
    return espCandidateCount<ESP_LIMIT;
}

/* Match poses while ActorMgr owns the actor. Cached addresses are only comparison keys.
   The generation guards reuse, and actors that unload disappear on the next frame. */
static int esp_visit_pose(const uint8_t *actor,void *context) {
    EspLiveSample *sample=context;
    EspCandidate key={.actor=(uintptr_t)actor};
    const EspCandidate *entry=bsearch(&key,espCandidates,espCandidateCount,sizeof *espCandidates,esp_candidate_compare);
    if (!entry) return 1;
    float pos[3];
    memcpy(pos,actor+GAME_ACTOR_POS,sizeof pos);
    float distance=esp_distance_squared(pos,sample->player);
    uint32_t generation=pickup_word(actor,0x10);
    while (entry>espCandidates&&entry[-1].actor==key.actor) entry--;
    for (;entry<espCandidates+espCandidateCount&&entry->actor==key.actor&&espPoseCount<ESP_LIMIT;entry++) {
        if (entry->generation!=generation||!(distance<=entry->rangeSquared)) continue;
        EspTarget *out=&espPoseTargets[espPoseCount++];
        *out=entry->target;
        memcpy(out->position,pos,sizeof pos);
        out->distance=sqrtf(distance);
        if (out->placement==UINT32_MAX||espPlacements[out->placement].kind!=ESP_KOROK) esp_live_basis(actor,out->basis);
    }
    return espPoseCount<ESP_LIMIT;
}

static uint32_t esp_scene_hash(const char *scene) {
    uint32_t hash=2166136261u;
    for (const unsigned char *c=(const void *)scene;*c;c++) hash=(hash^*c)*16777619u;
    return hash;
}

static int esp_map(char *scene,size_t size,const float *position,int *stable) {
    if (espReadScene&&pickup_ptr(espImage,0x3ad76f0)) {
        EspSceneName name={scene,(int)size};
        espReadScene(&name);
    }
    if (!strcmp(scene,"TitleScene")) {
        *stable=0;
        return ESP_INTERIOR;
    }
    int interior=*scene&&strncmp(scene,"MainField",9)&&strncmp(scene,"MinusField",10);
    int depth=!strncmp(scene,"MinusField",10);
    *stable=1;
    void *banc=(void *)pickup_ptr(espImage,0x3add238);
    if (banc&&espBancSlot&&espBancType) {
        void *slot=espBancSlot(banc,6);
        *stable=0;
        if (slot) {
            uintptr_t vtable=pickup_ptr(slot,0);
            if (vtable) {
                void *(*cast)(void *,void *)=(void *)pickup_ptr((const void *)vtable,0);
                const uint8_t *sceneData=cast?cast(slot,espBancType()):NULL;
                if (sceneData) {
                    /* QueryBancLoadMgrIsStable reads bit 2 of this component word. */
                    *stable=(pickup_word(sceneData,0xed30)&4)!=0;
                    depth|=(unsigned)(sceneData[0xed2c]-1)<8;
                }
            }
        }
    } else {
        depth|=position[1]<-300;
    }
    return interior?ESP_INTERIOR:depth?ESP_DEPTHS:ESP_FIELD;
}

static void esp_tick(void *player) {
    if (!atomic_load(&espEnabled)||!runtime_esp_available()) return;
    if (pthread_mutex_trylock(&espLock)) return;
    uint64_t now=esp_clock();
    const uint8_t *actor=(const void *)pickup_ptr(player,0x18);
    void *data=*espGameData;
    if (!actor||!data) {
        espLastSample=0;
        espFrame.count=0;
        pthread_mutex_unlock(&espLock);
        return;
    }
    float pos[3];
    memcpy(pos,actor+GAME_ACTOR_POS,sizeof pos);
    EspLiveSample sample={.player=pos};
    if (!espLastSample||now-espLastSample>=100000000||espSamplePlayer!=(uintptr_t)actor) {
        espLastSample=now;
        espSamplePlayer=(uintptr_t)actor;
        espCandidateCount=0;
        char scene[80]={0};
        int stable;
        int map=esp_map(scene,sizeof scene,pos,&stable);
        if (!stable) {
            espFrame.count=0;
            pthread_mutex_unlock(&espLock);
            return;
        }
        uint32_t sceneHash=map==ESP_INTERIOR?esp_scene_hash(scene):0;
        sample.sceneHash=sceneHash;
        sample.map=map;
        if (espPlacementCount) memset(espLiveSeen,0,espPlacementCount);
        if (!live_actor_visit(esp_visit_actor,&sample)&&!espCandidateCount) {
            espLastSample=0;
            pthread_mutex_unlock(&espLock);
            return;
        }
        for (size_t i=0;i<espPlacementCount&&espCandidateCount<ESP_LIMIT;i++) {
            const EspPlacement *p=espPlacements+i;
            if (p->map!=map||p->sceneHash!=sceneHash||espLiveSeen[i]||!esp_has_map_fallback(p->kind)) continue;
            float d=esp_distance_squared(p->position,pos);
            float range=p->distance*p->distance;
            if (!(d<=range)) continue;
            EspTarget *target=esp_add_candidate(NULL,p->actor,(uint32_t)i,p->instance,p->position,d,range);
            esp_placement_basis(p,target->basis);
        }
        for (size_t i=0;i<espCandidateCount;i++) {
            EspTarget *target=&espCandidates[i].target;
            if (target->placement!=UINT32_MAX)
                target->state=esp_progress_state(data,&espPlacements[target->placement]);
            espFrame.targets[i]=*target;
        }
        espFrame.count=espCandidateCount;
        qsort(espCandidates,espCandidateCount,sizeof *espCandidates,esp_candidate_compare);
    } else {
        espPoseCount=0;
        size_t i=0;
        for (;i<espCandidateCount&&!espCandidates[i].actor;i++) {
            EspTarget target=espCandidates[i].target;
            float d=esp_distance_squared(target.position,pos);
            if (!(d<=espCandidates[i].rangeSquared)) continue;
            target.distance=sqrtf(d);
            espPoseTargets[espPoseCount++]=target;
        }
        if (i<espCandidateCount&&!live_actor_visit(esp_visit_pose,&sample)) {
            pthread_mutex_unlock(&espLock);
            return;
        }
        memcpy(espFrame.targets,espPoseTargets,espPoseCount*sizeof *espPoseTargets);
        espFrame.count=espPoseCount;
    }
    espLastPose=now;
    pthread_mutex_unlock(&espLock);
}

static void esp_install(Module *m) {
    if (!runtime_pickup_available()||m->size<=0x3add240||pickup_word(m->base,0xb33e8)!=0xa9bd7bfd||
        !live_actor_install(m)) return;
    uint32_t call=pickup_word(m->base,0xbea74);
    if (call==0x97ffd25d) {
        if (!cheat_hook_call(m,0xbea74,call,(void *)esp_view,NULL,0)) return;
    } else if (!g_vr_headlook) {
        return;
    }
    espImage=m->base;
    espNativeView=(void *)(m->base+0xb33e8);
    espGameData=(void **)(m->base+0x3ad66b0);
    if (pickup_word(m->base,0x1995210)==0xa9bc7bfd) espReadScene=(void *)(m->base+0x1995210);
    if (pickup_word(m->base,0x89f9b0)==0xa9be7bfd&&pickup_word(m->base,0x1ee56b8)==0x38686808&&
        pickup_word(m->base,0x25e190c)==0x53020921) {
        espBancSlot=(void *)(m->base+0x89f9b0);
        espBancType=(void *)(m->base+0xb00edc);
    }
    if (pickup_word(m->base,0x3cf578)==0x340007a2) espReadEnum=(void *)(m->base+0x3cf578);
    if (pickup_word(m->base,0x4561c)==0x340007a2) espReadBool=(void *)(m->base+0x4561c);
    if (pickup_word(m->base,0x2ab6d34)==0xb4000322) espReadGuid=(void *)(m->base+0x2ab6d34);
    if (pickup_word(m->base,0x4f91c0)==0xf9411408&&pickup_word(m->base,0xb9f3dc)==0xb9418808&&
        pickup_word(m->base,0x1953160)==0x38604908) {
        espActorBlackboard=(void *)(m->base+0x4f91c0);
        espBlackboardBoolIndex=(void *)(m->base+0xb9f3dc);
    }
    atomic_store(&espProgress[ESP_SHRINE],!!espReadEnum);
    atomic_store(&espProgress[ESP_LIGHTROOT],!!espReadEnum);
    atomic_store(&espProgress[ESP_KOROK],!!espReadEnum&&!!espReadBool);
    atomic_store(&espProgress[ESP_BOSS],!!espReadBool);
    atomic_store(&espProgress[ESP_DISPENSER],!!espReadBool);
    atomic_store(&espProgress[ESP_CHEST],espReadGuid||espActorBlackboard);
    atomic_store(&espAvailable,1);
}
