/*
 * Copyright (c) 2006-2022, RT-Thread Development Team
 * Copyright (c) 2022, Xiaohua Semiconductor Co., Ltd.
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Change Logs:
 * Date           Author       Notes
 * 2022-04-28     CDT          first version
 */

#include <rtthread.h>
#include <rtdevice.h>
#include <board.h>
#include "common.h"
#include "rtt_manager.h"
#include "task_set.h"
#include "led_task.h"
#include "hc32_drv_timer.h"
#include "us_timer.h"

int main(void)
{
    MAIN_D("fw build 2026-12-01-clean");

    /* 时钟频率打印 + TMR6 us 时间基准初始化 */
    Print_All_Clock_Freq();
    UsTimer_Bind(&hc_us_timer_ops);
    UsTimer_Init();
    UsTimer_Start();

    /* 任务基础设施：饿死防护金丝雀 */
    Task_Set_Start();

    RttManager_DumpSwitches();

    Led_Task_Start();           /* LED 1s 翻转 */

    Task_Stack_Dump();          /* 打印各线程栈大小 + 总栈 + 堆余量 */

    while (1) {
        rt_thread_mdelay(1000);
        Task_Set_StarvationCheck();   /* 1s：周期任务心跳超时点名 */
        Task_Stack_Monitor();         /* 1s：栈哨兵水位监控，超阈值才打印 */
    }
}
