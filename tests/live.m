#import <Cocoa/Cocoa.h>
static void pump(double seconds) {
  [[NSRunLoop currentRunLoop] runUntilDate:[NSDate dateWithTimeIntervalSinceNow:seconds]];
}
static int width(int pid) {
  NSArray* list = CFBridgingRelease(CGWindowListCopyWindowInfo(kCGWindowListOptionOnScreenOnly, 0));
  for (NSDictionary* info in list)
    if ([info[@"kCGWindowOwnerPID"] intValue] == pid)
      return [info[@"kCGWindowBounds"][@"Width"] intValue];
  return 0;
}
static void expect(int pid, int expected) {
  for (int i = 0; i < 60; ++i) {
    pump(.025);
    if (width(pid) == expected) return;
  }
  fprintf(stderr, "Expected width %d, got %d\n", expected, width(pid));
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
    if (getenv("TEST_MISSION_CONTROL")) {
      assert(system("/usr/bin/open -a 'Mission Control'") == 0);
      pump(.85);
      int hidden = width(pid);
      assert(system("/usr/bin/open -a 'Mission Control'") == 0);
      assert(hidden == 0);
      expect(pid, 767);
      puts("Mission Control hide and restore passed");
    }
    [w close];
    expect(pid, 0);
    puts("Live configuration, filter, resize and close checks passed");
  }
}
