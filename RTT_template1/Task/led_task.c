/**
 * @file    led_task.c
 * @brief   LED 1s 翻转任务（LED_PIN 见 led_task.h）
 * @note    独立线程（C 模式），低优先级，栈 TASK_STACK_LED。
 */
#include "led_task.h"
#include "hc32_drv_gpio.h"
#include <rtthread.h>

/* LED 亮灭控制（ISR/线程上下文均可调，单脚写原子）：on=1 亮(置低) / on=0 灭(置高) */
void Led_SetOn(uint8_t on)
{
    if (on != 0U) {
        Hc32_Gpio_Reset(LED_PORT, LED_PIN);     /* 亮 = 置低 */
    } else {
        Hc32_Gpio_Set(LED_PORT, LED_PIN);       /* 灭 = 置高 */
    }
}

static void led_thread_entry(void *param)
{
    (void)param;
    while (1) {
        Hc32_Gpio_Toggle(LED_PORT, LED_PIN);
        Task_Set_Beat();
        rt_thread_mdelay(LED_POLL_MS);
    }
}

void Led_Task_Start(void)
{
    /* 初始化 LED GPIO：推挽输出，初始高电平（上电常灭） */
    Output_GPIO_Init(LED_PORT, LED_PIN, GPIO_INIT_HIGH);

    (void)Task_Set_Create("led", led_thread_entry, RT_NULL,
                          LED_THREAD_STACK, LED_THREAD_PRIO, 2000U);
}

/* EOF */
