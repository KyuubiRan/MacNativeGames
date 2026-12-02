/* AppKit views for the player and pouch editors. The game thread owns all mutations. */
#pragma once
#include "game_editors.h"

enum { EDITOR_PLAYER, EDITOR_CATEGORIES, EDITOR_OWNED, EDITOR_ADD, EDITOR_ITEM, EDITOR_ATTACH };
enum { GE_EDITOR_ROW_HEIGHT=34, GE_EDITOR_GAP=6 };
enum { GE_EDITOR_BOW_SHOTS_FIELD=4, GE_EDITOR_BOW_ANGLE_FIELD=5 };

static NSButton *settings_editor_button(NSString *title,id target,SEL action,NSRect frame) {
    NSButton *button=[NSButton buttonWithTitle:title target:target action:action];
    button.bezelStyle=NSBezelStyleRounded;
    button.frame=frame;
    button.refusesFirstResponder=YES;
    return button;
}

static NSString *editor_category_name(NSInteger category) {
    switch(category){
        case GE_ARMOR:return settings_text("防具","Armor");
        case GE_BOW:case GE_ARROW:return settings_text("弓箭","Bows & Arrows");
        case GE_SHIELD:return settings_text("盾牌","Shields");
        case GE_WEAPON:return settings_text("武器","Weapons");
        case GE_MATERIAL:return settings_text("材料","Materials");
        case GE_FOOD:return settings_text("料理","Meals");
        case GE_DEVICE:return settings_text("左纳乌装置","Zonai Devices");
        case GE_KEY:return settings_text("重要物品","Key Items");
    }
    return @"";
}

static NSString *editor_language(void) {
    char code[8];
    runtime_game_language_code(code);
    NSString *language=[NSString stringWithUTF8String:code]?:@"en-US";
    NSDictionary *archives=@{@"ja":@"JPja",@"en-US":@"USen",@"en-GB":@"EUen",@"fr":@"EUfr",
        @"fr-CA":@"USfr",@"es":@"EUes",@"es-419":@"USes",@"pt-BR":@"USpt",@"de":@"EUde",
        @"it":@"EUit",@"nl":@"EUnl",@"ru":@"EUru",@"ko":@"KRko",@"zh-Hans":@"CNzh",
        @"zh-CN":@"CNzh",@"zh-Hant":@"TWzh",@"zh-TW":@"TWzh"};
    return archives[language]?:@"USen";
}

static NSString *editor_result_text(GameEditorStatus result) {
    switch(result){
        case GE_OK:return settings_text("已应用","Applied");
        case GE_UNAVAILABLE:return settings_text("当前场景或条目不可编辑","Editing is unavailable here");
        case GE_INVALID:return settings_text("请检查数值范围和组合","Check the values and their ranges");
        case GE_BUSY:return settings_text("游戏正在保存、切换场景或处理手持物品","The game is saving, changing scenes, or handling held items");
        case GE_STALE:return settings_text("游戏状态已变化，请重新选择","Game state changed. Select the entry again.");
        case GE_FULL:return settings_text("超过当前背包容量","This would exceed the current pouch capacity");
        case GE_FAILED:return settings_text("游戏未确认本次改动","The game did not confirm this change");
        case GE_PROTECTED:return settings_text("此重要物品受保护","This key item is protected");
        case GE_PENDING:return settings_text("正在应用…","Applying…");
    }
    return @"";
}

static NSString *editor_block_text(GameEditorBlock block) {
    switch(block){
        case GE_EDIT_OPEN:return @"";
        case GE_EDIT_LOADING:return settings_text("请先读档并进入游戏场景","Load a save and enter the world first");
        case GE_EDIT_PAUSED:return settings_text("请关闭游戏菜单或等当前场景切换结束","Close the game menu or wait for the scene change");
        case GE_EDIT_SAVING:return settings_text("游戏正在保存…","The game is saving…");
        case GE_EDIT_HOLDING:return settings_text("请先放下或收回手持物品","Put down or put away the held items first");
        case GE_EDIT_EQUIPMENT:return settings_text("正在同步装备…","Updating equipped gear…");
    }
    return @"";
}

static NSString *editor_actor(const char *actor) {
    return [NSString stringWithUTF8String:actor]?:@"";
}

static BOOL editor_number(NSTextField *field,double *value) {
    if(!field)return NO;
    NSScanner *scanner=[NSScanner scannerWithString:field.stringValue];
    scanner.locale=[NSLocale localeWithLocaleIdentifier:@"en_US_POSIX"];
    return [scanner scanDouble:value]&&scanner.isAtEnd&&isfinite(*value);
}

static BOOL editor_int(NSTextField *field,int32_t *value) {
    double number;
    if(!editor_number(field,&number)||number<INT32_MIN||number>INT32_MAX||trunc(number)!=number)return NO;
    *value=(int32_t)number;
    return YES;
}

static BOOL editor_set_actor(char target[GE_NAME],NSString *actor) {
    const char *text=actor.UTF8String;
    if(!text||strlen(text)>=GE_NAME)return NO;
    memcpy(target,text,strlen(text)+1);
    return YES;
}

@interface TOTKEditorView:TOTKFlippedView<NSTableViewDataSource,NSTableViewDelegate,NSTextFieldDelegate,NSSearchFieldDelegate>
{
    GameEditorSnapshot *_snapshot;
    GameEditorItem _original,_draft;
    uint64_t _requestID,_draftGeneration,_revision,_playerGeneration,_messageRevision;
    NSInteger _submittedGroup;
    BOOL _adding,_pendingDelete,_playerDirtyLayout;
}
@property(copy) void(^leave)(void);
@property(nonatomic) NSInteger page;
@property NSInteger category,focus;
@property NSInteger itemReturnPage;
@property(copy) NSString *query,*ownedQuery,*addQuery,*message,*language;
@property(strong) NSURL *resourceRoot;
@property(strong) NSArray<NSDictionary *> *catalog,*attachments,*buffs;
@property(strong) NSDictionary<NSString *,NSDictionary *> *entries;
@property(strong) NSDictionary<NSString *,NSDictionary *> *fuseEntries;
@property(strong) NSDictionary<NSString *,NSDictionary *> *modifierNames;
@property(strong) NSMutableDictionary<NSNumber *,NSTextField *> *playerFields;
@property(strong) NSMutableSet<NSNumber *> *dirty;
@property(strong) NSMutableArray<NSControl *> *focusOrder;
@property(strong) NSMutableDictionary<NSNumber *,NSTextField *> *itemFields;
@property(strong) NSDictionary<NSNumber *,NSString *> *savedItemFields;
@property(strong) NSArray *results;
@property(strong) NSTextField *status;
@property(strong) NSPopUpButton *buffType,*modifier,*stars,*bowMode;
@property(strong) NSSearchField *search;
@property(strong) NSTableView *table;
@property(strong) NSTimer *poll;
@property(strong) NSCache<NSString *,NSImage *> *icons;
@property(strong) NSMutableSet<NSString *> *loadingIcons;
@property(strong) NSMutableDictionary<NSNumber *,NSButton *> *groupButtons;
@property(strong) NSButton *addButton,*saveItemButton;
-(instancetype)initWithFrame:(NSRect)frame editor:(int)editor leave:(void(^)(void))leave;
-(void)rebuild;
-(void)back;
-(void)stop;
-(void)move:(int)direction;
-(void)controllerSelect:(BOOL)select direction:(int)direction;
@end

