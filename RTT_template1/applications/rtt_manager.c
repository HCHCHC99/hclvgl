/**
 * @file    rtt_manager.c
 * @brief   RTT 打印开关管理（开关状态查询）
 */
#include "rtt_manager.h"

void RttManager_DumpSwitches(void)
{
    MAIN_D("[RTT_MGR] LED=%d FLASH=%d PARAM=%d TASK_STACK=%d RTT_PRINTF=%d",
           LED_PRINT_EN, FLASH_PRINT_EN, PARAM_PRINT_EN,
           TASK_STACK_PRINT_EN, RTT_PRINTF_EN);
}

/* EOF */
