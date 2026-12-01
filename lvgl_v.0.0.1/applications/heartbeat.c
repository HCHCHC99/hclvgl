/**
 * @file    heartbeat.c
 * @brief   RTT 心跳线程：每秒打印一次，用于判断系统是否卡死
 * @note    优先级高于 LVGL 线程（4 < 10），LVGL 卡在忙等里也能被抢占打印。
 */

#include "heartbeat.h"
#include <rtthread.h>

static rt_uint32_t s_hb_count = 0U;

static void heartbeat_thread_entry(void *param)
{
    (void)param;

    while (1) {
        rt_kprintf("[HB] alive cnt=%lu tick=%lu\r\n",
                   (unsigned long)s_hb_count,
                   (unsigned long)rt_tick_get());
        s_hb_count++;
        rt_thread_mdelay(1000U);
    }
}

int heartbeat_start(void)
{
    rt_thread_t tid = rt_thread_create("hb", heartbeat_thread_entry, RT_NULL,
                                       512U, 4U, 10U);
    if (tid == RT_NULL) {
        rt_kprintf("[HB] thread create failed\r\n");
        return -1;
    }
    rt_thread_startup(tid);
    rt_kprintf("[HB] started\r\n");
    return 0;
}
