/**
 * @file    rtt_manager.h
 * @brief   RTT 打印统一开关管理（各模块打印宏）
 * @note    在"开关区"把对应 _EN 置 0 即可关闭该模块打印，无需改业务代码；
 *          所有打印宏最终落到 rtt_log.h 的 MAIN_D（英文、不打印浮点）。
 */
#ifndef __RTT_MANAGER_H__
#define __RTT_MANAGER_H__

#include "RTT/rtt_log.h"

/* ===================== 开关区（1=启用 0=关闭） ===================== */
#define LED_PRINT_EN            0   /* LED：翻转打印（1s 一次，带 us 时间戳） */
#define FLASH_PRINT_EN          0   /* Flash 驱动：擦/写/解锁流程（量大，默认关） */
#define PARAM_PRINT_EN          1   /* 参数管理：加载/保存/默认值 */
#define TASK_STACK_PRINT_EN     0   /* 任务栈统一管理：各线程栈大小/总栈/堆余量 */
#define RTT_PRINTF_EN           0   /* RT-Thread rt_kprintf 重定向到 RTT（rt_hw_console_output） */

/* ===================== 各模块打印宏封装 ===================== */
#if LED_PRINT_EN
#define LED_PRINT(fmt, ...)         MAIN_D("[LED] " fmt, ##__VA_ARGS__)
#else
#define LED_PRINT(fmt, ...)         ((void)0)
#endif

#if FLASH_PRINT_EN
#define FLASH_PRINT(fmt, ...)       MAIN_D("[FLASH] " fmt, ##__VA_ARGS__)
#else
#define FLASH_PRINT(fmt, ...)       ((void)0)
#endif

#if PARAM_PRINT_EN
#define PARAM_PRINT(fmt, ...)       MAIN_D("[PARAM] " fmt, ##__VA_ARGS__)
#else
#define PARAM_PRINT(fmt, ...)       ((void)0)
#endif

#if TASK_STACK_PRINT_EN
#define TASK_STACK_PRINT(fmt, ...)  MAIN_D("[TASK_STACK] " fmt, ##__VA_ARGS__)
#else
#define TASK_STACK_PRINT(fmt, ...)  ((void)0)
#endif

#if RTT_PRINTF_EN
#define RTT_PRINTF(fmt, ...)    MAIN_D("[RT_PRINTF] " fmt, ##__VA_ARGS__)
#else
#define RTT_PRINTF(fmt, ...)    ((void)0)
#endif

/* 打印当前开关状态（调试用） */
void RttManager_DumpSwitches(void);

#endif /* __RTT_MANAGER_H__ */