@implementation TOTKEditorView
-(instancetype)initWithFrame:(NSRect)frame editor:(int)editor leave:(void(^)(void))leave {
    if(!(self=[super initWithFrame:frame]))return nil;
    _snapshot=calloc(1,sizeof *_snapshot);
    if(!_snapshot)return nil;
    self.autoresizingMask=NSViewWidthSizable|NSViewHeightSizable;
    self.leave=leave;
    self.page=editor==GE_EDITOR_PLAYER?EDITOR_PLAYER:EDITOR_CATEGORIES;
    self.ownedQuery=self.addQuery=self.query=self.message=@"";
    self.language=editor_language();
    self.icons=[NSCache new];
    self.icons.countLimit=128;
    self.loadingIcons=[NSMutableSet set];
    self.resourceRoot=[NSURL fileURLWithPath:@"build/editors-v143" isDirectory:YES];
    NSData *data=[NSData dataWithContentsOfURL:[self.resourceRoot URLByAppendingPathComponent:@"catalog.json"]];
    NSDictionary *catalog=data?[NSJSONSerialization JSONObjectWithData:data options:0 error:nil]:nil;
    if([catalog isKindOfClass:NSDictionary.class]&&[catalog[@"schema"] isEqual:@1]){
        self.catalog=catalog[@"items"];
        self.attachments=catalog[@"attachments"];
        self.buffs=catalog[@"buffs"];
        self.modifierNames=catalog[@"modifiers"];
        NSMutableDictionary *items=[NSMutableDictionary dictionary];
        for(NSDictionary *entry in self.catalog)if(entry[@"actor"])items[entry[@"actor"]]=entry;
        self.entries=items;
        NSMutableDictionary *fuse=[NSMutableDictionary dictionary];
        for(NSDictionary *entry in self.attachments)if(entry[@"actor"])fuse[entry[@"actor"]]=entry;
        self.fuseEntries=fuse;
    }
    self.dirty=[NSMutableSet set];
    runtime_editors_open(editor);
    [self rebuild];
    __weak TOTKEditorView *weak=self;
    self.poll=[NSTimer timerWithTimeInterval:0.16 repeats:YES block:^(NSTimer *timer){
        TOTKEditorView *view=weak;
        if(view)[view refresh];else [timer invalidate];
    }];
    [NSRunLoop.mainRunLoop addTimer:self.poll forMode:NSRunLoopCommonModes];
    [self refresh];
    return self;
}
-(void)dealloc { [self.poll invalidate];free(_snapshot); }
-(void)stop {
    [self.poll invalidate];
    self.poll=nil;
    [self note:@""];
    runtime_editors_open(GE_EDITOR_CLOSED);
}

