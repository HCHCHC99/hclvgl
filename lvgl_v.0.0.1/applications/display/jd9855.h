/**
 * @file    jd9855.h
 * @brief   TK015F5785 1.55 寸 360x360 QSPI 圆屏（JD9855）硬件 QSPI 驱动
 * @note    使用 HC32F460 QSPI 外设四线模式（custom mode，参考 DDL 3.3.0
 *          qspi_custom_mode 例程）：命令 0x02 走 1 线，参数/像素走 4 线。
 *          QSCK = HCLK/4 = 50MHz（JD9855 写周期上限 62.5MHz）。
 *
 *          接线（HC32F460JETA / LQFP48，GPIO_FUNC_7）：
 *            SCK = PB14   CS = PB1
 *            D0  = PB13   D1 = PB12   D2 = PB10   D3 = PB2
 *            LCD_RST = PB0（低复位）
 *            LCD_TE  = PA8（输入，撕裂同步，当前仅预留）
 *            LCD_BL  = PB15（高电平点亮背光）
 */
#ifndef __JD9855_H__
#define __JD9855_H__

#include <stdint.h>
#include "hc32_ll.h"
#include "hc32_ll_qspi.h"
#include "hc32_ll_gpio.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ============================================================
 * 屏幕参数
 * ============================================================ */
#define JD9855_WIDTH                    (360U)
#define JD9855_HEIGHT                   (360U)

/* 若实际可视区域有偏移（例如 360x390 GRAM 取中间 360 行），在这里调 */
#define JD9855_X_OFFSET                 (0U)
#define JD9855_Y_OFFSET                 (0U)

/* ============================================================
 * QSPI 引脚（GPIO_FUNC_7）
 * ============================================================ */
#define JD9855_CS_PORT                  (GPIO_PORT_B)
#define JD9855_CS_PIN                   (GPIO_PIN_01)

#define JD9855_SCK_PORT                 (GPIO_PORT_B)
#define JD9855_SCK_PIN                  (GPIO_PIN_14)

#define JD9855_D0_PORT                  (GPIO_PORT_B)
#define JD9855_D0_PIN                   (GPIO_PIN_13)

#define JD9855_D1_PORT                  (GPIO_PORT_B)
#define JD9855_D1_PIN                   (GPIO_PIN_12)

#define JD9855_D2_PORT                  (GPIO_PORT_B)
#define JD9855_D2_PIN                   (GPIO_PIN_10)

#define JD9855_D3_PORT                  (GPIO_PORT_B)
#define JD9855_D3_PIN                   (GPIO_PIN_02)

/* 源码内使用的 QSPI 命名别名 */
#define JD9855_QSPI_SCK_PORT            JD9855_SCK_PORT
#define JD9855_QSPI_SCK_PIN             JD9855_SCK_PIN
#define JD9855_QSPI_IO0_PORT            JD9855_D0_PORT
#define JD9855_QSPI_IO0_PIN             JD9855_D0_PIN
#define JD9855_QSPI_IO1_PORT            JD9855_D1_PORT
#define JD9855_QSPI_IO1_PIN             JD9855_D1_PIN
#define JD9855_QSPI_IO2_PORT            JD9855_D2_PORT
#define JD9855_QSPI_IO2_PIN             JD9855_D2_PIN
#define JD9855_QSPI_IO3_PORT            JD9855_D3_PORT
#define JD9855_QSPI_IO3_PIN             JD9855_D3_PIN

/* ============================================================
 * 屏幕控制脚
 * ============================================================ */
#define JD9855_RST_PORT                 (GPIO_PORT_B)
#define JD9855_RST_PIN                  (GPIO_PIN_00)

#define JD9855_TE_PORT                  (GPIO_PORT_A)
#define JD9855_TE_PIN                   (GPIO_PIN_08)

#define JD9855_BL_PORT                  (GPIO_PORT_B)
#define JD9855_BL_PIN                   (GPIO_PIN_15)

/* 上电是否自动初始化（1=main 启动时初始化并清黑屏） */
#define JD9855_AUTO_INIT                (1)

/* RGB565 字节序：JD9855 期望高字节在前 */
#define JD9855_SWAP_BYTES               (1)

/* ============================================================
 * API
 * ============================================================ */
int32_t jd9855_init(void);
void    jd9855_set_window(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1);
void    jd9855_begin_pixels(void);
void    jd9855_push_pixels(const uint16_t *pixels, uint32_t count);
void    jd9855_end_pixels(void);
void    jd9855_write_pixels(const uint16_t *pixels, uint32_t count);
void    jd9855_fill(uint16_t color);
uint8_t jd9855_te_level(void);
void    jd9855_backlight(uint8_t on);

#ifdef __cplusplus
}
#endif

#endif /* __JD9855_H__ */
