/* The editors share the observed PlayerComponent simulation call with pickup assist.
   AppKit communicates in copied snapshots and commands; its thread never calls the game. */
#pragma once
#include "game_editors.h"

#if !TARGET_OS_IPHONE && defined(TOTK_GAME_V143)
#include "player_editor_v143.h"
#include "inventory_bow_v143.h"
#include "inventory_editor_v143.h"

static pthread_mutex_t editors_lock = PTHREAD_MUTEX_INITIALIZER;
static atomic_flag editors_in_tick = ATOMIC_FLAG_INIT;
static _Atomic int editors_visible, editors_support;
static _Atomic uint64_t editors_save_epoch;
static GameEditorSnapshot editors_snapshot, editors_next;
static GameEditorCommand editors_request,editors_verification;
static uint64_t editors_serial, editors_queued, editors_running, editors_session, editors_latest;
static uint64_t editors_verify_id, editors_verify_until;
static uintptr_t editors_actor, editors_player, editors_save;
static uintptr_t *editors_pouch_root, *editors_save_root;
static uint32_t editors_world_frame;
static uint32_t editors_bank;
static void (*editors_native_life_init)(void *);

static uint32_t editors_spawn_parameter(const void *params,size_t tableOffset,uint32_t key) {
    const uint32_t *buckets=(const uint32_t *)pickup_ptr(params,tableOffset);
    uint32_t capacity=pickup_word(params,tableOffset+0xc);
    if(!buckets||!capacity)return UINT32_MAX;
    uint32_t index=key%capacity;
    for(uint32_t i=0;i<capacity;i++){
        size_t at=(size_t)index*2;
        if(buckets[at]==key)return buckets[at+1];
        if(!buckets[at])break;
        if(++index==capacity)index=0;
    }
    return UINT32_MAX;
}

static void editors_restore_equipment_life(void *life) {
    editors_native_life_init(life);
    const void *current=(const void *)pickup_ptr(life,0x1830);
    uint8_t *maximum=(uint8_t *)pickup_ptr(life,0x1838);
    if(!current||!maximum)return;
    int32_t restored=(int32_t)pickup_word(current,8),limit=(int32_t)pickup_word(maximum,8);
    if(limit<=0||restored<=limit)return;

    const void *owner=(const void *)pickup_ptr(life,0x18);
    const void *components=owner?(const void *)pickup_ptr(owner,0x228):NULL;
    const void *actorInfo=components?(const void *)pickup_ptr(components,0):NULL;
    const void *params=actorInfo?(const void *)pickup_ptr(actorInfo,0x10):NULL;
    if(!params)return;

    /* Equipment factory parameters accompany a stored, explicit Life_InitLife. An active item and its fused
       child can have both equipment flags present and false. Honor any separately supplied Life_InitMaxLife. */
    uint32_t size=pickup_word(params,0x198);
    if(editors_spawn_parameter(params,0x1c8,0x250fd917)>=size||
       editors_spawn_parameter(params,0x1c8,0xa1b41e93)>=size)return;
    const int32_t *values=(const int32_t *)pickup_ptr(params,0xb0);
    uint32_t count=pickup_word(params,0xa8);
    uint32_t initial=editors_spawn_parameter(params,0xd8,0xf8dbb7fc);
    uint32_t initialMaximum=editors_spawn_parameter(params,0xd8,0x58c04b8a);
    if(!values||initial>=count||values[initial]!=restored||initialMaximum<count)return;
    memcpy(maximum+8,&restored,sizeof restored);
}

static int editors_equipment_life_install(Module *m) {
    static const struct {uint64_t offset;uint32_t word;} calls[]={
        {0xae474c,0x9400060d},{0xe29d08,0x97f2f09e},
    };
    for(size_t i=0;i<sizeof calls/sizeof *calls;i++){
        uint32_t observed=0;
        if(calls[i].offset+4<=m->text_end)memcpy(&observed,m->base+calls[i].offset,4);
        if(observed!=calls[i].word)return 0;
    }
    uint64_t stub=cheat_reserve_stub(m,32);
    if(stub==UINT64_MAX)return 0;
    editors_native_life_init=(void *)(m->base+0xae5f80);
    uint64_t callback=(uintptr_t)runtime_hle_wrap_named((void *)editors_restore_equipment_life,"TOTK editor equipment life");
    uint32_t code[8]={0x580000d0,0xd61f0200,0xd503201f,0xd503201f,0xd503201f,0xd503201f,0,0};
    memcpy(code+6,&callback,sizeof callback);
    memcpy(m->base+stub,code,sizeof code);
    for(size_t i=0;i<sizeof calls/sizeof *calls;i++){
        uint32_t call=branch(calls[i].offset,stub)|0x80000000u;
        memcpy(m->base+calls[i].offset,&call,4);
    }
    return 1;
}

