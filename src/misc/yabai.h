#pragma once
#include <dispatch/dispatch.h>
#define _YABAI_INTEGRATION

#ifdef _YABAI_INTEGRATION
#include "extern.h"
#include "../events.h"
#include "../windows.h"
#include "../mach.h"
#include <CoreVideo/CoreVideo.h>
#include <pthread.h>

// Additional border interfaces needed for the yabai integration
void border_init(struct border* border, int cid);
void border_create_window(struct border* border, CGRect frame, bool unmanaged, bool hidpi);
void border_update_internal(struct border* border, struct settings* settings);

struct track_transform_payload {
  int cid;
  uint32_t border_wid;
  uint32_t proxy_wid;
  uint32_t target_wid;
  CGAffineTransform initial_transform;
};

static CVReturn track_transform(CVDisplayLinkRef display_link, const CVTimeStamp* now, const CVTimeStamp* output_time, CVOptionFlags flags, CVOptionFlags* flags_out, void* context) {
  struct animation* animation = context;
  usleep(0.25*animation->frame_time);

  struct track_transform_payload* payload = animation->context;
  CGAffineTransform target_transform, border_transform;
  CGError error = SLSGetWindowTransform(payload->cid,
                                        payload->target_wid,
                                        &target_transform   );

  if (error != kCGErrorSuccess) return kCVReturnSuccess;

  border_transform = CGAffineTransformConcat(target_transform,
                                             payload->initial_transform);

  CFTypeRef transaction = SLSTransactionCreate(payload->cid);
  if (transaction) {
    SLSTransactionSetWindowTransform(transaction, payload->proxy_wid, 0, 0, border_transform);
    SLSTransactionSetWindowTransform(transaction, payload->border_wid, 0, 0, border_transform);
    SLSTransactionCommit(transaction, 0);
    CFRelease(transaction);
  }
  return kCVReturnSuccess;
}

static bool valid_proxy_size(CGSize size) {
  return isfinite(size.width) && isfinite(size.height)
         && size.width > 0 && size.height > 0;
}

// The Mach source runs on the main run loop. Finish each transition before
// another message can retire the window or replace its proxy.
static inline void yabai_proxy_end(struct table* windows, uint32_t wid, uint32_t real_wid) {
  struct border* border = table_find(windows, &real_wid);
  if (!border || !border->proxy || border->external_proxy_wid != wid) return;
  struct border* proxy = border->proxy;
  animation_stop(&proxy->animation);
  border->proxy = NULL;
  border->external_proxy_wid = 0;
  CFTypeRef transaction = SLSTransactionCreate(border->cid);
  if (transaction) {
    SLSTransactionSetWindowAlpha(transaction, proxy->wid, 0.f);
    SLSTransactionSetWindowAlpha(transaction, border->wid, 1.f);
    SLSTransactionCommit(transaction, 0);
    CFRelease(transaction);
  } else {
    SLSSetWindowAlpha(border->cid, border->wid, 1.f);
  }
  border_destroy(proxy);
  border->event_buffer.disable_coalescing = true;
  border_update(border, false);
  border->event_buffer.disable_coalescing = false;
}