-(NSString *)name:(NSDictionary *)entry fallback:(NSString *)fallback {
    NSDictionary *names=entry[@"names"];
    return names[self.language]?:names[@"USen"]?:fallback?:@"";
}
-(NSString *)titleForActor:(NSString *)actor {
    return [self name:self.entries[actor]?:self.fuseEntries[actor] fallback:actor];
}
-(NSString *)pageTitle {
    switch(self.page){
        case EDITOR_PLAYER:return settings_text("玩家属性编辑器","Player Editor");
        case EDITOR_CATEGORIES:return settings_text("物品编辑器","Inventory Editor");
        case EDITOR_ADD:return [NSString stringWithFormat:settings_text("添加 · %@","Add · %@"),editor_category_name(self.category)];
        case EDITOR_ITEM:return [self titleForActor:editor_actor(_draft.actor)];
        case EDITOR_ATTACH:return settings_text("选择余料","Select Fuse Material");
        default:return editor_category_name(self.category);
    }
}
-(NSTextField *)label:(NSString *)title size:(CGFloat)size {
    NSTextField *label=[NSTextField labelWithString:title?:@""];
    label.font=[NSFont systemFontOfSize:size weight:NSFontWeightMedium];
    label.lineBreakMode=NSLineBreakByTruncatingTail;
    label.textColor=[NSColor colorWithCalibratedWhite:0.92 alpha:1];
    return label;
}
-(NSButton *)button:(NSString *)title action:(SEL)action tag:(NSInteger)tag frame:(NSRect)frame parent:(NSView *)parent {
    NSButton *button=settings_editor_button(title,self,action,frame);
    button.tag=tag;
    [parent addSubview:button];
    [self.focusOrder addObject:button];
    return button;
}
-(void)note:(NSString *)message {
    uint64_t revision=++_messageRevision;
    self.message=message?:@"";
    self.status.stringValue=self.message;
    if(message.length&&!_pendingDelete&&![message isEqualToString:editor_result_text(GE_PENDING)]){
        __weak TOTKEditorView *weak=self;
        dispatch_after(dispatch_time(DISPATCH_TIME_NOW,4*NSEC_PER_SEC),dispatch_get_main_queue(),^{
            TOTKEditorView *view=weak;
            if(view&&view->_messageRevision==revision)[view note:@""];
        });
    }
}
-(void)setPage:(NSInteger)page {
    if(_page==page)return;
    _page=page;
    [self note:@""];
}
-(void)back {
    if(_requestID)return;
    if(_pendingDelete){
        _pendingDelete=NO;
        [self note:@""];
    }else if(self.page==EDITOR_ATTACH){
        self.page=EDITOR_ITEM;
    }else if(self.page==EDITOR_ITEM){
        self.page=self.itemReturnPage;
        self.query=self.page==EDITOR_ADD?self.addQuery:self.ownedQuery;
        self.savedItemFields=nil;
    }else if(self.page==EDITOR_ADD){
        self.page=EDITOR_OWNED;
        self.query=self.ownedQuery;
    }else if(self.page==EDITOR_OWNED){
        self.page=EDITOR_CATEGORIES;
    }else{
        if(self.leave)self.leave();
        return;
    }
    [self rebuild];
}
-(void)goBack:(id)sender { (void)sender;[self back]; }
-(void)rebuild {
    for(NSView *view in [self.subviews copy])[view removeFromSuperview];
    self.focusOrder=[NSMutableArray array];
    self.focus=0;
    self.search=nil;self.table=nil;self.addButton=nil;self.saveItemButton=nil;
    CGFloat width=self.bounds.size.width,height=self.bounds.size.height;
    [self button:settings_text("‹ 返回","‹ Back") action:@selector(goBack:) tag:0 frame:NSMakeRect(10,3,80,26) parent:self];
    NSTextField *title=[self label:[self pageTitle] size:16];
    title.frame=NSMakeRect(100,6,width-118,22);
    [self addSubview:title];
    self.status=[self label:self.message size:12];
    self.status.frame=NSMakeRect(16,height-22,width-32,18);
    [self addSubview:self.status];
    if(self.page==EDITOR_PLAYER)[self buildPlayer];
    else if(self.page==EDITOR_CATEGORIES)[self buildCategories];
    else if(self.page==EDITOR_ITEM)[self buildItem];
    else [self buildList];
    [self syncControls];
}
-(TOTKFlippedView *)scrollBody:(CGFloat)top {
    NSScrollView *scroll=[[NSScrollView alloc] initWithFrame:NSMakeRect(12,top,self.bounds.size.width-24,
        MAX(0,self.bounds.size.height-top-25))];
    scroll.hasVerticalScroller=YES;
    scroll.autohidesScrollers=YES;
    scroll.drawsBackground=NO;
    [self addSubview:scroll];
    TOTKFlippedView *body=[[TOTKFlippedView alloc] initWithFrame:NSMakeRect(0,0,scroll.contentSize.width,0)];
    scroll.documentView=body;
    return body;
}
-(void)band:(NSString *)title body:(NSView *)body y:(CGFloat)y control:(NSControl *)control {
    CGFloat width=body.bounds.size.width;
    NSView *row=[[NSView alloc] initWithFrame:NSMakeRect(0,y,width,GE_EDITOR_ROW_HEIGHT)];
    row.wantsLayer=YES;
    row.layer.backgroundColor=[NSColor colorWithWhite:0 alpha:0.25].CGColor;
    row.layer.cornerRadius=6;
    NSTextField *label=[self label:title size:13];
    label.frame=NSMakeRect(12,8,width-238,18);
    [row addSubview:label];
    control.frame=NSMakeRect(width-220,4,208,26);
    control.accessibilityLabel=title;
    [row addSubview:control];
    [body addSubview:row];
    [self.focusOrder addObject:control];
}
-(NSTextField *)entryField:(NSInteger)number {
    NSTextField *field=[NSTextField textFieldWithString:@""];
    field.tag=number;
    field.delegate=self;
    field.font=[NSFont monospacedDigitSystemFontOfSize:13 weight:NSFontWeightRegular];
    field.alignment=NSTextAlignmentRight;
    return field;
}
-(void)buildCategories {
    TOTKFlippedView *body=[self scrollBody:39];
    const int order[]={GE_ARMOR,GE_BOW,GE_SHIELD,GE_WEAPON,GE_MATERIAL,GE_FOOD,GE_DEVICE,GE_KEY};
    CGFloat y=0;
    for(unsigned i=0;i<sizeof order/sizeof *order;i++){
        [self button:editor_category_name(order[i]) action:@selector(openCategory:) tag:order[i]
              frame:NSMakeRect(4,y,body.bounds.size.width-8,GE_EDITOR_ROW_HEIGHT) parent:body];
        y+=GE_EDITOR_ROW_HEIGHT+GE_EDITOR_GAP;
    }
    body.frameSize=NSMakeSize(body.bounds.size.width,y);
}
-(void)openCategory:(NSButton *)button {
    self.category=button.tag;
    self.page=EDITOR_OWNED;
    self.ownedQuery=self.addQuery=self.query=@"";
    [self rebuild];
}
-(BOOL)categoryMatches:(NSInteger)actual {
    return actual==self.category||(self.category==GE_BOW&&actual==GE_ARROW);
}
-(BOOL)matches:(NSString *)actor name:(NSString *)name {
    if(!self.query.length)return YES;
    NSStringCompareOptions options=NSCaseInsensitiveSearch|NSDiacriticInsensitiveSearch|NSWidthInsensitiveSearch;
    return [actor rangeOfString:self.query options:options].location!=NSNotFound||
        [name rangeOfString:self.query options:options].location!=NSNotFound;
}
-(BOOL)matchesEntry:(NSDictionary *)entry {
    NSString *actor=entry[@"actor"];
    if([self matches:actor name:[self name:entry fallback:actor]])return YES;
    for(NSString *alias in entry[@"aliases"])if([self matches:alias name:alias])return YES;
    return NO;
}
-(void)filter {
    if(!self.table)return;
    NSInteger selected=self.table.selectedRow;
    id previous=selected>=0&&selected<(NSInteger)self.results.count?self.results[(NSUInteger)selected]:nil;
    NSMutableArray *results=[NSMutableArray array];
    if(self.page==EDITOR_OWNED){
        for(size_t i=0;i<_snapshot->count;i++){
            const GameEditorItem *item=&_snapshot->items[i];
            if(![self categoryMatches:item->category])continue;
            NSString *actor=editor_actor(item->actor);
            if(self.entries[actor]?[self matchesEntry:self.entries[actor]]:[self matches:actor name:actor])
                [results addObject:[NSData dataWithBytes:item length:sizeof *item]];
        }
    }else{
        for(NSDictionary *entry in (self.page==EDITOR_ATTACH?self.attachments:self.catalog)){
            if(self.page==EDITOR_ADD&&(![entry[@"addable"] boolValue]||![self categoryMatches:[entry[@"category"] integerValue]]))continue;
            if(self.page==EDITOR_ATTACH){
                NSString *key=_draft.category==GE_SHIELD?@"shield":@"weapon";
                if(entry[key]&&![entry[key] boolValue])continue;
            }
            if([self matchesEntry:entry])[results addObject:entry];
        }
        [results sortUsingComparator:^NSComparisonResult(NSDictionary *left,NSDictionary *right){
            NSComparisonResult name=[[self name:left fallback:left[@"actor"]] localizedStandardCompare:[self name:right fallback:right[@"actor"]]];
            return name==NSOrderedSame?[left[@"actor"] compare:right[@"actor"]]:name;
        }];
    }
    if([self.results isEqualToArray:results])return;
    self.results=results;
    [self.table reloadData];
    NSUInteger keep=previous?[results indexOfObject:previous]:NSNotFound;
    if(keep!=NSNotFound)[self.table selectRowIndexes:[NSIndexSet indexSetWithIndex:keep] byExtendingSelection:NO];
}
-(void)buildList {
    CGFloat width=self.bounds.size.width;
    self.search=[[NSSearchField alloc] initWithFrame:NSMakeRect(14,39,width-(self.page==EDITOR_OWNED?126:28),28)];
    self.search.placeholderString=settings_text("搜索原版名称或 ID","Search names or IDs");
    self.search.stringValue=self.query?:@"";
    self.search.delegate=self;
    [self addSubview:self.search];[self.focusOrder addObject:self.search];
    if(self.page==EDITOR_OWNED)
        self.addButton=[self button:settings_text("添加","Add") action:@selector(addItem:) tag:0
             frame:NSMakeRect(width-105,39,91,28) parent:self];
    if(self.page==EDITOR_ATTACH){
        self.search.frame=NSMakeRect(14,39,width-126,28);
        [self button:settings_text("清除余料","Clear Fuse") action:@selector(clearFuse:) tag:0
             frame:NSMakeRect(width-107,39,95,28) parent:self];
    }
    NSScrollView *scroll=[[NSScrollView alloc] initWithFrame:NSMakeRect(14,73,width-28,MAX(0,self.bounds.size.height-98))];
    scroll.hasVerticalScroller=YES;scroll.autohidesScrollers=NO;
    scroll.scrollerStyle=NSScrollerStyleLegacy;
    [scroll tile];
    self.table=[[NSTableView alloc] initWithFrame:NSMakeRect(0,0,scroll.contentSize.width,scroll.contentSize.height)];
    self.table.headerView=nil;
    self.table.rowHeight=37;
    self.table.usesAlternatingRowBackgroundColors=YES;
    self.table.dataSource=self;self.table.delegate=self;
    self.table.target=self;self.table.action=@selector(rowClicked:);
    NSTableColumn *column=[[NSTableColumn alloc] initWithIdentifier:@"item"];
    column.width=scroll.contentSize.width;
    [self.table addTableColumn:column];self.table.columnAutoresizingStyle=NSTableViewLastColumnOnlyAutoresizingStyle;
    scroll.documentView=self.table;
    [self addSubview:scroll];[self.focusOrder addObject:self.table];
    self.results=nil;
    [self filter];
}
-(NSInteger)numberOfRowsInTableView:(NSTableView *)table { (void)table;return self.results.count; }
-(NSView *)tableView:(NSTableView *)table viewForTableColumn:(NSTableColumn *)column row:(NSInteger)row {
    (void)column;
    if(row<0||row>=(NSInteger)self.results.count)return nil;
    id entry=self.results[(NSUInteger)row];
    NSString *actor,*suffix=@"";
    BOOL protected=NO;
    NSDictionary *catalogEntry;
    if([entry isKindOfClass:NSData.class]){
        const GameEditorItem *item=[entry bytes];
        actor=editor_actor(item->actor);catalogEntry=self.entries[actor];
        protected=(item->fields&GE_ITEM_PROTECTED)!=0||[catalogEntry[@"protected"] boolValue];
        if(protected)suffix=settings_text("不可修改","Protected");
        else if(item->fields&GE_QUANTITY)suffix=[NSString stringWithFormat:@"×%d",item->quantity];
        else if(item->fields&GE_ARMOR_STARS)suffix=[NSString stringWithFormat:@"%d ★",item->armorStars];
        else if(item->fields&GE_DURABILITY)suffix=[NSString stringWithFormat:@"%d",item->durability];
    }else{catalogEntry=entry;actor=entry[@"actor"];}
    NSTableCellView *cell=[table makeViewWithIdentifier:@"editor-item" owner:self];
    CGFloat itemWidth=column.width;
    if(!cell){
        cell=[[NSTableCellView alloc] initWithFrame:NSMakeRect(0,0,table.bounds.size.width,37)];
        cell.identifier=@"editor-item";
        NSImageView *icon=[[NSImageView alloc] initWithFrame:NSMakeRect(7,3,30,30)];
        icon.imageScaling=NSImageScaleProportionallyUpOrDown;
        cell.imageView=icon;[cell addSubview:icon];
        NSTextField *label=[self label:@"" size:13];
        label.frame=NSMakeRect(47,10,itemWidth-168,18);
        cell.textField=label;[cell addSubview:label];
        NSTextField *extra=[self label:@"" size:12];
        extra.identifier=@"detail";
        extra.frame=NSMakeRect(itemWidth-111,10,94,18);
        extra.alignment=NSTextAlignmentRight;
        [cell addSubview:extra];
    }
    cell.objectValue=actor;
    cell.alphaValue=protected?0.42:1;
    NSString *name=[self name:catalogEntry fallback:actor];
    if([entry isKindOfClass:NSData.class]){
        const GameEditorItem *item=[entry bytes];
        if(item->fields&GE_ITEM_EQUIPPED)
            name=[NSString stringWithFormat:settings_text("%@ · 已装备","%@ · Equipped"),name];
        if(item->fuse[0])
            name=[NSString stringWithFormat:@"%@ · %@",name,[self titleForActor:editor_actor(item->fuse)]];
    }
    cell.textField.stringValue=name;
    cell.textField.frame=NSMakeRect(47,10,itemWidth-168,18);
    for(NSView *view in cell.subviews)if([view.identifier isEqualToString:@"detail"]){
        NSTextField *detail=(NSTextField *)view;
        detail.frame=NSMakeRect(itemWidth-111,10,94,18);
        detail.stringValue=suffix;
    }
    NSString *file=[catalogEntry[@"icon"] isKindOfClass:NSString.class]?catalogEntry[@"icon"]:nil;
    cell.imageView.image=file?[self.icons objectForKey:file]:nil;
    if(file&&[file hasPrefix:@"icons/"]&&![file containsString:@".."]&&!cell.imageView.image&&![self.loadingIcons containsObject:file]){
        [self.loadingIcons addObject:file];
        NSURL *url=[self.resourceRoot URLByAppendingPathComponent:file];
        __weak TOTKEditorView *weak=self;
        dispatch_async(dispatch_get_global_queue(QOS_CLASS_UTILITY,0),^{
            NSImage *image=[[NSImage alloc] initWithContentsOfURL:url];
            dispatch_async(dispatch_get_main_queue(),^{
                TOTKEditorView *view=weak;
                [view.loadingIcons removeObject:file];
                if(image){
                    [view.icons setObject:image forKey:file];
                    NSRange visibleRows=[view.table rowsInRect:view.table.visibleRect];
                    for(NSInteger r=(NSInteger)visibleRows.location;r>=0&&r<(NSInteger)NSMaxRange(visibleRows);r++){
                        NSTableCellView *visible=[view.table viewAtColumn:0 row:r makeIfNecessary:NO];
                        if([visible.objectValue isEqual:actor])visible.imageView.image=image;
                    }
                }
            });
        });
    }
    return cell;
}
-(BOOL)rowIsProtected:(NSInteger)row {
    if(row<0||row>=(NSInteger)self.results.count)return NO;
    id entry=self.results[(NSUInteger)row];
    if(![entry isKindOfClass:NSData.class])return NO;
    const GameEditorItem *item=[entry bytes];
    return (item->fields&GE_ITEM_PROTECTED)!=0||[self.entries[editor_actor(item->actor)][@"protected"] boolValue];
}
-(BOOL)tableView:(NSTableView *)table shouldSelectRow:(NSInteger)row {
    (void)table;
    return ![self rowIsProtected:row];
}
-(void)addItem:(id)sender {
    (void)sender;
    if(!(_snapshot->ready&GE_READY_ITEMS)||_requestID)return;
    self.page=EDITOR_ADD;self.addQuery=self.query=self.ownedQuery;
    [self rebuild];
}
-(void)rowClicked:(id)sender {
    (void)sender;[self chooseRow:self.table.clickedRow];
}
-(void)chooseRow:(NSInteger)row {
    if(row<0||row>=(NSInteger)self.results.count||_requestID||[self rowIsProtected:row])return;
    id entry=self.results[(NSUInteger)row];
    if(self.page==EDITOR_ATTACH){
        if(!editor_set_actor(_draft.fuse,entry[@"actor"]))return;
        if(strcmp(_draft.fuse,_original.fuse)){
            _draft.fuseDurability=[entry[@"durability"] intValue];
            NSMutableDictionary *saved=[self.savedItemFields mutableCopy];
            [saved removeObjectForKey:@3];
            self.savedItemFields=saved;
        }
        self.page=EDITOR_ITEM;[self rebuild];return;
    }
    _adding=self.page==EDITOR_ADD;
    _draftGeneration=_snapshot->generation;
    self.itemReturnPage=self.page;
    memset(&_original,0,sizeof _original);
    if(_adding){
        NSDictionary *item=entry;
        if(!editor_set_actor(_original.actor,item[@"actor"]))return;
        _original.quantity=1;_original.category=[item[@"category"] intValue];
        if([item[@"stockable"] boolValue])_original.fields|=GE_QUANTITY;
    }else [entry getBytes:&_original length:sizeof _original];
    _draft=_original;
    self.savedItemFields=nil;
    self.page=EDITOR_ITEM;[self rebuild];
}

