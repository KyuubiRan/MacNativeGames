#pragma once
#include <stdatomic.h>
#include "entity_esp.h"

static NSString *esp_text(const char *zh,const char *en) { return @(TOTK_UI(zh,en)); }
static NSString *esp_kind_key(int kind) {
    static NSString *const keys[]={@"resource",@"enemy",@"boss",@"chest",@"shrine",@"lightroot",@"dispenser",@"korok",@"animal",@"npc"};
    return keys[kind];
}
static NSString *esp_kind_name(int kind) {
    static const char *const zh[]={"资源","怪物","首领","宝箱","神庙","地底树根","左纳乌装置制造机","克洛格","动物","NPC"};
    static const char *const en[]={"Resources","Monsters","Bosses","Treasure chests","Shrines","Lightroots","Zonai device dispensers","Koroks","Animals","NPCs"};
    return esp_text(zh[kind],en[kind]);
}
static NSString *esp_chest_label(NSDictionary *entry,NSDictionary *itemNames,NSString *language) {
    NSString *item=entry[@"item"];
    if (!item) return nil;
    NSDictionary<NSString *,NSString *> *names=itemNames[item];
    NSString *name=names[language]?:names[@"USen"];
    if (!name.length) return nil;
    NSString *chest=esp_text("宝箱","Treasure chest");
    NSInteger count=[entry[@"itemCount"] integerValue];
    return count>1?[NSString stringWithFormat:@"%@(%@x%ld)",chest,name,(long)count]:
        [NSString stringWithFormat:@"%@(%@)",chest,name];
}
static int esp_kind(NSString *key) {
    for (int i=0;i<ESP_KIND_COUNT;i++) if ([key isEqualToString:esp_kind_key(i)]) return i;
    return -1;
}
static NSString *esp_group_key(int kind) {
    return [@"group." stringByAppendingString:esp_kind_key(kind)];
}
static int esp_group_kind(NSString *key) {
    return [key hasPrefix:@"group."]?esp_kind([key substringFromIndex:6]):-1;
}
static BOOL esp_entity_collection(int kind) {
    return kind==ESP_CHEST||kind==ESP_SHRINE||kind==ESP_LIGHTROOT||kind==ESP_DISPENSER||kind==ESP_KOROK;
}
static BOOL esp_live_kind(int kind) {
    return kind==ESP_ENEMY||kind==ESP_BOSS||kind==ESP_ANIMAL||kind==ESP_NPC||kind==ESP_CHEST||kind==ESP_RESOURCE;
}
typedef NS_ENUM(NSInteger, ESPBrowse) {
    ESPBrowseAll, ESPBrowseCommon, ESPBrowseEnemy, ESPBrowseBoss, ESPBrowseAnimal, ESPBrowsePlant,
    ESPBrowseNPC, ESPBrowseSpecial, ESPBrowseOther, ESPBrowseCount
};
static NSString *esp_browse_title(ESPBrowse category) {
    static const char *const zh[]={"全部","常用","敌对怪物","首领","动物","植物","NPC","特殊","其他"};
    static const char *const en[]={"All","Common","Hostile monsters","Bosses","Animals","Plants","NPCs","Special","Other"};
    return esp_text(zh[category],en[category]);
}
static ESPBrowse esp_actor_category(NSDictionary *actor) {
    static NSString *const keys[]={@"enemy",@"boss",@"animal",@"plant",@"npc",@"special",@"other"};
    for (NSInteger i=0;i<ESPBrowseCount-ESPBrowseEnemy;i++)
        if ([actor[@"category"] isEqual:keys[i]]) return ESPBrowseEnemy+i;
    switch (esp_kind(actor[@"kind"])) {
        case ESP_ENEMY:return ESPBrowseEnemy;
        case ESP_BOSS:return ESPBrowseBoss;
        case ESP_ANIMAL:return ESPBrowseAnimal;
        case ESP_NPC:return ESPBrowseNPC;
        case ESP_SHRINE:case ESP_LIGHTROOT:case ESP_DISPENSER:case ESP_KOROK:return ESPBrowseSpecial;
        default:return ESPBrowseOther;
    }
}
static NSArray<NSString *> *esp_states(int kind) {
    switch (kind) {
        case ESP_SHRINE: return @[esp_text("未激活","Unactivated"),esp_text("已激活未通关","Activated, not cleared"),esp_text("已通关","Cleared")];
        case ESP_CHEST: return @[esp_text("未开启","Unopened"),esp_text("已开启","Opened")];
        case ESP_BOSS: return @[esp_text("未讨伐","Never defeated"),esp_text("已讨伐","Defeated")];
        case ESP_LIGHTROOT: return @[esp_text("未点亮","Unlit"),esp_text("已点亮","Lit")];
        case ESP_KOROK: return @[esp_text("未完成","Unsolved"),esp_text("已完成","Solved")];
        default: return @[];
    }
}
static NSDictionary<NSString *,NSDictionary *> *espKorokTypes;
static NSArray<NSString *> *esp_subtypes(int kind) {
    if (kind==ESP_CHEST) return @[@"regular",@"hidden"];
    if (kind==ESP_SHRINE) return @[@"regular",@"crystal"];
    if (kind==ESP_KOROK) return [espKorokTypes.allKeys sortedArrayUsingSelector:@selector(compare:)]?:@[];
    return @[];
}
static NSString *esp_subtype_name(int kind,NSString *value) {
    if (kind==ESP_CHEST) return [value isEqualToString:@"hidden"]?esp_text("隐藏","Hidden"):esp_text("普通","Ordinary");
    if (kind==ESP_SHRINE) return [value isEqualToString:@"crystal"]?esp_text("水晶搬运挑战","Crystal transport"):esp_text("其他神庙","Other shrines");
    if (kind!=ESP_KOROK) return @"";
    return espKorokTypes[value?:@"other"][esp_text("name","nameEn")]?:esp_text("其他挑战","Other challenges");
}
static NSURL *esp_settings_url(void) {
    const char *controls=getenv("TOTK_CONTROLS");
    if (!controls||!*controls) return nil;
    NSString *path=[[NSFileManager defaultManager] stringWithFileSystemRepresentation:controls length:strlen(controls)];
    return [NSURL fileURLWithPath:[[path stringByDeletingLastPathComponent] stringByAppendingPathComponent:@"entity-esp.json"]];
}
static uint32_t esp_scene_key(NSString *key) {
    uint32_t hash=2166136261u;
    for (const unsigned char *c=(const void *)key.UTF8String;*c;c++) hash=(hash^*c)*16777619u;
    return hash;
}
static uint32_t esp_hash(NSString *key) {
    const unsigned char *bytes=(const void *)key.UTF8String;
    size_t length=strlen((const char *)bytes);
    uint32_t h=0;
    for (size_t i=0;i<length;) {
        uint32_t word=0;
        size_t n=MIN(4,length-i);
        for (size_t j=0;j<n;j++) word|=(uint32_t)bytes[i+j]<<(8*j);
        word*=0xcc9e2d51u;
        word=(word<<15)|(word>>17);
        h^=word*0x1b873593u;
        if (n==4) h=((h<<13)|(h>>19))*5+0xe6546b64u;
        i+=n;
    }
    h^=(uint32_t)length;
    h=(h^(h>>16))*0x85ebca6bu;
    h=(h^(h>>13))*0xc2b2ae35u;
    return h^(h>>16);
}
static NSColor *esp_color(NSString *hex) {
    unsigned rgb=0;
    [[NSScanner scannerWithString:hex] scanHexInt:&rgb];
    return [NSColor colorWithSRGBRed:((rgb>>16)&255)/255.0 green:((rgb>>8)&255)/255.0 blue:(rgb&255)/255.0 alpha:1];
}
static NSString *esp_rgb(NSColor *value) {
    NSColor *color=[value colorUsingColorSpace:NSColorSpace.sRGBColorSpace];
    return [NSString stringWithFormat:@"%02x%02x%02x",(int)lround(color.redComponent*255),
        (int)lround(color.greenComponent*255),(int)lround(color.blueComponent*255)];
}
static BOOL esp_vector(id value,float *out,NSUInteger count) {
    if (![value isKindOfClass:NSArray.class]||[value count]!=count) return NO;
    for (NSUInteger i=0;i<count;i++) {
        if (![value[i] isKindOfClass:NSNumber.class]||!isfinite([value[i] floatValue])) return NO;
        out[i]=[value[i] floatValue];
    }
    return YES;
}

