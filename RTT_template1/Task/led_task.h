/**
 * @file    led_task.h
 * @brief   LED 1s 翻转任务。LED 极性：亮 = 置低，灭 = 置高。
 */
#ifndef __LED_TASK_H__
#define __LED_TASK_H__

#include <stdint.h>
#include "task_set.h"         /* 栈大小/优先级统一管理 */
#include "hc32_drv_gpio.h"    /* PH2_PORT / PH2_PIN */

/* 默认配置宏（统一放头文件） */
#define LED_POLL_MS         (1000U)      /* LED 翻转周期 ms */
#define LED_PORT            (PH2_PORT)   /* GPIO_PORT_H */
#define LED_PIN             (PH2_PIN)    /* GPIO_PIN_02 */
#define LED_THREAD_STACK    TASK_STACK_LED
#define LED_THREAD_PRIO     TASK_PRIO_LED
#define LED_THREAD_TICK     (10)

/* 初始化 LED GPIO（上电常灭）并启动翻转线程 */
void Led_Task_Start(void);

/* LED 亮灭控制（ISR/线程上下文均可调，单脚写原子）：on=1 亮(置低) / on=0 灭(置高) */
void Led_SetOn(uint8_t on);

#endif /* __LED_TASK_H__ */
