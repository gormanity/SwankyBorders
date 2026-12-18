#pragma once
#include <CoreVideo/CoreVideo.h>
#include <pthread.h>

struct animation {
  void* context;
  double frame_time;
  CVDisplayLinkRef link;
};

void animation_init(struct animation* animation);
// Takes ownership of context, including when startup fails.
bool animation_start(struct animation* animation, CVDisplayLinkOutputCallback proc, void* context);
double animation_frame_time(CVTime period);
void animation_stop(struct animation* animation);
