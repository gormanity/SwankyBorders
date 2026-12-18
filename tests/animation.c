// Exercise the production startup sequence without a physical display.
#include "../src/animation.h"
#include <assert.h>

enum { FAIL_CREATE, FAIL_CALLBACK, FAIL_START, SUCCESS };
static int stage, releases, starts;

static CVReturn create_link(CVDisplayLinkRef* link) {
  if (stage == FAIL_CREATE) return kCVReturnError;
  *link = (CVDisplayLinkRef)&stage;
  return kCVReturnSuccess;
}

#define CVDisplayLinkCreateWithActiveCGDisplays create_link
#define CVDisplayLinkGetNominalOutputVideoRefreshPeriod(link) ((CVTime){0})
#define CVDisplayLinkSetOutputCallback(link, proc, ctx) \
  (stage == FAIL_CALLBACK ? kCVReturnError : kCVReturnSuccess)
#define CVDisplayLinkStart(link) (++starts, stage == FAIL_START ? kCVReturnError : kCVReturnSuccess)
#define CVDisplayLinkStop(link) ((void)0)
#define CVDisplayLinkRelease(link) (++releases)
#include "../src/animation.c"

static CVReturn callback(CVDisplayLinkRef link, const CVTimeStamp* now,
                         const CVTimeStamp* output, CVOptionFlags flags,
                         CVOptionFlags* out, void* context) {
  return kCVReturnSuccess;
}

void test_animation_startup(void) {
  struct animation animation;
  animation_init(&animation);
  for (stage = FAIL_CREATE; stage <= SUCCESS; ++stage) {
    releases = starts = 0;
    bool ok = animation_start(&animation, callback, malloc(1));
    assert(ok == (stage == SUCCESS));
    assert(starts == (stage >= FAIL_START));
    if (!ok) assert(!animation.link && !animation.context);
    else assert(animation.link && animation.context && animation.frame_time == 1e6 / 60);
    animation_stop(&animation);
    animation_stop(&animation);
    assert(releases == (stage != FAIL_CREATE));
    assert(!animation.link && !animation.context);
  }
}
