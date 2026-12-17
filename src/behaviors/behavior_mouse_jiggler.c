/*
 * Mouse jiggler behavior.
 *
 * Toggled by a key press. While active, every `interval-ms` it moves the
 * pointer by `distance` on the X axis and then, `return-delay-ms` later,
 * moves it back, so the cursor ends where it started but the host still
 * sees mouse input and does not go idle.
 *
 * The behavior node is also the input device: pair it with a
 * `zmk,input-listener` whose `device` points at it (see mtk64.keymap).
 *
 * SPDX-License-Identifier: MIT
 */

#define DT_DRV_COMPAT zmk_behavior_mouse_jiggler

#include <zephyr/device.h>
#include <zephyr/kernel.h>
#include <zephyr/input/input.h>
#include <zephyr/logging/log.h>
#include <drivers/behavior.h>

#include <zmk/behavior.h>
#include <zmk/events/mouse_jiggler_state_changed.h>

LOG_MODULE_DECLARE(zmk, CONFIG_ZMK_LOG_LEVEL);

#if DT_HAS_COMPAT_STATUS_OKAY(DT_DRV_COMPAT)

struct behavior_mouse_jiggler_config {
    uint32_t interval_ms;
    uint32_t return_delay_ms;
    int16_t distance;
};

struct behavior_mouse_jiggler_data {
    const struct device *dev;
    struct k_work_delayable work;
    bool active;
    // true when the pointer has been moved out and must be moved back next
    bool moved_out;
};

static void jiggle_work_cb(struct k_work *work) {
    struct k_work_delayable *d_work = k_work_delayable_from_work(work);
    struct behavior_mouse_jiggler_data *data =
        CONTAINER_OF(d_work, struct behavior_mouse_jiggler_data, work);
    const struct device *dev = data->dev;
    const struct behavior_mouse_jiggler_config *cfg = dev->config;

    if (!data->active) {
        return;
    }

    if (!data->moved_out) {
        input_report_rel(dev, INPUT_REL_X, cfg->distance, true, K_NO_WAIT);
        data->moved_out = true;
        k_work_schedule(&data->work, K_MSEC(cfg->return_delay_ms));
    } else {
        input_report_rel(dev, INPUT_REL_X, -cfg->distance, true, K_NO_WAIT);
        data->moved_out = false;
        k_work_schedule(&data->work, K_MSEC(cfg->interval_ms));
    }
}

static void jiggler_stop(struct behavior_mouse_jiggler_data *data) {
    const struct behavior_mouse_jiggler_config *cfg = data->dev->config;

    data->active = false;
    k_work_cancel_delayable(&data->work);

    // Put the cursor back if we were stopped between the two moves.
    if (data->moved_out) {
        input_report_rel(data->dev, INPUT_REL_X, -cfg->distance, true, K_NO_WAIT);
        data->moved_out = false;
    }
}

static int on_keymap_binding_pressed(struct zmk_behavior_binding *binding,
                                     struct zmk_behavior_binding_event event) {
    const struct device *dev = zmk_behavior_get_binding(binding->behavior_dev);
    struct behavior_mouse_jiggler_data *data = dev->data;

    if (data->active) {
        jiggler_stop(data);
        LOG_INF("Mouse jiggler off");
    } else {
        data->active = true;
        data->moved_out = false;
        // Jiggle once right away so the user can see it was turned on.
        k_work_schedule(&data->work, K_NO_WAIT);
        LOG_INF("Mouse jiggler on");
    }

    raise_zmk_mouse_jiggler_state_changed(
        (struct zmk_mouse_jiggler_state_changed){.active = data->active});

    return ZMK_BEHAVIOR_OPAQUE;
}

static int on_keymap_binding_released(struct zmk_behavior_binding *binding,
                                      struct zmk_behavior_binding_event event) {
    return ZMK_BEHAVIOR_OPAQUE;
}

static int behavior_mouse_jiggler_init(const struct device *dev) {
    struct behavior_mouse_jiggler_data *data = dev->data;

    data->dev = dev;
    data->active = false;
    data->moved_out = false;
    k_work_init_delayable(&data->work, jiggle_work_cb);

    return 0;
}

static const struct behavior_driver_api behavior_mouse_jiggler_driver_api = {
    .binding_pressed = on_keymap_binding_pressed,
    .binding_released = on_keymap_binding_released,
#if IS_ENABLED(CONFIG_ZMK_BEHAVIOR_METADATA)
    .get_parameter_metadata = zmk_behavior_get_empty_param_metadata,
#endif // IS_ENABLED(CONFIG_ZMK_BEHAVIOR_METADATA)
};

#define MJ_INST(n)                                                                                 \
    static struct behavior_mouse_jiggler_data behavior_mouse_jiggler_data_##n = {};                \
    static const struct behavior_mouse_jiggler_config behavior_mouse_jiggler_config_##n = {        \
        .interval_ms = DT_INST_PROP(n, interval_ms),                                               \
        .return_delay_ms = DT_INST_PROP(n, return_delay_ms),                                       \
        .distance = DT_INST_PROP(n, distance),                                                     \
    };                                                                                             \
    BEHAVIOR_DT_INST_DEFINE(n, behavior_mouse_jiggler_init, NULL,                                  \
                            &behavior_mouse_jiggler_data_##n, &behavior_mouse_jiggler_config_##n,  \
                            POST_KERNEL, CONFIG_KERNEL_INIT_PRIORITY_DEFAULT,                      \
                            &behavior_mouse_jiggler_driver_api);

DT_INST_FOREACH_STATUS_OKAY(MJ_INST)

#endif /* DT_HAS_COMPAT_STATUS_OKAY(DT_DRV_COMPAT) */