static int esp_filter_distance(NSDictionary *filter,int globalDistance) {
    NSNumber *distance=filter[@"distance"];
    if (![filter[@"overrideDistance"] boolValue]||![distance isKindOfClass:NSNumber.class]) return globalDistance;
    return MAX(1,MIN(ESP_MAX_DISTANCE,distance.intValue));
}

@interface TOTKESPCatalog : NSObject
@property(copy) NSDictionary<NSString *,NSDictionary *> *actors;
@property(copy) NSDictionary<NSString *,NSDictionary<NSString *,NSString *> *> *chestItems;
@property(copy) NSArray<NSString *> *keys;
@property(copy) NSDictionary<NSString *,NSNumber *> *indexes;
@property(copy) NSArray<NSDictionary *> *placements;
@property(copy) NSArray<NSDictionary *> *selected;
@property(copy) NSArray<NSArray<NSString *> *> *browseRows;
@property(copy) NSDictionary<NSString *,NSArray<NSString *> *> *memberIDs;
@property(strong) NSMutableDictionary<NSString *,NSDictionary *> *watch;
@property(copy) NSArray<NSColor *> *colors;
@property BOOL enabled,showName,showID,showDistance;
@property int shapes,distance;
-(void)apply;
-(void)save;
-(NSString *)name:(NSString *)key;
-(NSString *)canonicalActor:(NSString *)key;
-(NSDictionary *)watchForActor:(NSString *)actor kind:(int)kind;
@end

static _Atomic int espPresentationWanted;

