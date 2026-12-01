/**
 * @file    cst820.c
 * @brief   CST820 电容触摸软件 I2C 驱动（TK015F5785）
 * @note    只做轮询读取，不占用 EXTI；触摸坐标解析：
 *          buf[3] 高半字节 0x80 = 按下
 *          X = ((buf[3] & 0x0F) << 8) | buf[4]
 *          Y = ((buf[5] & 0x0F) << 8) | buf[6]
 */

#include "cst820.h"
#include "hc32_ll.h"
#include "hc32_ll_gpio.h"
#include <rtthread.h>
#include <rthw.h>
#include <stdlib.h>

#define CST820_ADDR_W               (0x2AU)
#define CST820_ADDR_R               (0x2BU)

#define SCL_H()                     GPIO_SetPins(CST820_SCL_PORT, CST820_SCL_PIN)
#define SCL_L()                     GPIO_ResetPins(CST820_SCL_PORT, CST820_SCL_PIN)
#define SDA_H()                     GPIO_SetPins(CST820_SDA_PORT, CST820_SDA_PIN)
#define SDA_L()                     GPIO_ResetPins(CST820_SDA_PORT, CST820_SDA_PIN)

static void cst820_delay(void)
{
    rt_hw_us_delay(CST820_I2C_DELAY_US);
}

static void cst820_sda_output(void)
{
    stc_gpio_init_t stcGpioInit;

    (void)GPIO_StructInit(&stcGpioInit);
    stcGpioInit.u16PinDir         = PIN_DIR_OUT;
    stcGpioInit.u16PinOutputType  = PIN_OUT_TYPE_NMOS;
    stcGpioInit.u16PullUp         = PIN_PU_ON;
    stcGpioInit.u16PinState       = PIN_STAT_SET;
    (void)GPIO_Init(CST820_SDA_PORT, CST820_SDA_PIN, &stcGpioInit);
}

/* SDA 开漏输出 + 上拉，读引脚电平即可；不要切方向，避免在 SCL 高时产生假停止位 */
static uint8_t cst820_sda_read(void)
{
    cst820_delay();
    return (GPIO_ReadInputPins(CST820_SDA_PORT, CST820_SDA_PIN) != 0U) ? 1U : 0U;
}

static void cst820_i2c_start(void)
{
    cst820_sda_output();
    SDA_H();
    SCL_H();
    cst820_delay();
    SDA_L();
    cst820_delay();
    SCL_L();
}

static void cst820_i2c_stop(void)
{
    SDA_L();
    SCL_L();
    cst820_delay();
    SCL_H();
    cst820_delay();
    SDA_H();
    cst820_delay();
}

static uint8_t cst820_i2c_write_byte(uint8_t byte)
{
    uint8_t i;
    uint8_t ack;

    for (i = 0U; i < 8U; i++) {
        if ((byte & 0x80U) != 0U) {
            SDA_H();
        } else {
            SDA_L();
        }
        cst820_delay();
        SCL_H();
        cst820_delay();
        SCL_L();
        byte <<= 1;
    }

    cst820_delay();
    SDA_H();
    cst820_delay();
    SCL_H();
    cst820_delay();
    ack = (cst820_sda_read() == 0U) ? 0U : 1U;   /* 0 = ACK, 1 = NACK */
    SCL_L();
    return ack;
}

static uint8_t cst820_i2c_read_byte(uint8_t ack)
{
    uint8_t i;
    uint8_t byte = 0U;

    SDA_H();                       /* 释放 SDA，由从机驱动 */
    for (i = 0U; i < 8U; i++) {
        SCL_L();
        cst820_delay();
        SCL_H();
        cst820_delay();
        byte <<= 1;
        if (cst820_sda_read() != 0U) {
            byte |= 1U;
        }
    }

    SCL_L();
    if (ack != 0U) {
        SDA_L();
    } else {
        SDA_H();
    }
    cst820_delay();
    SCL_H();
    cst820_delay();
    SCL_L();
    SDA_H();
    return byte;
}

int32_t cst820_init(void)
{
    stc_gpio_init_t stcGpioInit;

    LL_PERIPH_WE(LL_PERIPH_GPIO);

    /* SCL 推挽输出，SDA 开漏输出 */
    (void)GPIO_StructInit(&stcGpioInit);
    stcGpioInit.u16PinDir   = PIN_DIR_OUT;
    stcGpioInit.u16PinState = PIN_STAT_SET;
    (void)GPIO_Init(CST820_SCL_PORT, CST820_SCL_PIN, &stcGpioInit);

    (void)GPIO_StructInit(&stcGpioInit);
    stcGpioInit.u16PinDir        = PIN_DIR_OUT;
    stcGpioInit.u16PinOutputType = PIN_OUT_TYPE_NMOS;
    stcGpioInit.u16PullUp        = PIN_PU_ON;
    stcGpioInit.u16PinState      = PIN_STAT_SET;
    (void)GPIO_Init(CST820_SDA_PORT, CST820_SDA_PIN, &stcGpioInit);

    /* INT 输入上拉，轮询驱动暂不注册中断 */
    (void)GPIO_StructInit(&stcGpioInit);
    stcGpioInit.u16PinDir  = PIN_DIR_IN;
    stcGpioInit.u16PullUp  = PIN_PU_ON;
    stcGpioInit.u16PinAttr = PIN_ATTR_DIGITAL;
    (void)GPIO_Init(CST820_INT_PORT, CST820_INT_PIN, &stcGpioInit);

#if CST820_USE_RST
    (void)GPIO_StructInit(&stcGpioInit);
    stcGpioInit.u16PinDir   = PIN_DIR_OUT;
    stcGpioInit.u16PinState = PIN_STAT_RST;
    (void)GPIO_Init(CST820_RST_PORT, CST820_RST_PIN, &stcGpioInit);

    rt_thread_mdelay(10U);
    GPIO_SetPins(CST820_RST_PORT, CST820_RST_PIN);
    rt_thread_mdelay(100U);
#endif

    LL_PERIPH_WP(LL_PERIPH_GPIO);

    SCL_H();
    SDA_H();
    cst820_i2c_stop();
    rt_thread_mdelay(50U);
    return 0;
}

