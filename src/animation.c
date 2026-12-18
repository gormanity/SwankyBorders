#include "animation.h"

void animation_init(struct animation* animation) {
  memset(animation, 0, sizeof(struct animation));
}


#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
double animation_frame_time(CVTime period) {
  if (period.timeScale <= 0 || period.timeValue <= 0
      || (period.flags & kCVTimeIsIndefinite) || period.timeValue > period.timeScale)
    return 1e6 / 60;
  return 1e6 * (double)period.timeValue / period.timeScale;
}

bool animation_start(struct animation* animation, CVDisplayLinkOutputCallback proc, void* context) {
  assert(!animation->link && !animation->context);
  animation->context = context;
  if (!proc || !context || CVDisplayLinkCreateWithActiveCGDisplays(&animation->link)
      != kCVReturnSuccess || !animation->link) goto failed;
  animation->frame_time = animation_frame_time(
    CVDisplayLinkGetNominalOutputVideoRefreshPeriod(animation->link));
  if (CVDisplayLinkSetOutputCallback(animation->link, proc, animation) != kCVReturnSuccess
      || CVDisplayLinkStart(animation->link) != kCVReturnSuccess) goto failed;
  return true;

failed:
  animation_stop(animation);
  return false;
}

void animation_stop(struct animation* animation) {
  if (animation->link) {
    CVDisplayLinkStop(animation->link);
    CVDisplayLinkRelease(animation->link);
    animation->link = NULL;
  }
  if (animation->context) free(animation->context);
  animation->context = NULL;
}
#pragma clang diagnostic pop
