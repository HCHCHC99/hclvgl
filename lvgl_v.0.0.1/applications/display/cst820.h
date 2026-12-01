/**
 * @file    cst820.h
 * @brief   TK015F5785 电容触摸（CST820）软件 I2C 驱动
 * @note    CST820 7 位地址 0x15（写 0x2A / 读 0x2B），坐标寄存器从 0x00 连读 8 字节。
 *
 *          接线（HC32F460JETA / LQFP48）：
 *            TP_SCL = PB11   TP_SDA = PA0
 *            TP_INT = PA1    TP_RST = PA2（模块 RST 未接 MCU 时把 CST820_USE_RST 置 0）
 */
#ifndef __CST820_H__
#define __CST820_H__

#include <stdint.h>
#include "hc32_ll.h"
#include "hc32_ll_gpio.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ============================================================
 * 引脚
 * ============================================================ */
#define CST820_SCL_PORT             (GPIO_PORT_B)
#define CST820_SCL_PIN              (GPIO_PIN_11)

#define CST820_SDA_PORT             (GPIO_PORT_A)
#define CST820_SDA_PIN              (GPIO_PIN_00)

#define CST820_INT_PORT             (GPIO_PORT_A)
#define CST820_INT_PIN              (GPIO_PIN_01)

#define CST820_RST_PORT             (GPIO_PORT_A)
#define CST820_RST_PIN              (GPIO_PIN_02)

/* 模块 RST 是否由 MCU 控制；仅 RC 复位时置 0 */
#define CST820_USE_RST              (1)

/* 方向修正：与屏幕方向保持一致后再调整 */
#define CST820_SWAP_XY              (0)
#define CST820_MIRROR_X             (0)
#define CST820_MIRROR_Y             (0)

#define CST820_I2C_DELAY_US         (2U)

/* ============================================================
 * API
 * ============================================================ */
int32_t cst820_init(void);
int32_t cst820_read(uint16_t *x, uint16_t *y, uint8_t *pressed);

#ifdef __cplusplus
}
#endif

#endif /* __CST820_H__ */