int32_t cst820_read(uint16_t *x, uint16_t *y, uint8_t *pressed)
{
    uint8_t buf[8];
    uint8_t i;

    if ((x == RT_NULL) || (y == RT_NULL) || (pressed == RT_NULL)) {
        return -1;
    }

    /* 寄存器地址 0x00 */
    cst820_i2c_start();
    if (cst820_i2c_write_byte(CST820_ADDR_W) != 0U) {
        cst820_i2c_stop();
        return -1;
    }
    (void)cst820_i2c_write_byte(0x00U);
    cst820_i2c_stop();

    /* 连读 8 字节 */
    cst820_i2c_start();
    if (cst820_i2c_write_byte(CST820_ADDR_R) != 0U) {
        cst820_i2c_stop();
        return -1;
    }
    for (i = 0U; i < sizeof(buf); i++) {
        buf[i] = cst820_i2c_read_byte((i < (sizeof(buf) - 1U)) ? 1U : 0U);
    }
    cst820_i2c_stop();

    if ((buf[3] & 0xF0U) == 0x80U) {
        uint16_t tx = (uint16_t)((((uint16_t)buf[3] & 0x0FU) << 8) | buf[4]);
        uint16_t ty = (uint16_t)((((uint16_t)buf[5] & 0x0FU) << 8) | buf[6]);

#if CST820_SWAP_XY
        uint16_t tmp = tx;
        tx = ty;
        ty = tmp;
#endif
#if CST820_MIRROR_X
        tx = (uint16_t)(359U - tx);
#endif
#if CST820_MIRROR_Y
        ty = (uint16_t)(359U - ty);
#endif

        *x = tx;
        *y = ty;
        *pressed = 1U;
    } else {
        *pressed = 0U;
    }

    return 0;
}

/* ============================================================
 * MSH 调试命令
 * ============================================================ */
static void cmd_touch(int argc, char **argv)
{
    uint16_t x = 0U;
    uint16_t y = 0U;
    uint8_t pressed = 0U;

    (void)argc;
    (void)argv;

    if (cst820_init() != 0) {
        rt_kprintf("[TP] init failed\r\n");
        return;
    }
    if (cst820_read(&x, &y, &pressed) != 0) {
        rt_kprintf("[TP] no ACK (check SCL/SDA wiring)\r\n");
        return;
    }
    if (pressed != 0U) {
        rt_kprintf("[TP] pressed x=%u y=%u\r\n", (unsigned)x, (unsigned)y);
    } else {
        rt_kprintf("[TP] released\r\n");
    }
}
MSH_CMD_EXPORT_ALIAS(cmd_touch, touch, read CST820 touch once);

static void cmd_touch_loop(int argc, char **argv)
{
    uint32_t secs = 10U;
    uint32_t end;
    uint16_t x = 0U;
    uint16_t y = 0U;
    uint8_t pressed = 0U;

    if (argc >= 2) {
        secs = (uint32_t)strtoul(argv[1], RT_NULL, 0);
        if (secs == 0U) {
            secs = 1U;
        }
    }

    (void)cst820_init();
    end = (uint32_t)rt_tick_get() + secs * 1000U;
    rt_kprintf("[TP] poll %lu s, touch the panel...\r\n", (unsigned long)secs);

    while ((int32_t)(end - (uint32_t)rt_tick_get()) > 0) {
        if (cst820_read(&x, &y, &pressed) == 0) {
            if (pressed != 0U) {
                rt_kprintf("[TP] x=%u y=%u\r\n", (unsigned)x, (unsigned)y);
            }
        } else {
            rt_kprintf("[TP] NACK (check SCL/SDA/address)\r\n");
            rt_thread_mdelay(200U);
        }
        rt_thread_mdelay(50U);
    }
    rt_kprintf("[TP] done\r\n");
}
MSH_CMD_EXPORT_ALIAS(cmd_touch_loop, touch_loop, poll CST820 for N seconds);

static void cmd_i2c_scan(int argc, char **argv)
{
    uint16_t addr;

    (void)argc;
    (void)argv;

    (void)cst820_init();
    rt_kprintf("[I2C] scan 0x08..0x77\r\n");
    for (addr = 0x08U; addr < 0x78U; addr++) {
        cst820_i2c_start();
        if (cst820_i2c_write_byte((uint8_t)(addr << 1)) == 0U) {
            rt_kprintf("[I2C] ACK 0x%02X\r\n", (unsigned)addr);
        }
        cst820_i2c_stop();
    }
    rt_kprintf("[I2C] scan done\r\n");
}
MSH_CMD_EXPORT_ALIAS(cmd_i2c_scan, i2c_scan, scan I2C bus addresses);