-(void)buildPlayer {
    TOTKFlippedView *body=[self scrollBody:38];
    self.playerFields=[NSMutableDictionary dictionary];
    self.groupButtons=[NSMutableDictionary dictionary];
    self.buffType=nil;
    NSString *const headings[]={settings_text("生命","Health"),settings_text("精力","Stamina"),settings_text("左纳乌能源","Zonai Energy"),
        settings_text("当前 Buff","Active Buff"),settings_text("背包格数","Pouch Slots"),settings_text("驿站点数","Pony Points"),
        settings_text("卢比","Rupees")};
    NSArray *groups=@[
        @[settings_text("当前红心","Current Hearts"),settings_text("最大红心","Maximum Hearts"),settings_text("黄心","Bonus Hearts"),settings_text("因瘴气流失的心心","Hearts Lost to Gloom")],
        @[settings_text("当前精力","Current Stamina"),settings_text("最大精力","Maximum Stamina"),
          settings_text("额外精力","Bonus Stamina"),settings_text("精力容器","Stamina Vessels")],
        @[settings_text("电池容量（小格）","Battery Capacity (Cells)")],
        @[settings_text("效果","Effect"),settings_text("等级","Level"),settings_text("剩余秒数","Seconds Remaining")],
        @[settings_text("武器格","Weapon Slots"),settings_text("弓格","Bow Slots"),settings_text("盾牌格","Shield Slots")],
        @[settings_text("可用点数","Available Points")],
        @[settings_text("持有卢比","Rupee Balance")]];
    CGFloat y=0;
    for(int group=0;group<GE_GROUP_COUNT;group++){
        NSTextField *heading=[self label:headings[group] size:14];
        heading.frame=NSMakeRect(8,y+6,body.bounds.size.width-16,20);[body addSubview:heading];y+=30;
        NSArray *labels=groups[(NSUInteger)group];
        for(NSUInteger field=0;field<labels.count;field++){
            NSInteger key=group*10+(NSInteger)field;
            NSControl *control;
            if(group==GE_BUFF&&!field){
                self.buffType=[[NSPopUpButton alloc] initWithFrame:NSZeroRect pullsDown:NO];
                [self.buffType addItemWithTitle:settings_text("无","None")];self.buffType.lastItem.tag=0;
                for(NSDictionary *entry in self.buffs){
                    NSInteger type=[entry[@"type"] integerValue];if(!type)continue;
                    [self.buffType addItemWithTitle:[self name:entry fallback:[entry[@"type"] stringValue]]];
                    self.buffType.lastItem.tag=type;
                }
                self.buffType.tag=key;self.buffType.target=self;self.buffType.action=@selector(buffChanged:);control=self.buffType;
            }else{
                NSTextField *input=[self entryField:key];self.playerFields[@(key)]=input;control=input;
            }
            [self band:labels[field] body:body y:y control:control];y+=GE_EDITOR_ROW_HEIGHT+GE_EDITOR_GAP;
        }
        self.groupButtons[@(group)]=[self button:settings_text("应用","Apply") action:@selector(applyGroup:) tag:group
            frame:NSMakeRect(body.bounds.size.width-94,y,88,27) parent:body];y+=36;
    }
    body.frameSize=NSMakeSize(body.bounds.size.width,y);
    _playerDirtyLayout=YES;
}
-(void)buffChanged:(id)sender {
    (void)sender;
    NSInteger type=self.buffType.selectedItem.tag;
    NSInteger level=0,seconds=0;
    for(NSDictionary *entry in self.buffs)if([entry[@"type"] integerValue]==type&&type){
        level=[entry[@"min"] integerValue];
        seconds=[entry[@"seconds"] integerValue]?:60;
        break;
    }
    self.playerFields[@31].stringValue=[NSString stringWithFormat:@"%ld",(long)level];
    self.playerFields[@32].stringValue=[NSString stringWithFormat:@"%ld",(long)seconds];
    [self.dirty addObjectsFromArray:@[@30,@31,@32]];
}
-(void)playerValue:(double)value field:(NSInteger)key {
    NSTextField *field=self.playerFields[@(key)];
    NSInteger linked=key==11?13:key==13?11:-1;
    if(field&&![self.dirty containsObject:@(key)]&&![self.dirty containsObject:@(linked)]&&!field.currentEditor)
        field.stringValue=[NSString stringWithFormat:@"%g",value];
}
-(void)syncPlayer {
    GameEditorPlayer p=_snapshot->player;
    [self playerValue:p.life/4.0 field:0];[self playerValue:p.maxLife/4.0 field:1];
    [self playerValue:p.extraLife/4.0 field:2];[self playerValue:p.brokenLife/4.0 field:3];
    [self playerValue:roundf(p.stamina) field:10];[self playerValue:p.maxStamina field:11];
    [self playerValue:p.extraStamina field:12];
    [self playerValue:(p.maxStamina-1000.0)/200.0 field:13];
    [self playerValue:p.batteryCells field:20];
    if(![self.dirty containsObject:@30]&&[self.buffType indexOfItemWithTag:p.buffType]>=0)
        [self.buffType selectItemWithTag:p.buffType];
    [self playerValue:p.buffLevel field:31];[self playerValue:p.buffSeconds field:32];
    for(int i=0;i<3;i++){
        [self playerValue:p.slots[i] field:40+i];
        self.playerFields[@(40+i)].toolTip=[NSString stringWithFormat:@"%d–%d",p.slotMin[i],p.slotMax[i]];
    }
    [self playerValue:p.stablePoints field:50];
    [self playerValue:p.rupees field:60];
    _playerDirtyLayout=NO;
}
-(BOOL)playerCommand:(GameEditorCommand *)cmd group:(NSInteger)group {
    cmd->kind=GE_PLAYER_APPLY;cmd->group=(GameEditorGroup)group;cmd->generation=_snapshot->generation;
    cmd->player=_snapshot->player;
    GameEditorPlayer *p=&cmd->player;
    for(NSNumber *value in self.dirty){
        NSInteger field=value.integerValue%10;
        if(value.integerValue/10!=group)continue;
        if(group==GE_BUFF&&field==0){p->buffType=(int32_t)self.buffType.selectedItem.tag;cmd->changed|=1;continue;}
        double number;
        if(!editor_number(self.playerFields[value],&number)||number<0||number>INT32_MAX)return NO;
        switch(group){
            case GE_LIFE: {
                if(trunc(number*4)!=number*4||number>40)return NO;
                int32_t hearts=(int32_t)(number*4);
                switch(field){
                    case 0:p->life=hearts;break;case 1:p->maxLife=hearts;break;
                    case 2:p->extraLife=hearts;break;case 3:p->brokenLife=hearts;break;
                }
                break;
            }
            case GE_STAMINA:
                if(field==0)p->stamina=(float)number;
                else if(field==1)p->maxStamina=(float)number;
                else if(field==2)p->extraStamina=(float)number;
                else{p->maxStamina=(float)(1000+number*200);field=1;}
                break;
            case GE_ENERGY:if(trunc(number)!=number)return NO;p->batteryCells=(int32_t)number;break;
            case GE_BUFF:if(field==1){if(trunc(number)!=number)return NO;p->buffLevel=(int32_t)number;}
                         else p->buffSeconds=(float)number;break;
            case GE_SLOTS:if(trunc(number)!=number)return NO;p->slots[field]=(int32_t)number;break;
            case GE_STABLE:if(trunc(number)!=number)return NO;p->stablePoints=(int32_t)number;break;
            case GE_RUPEES:if(trunc(number)!=number)return NO;p->rupees=(int32_t)number;break;
        }
        cmd->changed|=1u<<field;
    }
    return cmd->changed!=0;
}
-(void)applyGroup:(NSButton *)button {
    GameEditorCommand cmd={0};
    if(![self playerCommand:&cmd group:button.tag]){[self note:editor_result_text(GE_INVALID)];return;}
    _submittedGroup=button.tag;
    [self sendCommand:&cmd];
}