int runtime_editors_available(void) {
    return atomic_load_explicit(&editors_support,memory_order_acquire);
}

void runtime_editors_open(int editor) {
    pthread_mutex_lock(&editors_lock);
    if(editor!=atomic_load_explicit(&editors_visible,memory_order_relaxed)){
        ++editors_session;
        ++editors_snapshot.generation;
        ++editors_snapshot.revision;
        editors_snapshot.ready=0;
        editors_snapshot.blocked=GE_EDIT_LOADING;
        editors_snapshot.count=0;
        memset(&editors_snapshot.player,0,sizeof editors_snapshot.player);
        editors_snapshot.resultID=0;
        editors_queued=0;
        if(editors_verify_id){
            editors_verify_id=0;
            editors_running=0;
        }
        editors_latest=0;
        atomic_store_explicit(&editors_visible,editor,memory_order_release);
    }
    pthread_mutex_unlock(&editors_lock);
}

static int editors_fresh(uint64_t now) {
    return editors_latest && now>=editors_latest && now-editors_latest<1000000000ULL;
}

void runtime_editors_save_opened(void) {
    atomic_fetch_add_explicit(&editors_save_epoch,1,memory_order_relaxed);
    if(!atomic_load_explicit(&editors_visible,memory_order_acquire))return;
    pthread_mutex_lock(&editors_lock);
    ++editors_snapshot.generation;
    ++editors_snapshot.revision;
    editors_snapshot.ready=0;
    editors_snapshot.blocked=GE_EDIT_LOADING;
    editors_snapshot.count=0;
    memset(&editors_snapshot.player,0,sizeof editors_snapshot.player);
    editors_latest=0;
    if(editors_queued){
        editors_snapshot.resultID=editors_queued;
        editors_snapshot.result=GE_STALE;
        editors_queued=0;
    }
    pthread_mutex_unlock(&editors_lock);
}

void runtime_editors_snapshot(GameEditorSnapshot *out) {
    pthread_mutex_lock(&editors_lock);
    int fresh=editors_fresh(runtime_now_ns());
    if(!fresh&&(editors_queued||editors_verify_id)){
        editors_snapshot.resultID=editors_queued?editors_queued:editors_verify_id;
        editors_snapshot.result=editors_queued?GE_STALE:GE_FAILED;
        editors_queued=0;
        if(editors_verify_id)editors_running=editors_verify_id=0;
    }
    size_t bytes=offsetof(GameEditorSnapshot,items)+editors_snapshot.count*sizeof out->items[0];
    memcpy(out,&editors_snapshot,bytes);
    if(!fresh){
        out->ready=0;
        out->count=0;
        out->blocked=GE_EDIT_LOADING;
        out->player.writable=0;
    }
    pthread_mutex_unlock(&editors_lock);
}

GameEditorStatus runtime_editors_submit(const GameEditorCommand *command,uint64_t *requestID) {
    if(!command||!requestID||command->kind<GE_PLAYER_APPLY||command->kind>GE_ITEM_COPY)return GE_INVALID;
    int player=command->kind==GE_PLAYER_APPLY;
    if(player&&(unsigned)command->group>=GE_GROUP_COUNT)return GE_INVALID;
    pthread_mutex_lock(&editors_lock);
    GameEditorStatus result=GE_UNAVAILABLE;
    uint32_t ready=player?GE_READY_PLAYER:GE_READY_ITEMS;
    if(command->generation!=editors_snapshot.generation)result=GE_STALE;
    else if(editors_running||editors_queued)result=GE_BUSY;
    else if((editors_snapshot.ready&ready)&&editors_fresh(runtime_now_ns())){
        editors_request=*command;
        editors_queued=++editors_serial;
        *requestID=editors_queued;
        result=GE_PENDING;
    }
    pthread_mutex_unlock(&editors_lock);
    return result;
}

