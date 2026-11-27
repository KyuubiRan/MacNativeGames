/* Exercise the real HUD views without a game, visible window, or user settings. */
#define main command_q_main
#include "../command_q/probe.m"
#undef main
#include <assert.h>
int main(void){@autoreleasepool{
 setenv("TOTK_TEST_COMPACT_HUD","1",1);setenv("TOTK_UI_LANG","en",1);setenv("TOTK_TITLE_FPS","1",1);
 [NSApplication sharedApplication];
 window=[[NSWindow alloc] initWithContentRect:NSMakeRect(0,0,640,480) styleMask:NSWindowStyleMaskTitled backing:NSBackingStoreBuffered defer:NO];
 window.title=@"HUD test";
 TOTKHudBox *box=[[TOTKHudBox alloc] initWithFrame:NSZeroRect];[window.contentView addSubview:box];hudBox=box;
 TOTKFpsGraph *graph=[[TOTKFpsGraph alloc] initWithFrame:NSZeroRect];[box addSubview:graph];fpsGraphBox=graph;
 front_menubar_fps_add([NSMenu new]);
 fps_overlay_set_hud_mode(HUD_MODE_OFF);hud_overlay_mode_changed();
 assert(box.hidden&&graph.hidden&&box.label.hidden&&graph.timer==nil&&fpsMenuItem.hidden);
 fpsValueFixture=120;fps_overlay_set_hud_mode(HUD_MODE_MINIMAL);hud_overlay_mode_changed();
 fpsValueFixture=60;[graph sample];[box refresh];
 assert(!box.hidden&&graph.hidden&&!box.label.hidden&&[graph averageFPS]==90);
 assert([box.label.stringValue containsString:@"60"]&&[box.label.stringValue containsString:@"90"]);
 assert(![box.label.stringValue containsString:@"Settings"]&&![box.label.stringValue containsString:@"playtime"]);
 front_title_fps(@"60 FPS");assert([window.title containsString:@"60 FPS"]);
 fps_overlay_set_hud_mode(HUD_MODE_PANEL);hud_overlay_mode_changed();
 assert(!box.hidden&&!graph.hidden&&box.label.hidden&&box.textSize.height==0);
 fps_overlay_set_hud_mode(HUD_MODE_ALL);hud_overlay_mode_changed();assert(!box.hidden&&!graph.hidden&&!box.label.hidden);
 fps_overlay_set_hud_mode(HUD_MODE_OFF);hud_overlay_mode_changed();
 assert(box.hidden&&graph.hidden&&box.label.hidden&&graph.timer==nil&&fpsMenuItem.hidden);
 assert([window.title isEqualToString:@"HUD test"]);
 puts("pass: HUD off hides text/graph/menu/title; FPS-only current+average; graph-only panel; full information");
 [box.timer invalidate];[graph.timer invalidate];
}}