static inline void yabai_proxy_begin(struct table* windows, uint32_t wid, uint32_t real_wid) {
  if (!real_wid || !wid || mission_control_active()) return;
  struct border* border = table_find(windows, &real_wid);
  if (!border || !border->wid || border->external_proxy_wid == wid) return;
  if (border->proxy) yabai_proxy_end(windows, border->external_proxy_wid, real_wid);

  CGRect frame;
  if (SLSGetWindowBounds(border->cid, wid, &frame)
      || !valid_proxy_size(frame.size) || !valid_proxy_size(border->target_bounds.size)) return;

  struct border* proxy = malloc(sizeof(*proxy));
  if (!proxy) return;
  border_init(proxy, border->cid);
  proxy->is_proxy = true;
  proxy->target_bounds = border->target_bounds;
  proxy->focused = border->focused;
  proxy->target_wid = border->target_wid;
  proxy->sid = border->sid;
  proxy->radius = border->radius;
  proxy->inner_radius = border->inner_radius;
  struct settings* settings = border_get_settings(border);
  border_update_internal(proxy, settings);
  if (!proxy->wid) goto failed;

  struct track_transform_payload* payload = malloc(sizeof(*payload));
  if (!payload) goto failed;
  payload->proxy_wid = proxy->wid;
  payload->border_wid = border->wid;
  payload->target_wid = wid;
  payload->cid = proxy->cid;
  CGSize size = proxy->target_bounds.size;
  payload->initial_transform = CGAffineTransformMake(
    size.width / frame.size.width, 0, 0, size.height / frame.size.height,
    (proxy->frame.size.width - size.width) / 2,
    (proxy->frame.size.height - size.height) / 2);

  CFTypeRef transaction = SLSTransactionCreate(proxy->cid);
  if (!transaction) {
    free(payload);
    goto failed;
  }
  if (!animation_start(&proxy->animation, track_transform, payload)) {
    CFRelease(transaction);
    goto failed;
  }
  border->proxy = proxy;
  border->external_proxy_wid = wid;
  SLSTransactionOrderWindow(transaction, proxy->wid, settings->border_order, wid);
  SLSTransactionSetWindowAlpha(transaction, border->wid, 0.f);
  SLSTransactionSetWindowAlpha(transaction, proxy->wid, 1.f);
  SLSTransactionCommit(transaction, 0);
  CFRelease(transaction);
  return;

failed:
  border_destroy(proxy);
}

static void yabai_message(CFMachPortRef port, void* data, CFIndex size, void* context) {
  if (!data || size < sizeof(mach_msg_header_t)) return;
  struct mach_message* message = data;
  if (mach_message_valid(message, size)) {

    struct payload {
      uint32_t event;
      uint32_t count;
      uint32_t proxy_wid[512];
      uint32_t real_wid[512];
    };

    if (message->descriptor.size == sizeof(struct payload)) {
      struct payload* payload = message->descriptor.address;
      uint32_t count = payload->count;
      if (count > sizeof(payload->proxy_wid) / sizeof(payload->proxy_wid[0])) count = 0;
      if (payload->event == 1325) {
        for (uint32_t i = 0; i < count; i++) {
          yabai_proxy_begin(context,
                            payload->proxy_wid[i],
                            payload->real_wid[i]  );
        }
      } else if (payload->event == 1326) {
        for (uint32_t i = 0; i < count; i++) {
          yabai_proxy_end(context,
                          payload->proxy_wid[i],
                          payload->real_wid[i]  );
        }
      }
    }
  }
  mach_msg_destroy(&message->header);
}

static inline void yabai_register_mach_port(struct table* windows) {
  ipc_space_t task = mach_task_self();
  mach_port_t port;
  if (mach_port_allocate(task,
                         MACH_PORT_RIGHT_RECEIVE,
                         &port                   ) != KERN_SUCCESS) {
    return;
  }

  struct mach_port_limits limits = { 1 };
  if (mach_port_set_attributes(task,
                               port,
                               MACH_PORT_LIMITS_INFO,
                               (mach_port_info_t)&limits,
                               MACH_PORT_LIMITS_INFO_COUNT) != KERN_SUCCESS) {
    return;
  }

  if (!mach_register_port(port, "git.felix.jbevent")) return;

  CFMachPortContext context = {0, (void*)windows};

  CFMachPortRef cf_mach_port = CFMachPortCreateWithPort(NULL,
                                                        port,
                                                        yabai_message,
                                                        &context,
                                                        false         );

  CFRunLoopSourceRef source = CFMachPortCreateRunLoopSource(NULL,
                                                            cf_mach_port,
                                                            0            );

  CFRunLoopAddSource(CFRunLoopGetMain(), source, kCFRunLoopDefaultMode);
  CFRelease(source);
  CFRelease(cf_mach_port);
}
#endif