static GameEditorBlock editors_block(uintptr_t actor) {
    if(runtime_fs_save_busy())return GE_EDIT_SAVING;
    if(pickup_word((void *)actor,0x5ac)&0x40)return GE_EDIT_PAUSED;
    uintptr_t pouch=*editors_pouch_root;
    if(!pouch)return GE_EDIT_LOADING;
    if(pickup_word((void *)pouch,0x1ad8)||pickup_word((void *)pouch,0x1ce8))return GE_EDIT_HOLDING;
    return GE_EDIT_OPEN;
}

static int editors_confirm_player(const GameEditorCommand *cmd,const GameEditorPlayer *live) {
    const GameEditorPlayer *wanted=&cmd->player;
    uint32_t change=cmd->changed;
    if(!(live->readable&(1u<<cmd->group)))return 0;
    switch(cmd->group){
        case GE_LIFE:
            return (!(change&1)||live->life==wanted->life) &&
                   (!(change&2)||live->maxLife==wanted->maxLife) &&
                   (!(change&4)||live->extraLife==wanted->extraLife) &&
                   (!(change&8)||live->brokenLife==wanted->brokenLife);
        case GE_STAMINA:
            return (!(change&1)||fabsf(live->stamina-wanted->stamina)<=10.0f) &&
                   (!(change&2)||fabsf(live->maxStamina-wanted->maxStamina)<0.5f) &&
                   (!(change&4)||fabsf(live->extraStamina-wanted->extraStamina)<0.5f);
        case GE_ENERGY:return live->batteryCells==wanted->batteryCells;
        case GE_BUFF:
            return (!(change&1)||live->buffType==wanted->buffType) &&
                   (!(change&2)||live->buffLevel==wanted->buffLevel) &&
                   (!(change&4)||fabsf(live->buffSeconds-wanted->buffSeconds)<=0.5f);
        case GE_SLOTS:
            for(unsigned i=0;i<3;i++)if((change&(1u<<i))&&live->slots[i]!=wanted->slots[i])return 0;
            return 1;
        case GE_STABLE:return live->stablePoints==wanted->stablePoints;
        case GE_RUPEES:return live->rupees==wanted->rupees;
        default:return 0;
    }
}