-(void)buildItem {
    TOTKFlippedView *body=[self scrollBody:38];
    self.itemFields=[NSMutableDictionary dictionary];
    self.stars=nil;self.modifier=nil;self.bowMode=nil;
    CGFloat y=0;
    if(_pendingDelete){
        [self note:[NSString stringWithFormat:settings_text("删除「%@」？","Delete “%@”?"),[self titleForActor:editor_actor(_original.actor)]]];
        [self button:settings_text("取消","Cancel") action:@selector(goBack:) tag:0 frame:NSMakeRect(4,y,88,28) parent:body];
        [self button:settings_text("确认删除","Confirm Delete") action:@selector(confirmDelete:) tag:0
            frame:NSMakeRect(100,y,116,28) parent:body];
        body.frameSize=NSMakeSize(body.bounds.size.width,38);
        self.focus=1;
        [self highlight];
        return;
    }
    if(_original.fields&GE_ITEM_PROTECTED){
        [self note:editor_result_text(GE_PROTECTED)];return;
    }
    if(_original.fields&GE_QUANTITY){
        [self itemField:0 title:_original.maximum>0?[NSString stringWithFormat:settings_text("数量（上限 %d）","Quantity (limit %d)"),_original.maximum]:settings_text("数量","Quantity")
            value:_draft.quantity body:body y:y];y+=40;
    }
    if(!_adding){
        if(_original.fields&GE_ARMOR_STARS){
            self.stars=[[NSPopUpButton alloc] initWithFrame:NSZeroRect pullsDown:NO];
            NSArray *variants=self.entries[editor_actor(_original.actor)][@"variants"];
            for(int i=0;i<5;i++){
                if(i!=_original.armorStars&&(variants.count<=(NSUInteger)i||![variants[(NSUInteger)i] isKindOfClass:NSString.class]))continue;
                [self.stars addItemWithTitle:[NSString stringWithFormat:@"%d ★",i]];self.stars.lastItem.tag=i;
            }
            [self.stars selectItemWithTag:_draft.armorStars];
            [self band:settings_text("妖精强化","Great Fairy Upgrade") body:body y:y control:self.stars];y+=40;
        }
        if(_original.fields&GE_DURABILITY){
            [self itemField:1 title:settings_text("当前耐久","Durability") value:_draft.durability body:body y:y];y+=40;
        }
        if(_original.fields&GE_BOW_SHOTS){
            self.bowMode=[[NSPopUpButton alloc] initWithFrame:NSZeroRect pullsDown:NO];
            [self.bowMode addItemsWithTitles:@[settings_text("原版","Original"),settings_text("连发","Rapid"),
                settings_text("散射","Spread")]];
            for(NSInteger i=0;i<self.bowMode.numberOfItems;i++)[self.bowMode itemAtIndex:i].tag=i;
            [self.bowMode selectItemWithTag:_draft.bow.mode];
            self.bowMode.target=self;
            self.bowMode.action=@selector(changeBowMode:);
            self.bowMode.toolTip=settings_text("5连发附魔时使用原版五发散射。","Five-Shot Burst uses the original five-arrow spread.");
            self.bowMode.accessibilityHelp=self.bowMode.toolTip;
            [self band:settings_text("发射模式","Shot Pattern") body:body y:y control:self.bowMode];y+=40;
            int32_t shots=_draft.bow.count?_draft.bow.count:_draft.bowBaseShots;
            [self itemField:GE_EDITOR_BOW_SHOTS_FIELD title:settings_text("发数","Shot Count") value:shots body:body y:y];y+=40;
            int32_t angle=_draft.bow.mode==GE_BOW_SPREAD?_draft.bow.angle:GE_BOW_DEFAULT_ANGLE;
            [self itemField:GE_EDITOR_BOW_ANGLE_FIELD title:settings_text("散射角度（°）","Spread Angle (°)") value:angle body:body y:y];y+=40;
            NSTextField *angleField=self.itemFields[@(GE_EDITOR_BOW_ANGLE_FIELD)];
            angleField.toolTip=[NSString stringWithFormat:settings_text("散射时可调，范围 0–%d°。","Spread only, from 0 to %d°."),GE_BOW_MAX_ANGLE];
            angleField.accessibilityHelp=angleField.toolTip;
        }
        if(_original.fields&GE_MODIFIER){
            self.modifier=[[NSPopUpButton alloc] initWithFrame:NSZeroRect pullsDown:NO];
            [self populateModifiers];
            self.modifier.target=self;
            self.modifier.action=@selector(changeModifier:);
            [self band:settings_text("附魔","Modifier") body:body y:y control:self.modifier];y+=40;
            [self itemField:2 title:settings_text("附魔数值","Modifier Value") value:_draft.modifierValue body:body y:y];y+=40;
        }
        if(_original.fields&GE_FUSE){
            NSString *fuse=_draft.fuse[0]?[self titleForActor:editor_actor(_draft.fuse)]:settings_text("无","None");
            NSButton *choose=[NSButton buttonWithTitle:fuse target:self action:@selector(chooseFuse:)];
            [self band:settings_text("余料建造","Fuse Material") body:body y:y control:choose];y+=40;
        }
        if((_original.fields&GE_FUSE_DURABILITY)&&_draft.fuse[0]&&!strcmp(_draft.fuse,_original.fuse)){
            [self itemField:3 title:settings_text("余料耐久","Fuse Durability") value:_draft.fuseDurability body:body y:y];y+=40;
        }
    }
    CGFloat width=body.bounds.size.width;
    self.saveItemButton=[self button:_adding?settings_text("添加","Add"):settings_text("应用","Apply")
        action:@selector(saveItem:) tag:0 frame:NSMakeRect(width-94,y+4,90,28) parent:body];
    if(!_adding){
        [self button:settings_text("删除","Delete") action:@selector(deleteItem:) tag:0 frame:NSMakeRect(4,y+4,90,28) parent:body];
        if(_original.fields&GE_ITEM_COPYABLE)
            [self button:_original.category==GE_FOOD?settings_text("复制成品","Copy Meal"):settings_text("复制","Copy")
                action:@selector(copyItem:) tag:0 frame:NSMakeRect(100,y+4,110,28) parent:body];
    }
    body.frameSize=NSMakeSize(width,y+45);
}
-(void)itemField:(NSInteger)tag title:(NSString *)title value:(int32_t)value body:(NSView *)body y:(CGFloat)y {
    NSTextField *field=[self entryField:tag];
    field.stringValue=self.savedItemFields[@(tag)]?:[NSString stringWithFormat:@"%d",value];
    self.itemFields[@(tag)]=field;
    [self band:title body:body y:y control:field];
}
-(void)syncBowControls {
    if(!self.bowMode)return;
    NSInteger mode=self.bowMode.selectedItem.tag;
    NSTextField *shots=self.itemFields[@(GE_EDITOR_BOW_SHOTS_FIELD)];
    if(mode==GE_BOW_ORIGINAL)shots.intValue=_draft.modifier==GE_BOW_FIVE_WAY?5:_draft.bowBaseShots;
    shots.enabled=self.bowMode.enabled&&mode!=GE_BOW_ORIGINAL;
    self.itemFields[@(GE_EDITOR_BOW_ANGLE_FIELD)].enabled=self.bowMode.enabled&&mode==GE_BOW_SPREAD;
}
-(void)changeBowMode:(NSPopUpButton *)sender {
    int32_t mode=(int32_t)sender.selectedItem.tag;
    NSTextField *shots=self.itemFields[@(GE_EDITOR_BOW_SHOTS_FIELD)];
    if(mode!=GE_BOW_ORIGINAL&&_draft.bow.mode==GE_BOW_ORIGINAL)shots.intValue=MAX(2,_draft.bowBaseShots);
    _draft.bow.mode=mode;
    [self syncBowControls];
}
-(void)populateModifiers {
    /* Native 1.4.3 modifier IDs. The backend repeats the type and value checks for the actual actor. */
    const struct { int id,value; unsigned categories; const char *key,*bowKey,*zh,*en; } mods[]={
        {0,0,0xff,NULL,NULL,"无","None"},
        {1,3,(1<<GE_WEAPON)|(1<<GE_BOW),"AttackUpWeapon","AttackUpBow","攻击力提升 +","Attack Up +"},
        {2,7,(1<<GE_WEAPON)|(1<<GE_BOW),"AttackUpWeaponPlus","AttackUpBowPlus","攻击力提升大 +","Attack Up +"},
        {3,5,0xff,"ToughnessUp",NULL,"耐用度提升","Durability Up"},
        {4,10,0xff,"ToughnessUpPlus",NULL,"耐用度提升大","Durability Up +"},
        {5,0,1<<GE_WEAPON,"FinishBlow",NULL,"结束暴击","Critical Hit"},
        {6,0,1<<GE_WEAPON,"LongThrow",NULL,"远距离投掷","Long Throw"},
        {7,0,1<<GE_BOW,"RapidShot",NULL,"速射","Quick Shot"},
        {9,0,1<<GE_BOW,"SpreadShot5",NULL,"5连发","Five-Shot Burst"},
        {10,3,1<<GE_SHIELD,"GuardUp",NULL,"盾防护提升 +","Shield Guard Up +"},
        {11,7,1<<GE_SHIELD,"GuardUpPlus",NULL,"盾防护提升大 +","Shield Guard Up +"},
    };
    for(unsigned i=0;i<sizeof mods/sizeof *mods;i++)if(mods[i].categories&(1u<<_draft.category)){
        const char *key=_draft.category==GE_BOW&&mods[i].bowKey?mods[i].bowKey:mods[i].key;
        NSString *title=settings_text(mods[i].zh,mods[i].en);
        if(key)title=[self name:self.modifierNames[@(key)] fallback:title];
        if(mods[i].value&&[title hasSuffix:@"+"]&&(mods[i].id<=2||mods[i].id>=10))
            title=[title stringByAppendingFormat:@"%d",mods[i].value];
        [self.modifier addItemWithTitle:title];
        self.modifier.lastItem.tag=mods[i].id;
        self.modifier.lastItem.representedObject=@(mods[i].value);
    }
    if([self.modifier indexOfItemWithTag:_draft.modifier]<0){
        [self.modifier addItemWithTitle:[NSString stringWithFormat:settings_text("当前附魔（%d）","Current Modifier (%d)"),_draft.modifier]];
        self.modifier.lastItem.tag=_draft.modifier;
    }
    [self.modifier selectItemWithTag:_draft.modifier];
}
-(void)changeModifier:(NSPopUpButton *)sender {
    NSMenuItem *item=sender.selectedItem;
    NSInteger selected=item.tag;
    if(selected&&selected==_draft.modifier)return;
    NSNumber *value=item.representedObject;
    if(!value)return;
    _draft.modifier=(int32_t)selected;
    _draft.modifierValue=value.intValue;
    self.itemFields[@2].stringValue=[NSString stringWithFormat:@"%d",_draft.modifierValue];
    self.itemFields[@2].enabled=sender.enabled&&selected!=0;
    [self syncBowControls];
}
-(void)chooseFuse:(id)sender {
    (void)sender;
    NSMutableDictionary *saved=[NSMutableDictionary dictionary];
    for(NSNumber *key in self.itemFields)saved[key]=self.itemFields[key].stringValue;
    self.savedItemFields=saved;
    if(self.modifier)_draft.modifier=(int32_t)self.modifier.selectedItem.tag;
    self.page=EDITOR_ATTACH;self.query=@"";[self rebuild];
}
-(void)clearFuse:(id)sender {
    (void)sender;
    memset(_draft.fuse,0,sizeof _draft.fuse);
    _draft.fuseDurability=0;
    self.page=EDITOR_ITEM;[self rebuild];
}
-(void)saveItem:(id)sender {
    (void)sender;
    GameEditorCommand cmd={.kind=_adding?GE_ITEM_ADD:GE_ITEM_EDIT,.generation=_draftGeneration,.item=_original,.replacement=_draft};
    GameEditorItem *r=&cmd.replacement;
    int32_t number;
    if(self.bowMode){
        r->bow=(GameEditorBow){.mode=(int32_t)self.bowMode.selectedItem.tag};
        if(r->bow.mode!=GE_BOW_ORIGINAL&&
           (!editor_int(self.itemFields[@(GE_EDITOR_BOW_SHOTS_FIELD)],&r->bow.count)||
            r->bow.count<1||r->bow.count>GE_BOW_MAX_SHOTS)){
            [self note:[NSString stringWithFormat:settings_text("请输入 1–%d 的发数。","Enter a shot count from 1 to %d."),GE_BOW_MAX_SHOTS]];
            return;
        }
        if(r->bow.mode==GE_BOW_SPREAD&&
           (!editor_int(self.itemFields[@(GE_EDITOR_BOW_ANGLE_FIELD)],&r->bow.angle)||(unsigned)r->bow.angle>GE_BOW_MAX_ANGLE)){
            [self note:[NSString stringWithFormat:settings_text("请输入 0–%d° 的整数角度。","Enter a whole angle from 0 to %d°."),GE_BOW_MAX_ANGLE]];
            return;
        }
        if(!editor_bow_equal(r->bow,_original.bow))cmd.changed|=GE_BOW_SHOTS;
    }
    for(NSNumber *key in self.itemFields){
        if(key.intValue==GE_EDITOR_BOW_SHOTS_FIELD||key.intValue==GE_EDITOR_BOW_ANGLE_FIELD)continue;
        NSTextField *field=self.itemFields[key];
        if(!editor_int(field,&number)||number<0){[self note:editor_result_text(GE_INVALID)];return;}
        switch(key.intValue){
            case 0:r->quantity=number;if(number!=_original.quantity)cmd.changed|=GE_QUANTITY;break;
            case 1:r->durability=number;if(number!=_original.durability)cmd.changed|=GE_DURABILITY;break;
            case 2:r->modifierValue=number;break;
            case 3:r->fuseDurability=number;if(number!=_original.fuseDurability)cmd.changed|=GE_FUSE_DURABILITY;break;
        }
    }
    if(self.modifier){
        r->modifier=(int32_t)self.modifier.selectedItem.tag;
        if(!r->modifier)r->modifierValue=0;
        if(r->modifier!=_original.modifier||r->modifierValue!=_original.modifierValue)cmd.changed|=GE_MODIFIER;
    }
    if(self.stars){
        r->armorStars=(int32_t)self.stars.selectedItem.tag;
        if(r->armorStars!=_original.armorStars){
            NSArray *variants=self.entries[editor_actor(_original.actor)][@"variants"];
            NSInteger star=r->armorStars;
            if(star<0||star>=(NSInteger)variants.count||![variants[(NSUInteger)star] isKindOfClass:NSString.class]||
                !editor_set_actor(r->actor,variants[(NSUInteger)star])){[self note:editor_result_text(GE_INVALID)];return;}
            cmd.changed|=GE_ARMOR_STARS;
        }
    }
    if(strcmp(r->fuse,_original.fuse))cmd.changed|=GE_FUSE;
    if(_adding){
        NSArray *ingredients=self.entries[editor_actor(r->actor)][@"ingredients"];
        for(NSUInteger i=0;i<MIN(ingredients.count,GE_MAX_INGREDIENTS);i++)
            if(!editor_set_actor(cmd.ingredients[i],ingredients[i])){[self note:editor_result_text(GE_INVALID)];return;}
    }else if((cmd.changed&GE_QUANTITY)&&!r->quantity){[self deleteItem:nil];return;}
    if(!_adding&&!cmd.changed){[self note:editor_result_text(GE_INVALID)];return;}
    if(_adding&&r->quantity<1){[self note:editor_result_text(GE_INVALID)];return;}
    [self sendCommand:&cmd];
}
-(void)deleteItem:(id)sender {
    (void)sender;
    if(_pendingDelete||_requestID||_original.fields&GE_ITEM_PROTECTED)return;
    _pendingDelete=YES;
    [self rebuild];
}
-(void)confirmDelete:(id)sender {
    (void)sender;
    if(!_pendingDelete)return;
    _pendingDelete=NO;
    GameEditorCommand cmd={.kind=GE_ITEM_DELETE,.generation=_draftGeneration,.item=_original};
    [self rebuild];
    [self sendCommand:&cmd];
}
-(void)copyItem:(id)sender {
    (void)sender;
    GameEditorCommand cmd={.kind=GE_ITEM_COPY,.generation=_draftGeneration,.item=_original};
    [self sendCommand:&cmd];
}
-(void)sendCommand:(const GameEditorCommand *)cmd {
    if(_requestID)return;
    GameEditorStatus status=runtime_editors_submit(cmd,&_requestID);
    [self note:editor_result_text(status)];
    [self syncControls];
}
-(void)syncControls {
    self.addButton.enabled=!_requestID&&(_snapshot->ready&GE_READY_ITEMS)&&self.catalog.count>0;
    self.saveItemButton.enabled=!_requestID&&(_snapshot->ready&GE_READY_ITEMS)&&_draftGeneration==_snapshot->generation;
    if(self.page==EDITOR_ITEM){
        BOOL canWrite=!_requestID&&(_snapshot->ready&GE_READY_ITEMS)&&_draftGeneration==_snapshot->generation;
        for(NSControl *control in self.focusOrder){
            if(control==self.focusOrder.firstObject)continue;
            control.enabled=canWrite;
        }
        if(self.modifier&&self.modifier.selectedItem.tag==0)self.itemFields[@2].enabled=NO;
        [self syncBowControls];
    }
    for(NSNumber *key in self.groupButtons){
        unsigned group=key.unsignedIntValue;
        self.groupButtons[key].enabled=!_requestID&&(_snapshot->player.writable&(1u<<group));
    }
    for(NSNumber *key in self.playerFields){
        NSTextField *field=self.playerFields[key];
        BOOL available=(_snapshot->player.readable&(1u<<(key.unsignedIntValue/10)))!=0;
        field.enabled=available&&!_requestID;
    }
    self.buffType.enabled=(_snapshot->player.writable&(1u<<GE_BUFF))!=0;
}
-(void)refresh {
    if(!self.superview)return;
    runtime_editors_snapshot(_snapshot);
    if(self.page==EDITOR_PLAYER&&_playerGeneration!=_snapshot->generation){
        if(_playerGeneration&&self.dirty.count)[self note:editor_result_text(GE_STALE)];
        [self.dirty removeAllObjects];
        _playerGeneration=_snapshot->generation;
    }
    if(_requestID&&_snapshot->resultID==_requestID){
        _requestID=0;
        if(self.page==EDITOR_PLAYER&&_snapshot->result==GE_OK){
            NSSet *edited=[self.dirty copy];
            for(NSNumber *key in edited)if(key.integerValue/10==_submittedGroup)[self.dirty removeObject:key];
            _playerDirtyLayout=YES;
        }
        if(self.page==EDITOR_ITEM&&_snapshot->result==GE_OK){
            self.page=EDITOR_OWNED;self.query=self.ownedQuery;[self rebuild];
        }
        [self note:editor_result_text(_snapshot->result)];
    }
    if(self.page==EDITOR_PLAYER&&(_playerDirtyLayout||_revision!=_snapshot->revision))[self syncPlayer];
    if(self.page==EDITOR_OWNED&&_revision!=_snapshot->revision)[self filter];
    _revision=_snapshot->revision;
    [self syncControls];
    if(!self.message.length){
        self.status.stringValue=editor_block_text(_snapshot->blocked);
        if(self.page==EDITOR_OWNED&&!self.catalog.count)
            self.status.stringValue=settings_text("物品目录不可用","Item catalog unavailable");
    }
}
-(void)controlTextDidChange:(NSNotification *)notification {
    NSTextField *field=notification.object;
    if(field==self.search){
        self.query=self.search.stringValue;
        if(self.page==EDITOR_OWNED)self.ownedQuery=self.query;
        else if(self.page==EDITOR_ADD)self.addQuery=self.query;
        [self filter];
    }else if(self.page==EDITOR_PLAYER){
        NSInteger tag=field.tag;
        [self.dirty addObject:@(tag)];
        double number;
        if(!editor_number(field,&number))return;
        NSInteger linked=-1;
        if(tag==11){linked=13;number=(number-1000)/200;}
        else if(tag==13){linked=11;number=1000+number*200;}
        if(linked>=0){
            [self.dirty removeObject:@(linked)];
            self.playerFields[@(linked)].stringValue=[NSString stringWithFormat:@"%g",number];
        }
    }
}
-(BOOL)control:(NSControl *)control textView:(NSTextView *)textView doCommandBySelector:(SEL)selector {
    (void)control;
    if(selector==@selector(cancelOperation:)&&!textView.hasMarkedText){[self back];return YES;}
    return NO;
}
-(void)highlight {
    for(NSUInteger i=0;i<self.focusOrder.count;i++){
        NSControl *view=self.focusOrder[i];view.wantsLayer=YES;
        view.layer.cornerRadius=5;view.layer.borderWidth=(NSInteger)i==self.focus?2:0;
        view.layer.borderColor=[NSColor colorWithRed:0.7 green:0.95 blue:0.8 alpha:1].CGColor;
    }
    if(self.focus>=0&&self.focus<(NSInteger)self.focusOrder.count){
        NSView *view=self.focusOrder[(NSUInteger)self.focus];
        [view scrollRectToVisible:NSInsetRect(view.bounds,0,-10)];
    }
}
-(void)move:(int)direction {
    if(!self.focusOrder.count)return;
    NSView *view=self.focusOrder[(NSUInteger)self.focus];
    if(view==self.table&&self.results.count){
        NSInteger row=self.table.selectedRow,next=row<0?(direction>0?0:(NSInteger)self.results.count-1):row+direction;
        while(next>=0&&next<(NSInteger)self.results.count&&[self rowIsProtected:next])next+=direction;
        if(next>=0&&next<(NSInteger)self.results.count){
            [self.table selectRowIndexes:[NSIndexSet indexSetWithIndex:(NSUInteger)next] byExtendingSelection:NO];
            [self.table scrollRowToVisible:next];[self highlight];return;
        }
    }
    NSInteger count=self.focusOrder.count;
    for(NSInteger i=0;i<count;i++){
        self.focus=(self.focus+direction+count)%count;
        if(self.focusOrder[(NSUInteger)self.focus].enabled)break;
    }
    [self highlight];
}
-(void)controllerSelect:(BOOL)select direction:(int)direction {
    if(!self.focusOrder.count)return;
    NSControl *target=self.focusOrder[(NSUInteger)self.focus];
    if(!target.enabled)return;
    if(target==self.table){
        if(select)[self chooseRow:MAX(0,self.table.selectedRow)];
    }else if([target isKindOfClass:NSPopUpButton.class]){
        NSPopUpButton *popup=(NSPopUpButton *)target;
        NSInteger n=popup.numberOfItems;
        if(n){[popup selectItemAtIndex:(MAX(0,popup.indexOfSelectedItem)+direction+n)%n];
            if(popup.action)[popup sendAction:popup.action to:popup.target];}
    }else if(select&&[target isKindOfClass:NSButton.class]){
        [(NSButton *)target performClick:nil];
    }else if(select&&[target isKindOfClass:NSTextField.class]){
        NSTextField *field=(NSTextField *)target;
        BOOL bowNumber=self.page==EDITOR_ITEM&&(field==self.itemFields[@(GE_EDITOR_BOW_SHOTS_FIELD)]||
            field==self.itemFields[@(GE_EDITOR_BOW_ANGLE_FIELD)]);
        __weak TOTKEditorView *weak=self;
        settings_editor_keyboard(field==self.search?self.search.placeholderString:field.accessibilityLabel,
            field.stringValue,bowNumber,^(NSString *value){
                TOTKEditorView *view=weak;
                if(!view||!value||!field.superview)return;
                field.stringValue=value;
                [view controlTextDidChange:[NSNotification notificationWithName:NSControlTextDidChangeNotification object:field]];
            });
    }
    [self highlight];
}
@end