@implementation TOTKESPCatalog
-(instancetype)init {
    if (!(self=[super init])) return nil;
    NSData *data=[NSData dataWithContentsOfFile:@"build/esp-v143.json"];
    id catalog=data?[NSJSONSerialization JSONObjectWithData:data options:0 error:NULL]:nil;
    if ([catalog isKindOfClass:NSDictionary.class]&&[catalog[@"version"] isEqual:@1]) {
        _actors=catalog[@"actors"];
        _chestItems=catalog[@"chestItems"];
        _placements=catalog[@"placements"];
        espKorokTypes=catalog[@"korokTypes"];
    }
    _keys=[_actors.allKeys sortedArrayUsingSelector:@selector(compare:)];
    NSMutableDictionary *indexes=[NSMutableDictionary dictionary];
    [_keys enumerateObjectsUsingBlock:^(NSString *key,NSUInteger idx,BOOL *stop){(void)stop;indexes[key]=@(idx);}];
    _indexes=indexes;
    [self buildBrowseRows];
    _showName=YES;
    _showDistance=YES;
    _distance=350;
    _shapes=ESP_LINE|ESP_BOX2D;
    _colors=@[esp_color(@"ffd56c"),esp_color(@"69f0dd"),esp_color(@"ab9cff")];
    _watch=[NSMutableDictionary dictionary];
    BOOL repairEnable=NO;
    NSURL *url=esp_settings_url();
    NSData *settings=url?[NSData dataWithContentsOfURL:url]:nil;
    if (settings.length&&settings.length<=256*1024) {
        id saved=[NSJSONSerialization JSONObjectWithData:settings options:0 error:NULL];
        if ([saved isKindOfClass:NSDictionary.class]&&[saved[@"version"] isEqual:@1]) {
            _enabled=[saved[@"enabled"] boolValue];
            _showName=[saved[@"showName"] boolValue];
            _showID=[saved[@"showID"] boolValue];
            if ([saved[@"showDistance"] isKindOfClass:NSNumber.class]) _showDistance=[saved[@"showDistance"] boolValue];
            _distance=MAX(1,MIN(ESP_MAX_DISTANCE,[saved[@"distance"] intValue]));
            int savedShapes=[saved[@"shapes"] intValue];
            /* Older versions ORed the enable button's default tag (-1) into shapes. */
            repairEnable=savedShapes==-1;
            if (repairEnable) _enabled=YES;
            _shapes=savedShapes&(ESP_LINE|ESP_BOX2D|ESP_BOX3D);
            if ((_shapes&ESP_BOX2D)&&(_shapes&ESP_BOX3D)) _shapes&=~ESP_BOX2D;
            NSArray *colors=saved[@"colors"];
            if ([colors isKindOfClass:NSArray.class]&&colors.count==3&&
                [colors[0] isKindOfClass:NSString.class]&&[colors[1] isKindOfClass:NSString.class]&&[colors[2] isKindOfClass:NSString.class])
                _colors=@[esp_color(colors[0]),esp_color(colors[1]),esp_color(colors[2])];
            NSDictionary *watch=saved[@"watch"];
            if ([watch isKindOfClass:NSDictionary.class]) {
                [self loadWatch:watch];
            }
        }
    }
    [self apply];
    if (repairEnable) [self save];
    return self;
}
-(NSString *)name:(NSString *)key {
    int group=esp_group_kind(key);
    return group>=0?esp_kind_name(group):(self.actors[key][esp_text("name","nameEn")]?:key);
}
-(NSString *)canonicalActor:(NSString *)key {
    NSDictionary *actor=self.actors[key];
    NSString *variantOf=actor[@"variantOf"];
    if ([variantOf isKindOfClass:NSString.class]&&[self.actors[variantOf][@"kind"] isEqual:actor[@"kind"]])
        return variantOf;
    return key;
}
-(NSDictionary *)watchForActor:(NSString *)actor kind:(int)kind {
    return self.watch[[self canonicalActor:actor]]?:self.watch[esp_group_key(kind)];
}
-(void)buildBrowseRows {
    NSMutableArray<NSMutableArray<NSString *> *> *rows=[NSMutableArray arrayWithCapacity:ESPBrowseCount];
    for (NSInteger i=0;i<ESPBrowseCount;i++) [rows addObject:[NSMutableArray array]];
    NSMutableDictionary<NSString *,NSMutableArray<NSString *> *> *members=[NSMutableDictionary dictionary];
    NSMutableSet<NSString *> *seen=[NSMutableSet set];
    for (NSString *actor in self.keys) {
        NSDictionary *entry=self.actors[actor];
        int kind=esp_kind(entry[@"kind"]);
        if (kind<0) continue;
        BOOL collection=esp_entity_collection(kind);
        NSString *entryKey=collection?esp_group_key(kind):[self canonicalActor:actor];
        if (!members[entryKey]) members[entryKey]=[NSMutableArray array];
        [members[entryKey] addObject:actor];
        if ([seen containsObject:entryKey]) continue;
        [seen addObject:entryKey];
        [rows[ESPBrowseAll] addObject:entryKey];
        if (kind!=ESP_CHEST) {
            ESPBrowse category=collection?ESPBrowseSpecial:esp_actor_category(self.actors[entryKey]);
            [rows[category] addObject:entryKey];
        }
    }
    for (NSInteger i=0;i<ESPBrowseCount;i++) {
        [rows[i] sortUsingComparator:^NSComparisonResult(NSString *a,NSString *b){
            NSComparisonResult result=[[self name:a] localizedStandardCompare:[self name:b]];
            return result==NSOrderedSame?[a compare:b]:result;
        }];
    }
    NSArray *exploration=@[esp_group_key(ESP_SHRINE),esp_group_key(ESP_LIGHTROOT),esp_group_key(ESP_CHEST)];
    for (NSString *key in exploration) if ([seen containsObject:key]) [rows[ESPBrowseCommon] addObject:key];
    for (NSString *key in rows[ESPBrowseAll]) if (self.actors[key]&&[self.actors[key][@"favorite"] boolValue])
        [rows[ESPBrowseCommon] addObject:key];
    for (NSString *key in @[esp_group_key(ESP_KOROK),esp_group_key(ESP_DISPENSER)])
        if ([seen containsObject:key]) [rows[ESPBrowseCommon] addObject:key];
    self.browseRows=rows;
    self.memberIDs=members;
}
-(void)loadWatch:(NSDictionary *)watch {
    NSString *legacyBoss=esp_group_key(ESP_BOSS);
    NSDictionary *bossFilter=watch[legacyBoss];
    for (NSString *key in [watch.allKeys sortedArrayUsingSelector:@selector(compare:)]) {
        NSDictionary *filter=watch[key];
        if (![filter isKindOfClass:NSDictionary.class]||[key isEqualToString:legacyBoss]) continue;
        if (self.actors[key]) {
            NSString *canonical=[self canonicalActor:key];
            if ([canonical isEqualToString:key]||!self.watch[canonical]) self.watch[canonical]=filter;
        } else if (esp_group_kind(key)>=0) {
            self.watch[key]=filter;
        }
    }
    if ([bossFilter isKindOfClass:NSDictionary.class]) {
        for (NSString *key in self.browseRows[ESPBrowseBoss]) {
            if (!self.watch[key]&&esp_kind(self.actors[key][@"kind"])==ESP_BOSS) self.watch[key]=bossFilter;
        }
    }
}
-(void)save {
    NSDictionary *settings=@{@"version":@1,@"enabled":@(self.enabled),@"showName":@(self.showName),@"showID":@(self.showID),
        @"showDistance":@(self.showDistance),
        @"distance":@(self.distance),@"shapes":@(self.shapes),@"watch":self.watch,
        @"colors":@[esp_rgb(self.colors[0]),esp_rgb(self.colors[1]),esp_rgb(self.colors[2])]};
    NSData *data=[NSJSONSerialization dataWithJSONObject:settings options:NSJSONWritingSortedKeys error:NULL];
    NSURL *url=esp_settings_url();
    if (url&&![data writeToURL:url options:NSDataWritingAtomic error:NULL])
        fprintf(stderr,"[esp] could not save entity settings\n");
}
-(void)apply {
    self.selected=@[];
    atomic_store_explicit(&espPresentationWanted,self.enabled&&self.watch.count,memory_order_relaxed);
    if (!self.enabled||!self.watch.count) {
        runtime_esp_configure(NULL,0,NULL,0,self.distance,0);
        return;
    }
    NSMutableData *watch=[NSMutableData data],*placements=[NSMutableData data];
    NSMutableArray<NSDictionary *> *selected=[NSMutableArray array];
    for (NSString *actor in self.keys) {
        int kind=esp_kind(self.actors[actor][@"kind"]);
        if (!esp_live_kind(kind)) continue;
        NSDictionary *filter=[self watchForActor:actor kind:kind];
        if (!filter) continue;
        EspWatchedActor row={.actor=self.indexes[actor].unsignedIntValue,.kind=(uint8_t)kind,
            .distance=esp_filter_distance(filter,self.distance)};
        if ([actor getCString:row.name maxLength:sizeof row.name encoding:NSUTF8StringEncoding]) [watch appendBytes:&row length:sizeof row];
    }
    for (NSDictionary *entry in self.placements) {
        NSString *actor=entry[@"actor"];
        NSNumber *idx=self.indexes[actor];
        int kind=esp_kind(entry[@"kind"]);
        if (!idx||kind<0||kind==ESP_ENEMY) continue;
        NSDictionary *filter=[self watchForActor:actor kind:kind];
        if (!filter) continue;
        NSString *map=entry[@"map"],*key=entry[@"stateKey"];
        int zone=[map isEqualToString:@"depths"]?ESP_DEPTHS:
            [map isEqualToString:@"surface"]||[map isEqualToString:@"sky"]?ESP_FIELD:ESP_INTERIOR;
        EspPlacement p={.actor=idx.unsignedIntValue,.kind=(uint8_t)kind,
            .map=zone,.sceneHash=zone==ESP_INTERIOR?esp_scene_key(map):0,.scale={1,1,1},
            .instance=strtoull([entry[@"id"] UTF8String],NULL,16),
            .distance=esp_filter_distance(filter,self.distance)};
        NSString *liveID=entry[@"actorId"];
        if (liveID.length) p.liveInstance=strtoull(liveID.UTF8String,NULL,16);
        else if (kind!=ESP_KOROK&&kind!=ESP_SHRINE&&kind!=ESP_LIGHTROOT) p.liveInstance=p.instance;
        if (!esp_vector(entry[@"p"],p.position,3)) continue;
        esp_vector(entry[@"r"],p.rotation,3);
        esp_vector(entry[@"s"],p.scale,3);
        NSString *prefix=nil;
        if (kind==ESP_SHRINE) {
            p.progress=ESP_PROGRESS_ENUM;prefix=@"DungeonState.";
            if (key.length&&[entry[@"subtype"] isEqualToString:@"crystal"])
                p.crystalHash=esp_hash([@"KeyCrystalDungeonState." stringByAppendingString:key]);
        }
        if (kind==ESP_LIGHTROOT) { p.progress=ESP_PROGRESS_ENUM; prefix=@"ArrivalPointState."; }
        if (kind==ESP_BOSS) { p.progress=ESP_PROGRESS_BOOL; prefix=@"IsDefeatBossEnemy."; }
        if (kind==ESP_CHEST) {
            if ([map hasPrefix:@"Dungeon"]) {
                p.progress=ESP_PROGRESS_BOOL;
                p.progressHash=esp_hash([NSString stringWithFormat:@"IsTreasureBoxOpen.%llu",(unsigned long long)p.instance]);
            } else if (key.length) {
                p.progress=ESP_PROGRESS_GUID;
            }
        }
        if (kind==ESP_KOROK) {
            BOOL carry=[entry[@"subtype"] isEqualToString:@"carry"];
            p.progress=carry?ESP_PROGRESS_ENUM:ESP_PROGRESS_BOOL;
            prefix=carry?@"KorokCarryProgress.":@"IsAppearKorok.";
        }
        if (key.length&&prefix) p.progressHash=esp_hash([prefix stringByAppendingString:key]);
        [placements appendBytes:&p length:sizeof p];
        [selected addObject:entry];
    }
    self.selected=selected;
    runtime_esp_configure(placements.bytes,placements.length/sizeof(EspPlacement),
        watch.bytes,watch.length/sizeof(EspWatchedActor),self.distance,1);
}
@end

