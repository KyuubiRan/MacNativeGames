/* Cheats tab rows, included after the shared AppKit row helpers. */
#pragma once

static void settings_cheat_rows(NSMutableArray<TOTKSettingRow *> *rows) {
 NSUInteger mods=rows.count;
 NSMutableArray<TOTKSettingRow *> *pickupRows=[NSMutableArray array];
 if(runtime_pickup_available()){
  [pickupRows addObject:settings_row(settings_text("自动拾取","Auto pickup"),nil,nil,
   ^int{return runtime_pickup_setting(PICKUP_AUTO_ENABLED);},^(int v){runtime_pickup_setting_set(PICKUP_AUTO_ENABLED,v);})];
  TOTKSettingRow *range=settings_row(settings_text("自动拾取最大距离（米）","Auto pickup maximum distance (m)"),nil,nil,
   ^int{return runtime_pickup_setting(PICKUP_AUTO_RANGE_M);},^(int v){runtime_pickup_setting_set(PICKUP_AUTO_RANGE_M,v);});
  range.sliderMin=PICKUP_AUTO_RANGE_NATIVE;range.sliderMax=PICKUP_AUTO_RANGE_MAX_M;range.sliderStep=1;
  range.valueText=^NSString *(int v){return v?[NSString stringWithFormat:@"%d",v]:settings_text("原版","Game");};
  [pickupRows addObject:range];
  [pickupRows addObject:settings_row(settings_text("长按拾取","Hold pickup"),nil,nil,
   ^int{return runtime_pickup_setting(0);},^(int v){runtime_pickup_setting_set(0,v);})];
  TOTKSettingRow *hold=settings_row(settings_text("长按触发时间（毫秒）","Hold threshold (ms)"),nil,nil,
   ^int{return runtime_pickup_setting(1);},^(int v){runtime_pickup_setting_set(1,v);});
  hold.sliderMin=50;hold.sliderMax=300;[pickupRows addObject:hold];
  TOTKSettingRow *interval=settings_row(settings_text("连续拾取间隔（毫秒）","Pickup interval (ms)"),nil,nil,
   ^int{return runtime_pickup_setting(2);},^(int v){runtime_pickup_setting_set(2,v);});
  interval.sliderMin=20;interval.sliderMax=100;[pickupRows addObject:interval];
 }else [pickupRows addObject:settings_fixed(settings_text("长按拾取","Hold pickup"),settings_text("需要 1.4.3 Mac 运行时支持","Requires the 1.4.3 Mac runtime"))];
 pickupRows.firstObject.sectionTitle=settings_text("物品","Items");
 const char *const cheatZh[]={"无限耐久","无限食物","无限箭矢","无限道具","隐匿模式","无视温度","无限生命","无限耐力","究极手解限","快速拉弓","无限电池","无限左纳乌装置持续时间","无限 Buff","蓝图无消耗","多倍拾取","移速等级","滑落无效","游泳速度等级","快速蓄力","刀刀暴击","神庙装置与蓝图解禁","穿墙模式","穿墙速度",NULL,"一击必杀","免疫燃烧","免疫冰冻","免疫雷电","免疫瘴气","满堆叠时允许拾取","最大堆叠","箭矢追踪","免疫摔落伤害","显示怪物血量","大师之剑状态",
  "杀戮光环","杀戮光环范围（米）","杀戮光环伤害","杀戮光环间隔（秒）","对敌人生效","对动物生效","仅对仇恨目标生效",
  "自动破坏","自动破坏范围（米）","自动破坏间隔（秒）","矿床","树木","可破坏岩壁","可破坏的箱、桶和罐","无仇恨（笨怪）","攀瀑",
  "耐热防护等级","火焰防护等级","耐寒防护等级","电麻防护等级","攻击力提升等级","低温时冷气攻击等级","高温时火焰攻击等级",
  "雷雨时电流攻击等级","安静性提升等级","防御提升等级","瘴气防护等级","滑落减轻等级","发光等级",
  "龙素材快速恢复（约1秒）","大师之剑恢复无冷却"};
 const char *const cheatEn[]={"Infinite durability","Infinite food","Infinite arrows","Infinite items","Stealth mode","Ignore temperature","Infinite health","Infinite stamina","Ultrahand limit removal","Fast bow draw","Infinite Zonai energy","Infinite Zonai device duration","Infinite buffs","Free Autobuild","Pickup multiplier","Movement speed level","Slip immunity","Swimming speed","Fast charge attack","Always critical","Unrestricted shrine devices and Autobuild","Noclip mode","Noclip speed",NULL,"One-hit kill","Fire immunity","Freeze immunity","Electric immunity","Gloom immunity","Pickup at full stack","Max stack","Arrow homing","Fall damage immunity","Enemy HP numbers","Master Sword state",
  "Kill Aura","Kill Aura range (m)","Kill Aura damage","Kill Aura interval (s)","Affect enemies","Affect animals","Only aggroed enemies",
  "Auto Break","Auto Break range (m)","Auto Break interval (s)","Break ore deposits","Fell trees","Break cracked rock walls","Break crates, barrels and pots","No enemy aggro","Waterfall ascent",
  "Heat resistance level","Flame guard level","Cold resistance level","Shock resistance level","Attack up level","Cold weather attack level",
  "Hot weather attack level","Stormy weather attack level","Stealth up level","Defense up level","Gloom resistance level","Slip resistance level","Glow level",
  "Fast dragon material recharge (~1s)","Instant Master Sword recharge"};
 _Static_assert(sizeof cheatZh/sizeof *cheatZh==CHEAT_COUNT,"Every cheat needs a Chinese label");
 _Static_assert(sizeof cheatEn/sizeof *cheatEn==CHEAT_COUNT,"Every cheat needs an English label");
 const int cheatOrder[]={CHEAT_NOCLIP,CHEAT_NOCLIP_SPEED,
  CHEAT_HEALTH,CHEAT_STAMINA,CHEAT_FAST_CHARGE,CHEAT_FAST_BOW,CHEAT_ARROW_HOMING,CHEAT_CRITICAL,CHEAT_MASTER_SWORD_STATE,CHEAT_MASTER_SWORD_RECHARGE,
  CHEAT_BUFF_TIME,CHEAT_MOVE_SPEED,CHEAT_SWIM_SPEED,CHEAT_BUFF_HEAT_RESIST,CHEAT_BUFF_FLAME_GUARD,CHEAT_BUFF_COLD_RESIST,CHEAT_BUFF_SHOCK_RESIST,
  CHEAT_BUFF_ATTACK,CHEAT_BUFF_COLD_ATTACK,CHEAT_BUFF_HEAT_ATTACK,CHEAT_BUFF_STORM_ATTACK,CHEAT_BUFF_QUIETNESS,CHEAT_BUFF_DEFENSE,
  CHEAT_BUFF_GLOOM_RESIST,CHEAT_BUFF_SLIP_RESIST,CHEAT_BUFF_GLOW,CHEAT_WATERFALL,CHEAT_STEALTH,
  CHEAT_TEMPERATURE,CHEAT_SLIP_PROOF,CHEAT_FIRE_IMMUNITY,CHEAT_FREEZE_IMMUNITY,CHEAT_ELECTRIC_IMMUNITY,CHEAT_GLOOM_IMMUNITY,CHEAT_FALL_IMMUNITY,
  CHEAT_PICKUP_FULL,CHEAT_STACK_LIMIT,CHEAT_PICKUP_MULTIPLIER,CHEAT_DURABILITY,CHEAT_FOOD,CHEAT_ARROWS,CHEAT_ITEMS,
  CHEAT_ONE_HIT,CHEAT_KILL_AURA,CHEAT_KILL_AURA_RANGE,CHEAT_KILL_AURA_DAMAGE,CHEAT_KILL_AURA_INTERVAL,
  CHEAT_KILL_AURA_ENEMIES,CHEAT_KILL_AURA_ANIMALS,CHEAT_KILL_AURA_AGGRO,CHEAT_ENEMY_HP,CHEAT_NO_AGGRO,
  CHEAT_AUTO_BREAK,CHEAT_AUTO_BREAK_RANGE,CHEAT_AUTO_BREAK_INTERVAL,CHEAT_AUTO_BREAK_MINERALS,CHEAT_AUTO_BREAK_TREES,CHEAT_AUTO_BREAK_WALLS,CHEAT_AUTO_BREAK_CONTAINERS,CHEAT_DRAGON_COOLDOWN,
  CHEAT_ENERGY,CHEAT_DEVICE_LIFETIME,CHEAT_SHRINE_UNLOCK,CHEAT_ULTRAHAND,CHEAT_AUTOBUILD};
 for(unsigned order=0;order<sizeof cheatOrder/sizeof *cheatOrder;order++){
  int c=cheatOrder[order];
  int buffMax=cheat_buff_max_level(c);
  if(c==CHEAT_PICKUP_FULL)[rows addObjectsFromArray:pickupRows];
  NSArray<NSString *> *choices=c==CHEAT_PICKUP_MULTIPLIER?@[settings_text("关","Off"),@"2x",@"4x",@"8x",@"16x",@"32x"]:
   buffMax==2?@[settings_text("关","Off"),@"Lv.1",@"Lv.2"]:
   buffMax==3?@[settings_text("关","Off"),@"Lv.1",@"Lv.2",@"Lv.3"]:
   c==CHEAT_STACK_LIMIT?@[settings_text("关","Off"),@"9999",@"99999",@"2147483647"]:
   c==CHEAT_MASTER_SWORD_STATE?@[settings_text("关","Off"),settings_text("不开光","Unpowered"),
    settings_text("半开光","Half awakened"),settings_text("全开光","Fully awakened")]:nil;
  NSArray<NSNumber *> *values=c==CHEAT_PICKUP_MULTIPLIER?@[@0,@1,@2,@3,@4,@5]:
   buffMax==2?@[@0,@1,@2]:(choices?@[@0,@1,@2,@3]:nil);
  TOTKSettingRow *row=runtime_cheat_available(c)?settings_row(settings_text(cheatZh[c],cheatEn[c]),choices,values,
   ^int{return runtime_cheat_value(c);},^(int v){runtime_cheat_set(c,v);}):
   settings_fixed(settings_text(cheatZh[c],cheatEn[c]),settings_text("此运行时不可用","Unavailable in this runtime"));
  row.cheatID=c;
  if(c==CHEAT_NOCLIP)row.sectionTitle=settings_text("玩家","Player");
  else if(c==CHEAT_BUFF_TIME)row.sectionTitle=settings_text("Buff","Buffs");
  else if(c==CHEAT_ONE_HIT)row.sectionTitle=settings_text("敌人","Enemies");
  else if(c==CHEAT_AUTO_BREAK)row.sectionTitle=settings_text("采集","Gathering");
  else if(c==CHEAT_ENERGY)row.sectionTitle=settings_text("世界","World");
  else if(c==CHEAT_ULTRAHAND)row.sectionTitle=settings_text("其他","Other");
  if(c==CHEAT_NOCLIP_SPEED&&runtime_cheat_available(c)){row.sliderMin=1;row.sliderMax=50;row.sliderStep=1;}
  if(runtime_cheat_available(c)&&c>=CHEAT_KILL_AURA_RANGE&&c<=CHEAT_KILL_AURA_INTERVAL){
   row.sliderMin=1;row.sliderStep=1;
   if(c==CHEAT_KILL_AURA_RANGE)row.sliderMax=KILL_AURA_MAX_RANGE;
   if(c==CHEAT_KILL_AURA_DAMAGE){
    row.sliderMax=KILL_AURA_MAX_DAMAGE;
    row.valueText=^NSString *(int v){return [NSString stringWithFormat:@"%d",v*KILL_AURA_DAMAGE_STEP];};
   }
   if(c==CHEAT_KILL_AURA_INTERVAL){
    row.sliderMax=KILL_AURA_MAX_INTERVAL;
    row.valueText=^NSString *(int v){return [NSString stringWithFormat:@"%.1f",v/10.0];};
   }
  }
  if(runtime_cheat_available(c)&&(c==CHEAT_AUTO_BREAK_RANGE||c==CHEAT_AUTO_BREAK_INTERVAL)){
   row.sliderMin=1;row.sliderStep=1;
   row.sliderMax=c==CHEAT_AUTO_BREAK_RANGE?AUTO_BREAK_MAX_RANGE:AUTO_BREAK_MAX_INTERVAL;
   if(c==CHEAT_AUTO_BREAK_INTERVAL)row.valueText=^NSString *(int v){return [NSString stringWithFormat:@"%.1f",v/10.0];};
  }
  [rows addObject:row];
 }
#ifdef TOTK_SETTINGS_EDITORS
 TOTKSettingRow *playerEditor=settings_row(settings_text("玩家属性编辑器","Player Editor"),nil,nil,nil,nil);
 playerEditor.editor=GE_EDITOR_PLAYER;
 playerEditor.sectionTitle=settings_text("编辑器","Editors");
 [rows addObject:playerEditor];
 TOTKSettingRow *itemEditor=settings_row(settings_text("物品编辑器","Inventory Editor"),nil,nil,nil,nil);
 itemEditor.editor=GE_EDITOR_ITEMS;
 [rows addObject:itemEditor];
#if defined(TOTK_GAME_V143)
 TOTKSettingRow *espEditor=settings_row(settings_text("实体 ESP","Entity ESP"),nil,nil,nil,nil);
 espEditor.editor=GE_EDITOR_ESP;
 [rows addObject:espEditor];
#endif
#endif
 for(NSUInteger i=mods;i<rows.count;i++)rows[i].page=SETTINGS_PAGE_MODS;
}
