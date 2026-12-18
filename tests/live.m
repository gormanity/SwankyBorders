#import <Cocoa/Cocoa.h>
static void pump(double seconds) {
  [[NSRunLoop currentRunLoop] runUntilDate:[NSDate dateWithTimeIntervalSinceNow:seconds]];
}
static bool matches(int pid, int expected) {
  bool found = false;
  NSArray* list = CFBridgingRelease(CGWindowListCopyWindowInfo(kCGWindowListOptionOnScreenOnly, 0));
  for (NSDictionary* info in list)
    if ([info[@"kCGWindowOwnerPID"] intValue] == pid)
      if (!expected || [info[@"kCGWindowBounds"][@"Width"] intValue] == expected)
        found = true;
  return expected ? found : !found;
}
static void expect(int pid, int expected) {
  for (int i = 0; i < 60; ++i) {
    pump(.025);
    if (matches(pid, expected)) return;
  }
  fprintf(stderr, "Expected overlay width %d (zero means none)\n", expected);
  exit(1);
}
static void sendOptions(NSArray* options) {
  NSTask* task = [NSTask new];
  task.launchPath = @"./bin/borders";
  task.arguments = options;
  [task launch];
  [task waitUntilExit];
  assert(task.terminationStatus == 0);
}
int main(int argc, char** argv) {
  @autoreleasepool {
    int pid = atoi(argv[1]);
    [NSApplication sharedApplication];
    [NSApp setActivationPolicy:NSApplicationActivationPolicyAccessory];
    NSWindow* w = [[NSWindow alloc] initWithContentRect:NSMakeRect(60,80,720,480)
      styleMask:NSWindowStyleMaskTitled | NSWindowStyleMaskResizable | NSWindowStyleMaskClosable
      backing:NSBackingStoreBuffered defer:NO];
    w.releasedWhenClosed = NO;
    w.title = @"SwankyBorders regression test";
    [w orderFront:nil];
    expect(pid, 746);
    sendOptions(@[[NSString stringWithFormat:@"apply-to=%ld", (long)w.windowNumber], @"width=9"]);
    expect(pid, 754);
    sendOptions(@[@"blacklist=SwankyQA"]);
    expect(pid, 0);
    sendOptions(@[@"blacklist=", @"width=6", @"style=uniform"]);
    expect(pid, 748);
    for (int i = 0; i < 20; ++i) {
      [w orderFront:nil];
      [w setFrame:NSMakeRect(60+i,80+i,720+i,490+i) display:YES];
      pump(.015);
    }
    expect(pid, 767);
    NSWindow* pip = [[NSWindow alloc] initWithContentRect:NSMakeRect(850,450,320,180)
      styleMask:w.styleMask backing:NSBackingStoreBuffered defer:NO];
    pip.releasedWhenClosed = NO;
    pip.title = @"Floating test video";
    [pip orderFront:nil];
    expect(pid, 348);
    pip.level = NSFloatingWindowLevel;
    pump(.25);
    expect(pid, 348);
    expect(pid, 767);
    puts("Raised window bordered");
    if (getenv("TEST_MISSION_CONTROL")) {
      assert(system("/usr/bin/open -a 'Mission Control'") == 0);
      pump(.25);
      bool transitioning = matches(pid, 0);
      pump(.60);
      bool hidden = matches(pid, 0);
      assert(system("/usr/bin/open -a 'Mission Control'") == 0);
      assert(transitioning && hidden);
      expect(pid, 348);
      expect(pid, 767);
      puts("Mission Control hide and restore passed");
    }
    [pip close];
    [w close];
    expect(pid, 0);
    puts("Live configuration, filter, resize and close checks passed");
  }
}