static TOTKESPCatalog *espCatalog;
static TOTKESPCatalog *esp_catalog(void) {
    if (!espCatalog) espCatalog=[TOTKESPCatalog new];
    return espCatalog;
}
static BOOL settings_esp_available(void) { return runtime_esp_available()&&esp_catalog().actors.count; }

static NSRect esp_viewport(NSRect bounds) {
    double w=NSWidth(bounds),h=NSHeight(bounds);
    if (w<=0||h<=0) return NSZeroRect;
    const char *stretch=getenv("TOTK_STRETCH");
    if (stretch&&!strcmp(stretch,"1")) return bounds;
    uint64_t canvas=runtime_output_size_current();
    unsigned cw=(unsigned)canvas,ch=(unsigned)(canvas>>32);
    double ratio=runtime_aspect_now();
    if (ratio<=0) ratio=cw&&ch?(double)cw/ch:16.0/9.0;
    if (fabs(w/h/ratio-1)<0.01) return bounds;
    double fit=fmin(w,h*ratio),height=fit/ratio;
    return NSMakeRect(NSMidX(bounds)-fit/2,NSMidY(bounds)-height/2,fit,height);
}
static NSPoint esp_screen(const float clip[3],NSRect view) {
    return NSMakePoint(NSMidX(view)+0.5*NSWidth(view)*clip[0]/clip[2],
                       NSMidY(view)-0.5*NSHeight(view)*clip[1]/clip[2]);
}
static void esp_bounds(NSDictionary *entry,int kind,float bounds[6]) {
    if (esp_vector(entry[@"bounds"],bounds,6)&&bounds[3]-bounds[0]>=0.08&&
        bounds[4]-bounds[1]>=0.08&&bounds[5]-bounds[2]>=0.08) return;
    const float sizes[ESP_KIND_COUNT][2]={
        [ESP_RESOURCE]={0.45,0.9},[ESP_ENEMY]={0.7,2.0},[ESP_BOSS]={2.0,4.0},
        [ESP_CHEST]={0.8,1.0},[ESP_SHRINE]={3.0,5.0},[ESP_LIGHTROOT]={2.0,5.0},
        [ESP_DISPENSER]={2.5,5.0},[ESP_KOROK]={0.35,1.1},[ESP_ANIMAL]={0.5,1.0},[ESP_NPC]={0.45,1.75}
    };
    float w=sizes[kind][0],h=sizes[kind][1];
    float fallback[]={-w,0,-w,w,h,w};
    memcpy(bounds,fallback,sizeof fallback);
}
static void esp_world_point(const EspTarget *target,const float *local,float *world) {
    for (int i=0;i<3;i++) {
        const float *row=target->basis+3*i;
        world[i]=target->position[i]+row[0]*local[0]+row[1]*local[1]+row[2]*local[2];
    }
}

@interface TOTKESPOverlay : NSView
@property(nonatomic) EspFrame *frameData;
@property BOOL rendered;
-(void)updateFrame;
@end
@implementation TOTKESPOverlay
-(instancetype)initWithFrame:(NSRect)frame {
    if (!(self=[super initWithFrame:frame])) return nil;
    _frameData=malloc(sizeof *_frameData);
    if (!_frameData) return nil;
    self.wantsLayer=YES;
    self.autoresizingMask=NSViewWidthSizable|NSViewHeightSizable;
    return self;
}
-(void)dealloc { free(_frameData); }
-(void)updateFrame {
    int visible=espCatalog.enabled&&!settingsOpen&&!textEntryOpen&&bootOverlay.hidden
        ? runtime_esp_frame(self.frameData) : 0;
    if (visible>=0&&(visible||self.rendered)) {
        self.rendered=visible;
        self.needsDisplay=YES;
    }
}
-(BOOL)isFlipped { return YES; }
-(NSView *)hitTest:(NSPoint)point { (void)point;return nil; }
-(void)drawRect:(NSRect)dirty {
    (void)dirty;
    if (!self.rendered) return;
    NSRect view=esp_viewport(self.bounds);
    if (NSIsEmptyRect(view)) return;
    TOTKESPCatalog *catalog=espCatalog;
    [NSGraphicsContext saveGraphicsState];
    NSRectClip(view);
    NSBezierPath *lines=[NSBezierPath bezierPath],*boxes=[NSBezierPath bezierPath],*edges=[NSBezierPath bezierPath];
    lines.lineWidth=1.25;boxes.lineWidth=1.5;edges.lineWidth=1.25;
    NSMutableArray<NSArray *> *labels=[NSMutableArray array];
    NSString *itemLanguage=nil;
    for (size_t i=0;i<self.frameData->count;i++) {
        const EspTarget *target=self.frameData->targets+i;
        if (target->actor>=catalog.keys.count) continue;
        NSString *key=catalog.keys[target->actor];
        NSDictionary *actor=catalog.actors[key];
        int kind=esp_kind(actor[@"kind"]);
        if (kind<0) continue;
        NSDictionary *filter=[catalog watchForActor:key kind:kind];
        if (!filter) continue;
        NSDictionary *entry=target->placement<catalog.selected.count?catalog.selected[target->placement]:nil;
        if (filter[@"states"]) {
            NSUInteger all=(1u<<esp_states(kind).count)-1,bits=[filter[@"states"] unsignedIntegerValue]&all;
            if (!bits||(target->state?(bits&target->state)==0:bits!=all)) continue;
        }
        NSArray *subtypes=filter[@"types"];
        NSString *subtype=entry[@"subtype"]?:(kind==ESP_CHEST?@"regular":@"other");
        if (subtypes?![subtypes containsObject:subtype]:(kind==ESP_CHEST&&[subtype isEqualToString:@"hidden"])) continue;
        float bounds[6],world[3],clip[3];
        esp_bounds(actor,kind,bounds);
        float local[3]={(bounds[0]+bounds[3])*0.5f,bounds[4],(bounds[2]+bounds[5])*0.5f};
        esp_world_point(target,local,world);
        esp_transform(self.frameData,world,clip);
        if (!(clip[2]>0.05f)) continue;
        NSPoint head=esp_screen(clip,view);
        if (!isfinite(head.x)||!isfinite(head.y)) continue;
        NSPoint points[8];
        unsigned valid=0;
        NSRect box=NSZeroRect;
        for (unsigned corner=0;corner<8;corner++) {
            for (unsigned axis=0;axis<3;axis++) local[axis]=bounds[axis+(corner&(1u<<axis)?3:0)];
            esp_world_point(target,local,world);
            esp_transform(self.frameData,world,clip);
            if (!(clip[2]>0.05f)) continue;
            NSPoint p=esp_screen(clip,view);
            if (!isfinite(p.x)||!isfinite(p.y)) continue;
            points[corner]=p;
            valid|=1u<<corner;
            NSRect dot=NSMakeRect(p.x,p.y,0.01,0.01);
            box=NSIsEmptyRect(box)?dot:NSUnionRect(box,dot);
        }
        if (!NSPointInRect(head,view)&&!NSIntersectsRect(box,view)) continue;
        if (catalog.shapes&ESP_LINE) {
            [lines moveToPoint:NSMakePoint(NSMidX(view),NSMinY(view))];
            [lines lineToPoint:head];
        }
        if (catalog.shapes&ESP_BOX2D&&valid==255) [boxes appendBezierPathWithRect:box];
        if (catalog.shapes&ESP_BOX3D) {
            for (unsigned corner=0;corner<8;corner++) {
                if (!(valid&(1u<<corner))) continue;
                for (unsigned axis=1;axis<=4;axis<<=1) {
                    unsigned other=corner^axis;
                    if (corner>=other||!(valid&(1u<<other))) continue;
                    [edges moveToPoint:points[corner]];
                    [edges lineToPoint:points[other]];
                }
            }
        }
        NSMutableArray<NSString *> *text=[NSMutableArray array];
        NSString *chestLabel=nil;
        if (kind==ESP_CHEST&&!target->fromMap&&entry[@"item"]&&[filter[@"showContents"] boolValue]) {
            if (!itemLanguage) itemLanguage=editor_language();
            chestLabel=esp_chest_label(entry,catalog.chestItems,itemLanguage);
        }
        if (catalog.showName||chestLabel) {
            NSString *name=chestLabel?:entry[esp_text("name","nameEn")]?:[catalog name:key];
            if (kind==ESP_KOROK&&entry[@"subtype"]) name=[NSString stringWithFormat:@"%@ · %@",name,esp_subtype_name(kind,entry[@"subtype"])];
            [text addObject:name];
        }
        if (catalog.showID) [text addObject:entry[@"stateKey"]&&kind==ESP_SHRINE?entry[@"stateKey"]:key];
        if (text.count&&target->state) {
            NSUInteger state=target->state==4?2:target->state==2?1:0;
            NSArray *states=esp_states(kind);
            if (state<states.count) [text addObject:states[state]];
        }
        if (catalog.showDistance) [text addObject:[NSString stringWithFormat:@"%.0f m",target->distance]];
        if (text.count) {
            [labels addObject:@[[text componentsJoinedByString:@" · "],[NSValue valueWithPoint:head],@(target->distance)]];
        }
    }
    [catalog.colors[0] setStroke];[lines stroke];
    [catalog.colors[1] setStroke];[boxes stroke];
    [catalog.colors[2] setStroke];[edges stroke];
    [labels sortUsingComparator:^NSComparisonResult(NSArray *a,NSArray *b){return [a[2] compare:b[2]];}];
    NSDictionary *style=@{NSFontAttributeName:[NSFont systemFontOfSize:11 weight:NSFontWeightSemibold],
                          NSForegroundColorAttributeName:NSColor.whiteColor};
    NSMutableArray<NSValue *> *occupied=[NSMutableArray array];
    for (NSArray *label in labels) {
        NSString *text=label[0];
        NSPoint point=[label[1] pointValue];
        NSSize size=[text sizeWithAttributes:style];
        CGFloat width=ceil(size.width)+10,height=ceil(size.height)+4;
        NSRect bg=NSMakeRect(MAX(NSMinX(view),MIN(point.x-width/2,NSMaxX(view)-width)),
            MAX(NSMinY(view),point.y-height-3),width,height);
        BOOL overlaps=NO;
        for (NSValue *previous in occupied) if (NSIntersectsRect(previous.rectValue,bg)) { overlaps=YES;break; }
        if (overlaps) continue;
        [occupied addObject:[NSValue valueWithRect:bg]];
        [[NSColor colorWithWhite:0 alpha:0.72] setFill];
        [[NSBezierPath bezierPathWithRoundedRect:bg xRadius:4 yRadius:4] fill];
        [text drawAtPoint:NSMakePoint(NSMinX(bg)+5,NSMinY(bg)+2) withAttributes:style];
    }
    [NSGraphicsContext restoreGraphicsState];
}
@end