static void game_editors_tick(void *player) {
    if(!runtime_editors_available())return;
    if(atomic_flag_test_and_set_explicit(&editors_in_tick,memory_order_acquire))return;
    int inventory_pending=inventory_editor_in_flight();
    if(!inventory_pending&&!atomic_load_explicit(&editors_visible,memory_order_acquire))goto finish;
    uintptr_t actor=pickup_ptr(player,0x18);
    uintptr_t components=actor?pickup_ptr((void *)actor,0x228):0;
    if(!components||pickup_ptr((void *)components,0x3a8)!=(uintptr_t)player)goto finish;
    uintptr_t save=*editors_save_root;
    uintptr_t pouch=*editors_pouch_root;
    uint32_t bank=pouch?pickup_word((void *)pouch,0x188):UINT32_MAX;
    uint32_t frame=pickup_word((void *)actor,0x5b4);
    uint64_t now=runtime_now_ns();
    /* The actor's suspension flag and the pouch's pending hold lists are independent of the active interaction prompt. */
    GameEditorBlock blocked=save?editors_block(actor):GE_EDIT_LOADING;
    uint64_t save_epoch=atomic_load_explicit(&editors_save_epoch,memory_order_relaxed);
    if(inventory_pending){
        inventory_editor_service(player,blocked==GE_EDIT_OPEN,save_epoch);
        if(blocked==GE_EDIT_OPEN&&inventory_editor_in_flight())blocked=GE_EDIT_EQUIPMENT;
    }
    int writable=blocked==GE_EDIT_OPEN;
    GameEditorCommand command={0};
    uint64_t id=0,session,generation,verify_until=0;
    GameEditorStatus result=GE_OK;

    pthread_mutex_lock(&editors_lock);
    int editor=atomic_load_explicit(&editors_visible,memory_order_relaxed);
    if(!editor){pthread_mutex_unlock(&editors_lock);goto finish;}
    if(actor!=editors_actor||(uintptr_t)player!=editors_player||save!=editors_save||bank!=editors_bank||
        frame<editors_world_frame||
        (editors_latest&&!editors_fresh(now))){
        ++editors_snapshot.generation;
        ++editors_snapshot.revision;
        editors_snapshot.ready=0;
        editors_actor=actor;
        editors_player=(uintptr_t)player;
        editors_save=save;
        editors_bank=bank;
    }
    editors_world_frame=frame;
    session=editors_session;
    generation=editors_snapshot.generation;
    if(editors_queued){
        id=editors_running=editors_queued;
        editors_queued=0;
        command=editors_request;
        if(command.generation!=generation)result=GE_STALE;
        else if(!writable)result=GE_BUSY;
    }else if(editors_verify_id){
        id=editors_verify_id;
        verify_until=editors_verify_until;
        command=editors_verification;
        result=command.generation==generation?GE_PENDING:GE_STALE;
    }else if(editors_latest&&now-editors_latest<125000000ULL){
        pthread_mutex_unlock(&editors_lock);
        goto finish;
    }
    pthread_mutex_unlock(&editors_lock);

    if(id&&!verify_until&&result==GE_OK){
        result=command.kind==GE_PLAYER_APPLY?player_editor_apply(player,&command):inventory_editor_apply(player,&command,save_epoch);
    }

    editors_next.ready=0;
    editors_next.count=0;
    memset(&editors_next.player,0,sizeof editors_next.player);
    int support=runtime_editors_available();
    if(save&&editor==GE_EDITOR_PLAYER&&(support&GE_READY_PLAYER)){
        player_editor_read(player,&editors_next.player);
        if(!writable)editors_next.player.writable=0;
        if(editors_next.player.readable)editors_next.ready|=GE_READY_PLAYER;
    }else if(save&&editor==GE_EDITOR_ITEMS&&(support&GE_READY_ITEMS)&&*editors_pouch_root){
        editors_next.count=inventory_editor_read(player,editors_next.items,GE_MAX_ITEMS);
        if(writable)editors_next.ready|=GE_READY_ITEMS;
    }
    if(id&&result==GE_PENDING){
        if(verify_until){
            if(command.kind==GE_PLAYER_APPLY){
                if(editors_confirm_player(&command,&editors_next.player))result=GE_OK;
            }else result=inventory_editor_poll(player,&command);
            if(result==GE_PENDING&&now>=verify_until)result=GE_FAILED;
        }else verify_until=now+(command.kind==GE_PLAYER_APPLY?2000000000ULL:7000000000ULL);
    }

    pthread_mutex_lock(&editors_lock);
    if(session==editors_session&&generation==editors_snapshot.generation){
        editors_snapshot.count=editors_next.count;
        editors_snapshot.ready=editors_next.ready;
        editors_snapshot.blocked=blocked;
        editors_snapshot.player=editors_next.player;
        memcpy(editors_snapshot.items,editors_next.items,editors_next.count*sizeof editors_next.items[0]);
        ++editors_snapshot.revision;
        editors_latest=runtime_now_ns();
        if(id&&result==GE_PENDING){
            editors_verification=command;
            editors_verify_id=id;
            editors_verify_until=verify_until;
        }else if(id){
            editors_verify_id=editors_running=0;
            editors_snapshot.resultID=id;
            editors_snapshot.result=result;
        }
    }else{
        if(session==editors_session&&id){
            editors_snapshot.resultID=id;
            editors_snapshot.result=GE_STALE;
        }
        editors_verify_id=editors_running=0;
    }
    pthread_mutex_unlock(&editors_lock);
finish:
    atomic_flag_clear_explicit(&editors_in_tick,memory_order_release);
}

static void game_editors_install(Module *m) {
    if(!runtime_pickup_available()||0x3a81680>m->size)return;
    editors_pouch_root=(uintptr_t *)(m->base+0x3a81678);
    editors_save_root=(uintptr_t *)pickup_ptr(m->base,0x395dff0);
    if(!editors_save_root)return;
    int support=0;
    if(player_editor_install(m))support|=GE_READY_PLAYER;
    if(inventory_editor_install(m)&&editors_equipment_life_install(m)){
        support|=GE_READY_ITEMS;
        inventory_bow_install(m);
    }
    atomic_store_explicit(&editors_support,support,memory_order_release);
    fprintf(stderr,"[editors] 1.4.3 player=%d inventory=%d bow_shots=%d\n",
            !!(support&GE_READY_PLAYER),!!(support&GE_READY_ITEMS),inventory_bow_supported);
}
#endif
