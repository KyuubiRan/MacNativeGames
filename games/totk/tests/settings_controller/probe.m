/* Actual settings view, shortcut latch and gamepad routing; no game files or player settings. */
#define FRONTEND_REAL_GAMEPAD
#define main command_q_main
#include "../command_q/probe.m"
#undef main
#include "../../runtime/gamepad.m"
#include <assert.h>
#ifdef TOTK_SETTINGS_EDITORS
static uint64_t editorGeneration,editorRevision,editorSerial;
static int editorOpen;
static GameEditorCommand editorSent;
int runtime_editors_available(void){return GE_READY_PLAYER|GE_READY_ITEMS;}
void runtime_game_language_code(char code[8]){memcpy(code,"zh-Hans",8);}
void runtime_editors_open(int editor){editorOpen=editor;editorGeneration++;editorRevision++;}
void runtime_editors_snapshot(GameEditorSnapshot *out){
 memset(out,0,sizeof *out);
 out->generation=editorGeneration;out->revision=editorRevision;
 out->ready=editorOpen==GE_EDITOR_PLAYER?GE_READY_PLAYER:GE_READY_ITEMS;
 out->player=(GameEditorPlayer){.readable=(1u<<GE_GROUP_COUNT)-1,.writable=(1u<<GE_GROUP_COUNT)-1,
  .life=12,.maxLife=12,.stamina=1000,.maxStamina=1000,.extraStamina=375,.batteryCells=3,.stablePoints=2,.rupees=321};
 out->count=4;
 out->items[0]=(GameEditorItem){.actor="Item_Fruit_A",.category=GE_MATERIAL,.quantity=7,.maximum=999,.fields=GE_QUANTITY,.identity=1};
 out->items[1]=(GameEditorItem){.actor="Item_Mushroom_A",.category=GE_MATERIAL,.quantity=8,.maximum=999,.fields=GE_QUANTITY,.identity=2};
 out->items[2]=(GameEditorItem){.actor="Obj_Camera",.category=GE_KEY,.quantity=1,.fields=GE_ITEM_PROTECTED,.identity=3};
 out->items[3]=(GameEditorItem){.actor="Weapon_Bow_032",.category=GE_BOW,.quantity=1,.durability=40,
   .modifier=1,.modifierValue=28,.bowBaseShots=1,.fields=GE_DURABILITY|GE_MODIFIER|GE_BOW_SHOTS,.identity=4};
 if(editorSerial){out->resultID=editorSerial;out->result=GE_OK;}
}
GameEditorStatus runtime_editors_submit(const GameEditorCommand *cmd,uint64_t *request){
 if(cmd->generation!=editorGeneration)return GE_STALE;
 editorSent=*cmd;*request=++editorSerial;return GE_PENDING;
}
#endif
void runtime_feedback_attach(GCController *c){(void)c;}
void runtime_feedback_detach(GCController *c){(void)c;}
void runtime_feedback_quiet(void){}
int runtime_gyro_enabled(void){return 0;}
void runtime_motion_mouse(int on){(void)on;}
void runtime_motion_feed_mouse(const double a[3],const double g[3],uint64_t n){(void)a;(void)g;(void)n;}
uint64_t runtime_keyboard_buttons(void){return 0;}
static unsigned checks;
#define CHECK(x) do{checks++;if(!(x)){fprintf(stderr,"FAIL %d: %s\n",__LINE__,#x);exit(1);}}while(0)
static RuntimeGamepadState pad(uint64_t b){return (RuntimeGamepadState){.connected=1,.buttons=b};}
static double instant;
static void press(uint64_t b){[settingsPanel controllerPad:pad(0) time:instant+=1 active:YES];[settingsPanel controllerPad:pad(b) time:instant+=0.1 active:YES];}
static BOOL focused_mod_visible(void){
 NSView *row=settingsPanel.controllerTargets[(NSUInteger)settingsPanel.controllerIndex];
 NSView *document=settingsPanel.modsScroll.documentView;
 return NSContainsRect(document.visibleRect,[row convertRect:row.bounds toView:document]);
}
static void finish_resize(void){
 [window.contentView layoutSubtreeIfNeeded];
 [[NSRunLoop currentRunLoop] runUntilDate:[NSDate dateWithTimeIntervalSinceNow:0.05]];
}
static NSInteger cheat_row(int id){
 for(NSUInteger i=0;i<settingsPanel.rows.count;i++)if(settingsPanel.rows[i].cheatID==id)return (NSInteger)i;
 CHECK(0);return 0;
}
static NSInteger pickup_row(int setting){
 NSArray<NSString *> *titles=@[settings_text("长按拾取","Hold pickup"),settings_text("长按触发时间（毫秒）","Hold threshold (ms)"),
  settings_text("连续拾取间隔（毫秒）","Pickup interval (ms)"),settings_text("自动拾取","Auto pickup"),
  settings_text("自动拾取最大距离（米）","Auto pickup maximum distance (m)")];
 for(NSUInteger i=0;i<settingsPanel.rows.count;i++)if([settingsPanel.rows[i].title isEqualToString:titles[(NSUInteger)setting]])return (NSInteger)i;
 CHECK(0);return 0;
}
static NSString *cheat_section(int id){
 NSString *section=nil;for(TOTKSettingRow *row in settingsPanel.rows){if(row.sectionTitle.length)section=row.sectionTitle;if(row.cheatID==id)return section;}
 CHECK(0);return nil;
}
@interface SettingsPreviewDelegate:NSObject<NSWindowDelegate>
@end
@implementation SettingsPreviewDelegate
-(void)windowWillClose:(NSNotification *)n{(void)n;[NSApp stop:nil];}
@end
int main(int argc,char **argv){@autoreleasepool{
 if(argc<2)return 2;start=clock_ns();
 NSString *controls=[@(argv[1]) stringByAppendingPathComponent:@"controls.txt"];setenv("TOTK_CONTROLS",controls.UTF8String,1);
 NSString *retiredFile=[@(argv[1]) stringByAppendingPathComponent:@"cheat-enemy-info.txt"];
 CHECK([@"1\n" writeToFile:retiredFile atomically:YES encoding:NSUTF8StringEncoding error:nil]);
 NSString *stealthFile=[@(argv[1]) stringByAppendingPathComponent:@"cheat-stealth.txt"];
 CHECK([@"1\n" writeToFile:stealthFile atomically:YES encoding:NSUTF8StringEncoding error:nil]);
 NSString *stealthLevelFile=[@(argv[1]) stringByAppendingPathComponent:@"cheat-stealth-level.txt"];
 CHECK([@"0\n" writeToFile:stealthLevelFile atomically:YES encoding:NSUTF8StringEncoding error:nil]);
 [NSApplication sharedApplication];controller_map_default(controllerMap,controllerModes);
 window=[[NSWindow alloc] initWithContentRect:NSMakeRect(0,0,1000,760) styleMask:NSWindowStyleMaskTitled|NSWindowStyleMaskClosable|NSWindowStyleMaskResizable backing:NSBackingStoreBuffered defer:NO];
 window.releasedWhenClosed=NO;window.contentView=[[TOTKInputView alloc] initWithFrame:window.contentView.bounds];
 /* L3 + R3 pressed together opens the panel at once (user 2026-10-29), not one of them alone; from there the game gets
    nothing until both are released; once per press. A button picked in the key bindings replaces the chord, opens the
    panel by itself, never reaches the game, and is saved in controller-settings.txt (-1: the chord, the file removed). */
 hidPad=(HIDPadState){.present=1};runtime_gamepad_settings_enable(1);RuntimeGamepadState out;
 CHECK(SETTINGS_CHORD==((1ull<<4)|(1ull<<5))&&runtime_gamepad_settings_button()==-1);
 hidPad.buttons=1ull<<4;refresh_gamepads();CHECK(!runtime_gamepad_settings_requested());
 hidPad.buttons=0;refresh_gamepads();hidPad.buttons=1ull<<5;refresh_gamepads();CHECK(!runtime_gamepad_settings_requested());
 hidPad.buttons=1ull<<8|1ull<<9|1ull<<4;refresh_gamepads();CHECK(!runtime_gamepad_settings_requested());   /* the old chord does nothing */
 hidPad.buttons=0;refresh_gamepads();runtime_gamepad_read(&out);
 hidPad.buttons=1ull<<4;refresh_gamepads();hidPad.buttons=SETTINGS_CHORD;refresh_gamepads();
 CHECK(runtime_gamepad_settings_requested());CHECK(!runtime_gamepad_settings_requested());
 runtime_gamepad_read(&out);CHECK(!out.buttons&&textCapture==2);
 refresh_gamepads();CHECK(!runtime_gamepad_settings_requested());   /* once per press */
 hidPad.buttons=0;refresh_gamepads();runtime_gamepad_read(&out);CHECK(textCapture==0);
 runtime_gamepad_settings_enable(0);hidPad.buttons=SETTINGS_CHORD;refresh_gamepads();CHECK(!runtime_gamepad_settings_requested());
 hidPad.buttons=0;refresh_gamepads();runtime_gamepad_read(&out);runtime_gamepad_settings_enable(1);
 NSString *saved=[@(argv[1]) stringByAppendingPathComponent:@"controller-settings.txt"];
 runtime_gamepad_settings_button_set(10);   /* the menu button (+ in the game) */
 CHECK(runtime_gamepad_settings_button()==10&&[[NSString stringWithContentsOfFile:saved encoding:NSUTF8StringEncoding error:nil] isEqualToString:@"menu\n"]);
 hidPad.buttons=SETTINGS_CHORD;refresh_gamepads();CHECK(!runtime_gamepad_settings_requested());
 runtime_gamepad_read(&out);CHECK(out.buttons);   /* the chord is the game's again */
 hidPad.buttons=0;refresh_gamepads();runtime_gamepad_read(&out);
 hidPad.buttons=1ull<<10;refresh_gamepads();CHECK(runtime_gamepad_settings_requested());
 runtime_gamepad_read(&out);CHECK(!(out.buttons&(1ull<<10)));
 hidPad.buttons=0;refresh_gamepads();runtime_gamepad_read(&out);runtime_gamepad_read(&out);CHECK(textCapture==0);
 hidPad.buttons=1ull<<10;refresh_gamepads();CHECK(runtime_gamepad_settings_requested());hidPad.buttons=0;refresh_gamepads();
 runtime_gamepad_read(&out);runtime_gamepad_read(&out);
 atomic_store(&settingsButton,-1);load_settings_button();CHECK(runtime_gamepad_settings_button()==10);   /* the next start reads it */
 runtime_gamepad_settings_button_set(-1);
 CHECK(runtime_gamepad_settings_button()==-1&&![NSFileManager.defaultManager fileExistsAtPath:saved]);
 hidPad.buttons=1ull<<10;refresh_gamepads();CHECK(!runtime_gamepad_settings_requested());runtime_gamepad_read(&out);CHECK(out.buttons);
 hidPad.buttons=0;refresh_gamepads();runtime_gamepad_read(&out);
 mode=0;
 hidPad=(HIDPadState){0};runtime_gamepad_clear();
 /* Independent camera settings: decimal persistence, every0.1 step, strict validation and native float words. */
 CHECK(runtime_turn_sensitivity(0)==10&&runtime_turn_sensitivity(1)==10&&!runtime_turn_sensitivity_available());
 CHECK(runtime_turn_sensitivity(-1)==10&&runtime_turn_sensitivity(RUNTIME_TURN_COUNT)==10);
 CHECK(!runtime_turn_sensitivity_word(-1)&&!runtime_turn_sensitivity_word(RUNTIME_TURN_COUNT));
 const char *badTurn[]={"","nan","inf","-inf","0.4","5.1","1.01","2.45","1junk","1.0 junk","0","-1","1.0000001"};
 for(unsigned i=0;i<sizeof badTurn/sizeof*badTurn;i++)CHECK(!turn_sensitivity_parse(badTurn[i]));
 CHECK(turn_sensitivity_parse(" \t0.5\n")==5&&turn_sensitivity_parse("5.0")==50&&turn_sensitivity_parse("1")==10);
 for(int source=0;source<RUNTIME_TURN_COUNT;source++)for(int value=5;value<=50;value++){
  runtime_turn_sensitivity_set(source,value);CHECK(runtime_turn_sensitivity(source)==value);
  uint32_t word=atomic_load(runtime_turn_sensitivity_word(source));float multiplier;memcpy(&multiplier,&word,4);
  CHECK(multiplier==value/10.0f);
  NSString *file=[@(argv[1]) stringByAppendingPathComponent:@(turnSensitivityFiles[source])];
  NSString *text=[NSString stringWithFormat:@"%d.%d\n",value/10,value%10];
  CHECK([[NSString stringWithContentsOfFile:file encoding:NSUTF8StringEncoding error:nil] isEqualToString:text]);
 }
 runtime_turn_sensitivity_set(0,12);runtime_turn_sensitivity_set(1,34);
 runtime_turn_sensitivity_set(0,4);runtime_turn_sensitivity_set(1,51);runtime_turn_sensitivity_set(-1,20);
 CHECK(runtime_turn_sensitivity(0)==12&&runtime_turn_sensitivity(1)==34);
 turn_sensitivity_store(0,10);turn_sensitivity_store(1,10);turn_sensitivity_load();
 CHECK(runtime_turn_sensitivity(0)==12&&runtime_turn_sensitivity(1)==34);
 NSString *stickFile=[@(argv[1]) stringByAppendingPathComponent:@(turnSensitivityFiles[0])];
 CHECK([@"nan\n" writeToFile:stickFile atomically:YES encoding:NSUTF8StringEncoding error:nil]);
 turn_sensitivity_load();CHECK(runtime_turn_sensitivity(0)==10&&runtime_turn_sensitivity(1)==34);
 runtime_turn_sensitivity_set(0,10);runtime_turn_sensitivity_set(1,10);
 CHECK(!settings_turn_sensitivity_row(0).set);runtime_turn_sensitivity_available_set(1);
 NSString *legacyRangeFile=[@(argv[1]) stringByAppendingPathComponent:@"pickup-auto-range-dm.txt"];
 CHECK([@"245\n" writeToFile:legacyRangeFile atomically:YES encoding:NSUTF8StringEncoding error:nil]);
 runtime_pickup_available_set(1);
 for(int c=0;c<CHEAT_COUNT;c++)runtime_cheat_available_set(c,1);
 CHECK(runtime_cheat_value(CHEAT_STEALTH)==1);
 runtime_cheat_set(CHEAT_STEALTH,0);
 settings_controller_tick(pad(0),NO,YES,0);settings_controller_tick(pad(SETTINGS_CHORD),YES,YES,0.1);CHECK(settingsOpen&&textCapture==1);
 CHECK(settingsPanel.controllerTargets.count==settingsPanel.rows.count+(settingsPanel.page==SETTINGS_PAGE_DISPLAY?settingsPanel.displayButtons.count:0));   /* the display page: its buttons after the rows */
 CHECK(runtime_pickup_setting(0)==0&&runtime_pickup_setting(1)==100&&runtime_pickup_setting(2)==50);
 [settingsPanel selectPage:SETTINGS_PAGE_INPUT];
 for(int source=0;source<RUNTIME_TURN_COUNT;source++){
  NSString *title=source?@"陀螺仪转向灵敏度":@"摇杆转向灵敏度";NSInteger index=-1;
  for(NSUInteger i=0;i<settingsPanel.rows.count;i++)if([settingsPanel.rows[i].title isEqualToString:title])index=(NSInteger)i;
  CHECK(index>=0);TOTKSettingRow *row=settingsPanel.rows[(NSUInteger)index];
  CHECK(row.sliderMin==5&&row.sliderMax==50&&row.sliderStep==1&&[row.control isKindOfClass:NSSlider.class]);
  CHECK([row.valueLabel.stringValue isEqualToString:@"1.0×"]);
  g_settings_controller_active=YES;settingsPanel.controllerIndex=index;press(1ull<<14);
  CHECK(runtime_turn_sensitivity(source)==11&&runtime_turn_sensitivity(!source)==10);
  CHECK([row.valueLabel.stringValue isEqualToString:@"1.1×"]);
  for(int i=0;i<50;i++)press(1ull<<14);CHECK(runtime_turn_sensitivity(source)==50);
  for(int i=0;i<50;i++)press(1ull<<12);CHECK(runtime_turn_sensitivity(source)==5);
  CHECK([row.valueLabel.stringValue isEqualToString:@"0.5×"]);
  ((NSSlider *)row.control).doubleValue=17.2;[row changed:row.control];
  CHECK(runtime_turn_sensitivity(source)==17&&((NSSlider *)row.control).doubleValue==17);
  runtime_turn_sensitivity_set(source,10);[row refresh];
 }
 [settingsPanel selectPage:SETTINGS_PAGE_MODS];NSUInteger expectedCheatRows=PICKUP_SETTING_COUNT+CHEAT_COUNT-1;
#ifdef TOTK_SETTINGS_EDITORS
 expectedCheatRows+=2;
#endif
 CHECK(settingsPanel.rows.count==expectedCheatRows);
 CHECK(settingsPanel.controllerTargets.count==expectedCheatRows&&[settingsPanel.rows[0].control isKindOfClass:NSSwitch.class]);
 g_settings_controller_active=YES;settingsPanel.controllerIndex=pickup_row(0);press(1ull<<14);CHECK(runtime_pickup_setting(0)==1);
 NSString *pickupFile=[@(argv[1]) stringByAppendingPathComponent:@"pickup-assist.txt"];
 CHECK([[NSString stringWithContentsOfFile:pickupFile encoding:NSUTF8StringEncoding error:nil] isEqualToString:@"1\n"]);
 TOTKSettingRow *holdRow=settingsPanel.rows[pickup_row(1)];((NSSlider *)holdRow.control).intValue=200;[holdRow changed:holdRow.control];
 CHECK(runtime_pickup_setting(1)==200);atomic_store(&pickupValues[1],100);pickup_settings_load();CHECK(runtime_pickup_setting(1)==200);
 runtime_pickup_setting_set(1,49);runtime_pickup_setting_set(1,301);CHECK(runtime_pickup_setting(1)==200);
 settingsPanel.controllerIndex=pickup_row(2);press(1ull<<14);CHECK(runtime_pickup_setting(2)>50);
 runtime_pickup_setting_set(0,0);CHECK(!runtime_pickup_setting(0));
 runtime_pickup_setting_set(1,100);runtime_pickup_setting_set(2,50);
 CHECK(!runtime_pickup_setting(3));settingsPanel.controllerIndex=pickup_row(3);press(1ull<<14);CHECK(runtime_pickup_setting(3));
 TOTKSettingRow *rangeRow=settingsPanel.rows[pickup_row(PICKUP_AUTO_RANGE_M)];
 CHECK(runtime_pickup_setting(PICKUP_AUTO_RANGE_M)==PICKUP_AUTO_RANGE_NATIVE&&rangeRow.slider);
 CHECK([rangeRow.valueLabel.stringValue isEqualToString:settings_text("原版","Game")]);
 settingsPanel.controllerIndex=pickup_row(PICKUP_AUTO_RANGE_M);press(1ull<<14);
 CHECK(runtime_pickup_setting(PICKUP_AUTO_RANGE_M)==1&&[rangeRow.valueLabel.stringValue isEqualToString:@"1"]);
 NSString *rangeFile=[@(argv[1]) stringByAppendingPathComponent:@"pickup-auto-range-m.txt"];
 CHECK([[NSString stringWithContentsOfFile:rangeFile encoding:NSUTF8StringEncoding error:nil] isEqualToString:@"1\n"]);
 runtime_pickup_setting_set(PICKUP_AUTO_RANGE_M,PICKUP_AUTO_RANGE_MAX_M+1);
 CHECK(runtime_pickup_setting(PICKUP_AUTO_RANGE_M)==1);
 CHECK(rangeRow.sliderMax==100);
 ((NSSlider *)rangeRow.control).doubleValue=42.2;
 [rangeRow changed:rangeRow.control];
 CHECK(runtime_pickup_setting(PICKUP_AUTO_RANGE_M)==42&&[rangeRow.valueLabel.stringValue isEqualToString:@"42"]);
 ((NSSlider *)rangeRow.control).intValue=100;
 [rangeRow changed:rangeRow.control];
 CHECK(runtime_pickup_setting(PICKUP_AUTO_RANGE_M)==100&&[rangeRow.valueLabel.stringValue isEqualToString:@"100"]);
 atomic_store(&pickupValues[PICKUP_AUTO_RANGE_M],PICKUP_AUTO_RANGE_NATIVE);pickup_settings_load();
 CHECK(runtime_pickup_setting(PICKUP_AUTO_RANGE_M)==100);
 runtime_pickup_setting_set(3,0);CHECK(!runtime_pickup_setting(3));
 uint64_t dropBefore=runtime_now_ns();runtime_pickup_drop_committed();uint64_t dropAfter=runtime_now_ns();
 CHECK(runtime_pickup_auto_resume_time()>=dropBefore+3000000000ULL&&runtime_pickup_auto_resume_time()<=dropAfter+3000000000ULL);
 for(int c=0;c<CHEAT_COUNT;c++){
  if(c==CHEAT_UNUSED_23){CHECK(!runtime_cheat_available(c)&&runtime_cheat_value(c)==0);continue;}
  if(c==CHEAT_NOCLIP_SPEED){CHECK(runtime_cheat_value(c)==10);continue;} /* auxiliary speed has no Off value */
  if((c>=CHEAT_KILL_AURA_RANGE&&c<=CHEAT_KILL_AURA_INTERVAL)||c==CHEAT_KILL_AURA_ENEMIES||
     (c>=CHEAT_AUTO_BREAK_RANGE&&c<=CHEAT_AUTO_BREAK_CONTAINERS))continue;
  CHECK(!runtime_cheat_enabled(c));settingsPanel.controllerIndex=cheat_row(c);press(1ull<<14);CHECK(runtime_cheat_enabled(c));
  CHECK(atomic_load(runtime_cheat_switch(c))==1);runtime_cheat_available_set(c,0);CHECK(!runtime_cheat_enabled(c));
  runtime_cheat_available_set(c,1);CHECK(runtime_cheat_enabled(c));runtime_cheat_set(c,0);
 }
 /* Numbered cheat selections retain their integer value through native popup actions, controller cycling,
    availability changes and a settings reload. The legacy predicate stays boolean for every nonzero level. */
 CHECK(CHEAT_PICKUP_MULTIPLIER==14&&CHEAT_MOVE_SPEED==15&&CHEAT_SLIP_PROOF==16&&CHEAT_SWIM_SPEED==17&&CHEAT_FAST_CHARGE==18&&
       CHEAT_CRITICAL==19&&CHEAT_SHRINE_UNLOCK==20&&CHEAT_NOCLIP==21&&CHEAT_NOCLIP_SPEED==22&&CHEAT_UNUSED_23==23&&
       CHEAT_ONE_HIT==24&&CHEAT_FIRE_IMMUNITY==25&&CHEAT_FREEZE_IMMUNITY==26&&CHEAT_ELECTRIC_IMMUNITY==27&&CHEAT_GLOOM_IMMUNITY==28&&
       CHEAT_PICKUP_FULL==29&&CHEAT_STACK_LIMIT==30&&CHEAT_ARROW_HOMING==31&&CHEAT_FALL_IMMUNITY==32&&CHEAT_ENEMY_HP==33&&
       CHEAT_MASTER_SWORD_STATE==34&&CHEAT_KILL_AURA==35);
 const char *oldFiles[]={"cheat-durability.txt","cheat-food.txt","cheat-arrows.txt","cheat-items.txt","cheat-stealth.txt",
  "cheat-temperature.txt","cheat-health.txt","cheat-stamina.txt","cheat-ultrahand.txt","cheat-fast-bow.txt","cheat-energy.txt",
  "cheat-device-lifetime.txt","cheat-buff-time.txt","cheat-autobuild-free.txt","cheat-pickup-multiplier.txt","cheat-move-speed.txt",
  "cheat-slip-proof.txt","cheat-swim-speed.txt","cheat-fast-charge.txt","cheat-critical.txt","cheat-shrine-unlock.txt","cheat-noclip.txt","cheat-noclip-speed.txt",NULL,
  "cheat-one-hit.txt","cheat-fire-immunity.txt","cheat-freeze-immunity.txt","cheat-electric-immunity.txt","cheat-gloom-immunity.txt"};
 int oldValues[29];
 for(int i=0;i<29;i++){
  if(i==CHEAT_UNUSED_23){CHECK(cheatFiles[i]==NULL);continue;}
  CHECK(!strcmp(cheatFiles[i],oldFiles[i]));oldValues[i]=i==CHEAT_PICKUP_MULTIPLIER?5:(i==CHEAT_MOVE_SPEED||i==CHEAT_SWIM_SPEED||i==CHEAT_NOCLIP_SPEED)?3:1;
  runtime_cheat_set(i,oldValues[i]);atomic_store(&cheatRequested[i],0);atomic_store(&cheatEffective[i],0);
 }
 cheat_settings_load();for(int i=0;i<29;i++)if(i!=CHEAT_UNUSED_23){CHECK(runtime_cheat_value(i)==oldValues[i]);runtime_cheat_set(i,i==CHEAT_NOCLIP_SPEED?10:0);}
 CHECK(cheat_row(CHEAT_FAST_CHARGE)+1==cheat_row(CHEAT_FAST_BOW));
 CHECK(cheat_row(CHEAT_FAST_BOW)+1==cheat_row(CHEAT_ARROW_HOMING));
 CHECK([settingsPanel.rows[cheat_row(CHEAT_ARROW_HOMING)].title isEqualToString:@"箭矢追踪"]);
 CHECK([settingsPanel.rows[cheat_row(CHEAT_FALL_IMMUNITY)].title isEqualToString:@"免疫摔落伤害"]);
 CHECK([settingsPanel.rows[cheat_row(CHEAT_STEALTH)].title isEqualToString:@"隐匿模式"]);
 CHECK([settingsPanel.rows[cheat_row(CHEAT_STEALTH)].control isKindOfClass:NSSwitch.class]);
 CHECK([settingsPanel.rows[cheat_row(CHEAT_NO_AGGRO)].title isEqualToString:@"无仇恨（笨怪）"]);
 CHECK([settingsPanel.rows[cheat_row(CHEAT_WATERFALL)].title isEqualToString:@"攀瀑"]);
 CHECK(cheat_row(CHEAT_ONE_HIT)+1==cheat_row(CHEAT_KILL_AURA));
 CHECK(cheat_row(CHEAT_KILL_AURA_AGGRO)+1==cheat_row(CHEAT_ENEMY_HP));
 CHECK(runtime_cheat_enabled(CHEAT_KILL_AURA_ENEMIES));
 CHECK(!runtime_cheat_enabled(CHEAT_KILL_AURA_ANIMALS)&&!runtime_cheat_enabled(CHEAT_KILL_AURA_AGGRO));
 CHECK(!runtime_cheat_enabled(CHEAT_AUTO_BREAK));
 CHECK(runtime_cheat_value(CHEAT_AUTO_BREAK_RANGE)==25&&runtime_cheat_value(CHEAT_AUTO_BREAK_INTERVAL)==10);
 CHECK(runtime_cheat_enabled(CHEAT_AUTO_BREAK_MINERALS)&&runtime_cheat_enabled(CHEAT_AUTO_BREAK_TREES)&&runtime_cheat_enabled(CHEAT_AUTO_BREAK_WALLS));
 CHECK(!runtime_cheat_enabled(CHEAT_AUTO_BREAK_CONTAINERS));
 CHECK(cheat_row(CHEAT_AUTO_BREAK_WALLS)+1==cheat_row(CHEAT_AUTO_BREAK_CONTAINERS));
 CHECK([settingsPanel.rows[cheat_row(CHEAT_AUTO_BREAK_CONTAINERS)].title isEqualToString:@"可破坏的箱、桶和罐"]);
 CHECK(!runtime_cheat_enabled(CHEAT_KILL_AURA));
 CHECK([settingsPanel.rows[cheat_row(CHEAT_KILL_AURA)].title isEqualToString:@"杀戮光环"]);
 const int auraSettings[]={CHEAT_KILL_AURA_RANGE,CHEAT_KILL_AURA_DAMAGE,CHEAT_KILL_AURA_INTERVAL};
 const int auraDefaults[]={25,100,10};
 NSArray *auraTitles=@[@"杀戮光环范围（米）",@"杀戮光环伤害",@"杀戮光环间隔（秒）"];
 NSArray *auraLabels=@[@"25",@"1000",@"1.0"],*auraNextLabels=@[@"26",@"1010",@"1.1"];
 for(int i=0;i<3;i++){
  int id=auraSettings[i];
  NSInteger index=cheat_row(id);
  TOTKSettingRow *row=settingsPanel.rows[index];
  CHECK([row.title isEqualToString:auraTitles[i]]);
  CHECK(row.sliderStep==1&&row.sliderMin==1&&[row.control isKindOfClass:NSSlider.class]);
  NSDictionary *attributes=@{NSFontAttributeName:row.valueLabel.font};
  CHECK(NSWidth(row.valueLabel.frame)>=[[row labelForValue:row.sliderMax] sizeWithAttributes:attributes].width+4);
  CHECK(NSMaxX(row.control.frame)<NSMinX(row.valueLabel.frame));
  CHECK(runtime_cheat_value(id)==auraDefaults[i]&&[row.valueLabel.stringValue isEqualToString:auraLabels[i]]);
  settingsPanel.controllerIndex=index;press(1ull<<14);
  CHECK(runtime_cheat_value(id)==auraDefaults[i]+1&&[row.valueLabel.stringValue isEqualToString:auraNextLabels[i]]);
  atomic_store(&cheatRequested[id],auraDefaults[i]);atomic_store(&cheatEffective[id],0);cheat_settings_load();
  CHECK(runtime_cheat_value(id)==auraDefaults[i]+1);
  runtime_cheat_set(id,auraDefaults[i]);
 }
 CHECK([settingsPanel.rows[cheat_row(CHEAT_ENEMY_HP)].title isEqualToString:@"显示怪物血量"]);
 CHECK(cheat_row(CHEAT_GLOOM_IMMUNITY)+1==cheat_row(CHEAT_FALL_IMMUNITY));
 runtime_cheat_set(CHEAT_FALL_IMMUNITY,1);atomic_store(&cheatRequested[CHEAT_FALL_IMMUNITY],0);atomic_store(&cheatEffective[CHEAT_FALL_IMMUNITY],0);
 cheat_settings_load();CHECK(runtime_cheat_enabled(CHEAT_FALL_IMMUNITY));runtime_cheat_set(CHEAT_FALL_IMMUNITY,0);
 CHECK([settingsPanel.rows[cheat_row(CHEAT_ARROWS)].title isEqualToString:@"无限箭矢"]);
 CHECK([settingsPanel.rows[cheat_row(CHEAT_FAST_CHARGE)].title isEqualToString:@"快速蓄力"]&&[settingsPanel.rows[cheat_row(CHEAT_FAST_BOW)].title isEqualToString:@"快速拉弓"]);
 CHECK([settingsPanel.rows[cheat_row(CHEAT_FAST_CHARGE)].control isKindOfClass:NSSwitch.class]);
 runtime_cheat_set(CHEAT_FAST_CHARGE,1);atomic_store(&cheatRequested[CHEAT_FAST_CHARGE],0);atomic_store(&cheatEffective[CHEAT_FAST_CHARGE],0);
 cheat_settings_load();CHECK(runtime_cheat_enabled(CHEAT_FAST_CHARGE));runtime_cheat_set(CHEAT_FAST_CHARGE,0);
 const int numbered[]={CHEAT_PICKUP_MULTIPLIER,CHEAT_MOVE_SPEED,CHEAT_SWIM_SPEED,CHEAT_STACK_LIMIT,CHEAT_MASTER_SWORD_STATE},maximum[]={5,3,3,3,3};
 NSArray<NSString *> *lastTitles=@[@"32x",@"Lv.3",@"Lv.3",@"2147483647",@"全开光"];
 for(unsigned n=0;n<sizeof numbered/sizeof*numbered;n++){
  int id=numbered[n],max=maximum[n];TOTKSettingRow *row=settingsPanel.rows[cheat_row(id)];
  CHECK([row.control isKindOfClass:NSPopUpButton.class]);NSPopUpButton *popup=(NSPopUpButton *)row.control;
  CHECK(popup.numberOfItems==max+1);CHECK(runtime_cheat_value(id)==0);
  CHECK([[popup itemAtIndex:max].title isEqualToString:lastTitles[n]]);
  if(id==CHEAT_STACK_LIMIT){
   NSArray<NSString *> *expected=@[settings_text("关","Off"),@"9999",@"99999",@"2147483647"];
   CHECK([popup.itemTitles isEqualToArray:expected]);CHECK(([row.values isEqualToArray:@[@0,@1,@2,@3]]));
  }
  if(id==CHEAT_MASTER_SWORD_STATE){
   CHECK([row.title isEqualToString:@"大师之剑状态"]);
   CHECK(([popup.itemTitles isEqualToArray:@[@"关",@"不开光",@"半开光",@"全开光"]]));
   CHECK(!strcmp(cheatFiles[id],"cheat-master-sword-state.txt"));
  }
  settingsPanel.controllerIndex=cheat_row(id);
  for(int value=1;value<=max;value++){
   press(1ull<<14);CHECK(runtime_cheat_value(id)==value);CHECK(runtime_cheat_enabled(id)==1);
   CHECK(atomic_load(runtime_cheat_switch(id))==value);CHECK(popup.indexOfSelectedItem==value);
  }
  press(1ull<<14);CHECK(runtime_cheat_value(id)==0);CHECK(!runtime_cheat_enabled(id));
  press(1ull<<12);CHECK(runtime_cheat_value(id)==max);
  /* Keyboard and mouse popup selections arrive through this same native control action. */
  for(int value=0;value<=max;value++){
   [popup selectItemAtIndex:value];CHECK([popup sendAction:popup.action to:popup.target]);
   CHECK(runtime_cheat_value(id)==value);CHECK(runtime_cheat_enabled(id)==(value>0));
  }
  NSString *path=[@(argv[1]) stringByAppendingPathComponent:@(cheatFiles[id])];
  NSString *savedValue=[NSString stringWithFormat:@"%d\n",max];
  CHECK([[NSString stringWithContentsOfFile:path encoding:NSUTF8StringEncoding error:nil]
    isEqualToString:savedValue]);
  atomic_store(&cheatRequested[id],0);atomic_store(&cheatEffective[id],0);cheat_settings_load();
  CHECK(runtime_cheat_value(id)==max);CHECK(runtime_cheat_enabled(id)==1);
  runtime_cheat_available_set(id,0);CHECK(runtime_cheat_value(id)==0);CHECK(!runtime_cheat_enabled(id));
  runtime_cheat_available_set(id,1);CHECK(runtime_cheat_value(id)==max);
  runtime_cheat_set(id,-1);CHECK(runtime_cheat_value(id)==0);runtime_cheat_set(id,999);CHECK(runtime_cheat_value(id)==max);
  runtime_cheat_set(id,0);CHECK([@"99\n" writeToFile:path atomically:YES encoding:NSUTF8StringEncoding error:nil]);
  cheat_settings_load();CHECK(runtime_cheat_value(id)==0);runtime_cheat_set(id,0);
 }
 CHECK([settingsPanel.rows[cheat_row(CHEAT_SLIP_PROOF)].control isKindOfClass:NSSwitch.class]);
 CHECK([settingsPanel.rows[cheat_row(CHEAT_SLIP_PROOF)].title isEqualToString:@"滑落无效"]);
 runtime_cheat_set(CHEAT_SLIP_PROOF,9);CHECK(runtime_cheat_value(CHEAT_SLIP_PROOF)==1);CHECK(runtime_cheat_enabled(CHEAT_SLIP_PROOF)==1);
 runtime_cheat_set(CHEAT_SLIP_PROOF,-9);CHECK(runtime_cheat_value(CHEAT_SLIP_PROOF)==0);
 CHECK(runtime_cheat_value(-1)==0&&runtime_cheat_value(CHEAT_COUNT)==0&&runtime_cheat_switch(CHEAT_COUNT)==NULL);
 /* Noclip's auxiliary speed keeps a1..50 value even while the mode is off; only the mode switch activates it. */
 TOTKSettingRow *noclipSpeed=settingsPanel.rows[cheat_row(CHEAT_NOCLIP_SPEED)];
 CHECK([noclipSpeed.control isKindOfClass:NSSlider.class]);CHECK(noclipSpeed.sliderMin==1&&noclipSpeed.sliderMax==50);
 CHECK(runtime_cheat_value(CHEAT_NOCLIP_SPEED)==10&&!runtime_cheat_enabled(CHEAT_NOCLIP));
 NSSlider *speedSlider=(NSSlider *)noclipSpeed.control;CHECK(speedSlider.intValue==10);
 runtime_cheat_set(CHEAT_NOCLIP,1);speedSlider.intValue=8;[noclipSpeed changed:speedSlider];
 CHECK(runtime_cheat_value(CHEAT_NOCLIP_SPEED)==8&&runtime_cheat_enabled(CHEAT_NOCLIP));
 runtime_cheat_set(CHEAT_NOCLIP,0);CHECK(!runtime_cheat_enabled(CHEAT_NOCLIP));CHECK(runtime_cheat_value(CHEAT_NOCLIP_SPEED)==8);
 runtime_cheat_available_set(CHEAT_NOCLIP_SPEED,0);CHECK(runtime_cheat_value(CHEAT_NOCLIP_SPEED)==0);
 runtime_cheat_available_set(CHEAT_NOCLIP_SPEED,1);CHECK(runtime_cheat_value(CHEAT_NOCLIP_SPEED)==8);
 runtime_cheat_set(CHEAT_NOCLIP_SPEED,-10);CHECK(runtime_cheat_value(CHEAT_NOCLIP_SPEED)==1);
 runtime_cheat_set(CHEAT_NOCLIP_SPEED,999);CHECK(runtime_cheat_value(CHEAT_NOCLIP_SPEED)==50);
 runtime_cheat_set(CHEAT_NOCLIP_SPEED,3);[noclipSpeed refresh];settingsPanel.controllerIndex=cheat_row(CHEAT_NOCLIP_SPEED);
 press(1ull<<12);CHECK(runtime_cheat_value(CHEAT_NOCLIP_SPEED)==2);press(1ull<<14);CHECK(runtime_cheat_value(CHEAT_NOCLIP_SPEED)==3);
 for(int i=0;i<60;i++)press(1ull<<14);CHECK(runtime_cheat_value(CHEAT_NOCLIP_SPEED)==50);
 for(int i=0;i<60;i++)press(1ull<<12);CHECK(runtime_cheat_value(CHEAT_NOCLIP_SPEED)==1);
 runtime_cheat_set(CHEAT_NOCLIP_SPEED,37);atomic_store(&cheatRequested[CHEAT_NOCLIP_SPEED],10);atomic_store(&cheatEffective[CHEAT_NOCLIP_SPEED],0);cheat_settings_load();
 CHECK(runtime_cheat_value(CHEAT_NOCLIP_SPEED)==37); /* retain saved custom speeds instead of replacing them with10 */
 runtime_cheat_set(CHEAT_NOCLIP_SPEED,10);
 NSString *speedFile=[@(argv[1]) stringByAppendingPathComponent:@"cheat-noclip-speed.txt"];
 CHECK([[NSString stringWithContentsOfFile:speedFile encoding:NSUTF8StringEncoding error:nil] isEqualToString:@"10\n"]);
 /* Section headings are accessible plain labels, not settings, switches or controller destinations. Every cheat
    retains its stable ID despite grouping, and every actual control maps directly to its native controller row. */
 NSMutableArray<NSString *> *headings=[NSMutableArray array];NSMutableIndexSet *ids=[NSMutableIndexSet indexSet];
 for(NSView *v in settingsPanel.modsScroll.documentView.subviews)if([v.identifier isEqualToString:@"cheats-section"]){
  CHECK([v isKindOfClass:NSTextField.class]);NSTextField *heading=(NSTextField *)v;[headings addObject:heading.stringValue];
  CHECK(!heading.editable&&!heading.selectable&&heading.refusesFirstResponder);CHECK(heading.action==NULL);
  CHECK([heading.accessibilityRole isEqualToString:NSAccessibilityHeadingRole]);CHECK(![settingsPanel.controllerTargets containsObject:heading]);
 }
 NSArray<NSString *> *expectedHeadings=@[settings_text("玩家","Player"),settings_text("Buff","Buffs"),settings_text("物品","Items"),settings_text("敌人","Enemies"),
  settings_text("采集","Gathering"),settings_text("世界","World"),settings_text("其他","Other")];
#ifdef TOTK_SETTINGS_EDITORS
 expectedHeadings=[expectedHeadings arrayByAddingObject:settings_text("编辑器","Editors")];
#endif
 CHECK([headings isEqualToArray:expectedHeadings]);
 CHECK(cheat_row(CHEAT_NOCLIP)+1==cheat_row(CHEAT_NOCLIP_SPEED));
 CHECK(cheat_row(CHEAT_NOCLIP)==0&&cheat_row(CHEAT_NOCLIP_SPEED)==1);
 CHECK(cheat_row(CHEAT_CRITICAL)+1==cheat_row(CHEAT_MASTER_SWORD_STATE));
 CHECK(cheat_row(CHEAT_MASTER_SWORD_STATE)+1==cheat_row(CHEAT_MASTER_SWORD_RECHARGE));
 CHECK(cheat_row(CHEAT_MASTER_SWORD_RECHARGE)+1==cheat_row(CHEAT_BUFF_TIME));
 CHECK(cheat_row(CHEAT_FALL_IMMUNITY)+1==pickup_row(3));
 CHECK([cheat_section(CHEAT_MASTER_SWORD_STATE) isEqualToString:settings_text("玩家","Player")]);
 CHECK([cheat_section(CHEAT_MASTER_SWORD_RECHARGE) isEqualToString:settings_text("玩家","Player")]);
 CHECK([cheat_section(CHEAT_DRAGON_COOLDOWN) isEqualToString:settings_text("采集","Gathering")]);
 CHECK([settingsPanel.rows[cheat_row(CHEAT_MASTER_SWORD_RECHARGE)].title isEqualToString:settings_text("大师之剑恢复无冷却","Instant Master Sword recharge")]);
 CHECK([settingsPanel.rows[cheat_row(CHEAT_DRAGON_COOLDOWN)].title isEqualToString:settings_text("龙素材快速恢复（约1秒）","Fast dragon material recharge (~1s)")]);
 CHECK(cheat_row(CHEAT_ITEMS)+1==cheat_row(CHEAT_ONE_HIT));
 CHECK(pickup_row(3)+1==pickup_row(PICKUP_AUTO_RANGE_M)&&pickup_row(PICKUP_AUTO_RANGE_M)+1==pickup_row(0));
 CHECK(pickup_row(0)+1==pickup_row(1)&&pickup_row(1)+1==pickup_row(2));
 CHECK(pickup_row(2)+1==cheat_row(CHEAT_PICKUP_FULL));
 CHECK(cheat_row(CHEAT_PICKUP_FULL)+1==cheat_row(CHEAT_STACK_LIMIT));
 CHECK(cheat_row(CHEAT_STACK_LIMIT)+1==cheat_row(CHEAT_PICKUP_MULTIPLIER));
 CHECK([cheat_section(CHEAT_PICKUP_FULL) isEqualToString:settings_text("物品","Items")]);
 CHECK([cheat_section(CHEAT_STACK_LIMIT) isEqualToString:settings_text("物品","Items")]);
 CHECK([settingsPanel.rows[cheat_row(CHEAT_PICKUP_FULL)].control isKindOfClass:NSSwitch.class]);
 CHECK([settingsPanel.rows[cheat_row(CHEAT_PICKUP_FULL)].title isEqualToString:settings_text("满堆叠时允许拾取","Pickup at full stack")]);
 CHECK([settingsPanel.rows[cheat_row(CHEAT_ONE_HIT)].sectionTitle isEqualToString:settings_text("敌人","Enemies")]);
 CHECK(cheat_row(CHEAT_ONE_HIT)<cheat_row(CHEAT_ENERGY));
 CHECK([cheat_section(CHEAT_ONE_HIT) isEqualToString:settings_text("敌人","Enemies")]);
 const int immunities[]={CHEAT_FIRE_IMMUNITY,CHEAT_FREEZE_IMMUNITY,CHEAT_ELECTRIC_IMMUNITY,CHEAT_GLOOM_IMMUNITY,
  CHEAT_FALL_IMMUNITY,CHEAT_SLIP_PROOF,CHEAT_TEMPERATURE,CHEAT_WATERFALL,CHEAT_BUFF_TIME,CHEAT_STEALTH,
  CHEAT_MOVE_SPEED,CHEAT_SWIM_SPEED};
 for(unsigned i=0;i<sizeof immunities/sizeof*immunities;i++)CHECK([cheat_section(immunities[i]) isEqualToString:settings_text("Buff","Buffs")]);
 for(int id=CHEAT_BUFF_HEAT_RESIST;id<=CHEAT_BUFF_GLOW;id++){
  TOTKSettingRow *row=settingsPanel.rows[cheat_row(id)];
  CHECK([cheat_section(id) isEqualToString:settings_text("Buff","Buffs")]);
  CHECK([row.control isKindOfClass:NSPopUpButton.class]);
  NSPopUpButton *popup=(NSPopUpButton *)row.control;
  int maximum=id<=CHEAT_BUFF_COLD_RESIST?2:3;
  CHECK(popup.numberOfItems==maximum+1);
  for(int value=0;value<=maximum;value++){
   [popup selectItemAtIndex:value];CHECK([popup sendAction:popup.action to:popup.target]);
   CHECK(runtime_cheat_value(id)==value);
  }
  runtime_cheat_set(id,99);CHECK(runtime_cheat_value(id)==maximum);
  atomic_store(&cheatRequested[id],0);atomic_store(&cheatEffective[id],0);cheat_settings_load();
  CHECK(runtime_cheat_value(id)==maximum);
  runtime_cheat_set(id,0);
 }
 const int added[]={CHEAT_ONE_HIT,CHEAT_FIRE_IMMUNITY,CHEAT_FREEZE_IMMUNITY,CHEAT_ELECTRIC_IMMUNITY,CHEAT_GLOOM_IMMUNITY,CHEAT_PICKUP_FULL};
 const char *addedFiles[]={"cheat-one-hit.txt","cheat-fire-immunity.txt","cheat-freeze-immunity.txt","cheat-electric-immunity.txt","cheat-gloom-immunity.txt","cheat-pickup-full.txt"};
 for(unsigned i=0;i<sizeof added/sizeof*added;i++){
  CHECK(!strcmp(cheatFiles[added[i]],addedFiles[i]));runtime_cheat_set(added[i],1);atomic_store(&cheatRequested[added[i]],0);atomic_store(&cheatEffective[added[i]],0);
  cheat_settings_load();CHECK(runtime_cheat_enabled(added[i]));runtime_cheat_set(added[i],0);
 }
 runtime_cheat_available_set(CHEAT_UNUSED_23,1);runtime_cheat_set(CHEAT_UNUSED_23,1);cheat_settings_load();
 CHECK(!runtime_cheat_available(CHEAT_UNUSED_23)&&!runtime_cheat_enabled(CHEAT_UNUSED_23)&&runtime_cheat_value(CHEAT_UNUSED_23)==0);
 CHECK(cheatFiles[CHEAT_UNUSED_23]==NULL&&runtime_cheat_switch(CHEAT_UNUSED_23)==NULL);
 CHECK([[NSString stringWithContentsOfFile:retiredFile encoding:NSUTF8StringEncoding error:nil] isEqualToString:@"1\n"]);
 for(NSUInteger i=0;i<settingsPanel.rows.count;i++){
  TOTKSettingRow *row=settingsPanel.rows[i];CHECK(settingsPanel.controllerTargets[i]==(row.editor?row.control:row.control.superview));
  CHECK(row.cheatID!=CHEAT_UNUSED_23);CHECK(![row.title isEqualToString:settings_text("显示信息","Enemy information")]);
  if(row.cheatID>=0){CHECK(![ids containsIndex:(NSUInteger)row.cheatID]);[ids addIndex:(NSUInteger)row.cheatID];}
 }
 CHECK(ids.count==CHEAT_COUNT-1&&![ids containsIndex:CHEAT_UNUSED_23]);
 /* A growing Cheats list scrolls within the game window, keeping title/tabs/footer fixed. Real D-pad navigation
    reaches the final toggle, wraps back to the top, and scrolls correctly when wrapping upward to the bottom. */
 CHECK(settingsPanel.frame.size.height<=window.contentView.bounds.size.height-8);
 CHECK(settingsPanel.modsScroll&&settingsPanel.modsScroll.hasVerticalScroller);
 CHECK(settingsPanel.modsScroll.scrollerStyle==NSScrollerStyleOverlay);
 CHECK(NSWidth(settingsPanel.modsScroll.documentView.frame)+settings_scroll_gutter()==settingsPanel.modsScroll.contentSize.width);
 CHECK(settingsPanel.modsScroll.documentView.frame.size.height>settingsPanel.modsScroll.contentSize.height);
 CHECK(settingsPanel.rows.lastObject.control.enclosingScrollView==settingsPanel.modsScroll);
 CHECK(settingsPanel.rows.firstObject.control.superview.frame.size.height==SETTINGS_ROW_H);
 CHECK(settingsPanel.tabs.superview==settingsPanel&&settingsPanel.versionLabel.superview==settingsPanel);
 NSRect tabsFrame=settingsPanel.tabs.frame,footerFrame=settingsPanel.versionLabel.frame;
 g_settings_controller_active=YES;settingsPanel.controllerIndex=0;[settingsPanel controllerHighlight];CHECK(focused_mod_visible());
 for(NSUInteger i=1;i<settingsPanel.controllerTargets.count;i++){press(1ull<<15);CHECK(settingsPanel.controllerIndex==(NSInteger)i);CHECK(focused_mod_visible());}
 CHECK(settingsPanel.controllerIndex==(NSInteger)settingsPanel.controllerTargets.count-1);CHECK(focused_mod_visible());
 CHECK(settingsPanel.modsScroll.contentView.bounds.origin.y>0);
 CHECK(NSEqualRects(settingsPanel.tabs.frame,tabsFrame)&&NSEqualRects(settingsPanel.versionLabel.frame,footerFrame));
 press(1ull<<15);CHECK(settingsPanel.controllerIndex==0);CHECK(focused_mod_visible());
 CHECK(settingsPanel.modsScroll.contentView.bounds.origin.y==0);
 press(1ull<<13);CHECK(settingsPanel.controllerIndex==(NSInteger)settingsPanel.controllerTargets.count-1);CHECK(focused_mod_visible());
 [settingsPanel selectPage:SETTINGS_PAGE_INPUT];CHECK(settingsPanel.controllerIndex==0);
 [settingsPanel selectPage:SETTINGS_PAGE_MODS];CHECK(settingsPanel.controllerIndex==0);CHECK(focused_mod_visible());
 /* A live game-window resize rebuilds the available body height and preserves a valid bottom-row focus. */
 settingsPanel.controllerIndex=(NSInteger)settingsPanel.controllerTargets.count-1;[settingsPanel controllerHighlight];
 TOTKSettingsPanel *beforeResize=settingsPanel;
 [window setContentSize:NSMakeSize(1000,480)];finish_resize();
 CHECK(settingsPanel!=beforeResize);CHECK(settingsPanel.page==SETTINGS_PAGE_MODS);
 CHECK(settingsPanel.frame.size.height<=window.contentView.bounds.size.height-8);
 CHECK(settingsPanel.controllerIndex==(NSInteger)settingsPanel.controllerTargets.count-1);CHECK(focused_mod_visible());
 CHECK(settingsPanel.modsScroll.documentView.frame.size.height>settingsPanel.modsScroll.contentSize.height);
 [window setContentSize:NSMakeSize(1000,760)];finish_resize();
 CHECK(settingsPanel.frame.size.height<=window.contentView.bounds.size.height-8);CHECK(focused_mod_visible());
 settings_show(0);g_settings_page=SETTINGS_PAGE_DISPLAY;g_settings_controller_active=NO;settings_show(1);
 /* The input page: a menu first (controller type) and switches after row 1 (the display page's switches went to the
    effects page, 2026-10-30). */
 [settingsPanel selectPage:SETTINGS_PAGE_INPUT];CHECK(settingsPanel.controllerTargets.count==settingsPanel.rows.count);
 /* Replace row setters with test-local values; changes must use each row's original control action. */
 __block int choice=0,toggle=0;
 TOTKSettingRow *r=settingsPanel.rows[0];r.choices=@[@"Off",@"30",@"60"];r.values=@[@0,@30,@60];r.get=^int{return choice;};r.set=^(int v){choice=v;};
 NSPopUpButton *popup=(NSPopUpButton *)r.control;[popup removeAllItems];[popup addItemsWithTitles:r.choices];[r refresh];
 settingsPanel.rows[1].set=nil;settingsPanel.rows[1].control.enabled=NO;
 /* The first switch past row 1, found by kind: rows move when the panel gains one (PR #940's FPS graph). */
 NSUInteger sw=NSNotFound;for(NSUInteger i=2;i<settingsPanel.rows.count&&sw==NSNotFound;i++)if(!settingsPanel.rows[i].choices&&settingsPanel.rows[i].control.enabled)sw=i;
 CHECK(sw!=NSNotFound);
 TOTKSettingRow *s=settingsPanel.rows[sw];s.get=^int{return toggle;};s.set=^(int v){toggle=v;};
 settingsPanel.controllerIndex=0;[settingsPanel controllerHighlight];
 [settingsPanel controllerPad:pad(1) time:0.2 active:YES];CHECK(choice==0); /* opening input must be released */
 for(NSView *v in settingsPanel.controllerTargets)CHECK(v.layer.borderWidth==0);   /* nothing highlighted before the controller moves */
 press(1ull<<14);CHECK(choice==0&&settingsPanel.controllerTargets[0].layer.borderWidth==2);   /* the first move only shows where it is */
 press(1ull<<14);CHECK(choice==30);press(1ull<<12);CHECK(choice==0);
 press(1ull<<15);CHECK(settingsPanel.controllerIndex!=1&&settingsPanel.controllerIndex>1);
 settingsPanel.controllerIndex=sw;press(1ull<<14);CHECK(toggle==1);press(1ull<<14);CHECK(toggle==1);press(1ull<<12);CHECK(toggle==0);
 for(int family=GAMEPAD_TYPE_XBOX;family<=GAMEPAD_TYPE_SWITCH;family++){
  runtime_gamepad_type_set(family);settingsPanel.controllerIndex=sw;toggle=0;g_settings_controller_active=YES;
  settingsPanel.rows[sw].get=^int{return toggle;};settingsPanel.rows[sw].set=^(int v){toggle=v;};
  press(family==GAMEPAD_TYPE_SWITCH?2:1);CHECK(toggle==1);
  press(family==GAMEPAD_TYPE_SWITCH?1:2);CHECK(!settingsOpen&&textCapture==2);
  settings_show(1);CHECK(settingsOpen);
 }
 [settingsPanel controllerPad:pad(0) time:2 active:NO];[settingsPanel controllerPad:pad(1ull<<15) time:3 active:YES];CHECK(!settingsPanel.controllerArmed);
 [settingsPanel controllerPad:pad(0) time:4 active:YES];CHECK(settingsPanel.controllerArmed);
 g_settings_controller_active=YES;settingsPanel.controllerIndex=0;[settingsPanel controllerPad:pad(1ull<<15) time:5 active:YES];NSInteger first=settingsPanel.controllerIndex;
 [settingsPanel controllerPad:pad(1ull<<15) time:5.1 active:YES];CHECK(settingsPanel.controllerIndex==first);
 [settingsPanel controllerPad:pad(1ull<<15) time:5.5 active:YES];CHECK(settingsPanel.controllerIndex!=first);
 settings_show(0);textEntryOpen=1;settings_show(1);CHECK(!settingsOpen);
 settings_controller_tick(pad(SETTINGS_CHORD),YES,YES,6);CHECK(!settingsOpen);textEntryOpen=0;
 settings_controller_tick(pad(SETTINGS_CHORD),YES,YES,7);CHECK(!settingsOpen);
 settings_controller_tick(pad(0),NO,YES,8);settings_controller_tick(pad(SETTINGS_CHORD),YES,YES,9);CHECK(settingsOpen);
 settings_controller_tick(pad(0),NO,YES,10);settings_controller_tick(pad(SETTINGS_CHORD),YES,YES,11);CHECK(!settingsOpen);
#ifdef TOTK_SETTINGS_EDITORS
 settings_show(1);[settingsPanel selectPage:SETTINGS_PAGE_MODS];
 TOTKSettingRow *playerRow=settingsPanel.rows[settingsPanel.rows.count-2],*itemRow=settingsPanel.rows.lastObject;
 CHECK(playerRow.editor==GE_EDITOR_PLAYER&&itemRow.editor==GE_EDITOR_ITEMS);
 CHECK(playerRow.control.superview==settingsPanel.modsScroll.documentView&&itemRow.control.superview==playerRow.control.superview);
 CHECK(settingsPanel.controllerTargets[settingsPanel.rows.count-2]==playerRow.control);
 CHECK(settingsPanel.controllerTargets[settingsPanel.rows.count-1]==itemRow.control);
 [(NSButton *)playerRow.control performClick:nil];
 TOTKEditorView *editor=settingsPanel.editorView;CHECK(editor&&editor.page==EDITOR_PLAYER&&editorOpen==GE_EDITOR_PLAYER);
 [editor refresh];CHECK(editor.playerFields[@60].intValue==321);
 CHECK(editor.playerFields[@4]==nil&&editor.playerFields[@10].intValue==1000&&editor.playerFields[@11].intValue==1000);
 NSTextField *rupees=editor.playerFields[@60];rupees.stringValue=@"1234";
 [editor controlTextDidChange:[NSNotification notificationWithName:NSControlTextDidChangeNotification object:rupees]];
 [editor.groupButtons[@(GE_RUPEES)] performClick:nil];
 CHECK(editorSent.kind==GE_PLAYER_APPLY&&editorSent.group==GE_RUPEES&&editorSent.player.rupees==1234);
 [editor refresh];CHECK([editor.status.stringValue isEqualToString:editor_result_text(GE_OK)]);
 NSTextField *extraStamina=editor.playerFields[@12];
 CHECK(extraStamina.intValue==375&&[extraStamina.accessibilityLabel isEqualToString:@"额外精力"]);
 extraStamina.stringValue=@"950";
 [editor controlTextDidChange:[NSNotification notificationWithName:NSControlTextDidChangeNotification object:extraStamina]];
 CHECK(editor.playerFields[@11].intValue==1000&&editor.playerFields[@13].intValue==0);
 [editor.groupButtons[@(GE_STAMINA)] performClick:nil];
 CHECK(editorSent.group==GE_STAMINA&&editorSent.changed==4&&editorSent.player.extraStamina==950);
 [editor refresh];CHECK([editor.status.stringValue isEqualToString:editor_result_text(GE_OK)]);
 CHECK(settings_editor_key(53)&&settingsPanel.editorView==nil&&editorOpen==GE_EDITOR_CLOSED);
 [(NSButton *)itemRow.control performClick:nil];editor=settingsPanel.editorView;CHECK(editor.page==EDITOR_CATEGORIES&&editor.focusOrder.count==9);
 NSButton *categoryButton=(NSButton *)editor.focusOrder[1];
 CHECK(((NSButton *)itemRow.control).bezelStyle==categoryButton.bezelStyle);
 CHECK(NSHeight(itemRow.control.frame)==NSHeight(categoryButton.frame)&&NSHeight(playerRow.control.frame)==NSHeight(categoryButton.frame));
 [[editor.focusOrder objectAtIndex:5] performClick:nil];
 CHECK(editor.page==EDITOR_OWNED&&editor.category==GE_MATERIAL);
 [editor refresh];CHECK(editor.results.count==2);
 [editor.table layoutSubtreeIfNeeded];
 NSTableCellView *material=[editor.table viewAtColumn:0 row:0 makeIfNecessary:YES];
 NSView *detail=nil;
 for(NSView *view in material.subviews)if([view.identifier isEqualToString:@"detail"])detail=view;
 NSScrollView *itemsScroll=editor.table.enclosingScrollView;
 NSSize itemsScrollSize=itemsScroll.frame.size;
 CGFloat viewportWidth=itemsScroll.contentSize.width;
 CGFloat columnWidth=editor.table.tableColumns.firstObject.width;
 CHECK(itemsScroll.scrollerStyle==NSScrollerStyleOverlay);
 CHECK(detail&&NSMaxX([material convertRect:detail.frame toView:editor.table])+settings_scroll_gutter()<=
       NSMaxX(itemsScroll.documentVisibleRect));
 /* Two rows overflow; one filtered row fits. The scrollbar must not affect the row width. */
 itemsScroll.frameSize=NSMakeSize(itemsScrollSize.width,60);
 [itemsScroll tile];
 CHECK(!itemsScroll.verticalScroller.hidden&&itemsScroll.contentSize.width==viewportWidth);
 editor.focus=[editor.focusOrder indexOfObject:editor.search];
 [editor controllerSelect:YES direction:1];
 CHECK(textEntryOpen&&openBar);
 openBar.done(@"Mushroom");
 CHECK(!textEntryOpen&&[editor.search.stringValue isEqualToString:@"Mushroom"]);
 CHECK(editor.results.count==1);
 [itemsScroll tile];
 CHECK(itemsScroll.verticalScroller.hidden&&itemsScroll.contentSize.width==viewportWidth);
 CHECK(editor.table.tableColumns.firstObject.width==columnWidth);
 itemsScroll.frameSize=itemsScrollSize;
 [editor chooseRow:0];CHECK(editor.page==EDITOR_ITEM);
 [editor deleteItem:nil];CHECK(editorSent.kind==GE_PLAYER_APPLY);
 [editor back];CHECK(editor.page==EDITOR_ITEM);
 [editor note:editor_result_text(GE_INVALID)];[editor back];
 CHECK(editor.page==EDITOR_OWNED&&editor.message.length==0);
 [editor chooseRow:0];
 [editor note:editor_result_text(GE_INVALID)];
 [[NSRunLoop mainRunLoop] runUntilDate:[NSDate dateWithTimeIntervalSinceNow:4.2]];
 CHECK(editor.status.stringValue.length==0);
 [editor deleteItem:nil];[editor confirmDelete:nil];
 CHECK(editorSent.kind==GE_ITEM_DELETE&&editorSent.item.identity==2);
 [editor refresh];CHECK(editor.page==EDITOR_OWNED);
 [editor back];CHECK(editor.page==EDITOR_CATEGORIES);
 [(NSButton *)editor.focusOrder.lastObject performClick:nil];
 [editor refresh];CHECK(editor.page==EDITOR_OWNED&&editor.results.count==1);
 CHECK(![editor tableView:editor.table shouldSelectRow:0]);
 NSTableCellView *protectedItem=(NSTableCellView *)[editor tableView:editor.table viewForTableColumn:editor.table.tableColumns.firstObject row:0];
 NSTextField *protectedDetail=nil;
 for(NSView *view in protectedItem.subviews)if([view.identifier isEqualToString:@"detail"])protectedDetail=(NSTextField *)view;
 CHECK(protectedItem.alphaValue<1&&[protectedDetail.stringValue isEqualToString:@"不可修改"]);
 [editor back];CHECK(editor.page==EDITOR_CATEGORIES);
 [[editor.focusOrder objectAtIndex:2] performClick:nil];
 [editor refresh];CHECK(editor.page==EDITOR_OWNED&&editor.category==GE_BOW&&editor.results.count==1);
 [editor chooseRow:0];CHECK(editor.page==EDITOR_ITEM);
 NSTextField *shots=editor.itemFields[@(GE_EDITOR_BOW_SHOTS_FIELD)];
 NSTextField *angle=editor.itemFields[@(GE_EDITOR_BOW_ANGLE_FIELD)];
 CHECK(shots&&shots.editable&&!shots.enabled&&shots.intValue==1&&!angle.enabled);
 CHECK(editor.bowMode.enabled&&editor.bowMode.selectedItem.tag==GE_BOW_ORIGINAL);
 editor.focus=[editor.focusOrder indexOfObject:editor.bowMode];
 [editor controllerSelect:NO direction:1];
 CHECK(editor.bowMode.selectedItem.tag==GE_BOW_RAPID&&shots.enabled&&shots.intValue==2&&!angle.enabled);
 [editor controllerSelect:NO direction:1];
 CHECK(editor.bowMode.selectedItem.tag==GE_BOW_SPREAD&&shots.enabled&&angle.enabled&&angle.intValue==GE_BOW_DEFAULT_ANGLE);
 editor.focus=[editor.focusOrder indexOfObject:angle];
 [editor controllerSelect:YES direction:1];
 CHECK(textEntryOpen&&openBar.digitsOnly);
 openBar.done(@"18");
 CHECK(!textEntryOpen&&angle.intValue==18);
 editor.focus=[editor.focusOrder indexOfObject:shots];
 [editor controllerSelect:YES direction:1];
 CHECK(textEntryOpen&&openBar.digitsOnly);
 openBar.done(@"7");
 CHECK(!textEntryOpen&&shots.intValue==7&&editor.modifier.selectedItem.tag==1);
 NSPopUpButton *modifier=editor.modifier;
 NSTextField *modifierValue=editor.itemFields[@2];
 CHECK(modifierValue.intValue==28&&[modifier indexOfItemWithTag:8]<0);
 CHECK([[modifier itemAtIndex:[modifier indexOfItemWithTag:9]].title isEqualToString:@"5连发"]);
 editor.focus=[editor.focusOrder indexOfObject:modifier];
 [editor controllerSelect:NO direction:1];
 CHECK(modifier.selectedItem.tag==2&&modifierValue.intValue==7);
 [modifier selectItemWithTag:0];
 [modifier sendAction:modifier.action to:modifier.target];
 CHECK(modifierValue.intValue==0);
 [modifier selectItemWithTag:1];
 [modifier sendAction:modifier.action to:modifier.target];
 CHECK(modifierValue.intValue==3);
 modifierValue.stringValue=@"123";
 [modifier sendAction:modifier.action to:modifier.target];
 CHECK(modifierValue.intValue==123);
 uint64_t priorSerial=editorSerial;
 shots.stringValue=[NSString stringWithFormat:@"%d",GE_BOW_MAX_SHOTS+1];
 [editor.saveItemButton performClick:nil];
 CHECK((editorSerial==priorSerial&&[editor.message containsString:[NSString stringWithFormat:@"1–%d",GE_BOW_MAX_SHOTS]]));
 shots.stringValue=@"7";
 angle.stringValue=@"181";
 [editor.saveItemButton performClick:nil];
 CHECK(editorSerial==priorSerial&&[editor.message containsString:@"0–180°"]);
 angle.stringValue=@"18";
 [editor.saveItemButton performClick:nil];
 CHECK(editorSent.kind==GE_ITEM_EDIT&&editorSent.changed==(GE_MODIFIER|GE_BOW_SHOTS)&&
       editorSent.replacement.modifier==1&&editorSent.replacement.modifierValue==123&&
       editor_bow_equal(editorSent.replacement.bow,(GameEditorBow){GE_BOW_SPREAD,7,18}));
 [editor refresh];CHECK(editor.page==EDITOR_OWNED);
 [editor back];CHECK(editor.page==EDITOR_CATEGORIES);
 [(NSButton *)editor.focusOrder.lastObject performClick:nil];
 [editor refresh];CHECK(editor.page==EDITOR_OWNED&&editor.category==GE_KEY);
 [editor chooseRow:0];CHECK(editor.page==EDITOR_OWNED);
 [editor back];[editor back];
 CHECK(!settingsPanel.editorView&&editorOpen==GE_EDITOR_CLOSED);
 settings_show(0);
#endif
 printf("pass: controller settings (%u checks)\n",checks);
 if(argc>2){
  window.title=@"Controller Settings Preview — no game settings changed";
  runtime_gamepad_clear();runtime_gamepad_type_set(!strcmp(argv[2],"--preview")?GAMEPAD_TYPE_AUTO:GAMEPAD_TYPE_PLAYSTATION);
  settings_show(1);[window center];[window.contentView layoutSubtreeIfNeeded];
  if(strcmp(argv[2],"--preview")){
   [settingsPanel selectPage:SETTINGS_PAGE_MODS];[window.contentView layoutSubtreeIfNeeded];
   NSView *v=window.contentView;NSBitmapImageRep *rep=[v bitmapImageRepForCachingDisplayInRect:v.bounds];[v cacheDisplayInRect:v.bounds toBitmapImageRep:rep];
   CHECK([[rep representationUsingType:NSBitmapImageFileTypePNG properties:@{}] writeToFile:@(argv[2]) atomically:YES]);
  }else{
   SettingsPreviewDelegate *delegate=[SettingsPreviewDelegate new];window.delegate=delegate;
   [NSApp setActivationPolicy:NSApplicationActivationPolicyRegular];[window makeKeyAndOrderFront:nil];[NSApp activateIgnoringOtherApps:YES];
   dispatch_async(dispatch_get_main_queue(),^{runtime_gamepad_start();settings_controller_start();});[NSApp run];
  }
 }
 [settingsPanel.timer invalidate];[settingsControllerTimer invalidate];runtime_gamepad_settings_enable(0);return 0;
}}