@interface TOTKESPSettings : NSViewController <NSTableViewDataSource,NSTableViewDelegate,NSSearchFieldDelegate>
@property(copy) void (^leave)(void);
@property(strong) NSView *preferences;
@property(strong) NSTableView *table;
@property(strong) NSScrollView *scroll;
@property(strong) NSSearchField *search;
@property(strong) NSPopUpButton *category;
@property(strong) NSTextField *titleLabel,*heading,*emptyHint;
@property(strong) NSButton *primary,*secondary,*options;
@property(strong) NSColorWell *boxColor;
@property(strong) NSView *detail;
@property(strong) NSScrollView *detailScroll;
@property(copy) NSArray<NSString *> *rows;
@property(copy) NSString *editing,*watchQuery,*addQuery;
@property BOOL adding;
-(void)fitViewport:(NSSize)size;
-(void)navigateBack;
-(void)move:(int)direction;
-(void)confirm;
@end

@implementation TOTKESPSettings
-(void)loadView {
    self.view=[[TOTKFlippedView alloc] initWithFrame:NSMakeRect(0,0,600,430)];
    NSButton *back=settings_editor_button(esp_text("‹ 返回","‹ Back"),self,@selector(backPressed:),NSMakeRect(10,3,80,26));
    [self.view addSubview:back];
    self.titleLabel=[NSTextField labelWithString:@""];
    self.titleLabel.font=[NSFont systemFontOfSize:16 weight:NSFontWeightSemibold];
    self.titleLabel.accessibilityRole=NSAccessibilityHeadingRole;
    [self.view addSubview:self.titleLabel];
    self.preferences=[[TOTKFlippedView alloc] initWithFrame:NSMakeRect(0,37,600,114)];
    [self.view addSubview:self.preferences];
    TOTKESPCatalog *catalog=esp_catalog();
    NSButton *enabled=[NSButton checkboxWithTitle:esp_text("启用实体 ESP","Enable Entity ESP") target:self action:@selector(enabledChanged:)];
    enabled.state=catalog.enabled;
    enabled.frame=NSMakeRect(20,5,260,24);[self.preferences addSubview:enabled];
    NSTextField *distanceLabel=[NSTextField labelWithString:esp_text("最大距离（米）","Maximum distance (m)")];
    distanceLabel.frame=NSMakeRect(309,7,167,20);[self.preferences addSubview:distanceLabel];
    NSTextField *distance=[NSTextField textFieldWithString:[NSString stringWithFormat:@"%d",catalog.distance]];
    distance.identifier=@"globalDistance";
    distance.frame=NSMakeRect(484,5,94,24);distance.alignment=NSTextAlignmentRight;
    distance.accessibilityLabel=distanceLabel.stringValue;
    distance.target=self;distance.action=@selector(distanceChanged:);
    distance.delegate=self;
    NSNumberFormatter *integer=[NSNumberFormatter new];
    integer.minimum=@1;integer.maximum=@(ESP_MAX_DISTANCE);integer.allowsFloats=NO;
    distance.formatter=integer;[self.preferences addSubview:distance];
    NSButton *line=[NSButton checkboxWithTitle:esp_text("追踪线","Tracker line") target:self action:@selector(toggle:)];
    line.tag=ESP_LINE;line.state=(catalog.shapes&ESP_LINE)!=0;
    line.frame=NSMakeRect(20,42,155,25);[self.preferences addSubview:line];
    NSColorWell *lineColor=[[NSColorWell alloc] initWithFrame:NSMakeRect(180,42,52,25)];
    lineColor.tag=0;
    lineColor.color=catalog.colors[0];lineColor.target=self;lineColor.action=@selector(colorChanged:);
    lineColor.accessibilityLabel=esp_text("追踪线颜色","Tracker line colour");
    [self.preferences addSubview:lineColor];
    NSTextField *boxLabel=[NSTextField labelWithString:esp_text("方框","Box")];
    boxLabel.frame=NSMakeRect(309,45,62,21);[self.preferences addSubview:boxLabel];
    NSPopUpButton *box=[[NSPopUpButton alloc] initWithFrame:NSMakeRect(371,42,150,25) pullsDown:NO];
    [box addItemsWithTitles:@[esp_text("关","Off"),@"2D Box",@"3D Box"]];
    NSInteger boxIndex=(catalog.shapes&ESP_BOX3D)?2:(catalog.shapes&ESP_BOX2D)?1:0;
    [box selectItemAtIndex:boxIndex];box.target=self;box.action=@selector(boxChanged:);
    box.accessibilityLabel=boxLabel.stringValue;[self.preferences addSubview:box];
    self.boxColor=[[NSColorWell alloc] initWithFrame:NSMakeRect(526,42,52,25)];
    self.boxColor.tag=boxIndex?boxIndex:-1;
    self.boxColor.enabled=boxIndex!=0;
    self.boxColor.color=catalog.colors[MAX(1,boxIndex)];
    self.boxColor.target=self;self.boxColor.action=@selector(colorChanged:);
    self.boxColor.accessibilityLabel=esp_text("方框颜色","Box colour");
    [self.preferences addSubview:self.boxColor];
    NSArray *labelTitles=@[esp_text("显示名称","Show name"),esp_text("显示 ID","Show ID"),esp_text("显示距离","Show distance")];
    BOOL labelFlags[]={catalog.showName,catalog.showID,catalog.showDistance};
    for (NSUInteger i=0;i<labelTitles.count;i++) {
        NSButton *check=[NSButton checkboxWithTitle:labelTitles[i] target:self action:@selector(toggle:)];
        check.tag=8u<<i;check.state=labelFlags[i];
        check.frame=NSMakeRect(20+i*189,78,174,24);[self.preferences addSubview:check];
    }
    self.heading=[NSTextField labelWithString:@""];
    self.heading.font=[NSFont systemFontOfSize:15 weight:NSFontWeightSemibold];
    [self.view addSubview:self.heading];
    self.category=[[NSPopUpButton alloc] initWithFrame:NSZeroRect pullsDown:NO];
    for (NSInteger i=0;i<ESPBrowseCount;i++) [self.category addItemWithTitle:esp_browse_title(i)];
    self.category.accessibilityLabel=esp_text("实体分类","Entity category");
    self.category.target=self;self.category.action=@selector(categoryChanged:);
    [self.view addSubview:self.category];
    self.search=[[NSSearchField alloc] initWithFrame:NSZeroRect];
    self.search.delegate=self;[self.view addSubview:self.search];
    self.table=[[NSTableView alloc] initWithFrame:NSZeroRect];
    NSTableColumn *name=[[NSTableColumn alloc] initWithIdentifier:@"name"];
    [self.table addTableColumn:name];
    self.table.headerView=nil;
    self.table.accessibilityLabel=esp_text("实体","Entities");
    self.table.columnAutoresizingStyle=NSTableViewLastColumnOnlyAutoresizingStyle;
    self.table.rowHeight=29;self.table.usesAlternatingRowBackgroundColors=YES;
    self.table.delegate=self;self.table.dataSource=self;
    self.table.target=self;self.table.doubleAction=@selector(pick:);
    self.scroll=settings_scroll_view(NSZeroRect);
    self.scroll.documentView=self.table;self.scroll.drawsBackground=YES;
    [self.view addSubview:self.scroll];
    self.emptyHint=[NSTextField labelWithString:@""];
    self.emptyHint.alignment=NSTextAlignmentCenter;
    self.emptyHint.textColor=NSColor.secondaryLabelColor;
    [self.view addSubview:self.emptyHint];
    self.primary=settings_editor_button(@"",self,@selector(primaryAction:),NSZeroRect);
    [self.view addSubview:self.primary];
    self.secondary=settings_editor_button(esp_text("移除","Remove"),self,@selector(remove:),NSZeroRect);
    [self.view addSubview:self.secondary];
    self.options=settings_editor_button(esp_text("选项…","Options…"),self,@selector(pick:),NSZeroRect);
    [self.view addSubview:self.options];
    [self rebuild];
}
-(void)fitViewport:(NSSize)size {
    self.view.frame=NSMakeRect(0,0,size.width,MAX(350,size.height));
    [self rebuild];
}
-(void)enabledChanged:(NSButton *)sender {
    TOTKESPCatalog *catalog=esp_catalog();
    catalog.enabled=sender.state==NSControlStateValueOn;
    [catalog apply];
    [catalog save];
}
-(void)toggle:(NSButton *)button {
    TOTKESPCatalog *catalog=esp_catalog();
    BOOL on=button.state==NSControlStateValueOn;
    switch (button.tag) {
        case 8: catalog.showName=on;break;
        case 16: catalog.showID=on;break;
        case 32: catalog.showDistance=on;break;
        case ESP_LINE:
            if (on) catalog.shapes|=ESP_LINE;
            else catalog.shapes&=~ESP_LINE;
            break;
        default: return;
    }
    [catalog save];
}
-(void)colorChanged:(NSColorWell *)sender {
    TOTKESPCatalog *catalog=esp_catalog();
    if (sender.tag<0||sender.tag>=(NSInteger)catalog.colors.count) return;
    NSMutableArray *colors=[catalog.colors mutableCopy];
    colors[(NSUInteger)sender.tag]=sender.color;
    catalog.colors=colors;
    [catalog save];
}
-(void)boxChanged:(NSPopUpButton *)sender {
    TOTKESPCatalog *catalog=esp_catalog();
    NSInteger index=sender.indexOfSelectedItem;
    if (index<0||index>2) return;
    catalog.shapes=(catalog.shapes&ESP_LINE)|(index==2?ESP_BOX3D:index==1?ESP_BOX2D:0);
    self.boxColor.tag=index?index:-1;
    self.boxColor.enabled=index!=0;
    self.boxColor.color=catalog.colors[MAX(1,index)];
    [catalog save];
}
-(void)distanceChanged:(NSTextField *)sender {
    TOTKESPCatalog *catalog=esp_catalog();
    catalog.distance=MAX(1,MIN(ESP_MAX_DISTANCE,sender.intValue));
    sender.integerValue=catalog.distance;
    [catalog apply];[catalog save];
}
-(void)backPressed:(id)sender {
    (void)sender;
    [self navigateBack];
}
-(void)rebuild {
    TOTKESPCatalog *catalog=esp_catalog();
    [self.detailScroll removeFromSuperview];self.detailScroll=nil;self.detail=nil;
    BOOL detail=self.editing!=nil;
    BOOL mainPage=!self.adding&&!detail;
    CGFloat width=NSWidth(self.view.bounds),height=NSHeight(self.view.bounds);
    self.titleLabel.frame=NSMakeRect(100,6,width-118,22);
    self.preferences.hidden=self.heading.hidden=!mainPage;
    self.preferences.frame=NSMakeRect(0,37,width,114);
    self.scroll.hidden=self.primary.hidden=detail;
    self.search.hidden=detail;
    self.category.hidden=!self.adding||detail;
    self.secondary.hidden=self.options.hidden=!mainPage;
    self.emptyHint.hidden=YES;
    if (detail) {
        self.titleLabel.stringValue=[NSString stringWithFormat:esp_text("%@选项","%@ options"),[catalog name:self.editing]];
        [self rebuildDetail];
        return;
    }
    self.titleLabel.stringValue=self.adding?esp_text("添加实体","Add entities"):esp_text("实体 ESP","Entity ESP");
    self.heading.stringValue=[NSString stringWithFormat:@"%@（%lu）",esp_text("实体名单","Watch list"),(unsigned long)catalog.watch.count];
    self.heading.frame=NSMakeRect(20,152,width-40,22);
    self.search.placeholderString=self.adding?esp_text("搜索实体名称或 ID","Search entity name or ID"):
        esp_text("搜索实体名单","Search watch list");
    self.search.stringValue=(self.adding?self.addQuery:self.watchQuery)?:@"";
    CGFloat searchTop=self.adding?40:180,searchX=self.adding?166:20;
    self.category.frame=NSMakeRect(20,searchTop,137,28);
    self.search.frame=NSMakeRect(searchX,searchTop,width-searchX-22,28);
    CGFloat listTop=searchTop+36,buttonsTop=height-38;
    self.scroll.frame=NSMakeRect(20,listTop,width-42,MAX(0,buttonsTop-listTop-7));
    self.table.tableColumns.firstObject.width=NSWidth(self.scroll.contentView.bounds);
    self.emptyHint.frame=NSMakeRect(30,NSMidY(self.scroll.frame)-10,width-62,20);
    self.primary.title=self.adding?esp_text("加入所选","Add selected"):esp_text("添加实体…","Add entities…");
    self.primary.frame=NSMakeRect(20,buttonsTop,145,30);
    self.secondary.frame=NSMakeRect(171,buttonsTop,100,30);
    self.options.frame=NSMakeRect(277,buttonsTop,100,30);
    [self updateRows];
}
-(void)updateRows {
    TOTKESPCatalog *catalog=esp_catalog();
    NSString *query=[self.search.stringValue stringByTrimmingCharactersInSet:NSCharacterSet.whitespaceAndNewlineCharacterSet];
    NSArray<NSString *> *available;
    NSMutableArray<NSString *> *keys=[NSMutableArray array];
    if (self.adding) {
        NSInteger category=self.category.indexOfSelectedItem;
        if (category<0||category>=ESPBrowseCount) category=ESPBrowseAll;
        available=catalog.browseRows[category];
    } else {
        available=[catalog.watch.allKeys sortedArrayUsingComparator:^NSComparisonResult(NSString *a,NSString *b){
            return [[catalog name:a] localizedStandardCompare:[catalog name:b]];
        }];
    }
    for (NSString *key in available) {
        if (self.adding&&catalog.watch[key]) continue;
        if (!query.length||[[catalog name:key] localizedCaseInsensitiveContainsString:query]||
            [key localizedCaseInsensitiveContainsString:query]) {
            [keys addObject:key];
            continue;
        }
        for (NSString *actor in catalog.memberIDs[key]) {
            if ([actor localizedCaseInsensitiveContainsString:query]) {
                [keys addObject:key];
                break;
            }
        }
    }
    [self.table deselectAll:nil];
    self.rows=keys;
    [self.table reloadData];
    if (keys.count) [self.table scrollRowToVisible:0];
    self.emptyHint.hidden=keys.count!=0;
    self.emptyHint.stringValue=query.length?esp_text("没有匹配的实体","No matching entities"):
        self.adding?esp_text("暂无可添加的实体","No entities to add"):esp_text("实体名单为空","The watch list is empty");
    [self refreshActions];
}
-(void)categoryChanged:(id)sender { (void)sender;[self updateRows]; }
-(void)controlTextDidChange:(NSNotification *)note {
    if (note.object!=self.search) return;
    if (self.adding) self.addQuery=self.search.stringValue;
    else self.watchQuery=self.search.stringValue;
    [self updateRows];
}
-(NSInteger)numberOfRowsInTableView:(NSTableView *)tableView { (void)tableView;return self.rows.count; }
-(NSView *)tableView:(NSTableView *)tableView viewForTableColumn:(NSTableColumn *)column row:(NSInteger)row {
    if (row<0||row>=(NSInteger)self.rows.count) return nil;
    NSString *key=self.rows[(NSUInteger)row];
    NSTableCellView *cell=[tableView makeViewWithIdentifier:@"esp-entity" owner:self];
    if (!cell) {
        cell=[[NSTableCellView alloc] initWithFrame:NSMakeRect(0,0,column.width,tableView.rowHeight)];
        cell.identifier=@"esp-entity";
        NSTextField *name=[NSTextField labelWithString:@""];
        name.frame=NSMakeRect(10,6,MAX(0,column.width-20),17);
        name.autoresizingMask=NSViewWidthSizable;
        name.lineBreakMode=NSLineBreakByTruncatingTail;
        cell.textField=name;
        [cell addSubview:name];
    }
    cell.textField.stringValue=[esp_catalog() name:key];
    return cell;
}
-(void)tableViewSelectionDidChange:(NSNotification *)note {
    (void)note;
    [self refreshActions];
}
-(void)refreshActions {
    BOOL selection=self.table.selectedRow>=0;
    self.secondary.enabled=selection;
    NSString *key=[self selectedKey];
    int kind=esp_group_kind(key);
    if (key&&kind<0) kind=esp_kind(esp_catalog().actors[key][@"kind"]);
    self.options.enabled=selection&&kind>=0;
    self.primary.enabled=self.adding?selection:esp_catalog().actors.count!=0;
}
-(NSString *)selectedKey {
    NSInteger index=self.table.selectedRow;
    return index>=0&&index<(NSInteger)self.rows.count?self.rows[(NSUInteger)index]:nil;
}
-(void)primaryAction:(id)sender {
    (void)sender;
    if (self.adding) { [self pick:nil];return; }
    self.adding=YES;self.addQuery=@"";
    [self rebuild];[self.view.window makeFirstResponder:self.search];
}
-(void)pick:(id)sender {
    (void)sender;
    NSString *key=[self selectedKey];
    if (!key) return;
    TOTKESPCatalog *catalog=esp_catalog();
    if (self.adding) {
        catalog.watch[key]=@{};
        self.adding=NO;
        [catalog apply];[catalog save];
    }
    int kind=esp_group_kind(key);
    if (kind<0) kind=esp_kind(catalog.actors[key][@"kind"]);
    if (kind>=0) self.editing=key;
    [self rebuild];
}
-(void)remove:(id)sender {
    (void)sender;
    NSString *key=[self selectedKey];
    if (!key) return;
    TOTKESPCatalog *catalog=esp_catalog();
    [catalog.watch removeObjectForKey:key];
    [catalog apply];[catalog save];[self rebuild];
}
-(void)backToList:(id)sender {
    (void)sender;
    self.editing=nil;self.adding=NO;[self rebuild];
}
-(void)navigateBack {
    if (self.view.window&&![self.view.window makeFirstResponder:nil]) return;
    if (self.editing||self.adding) [self backToList:nil];
    else if (self.leave) self.leave();
}
-(void)move:(int)direction {
    if (!self.rows.count||self.editing) return;
    NSInteger row=MAX(0,MIN((NSInteger)self.rows.count-1,self.table.selectedRow+direction));
    [self.table selectRowIndexes:[NSIndexSet indexSetWithIndex:(NSUInteger)row] byExtendingSelection:NO];
    [self.table scrollRowToVisible:row];
}
-(void)confirm {
    if (self.editing) return;
    if (self.table.selectedRow>=0) [self pick:nil];
    else [self primaryAction:nil];
}
-(void)rebuildDetail {
    TOTKESPCatalog *catalog=esp_catalog();
    int kind=esp_group_kind(self.editing);
    if (kind<0) kind=esp_kind(catalog.actors[self.editing][@"kind"]);
    if (kind<0) return;
    NSArray *states=esp_states(kind),*types=esp_subtypes(kind);
    NSDictionary *filter=catalog.watch[self.editing];
    NSUInteger bits=filter[@"states"]?[filter[@"states"] unsignedIntegerValue]:(1u<<states.count)-1;
    NSArray *enabled=filter[@"types"]?:(kind==ESP_CHEST?@[@"regular"]:types);
    CGFloat width=NSWidth(self.view.bounds)-42;
    CGFloat height=MAX(0,NSHeight(self.view.bounds)-56),column=width/3;
    BOOL overrideDistance=[filter[@"overrideDistance"] boolValue];
    CGFloat rangeHeight=overrideDistance?70:38;
    CGFloat contentHeight=12+rangeHeight+(states.count?60:0)+(types.count?27+ceil(types.count/3.0)*25:0)+(kind==ESP_CHEST?22:0);
    self.detail=[[TOTKFlippedView alloc] initWithFrame:NSMakeRect(0,0,width,MAX(height,contentHeight))];
    self.detailScroll=settings_scroll_view(NSMakeRect(20,42,width,height));
    self.detailScroll.documentView=self.detail;
    [self.view addSubview:self.detailScroll];
    [self.detailScroll.contentView scrollToPoint:NSZeroPoint];
    [self.detailScroll reflectScrolledClipView:self.detailScroll.contentView];
    CGFloat y=3;
    NSButton *override=[NSButton checkboxWithTitle:esp_text("覆盖显示范围","Override display range")
        target:self action:@selector(changeDistanceOverride:)];
    override.identifier=@"overrideDistance";
    override.state=overrideDistance;
    override.frame=NSMakeRect(0,y,width,22);
    [self.detail addSubview:override];
    y+=28;
    if (overrideDistance) {
        NSTextField *label=[NSTextField labelWithString:esp_text("显示范围（米）","Display range (m)")];
        label.frame=NSMakeRect(0,y+3,width-130,22);
        [self.detail addSubview:label];
        NSTextField *distance=[NSTextField textFieldWithString:[NSString stringWithFormat:@"%d",esp_filter_distance(filter,catalog.distance)]];
        distance.identifier=@"distance";
        distance.frame=NSMakeRect(width-124,y,124,24);
        distance.alignment=NSTextAlignmentRight;
        distance.accessibilityLabel=label.stringValue;
        NSNumberFormatter *integer=[NSNumberFormatter new];
        integer.minimum=@1;integer.maximum=@(ESP_MAX_DISTANCE);integer.allowsFloats=NO;
        distance.formatter=integer;
        distance.delegate=self;
        distance.target=self;distance.action=@selector(changeDistance:);
        [self.detail addSubview:distance];
        y+=32;
    }
    y+=10;
    if (states.count) {
        NSTextField *group=[NSTextField labelWithString:esp_text("进度","Progress")];
        group.font=[NSFont systemFontOfSize:12 weight:NSFontWeightSemibold];group.frame=NSMakeRect(0,y,395,19);
        [self.detail addSubview:group];y+=22;
        [states enumerateObjectsUsingBlock:^(NSString *title,NSUInteger idx,BOOL *stop){
            (void)stop;
            NSButton *check=[NSButton checkboxWithTitle:title target:self action:@selector(changeFilter:)];
            check.tag=(NSInteger)idx;check.state=(bits&(1u<<idx))!=0;
            check.frame=NSMakeRect(idx*column,y,column-4,22);
            check.enabled=runtime_esp_progress_available(kind);[self.detail addSubview:check];
        }];
        y+=38;
    }
    if (kind==ESP_CHEST) {
        NSButton *check=[NSButton checkboxWithTitle:esp_text("显示宝箱内物品","Show chest contents")
                                            target:self action:@selector(changeFilter:)];
        check.identifier=@"showContents";
        check.state=[filter[@"showContents"] boolValue];
        check.frame=NSMakeRect(0,y,width,22);
        [self.detail addSubview:check];
        y+=22;
    }
    if (types.count) {
        NSTextField *group=[NSTextField labelWithString:kind==ESP_CHEST?esp_text("宝箱类型","Chest type"):esp_text("挑战类型","Challenge type")];
        group.font=[NSFont systemFontOfSize:12 weight:NSFontWeightSemibold];group.frame=NSMakeRect(0,y,395,19);
        [self.detail addSubview:group];y+=22;
        [types enumerateObjectsUsingBlock:^(NSString *type,NSUInteger idx,BOOL *stop){
            (void)stop;
            NSButton *check=[NSButton checkboxWithTitle:esp_subtype_name(kind,type) target:self action:@selector(changeFilter:)];
            check.identifier=type;check.state=[enabled containsObject:type];
            check.toolTip=check.title;
            check.frame=NSMakeRect(idx%3*column,y+(idx/3)*25,column-4,22);[self.detail addSubview:check];
        }];
    }
}
-(void)changeDistanceOverride:(NSButton *)sender {
    TOTKESPCatalog *catalog=esp_catalog();
    NSMutableDictionary *filter=[catalog.watch[self.editing] mutableCopy];
    filter[@"overrideDistance"]=@(sender.state==NSControlStateValueOn);
    if (!filter[@"distance"]) filter[@"distance"]=@(catalog.distance);
    catalog.watch[self.editing]=filter;
    [catalog apply];[catalog save];[self rebuild];
}
-(void)changeDistance:(NSTextField *)sender {
    if (!self.editing) return;
    TOTKESPCatalog *catalog=esp_catalog();
    NSMutableDictionary *filter=[catalog.watch[self.editing] mutableCopy];
    int distance=MAX(1,MIN(ESP_MAX_DISTANCE,sender.intValue));
    sender.integerValue=distance;
    filter[@"distance"]=@(distance);
    catalog.watch[self.editing]=filter;
    [catalog apply];[catalog save];
}
-(void)controlTextDidEndEditing:(NSNotification *)note {
    NSTextField *field=note.object;
    if ([field.identifier isEqualToString:@"distance"]) [self changeDistance:field];
    else if ([field.identifier isEqualToString:@"globalDistance"]) [self distanceChanged:field];
}
-(void)changeFilter:(NSButton *)sender {
    (void)sender;
    TOTKESPCatalog *catalog=esp_catalog();
    NSMutableDictionary *filter=[catalog.watch[self.editing] mutableCopy];
    NSMutableArray *types=[NSMutableArray array];
    BOOL hasStates=NO,hasTypes=NO;
    NSUInteger states=0;
    for (NSView *view in self.detail.subviews) {
        if (![view isKindOfClass:NSButton.class]) continue;
        NSButton *button=(NSButton *)view;
        if ([button.identifier isEqualToString:@"overrideDistance"]) continue;
        BOOL on=button.state==NSControlStateValueOn;
        if ([button.identifier isEqualToString:@"showContents"]) {
            filter[@"showContents"]=@(on);
        } else if (button.identifier) {
            hasTypes=YES;
            if (on) [types addObject:button.identifier];
        } else {
            hasStates=YES;
            if (on) states|=1u<<button.tag;
        }
    }
    if (hasStates) filter[@"states"]=@(states);
    if (hasTypes) filter[@"types"]=types;
    catalog.watch[self.editing]=filter;
    [catalog save];
}
@end
