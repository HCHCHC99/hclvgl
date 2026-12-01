/**
 * @file    main.c
 * @brief   系统入口：启动 LVGL 示例，MSH 控制台保持可用
 */

#include <rtthread.h>
#include "display/lv_port.h"
#include "heartbeat.h"

int main(void)
{
    rt_kprintf("[Main] MSH ready, console = jlinkRtt\r\n");

    (void)heartbeat_start();

    if (lvgl_demo_start() == 0) {
        rt_kprintf("[Main] LVGL task started\r\n");
    } else {
        rt_kprintf("[Main] LVGL task create failed\r\n");
    }

    while (1) {
        rt_thread_mdelay(1000);
    }
}
