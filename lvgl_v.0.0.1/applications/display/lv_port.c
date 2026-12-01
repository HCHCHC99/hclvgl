/**
 * @file    lv_port.c
 * @brief   LVGL 8.3.11 移植：JD9855 QSPI 显示 + CST820 触摸 + 示例界面
 * @note    显示刷新使用 360x40 RGB565 局部缓冲；flush 内同步写完再通知 LVGL。
 */

#include "lv_port.h"
#include "lvgl.h"
#include "jd9855.h"
#include "cst820.h"
#include <rtthread.h>

#define LV_DRAW_BUF_LINES       (40U)
#define LV_DRAW_BUF_PIXELS      (JD9855_WIDTH * LV_DRAW_BUF_LINES)

/* 0 = 只初始化显示屏，不初始化触摸；调通显示后再改成 1 */
#define LV_PORT_USE_TOUCH       (0)

static lv_color_t s_draw_buf[LV_DRAW_BUF_PIXELS];
static lv_disp_draw_buf_t s_disp_buf;
static lv_disp_drv_t s_disp_drv;
#if LV_PORT_USE_TOUCH
static lv_indev_drv_t s_indev_drv;
#endif

#if LV_USE_LOG
static void lv_log_cb(const char *buf)
{
    rt_kprintf("%s", buf);
}
#endif

static void lv_disp_flush_cb(lv_disp_drv_t *drv, const lv_area_t *area, lv_color_t *color_p)
{
    uint32_t w = (uint32_t)(area->x2 - area->x1 + 1);
    uint32_t h = (uint32_t)(area->y2 - area->y1 + 1);

    jd9855_set_window((uint16_t)area->x1, (uint16_t)area->y1,
                      (uint16_t)area->x2, (uint16_t)area->y2);
    jd9855_write_pixels((const uint16_t *)color_p, w * h);

    lv_disp_flush_ready(drv);
}

#if LV_PORT_USE_TOUCH
static void lv_touch_read_cb(lv_indev_drv_t *drv, lv_indev_data_t *data)
{
    uint16_t x = 0U;
    uint16_t y = 0U;
    uint8_t pressed = 0U;

    (void)drv;

    if ((cst820_read(&x, &y, &pressed) == 0) && (pressed != 0U)) {
        data->point.x = (lv_coord_t)x;
        data->point.y = (lv_coord_t)y;
        data->state = LV_INDEV_STATE_PRESSED;
    } else {
        data->state = LV_INDEV_STATE_RELEASED;
    }
}
#endif

static int lv_port_disp_init(void)
{
    if (jd9855_init() != 0) {
        return -1;
    }
    /* 开机自检：先整屏填红。若这里仍黑，问题在 QSPI/背光/面板初始化；
       若能看到红再变暗，说明显示链路正常，问题在 LVGL UI 或触摸线程 */
    jd9855_fill(0xF800U);
    rt_thread_mdelay(80);

    lv_disp_draw_buf_init(&s_disp_buf, s_draw_buf, RT_NULL, LV_DRAW_BUF_PIXELS);

    lv_disp_drv_init(&s_disp_drv);
    s_disp_drv.hor_res  = JD9855_WIDTH;
    s_disp_drv.ver_res  = JD9855_HEIGHT;
    s_disp_drv.flush_cb = lv_disp_flush_cb;
    s_disp_drv.draw_buf = &s_disp_buf;
    lv_disp_drv_register(&s_disp_drv);

    return 0;
}

#if LV_PORT_USE_TOUCH
static int lv_port_indev_init(void)
{
    (void)cst820_init();

    lv_indev_drv_init(&s_indev_drv);
    s_indev_drv.type    = LV_INDEV_TYPE_POINTER;
    s_indev_drv.read_cb = lv_touch_read_cb;
    lv_indev_drv_register(&s_indev_drv);

    return 0;
}
#endif

static void lv_btn_event_cb(lv_event_t *e)
{
    static int count = 0;
    lv_obj_t *label = (lv_obj_t *)lv_event_get_user_data(e);

    count++;
    lv_label_set_text_fmt(label, "count: %d", count);
}

static void lv_slider_event_cb(lv_event_t *e)
{
    lv_obj_t *slider = lv_event_get_target(e);
    lv_obj_t *label = (lv_obj_t *)lv_event_get_user_data(e);

    lv_label_set_text_fmt(label, "value: %d", (int)lv_slider_get_value(slider));
}

static void lv_demo_ui(void)
{
    lv_obj_t *scr = lv_scr_act();

    lv_obj_set_style_bg_color(scr, lv_color_hex(0x0B1020), 0);
    lv_obj_set_style_bg_opa(scr, LV_OPA_COVER, 0);
    lv_obj_set_scrollbar_mode(scr, LV_SCROLLBAR_MODE_OFF);

    lv_obj_t *title = lv_label_create(scr);
    lv_label_set_text(title, "HC32F460 + LVGL 8.3");
    lv_obj_set_style_text_color(title, lv_color_hex(0x7FD4FF), 0);
    lv_obj_set_style_text_font(title, &lv_font_montserrat_20, 0);
    lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 22);

    lv_obj_t *count = lv_label_create(scr);
    lv_label_set_text(count, "count: 0");
    lv_obj_set_style_text_color(count, lv_color_white(), 0);
    lv_obj_align(count, LV_ALIGN_CENTER, 0, 55);

    lv_obj_t *btn = lv_btn_create(scr);
    lv_obj_set_size(btn, 180, 64);
    lv_obj_align(btn, LV_ALIGN_CENTER, 0, -20);
    lv_obj_add_event_cb(btn, lv_btn_event_cb, LV_EVENT_CLICKED, count);

    lv_obj_t *btn_label = lv_label_create(btn);
    lv_label_set_text(btn_label, "Click me");
    lv_obj_center(btn_label);

    lv_obj_t *slider = lv_slider_create(scr);
    lv_obj_set_width(slider, 220);
    lv_obj_align(slider, LV_ALIGN_BOTTOM_MID, 0, -55);
    lv_slider_set_range(slider, 0, 100);
    lv_slider_set_value(slider, 30, LV_ANIM_OFF);

    lv_obj_t *value = lv_label_create(scr);
    lv_label_set_text(value, "value: 30");
    lv_obj_set_style_text_color(value, lv_color_hex(0xB0C4DE), 0);
    lv_obj_align(value, LV_ALIGN_BOTTOM_MID, 0, -25);
    lv_obj_add_event_cb(slider, lv_slider_event_cb, LV_EVENT_VALUE_CHANGED, value);
}

static void lvgl_thread_entry(void *param)
{
    (void)param;

    lv_init();
#if LV_USE_LOG
    lv_log_register_print_cb(lv_log_cb);
#endif

    if (lv_port_disp_init() != 0) {
        rt_kprintf("[LVGL] display init failed\r\n");
        return;
    }
#if LV_PORT_USE_TOUCH
    (void)lv_port_indev_init();
#else
    rt_kprintf("[LVGL] display only, touch disabled\r\n");
#endif
    lv_demo_ui();

    rt_kprintf("[LVGL] demo started\r\n");
    while (1) {
        lv_timer_handler();
        rt_thread_mdelay(5U);
    }
}

int lvgl_demo_start(void)
{
    rt_thread_t tid = rt_thread_create("lvgl", lvgl_thread_entry, RT_NULL,
                                       8192U, 10U, 10U);
    if (tid == RT_NULL) {
        return -1;
    }
    rt_thread_startup(tid);
    return 0;
}
