/*
 * Mouse jiggler indicator for the dongle display.
 *
 * Shows a 14x14 "jiggling mouse" icon on the bottom row of the dongle_display
 * status screen, in the free slot between the modifier symbols and the layer
 * name, while the jiggler is on. The icon is added on top of the screen the
 * dongle_display module builds, so that module does not need to be changed.
 *
 * SPDX-License-Identifier: MIT
 */

#include <zephyr/kernel.h>
#include <zephyr/sys/atomic.h>
#include <zephyr/logging/log.h>
#include <lvgl.h>

#include <zmk/display.h>
#include <zmk/event_manager.h>
#include <zmk/events/mouse_jiggler_state_changed.h>

LOG_MODULE_DECLARE(zmk, CONFIG_ZMK_LOG_LEVEL);

// Same 14x14, 1 bit per pixel format as the dongle_display modifier icons:
// index 0 is background, index 1 is a lit pixel (the panel is inverted).
// A mouse with a split between its buttons, and "( )" shake marks either side.
static const uint8_t jiggler_icon_map[] = {
    0xff, 0xff, 0xff, 0xff, /* Color of index 0 */
    0x00, 0x00, 0x00, 0xff, /* Color of index 1 */

    0x00, 0x00, /* .............. */
    0x00, 0x00, /* .............. */
    0x0f, 0x80, /* ....#####..... */
    0x12, 0x40, /* ...#..#..#.... */
    0x12, 0x40, /* ...#..#..#.... */
    0x5f, 0xd0, /* .#.#######.#.. */
    0x90, 0x48, /* #..#.....#..#. */
    0x90, 0x48, /* #..#.....#..#. */
    0x50, 0x50, /* .#.#.....#.#.. */
    0x10, 0x40, /* ...#.....#.... */
    0x0f, 0x80, /* ....#####..... */
    0x00, 0x00, /* .............. */
    0x00, 0x00, /* .............. */
    0x00, 0x00, /* .............. */
};

static const lv_img_dsc_t jiggler_icon = {
    .header.cf = LV_COLOR_FORMAT_I1,
    .header.w = 14,
    .header.h = 14,
    .data_size = sizeof(jiggler_icon_map),
    .data = jiggler_icon_map,
};

// Position on the 128x64 screen: the modifier widget sits at the bottom left
// and is 4 * (14 + 1) + 1 = 61 px wide with its icons 2 px above the bottom,
// and the layer name starts at x = 78. The icon goes in the slot after the
// fourth modifier icon.
#define JIGGLER_ICON_X 62
#define JIGGLER_ICON_Y_FROM_BOTTOM -2

static lv_obj_t *icon;
static atomic_t jiggler_active;

static void jiggler_indicator_update(struct k_work *work) {
    // Runs on the display work queue, where LVGL may be used.
    if (icon == NULL) {
        lv_obj_t *screen = lv_screen_active();
        if (screen == NULL) {
            return;
        }
        icon = lv_image_create(screen);
        lv_image_set_src(icon, &jiggler_icon);
        lv_obj_align(icon, LV_ALIGN_BOTTOM_LEFT, JIGGLER_ICON_X, JIGGLER_ICON_Y_FROM_BOTTOM);
    }

    if (atomic_get(&jiggler_active)) {
        lv_obj_remove_flag(icon, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_flag(icon, LV_OBJ_FLAG_HIDDEN);
    }
}

static K_WORK_DEFINE(jiggler_indicator_work, jiggler_indicator_update);

static int jiggler_indicator_listener(const zmk_event_t *eh) {
    const struct zmk_mouse_jiggler_state_changed *ev = as_zmk_mouse_jiggler_state_changed(eh);
    if (ev == NULL || !zmk_display_is_initialized()) {
        return ZMK_EV_EVENT_BUBBLE;
    }

    atomic_set(&jiggler_active, ev->active ? 1 : 0);
    k_work_submit_to_queue(zmk_display_work_q(), &jiggler_indicator_work);

    return ZMK_EV_EVENT_BUBBLE;
}

ZMK_LISTENER(mouse_jiggler_indicator, jiggler_indicator_listener);
ZMK_SUBSCRIPTION(mouse_jiggler_indicator, zmk_mouse_jiggler_state_changed);
