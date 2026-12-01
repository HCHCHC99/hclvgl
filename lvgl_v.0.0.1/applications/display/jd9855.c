/**
 * @file    jd9855.c
 * @brief   JD9855 硬件 QSPI 四线驱动（HC32F460 DDL 3.0.0）
 * @note    依据 DDL 3.3.0 qspi_custom_mode 例程：
 *          - QSPI 初始化为 QSPI_RD_MD_CUSTOM_STANDARD_RD
 *          - 每阶段用 QSPI_CustomReadConfig 设置 IPRSL/APRSL/DPRSL
 *          - 命令：1 线 0x02 + 24bit 地址 {0x00, cmd, 0x00}
 *          - GRAM：1 线 0x32 + 24bit 地址 {0x00, 0x2C, 0x00}，随后 4 线 RGB565
 *          QSCK = HCLK/4 = 50MHz（JD9855 写周期上限 62.5MHz）。
 */

#include "jd9855.h"
#include "hc32_ll.h"
#include "hc32_ll_qspi.h"
#include "hc32_ll_gpio.h"
#include "hc32_ll_fcg.h"
#include <rtthread.h>
#include <stdlib.h>
#include <string.h>

#define JD9855_CS_LOW()     GPIO_ResetPins(JD9855_CS_PORT, JD9855_CS_PIN)
#define JD9855_CS_HIGH()    GPIO_SetPins(JD9855_CS_PORT, JD9855_CS_PIN)

#define JD9855_CMD_WRITE    (0x02U)
#define JD9855_CMD_QWRITE   (0x32U)
#define JD9855_ADDR_GRAM    (0x2CU)

/* 初始化命令表：{ 命令, 参数长度, 参数, 延时 ms } */
typedef struct {
    uint8_t  cmd;
    uint8_t  len;
    uint8_t  data[16];
    uint16_t delay_ms;
} jd9855_init_cmd_t;

static const jd9855_init_cmd_t s_jd9855_init_cmds[] = {
    /* 命令集切换：用户命令集（官方 panel init 开头固定发） */
    {0xFF, 3U, {0x20, 0x10, 0x00}, 0U},
    /* 0x0B = BGR + MX + MY，与 ESP32 LVGL 例程一致 */
    {0x36, 1U, {0x0B}, 0U},
    {0x3A, 1U, {0x55}, 0U},
    {0xDE, 1U, {0x00}, 0U},
    {0xDF, 2U, {0x98, 0x55}, 0U},
    {0xCE, 2U, {0x0D, 0x00}, 0U},
    {0xD8, 2U, {0x08, 0x00}, 0U},
    {0xB2, 1U, {0x30}, 0U},
    {0xB7, 4U, {0x01, 0x35, 0x01, 0x5D}, 0U},
    {0xBB, 6U, {0x1B, 0x64, 0xE3, 0x34, 0x3E, 0xF3}, 0U},
    {0xBC, 4U, {0x00, 0x1A, 0xF3, 0xC0}, 0U},
    {0xC0, 2U, {0x22, 0xC1}, 0U},
    {0xC3, 11U, {0x00, 0x01, 0x8D, 0x0B, 0x08, 0x48, 0x07, 0x04, 0x62, 0x30, 0x30}, 0U},
    {0xC4, 11U, {0x40, 0x00, 0xAD, 0x68, 0x37, 0x07, 0x04, 0x16, 0x43, 0x07, 0x04}, 0U},
    {0xC8, 16U, {0x3F, 0x2D, 0x22, 0x1D, 0x1D, 0x1F, 0x1B, 0x1C,
                 0x1B, 0x1B, 0x17, 0x0D, 0x09, 0x05, 0x01, 0x02}, 0U},
    {0xC8, 16U, {0x3F, 0x2D, 0x22, 0x1D, 0x1D, 0x1F, 0x1B, 0x1C,
                 0x1B, 0x1B, 0x17, 0x0D, 0x09, 0x05, 0x01, 0x02}, 0U},
    {0xD3, 2U, {0x28, 0x13}, 0U},
    {0xD9, 6U, {0x00, 0x00, 0xFF, 0x00, 0xF0, 0x00}, 0U},
    {0xDE, 1U, {0x01}, 0U},
    {0xB7, 8U, {0x17, 0xA7, 0x64, 0x3B, 0x06, 0x36, 0x18, 0x18}, 0U},
    {0xBE, 1U, {0x00}, 0U},
    {0xC1, 4U, {0x04, 0x40, 0x90, 0x08}, 0U},
    {0xC2, 4U, {0x00, 0x16, 0xDA, 0xE7}, 0U},
    {0xC4, 2U, {0x72, 0x12}, 0U},
    {0xC7, 6U, {0x00, 0x00, 0x02, 0x32, 0x10, 0x32}, 0U},
    {0xC8, 6U, {0x00, 0x00, 0x0B, 0x32, 0x12, 0x2E}, 0U},
    {0xC9, 5U, {0x00, 0x0A, 0x08, 0x06, 0x04}, 0U},
    {0xCA, 5U, {0x1E, 0x1F, 0x10, 0x17, 0x18}, 0U},
    {0xCB, 5U, {0x01, 0x0B, 0x09, 0x07, 0x05}, 0U},
    {0xCC, 5U, {0x1E, 0x1F, 0x11, 0x17, 0x18}, 0U},
    {0xCD, 5U, {0x31, 0x25, 0x27, 0x29, 0x2B}, 0U},
    {0xCE, 5U, {0x3F, 0x3E, 0x21, 0x37, 0x38}, 0U},
    {0xCF, 5U, {0x30, 0x24, 0x26, 0x28, 0x2A}, 0U},
    {0xD0, 5U, {0x3F, 0x3E, 0x20, 0x37, 0x38}, 0U},
    {0xD1, 5U, {0x06, 0x30, 0xA5, 0xDB, 0x30}, 0U},
    {0xD3, 6U, {0x3B, 0x08, 0x00, 0x00, 0x00, 0x00}, 0U},
    {0xD4, 6U, {0x67, 0x00, 0x00, 0x01, 0x00, 0x01}, 0U},
    {0xD5, 7U, {0x10, 0x10, 0x07, 0x07, 0x0F, 0x94, 0x26}, 0U},
    {0xD6, 3U, {0x00, 0x00, 0x40}, 0U},
    {0xD7, 3U, {0x01, 0x84, 0x20}, 0U},
    {0xDE, 1U, {0x02}, 0U},
    {0xB6, 1U, {0x1C}, 0U},
    {0xDE, 1U, {0x00}, 0U},
    {0x2A, 4U, {0x00, 0x00, 0x01, 0x67}, 0U},
    {0x2B, 4U, {0x00, 0x00, 0x01, 0x67}, 0U},
    {0x35, 0U, {0x00}, 0U},
    /* 0x0B = BGR + MX + MY；若显示方向相反改成 0x00 */
    {0x36, 1U, {0x0B}, 0U},
    {0x3A, 1U, {0x55}, 0U},
    {0xDE, 1U, {0x00}, 0U},
    {0x11, 0U, {0x00}, 120U},
    {0x29, 0U, {0x00}, 10U},
};

static uint8_t s_jd9855_inited = 0U;
/* 默认走 1 线 DCOM：手册明确 DCOM 不支持多线，先保证能点亮；
   需要试四线时在 MSH 执行 lcd_4line */
static uint8_t s_use_4line = 0U;

static void jd9855_qspi_wait_idle(void)
{
    uint32_t timeout = 2000000U;

    while (SET == QSPI_GetStatus(QSPI_FLAG_DIRECT_COMM_BUSY)) {
        if (timeout == 0U) {
            return;
        }
        timeout--;
    }
}

/* 1 线或 4 线阶段（依据 3.3.0 qspi_custom_mode 例程） */
static void jd9855_qspi_protocol(uint8_t use_4line)
{
    stc_qspi_custom_mode_t stcCustom;

    stcCustom.u32InstrProtocol = (use_4line != 0U) ? QSPI_INSTR_PROTOCOL_4LINE
                                                   : QSPI_INSTR_PROTOCOL_1LINE;
    stcCustom.u32AddrProtocol  = (use_4line != 0U) ? QSPI_ADDR_PROTOCOL_4LINE
                                                   : QSPI_ADDR_PROTOCOL_1LINE;
    stcCustom.u32DataProtocol  = (use_4line != 0U) ? QSPI_DATA_PROTOCOL_4LINE
                                                   : QSPI_DATA_PROTOCOL_1LINE;
    stcCustom.u8InstrCode      = 0U;
    (void)QSPI_CustomReadConfig(&stcCustom);
}

static void jd9855_qspi_write(const uint8_t *buf, uint32_t len)
{
    uint32_t i;

    for (i = 0U; i < len; i++) {
        QSPI_WriteDirectCommValue(buf[i]);
    }
    jd9855_qspi_wait_idle();
}

static void jd9855_qspi_begin(uint8_t use_4line)
{
    JD9855_CS_LOW();
    /* 重要：QSPI_CustomReadConfig 会写 CCMD，DCOM 下写非 QSCR/QSDCOM
       寄存器会退出直接通信模式。所以必须在进入 DCOM 之前配好协议。 */
    jd9855_qspi_protocol(use_4line);
    QSPI_EnterDirectCommMode();
}

static void jd9855_qspi_switch(uint8_t use_4line)
{
    jd9855_qspi_wait_idle();
    QSPI_ExitDirectCommMode();
    jd9855_qspi_protocol(use_4line);
    QSPI_EnterDirectCommMode();
}

static void jd9855_qspi_end(void)
{
    jd9855_qspi_wait_idle();
    QSPI_ExitDirectCommMode();
    JD9855_CS_HIGH();
}

/* 写命令：1 线 0x02 + 24bit 地址 + 参数 */
static void jd9855_cmd(uint8_t cmd, const uint8_t *param, uint32_t len)
{
    uint8_t header[4] = {JD9855_CMD_WRITE, 0x00U, cmd, 0x00U};

    jd9855_qspi_begin(0U);
    jd9855_qspi_write(header, sizeof(header));

    if ((param != RT_NULL) && (len != 0U)) {
        if (s_use_4line != 0U) {
            jd9855_qspi_switch(1U);
        }
        jd9855_qspi_write(param, len);
    }
    jd9855_qspi_end();
}

int32_t jd9855_init(void)
{
    stc_gpio_init_t stcGpioInit;
    stc_qspi_init_t stcQspiInit;
    uint32_t i;

    if (s_jd9855_inited != 0U) {
        return 0;
    }

    LL_PERIPH_WE(LL_PERIPH_GPIO | LL_PERIPH_FCG | LL_PERIPH_PWC_CLK_RMU);
    FCG_Fcg1PeriphClockCmd(FCG1_PERIPH_QSPI, ENABLE);

    /* QSPI SCK/IO0~IO3：复用功能 7，高驱动 */
    (void)GPIO_StructInit(&stcGpioInit);
    stcGpioInit.u16PinDrv = PIN_HIGH_DRV;
    (void)GPIO_Init(JD9855_QSPI_SCK_PORT, JD9855_QSPI_SCK_PIN, &stcGpioInit);
    (void)GPIO_Init(JD9855_QSPI_IO0_PORT, JD9855_QSPI_IO0_PIN, &stcGpioInit);
    (void)GPIO_Init(JD9855_QSPI_IO1_PORT, JD9855_QSPI_IO1_PIN, &stcGpioInit);
    (void)GPIO_Init(JD9855_QSPI_IO2_PORT, JD9855_QSPI_IO2_PIN, &stcGpioInit);
    (void)GPIO_Init(JD9855_QSPI_IO3_PORT, JD9855_QSPI_IO3_PIN, &stcGpioInit);

    GPIO_SetFunc(JD9855_QSPI_SCK_PORT, JD9855_QSPI_SCK_PIN, GPIO_FUNC_7);
    GPIO_SetFunc(JD9855_QSPI_IO0_PORT, JD9855_QSPI_IO0_PIN, GPIO_FUNC_7);
    GPIO_SetFunc(JD9855_QSPI_IO1_PORT, JD9855_QSPI_IO1_PIN, GPIO_FUNC_7);
    GPIO_SetFunc(JD9855_QSPI_IO2_PORT, JD9855_QSPI_IO2_PIN, GPIO_FUNC_7);
    GPIO_SetFunc(JD9855_QSPI_IO3_PORT, JD9855_QSPI_IO3_PIN, GPIO_FUNC_7);

    /* CS 由 GPIO 手动控制 */
    (void)GPIO_StructInit(&stcGpioInit);
    stcGpioInit.u16PinDir   = PIN_DIR_OUT;
    stcGpioInit.u16PinState = PIN_STAT_SET;
    stcGpioInit.u16PinDrv   = PIN_HIGH_DRV;
    (void)GPIO_Init(JD9855_CS_PORT, JD9855_CS_PIN, &stcGpioInit);

    /* 复位脚/背光脚 */
    (void)GPIO_StructInit(&stcGpioInit);
    stcGpioInit.u16PinDir   = PIN_DIR_OUT;
    stcGpioInit.u16PinState = PIN_STAT_SET;
    (void)GPIO_Init(JD9855_RST_PORT, JD9855_RST_PIN, &stcGpioInit);

    (void)GPIO_StructInit(&stcGpioInit);
    stcGpioInit.u16PinDir   = PIN_DIR_OUT;
    stcGpioInit.u16PinState = PIN_STAT_RST;
    (void)GPIO_Init(JD9855_BL_PORT, JD9855_BL_PIN, &stcGpioInit);

    /* TE：输入 */
    (void)GPIO_StructInit(&stcGpioInit);
    stcGpioInit.u16PinDir  = PIN_DIR_IN;
    stcGpioInit.u16PinAttr = PIN_ATTR_DIGITAL;
    (void)GPIO_Init(JD9855_TE_PORT, JD9855_TE_PIN, &stcGpioInit);

    LL_PERIPH_WP(LL_PERIPH_GPIO | LL_PERIPH_FCG | LL_PERIPH_PWC_CLK_RMU);

    /* 先点亮背光，便于区分是背光/供电问题还是 QSPI 初始化问题 */
    jd9855_backlight(1U);
    rt_kprintf("[LCD] qspi init start\r\n");

    /* QSPI：自定义标准读模式，Mode0，50MHz */
    (void)QSPI_StructInit(&stcQspiInit);
    stcQspiInit.u32ClockDiv     = QSPI_CLK_DIV4;
    stcQspiInit.u32SpiMode      = QSPI_SPI_MD0;
    stcQspiInit.u32PrefetchMode = QSPI_PREFETCH_MD_INVD;
    stcQspiInit.u32ReadMode     = QSPI_RD_MD_CUSTOM_STANDARD_RD;
    stcQspiInit.u32DummyCycle   = QSPI_DUMMY_CYCLE3;
    stcQspiInit.u32AddrWidth    = QSPI_ADDR_WIDTH_24BIT;
    stcQspiInit.u32SetupTime    = QSPI_QSSN_SETUP_ADVANCE_QSCK1P5;
    stcQspiInit.u32ReleaseTime  = QSPI_QSSN_RELEASE_DELAY_QSCK1P5;
    stcQspiInit.u32IntervalTime = QSPI_QSSN_INTERVAL_QSCK2;
    if (QSPI_Init(&stcQspiInit) != LL_OK) {
        rt_kprintf("[LCD] QSPI_Init failed\r\n");
        return -1;
    }

    /* 硬件复位 */
    JD9855_CS_HIGH();
    GPIO_ResetPins(JD9855_RST_PORT, JD9855_RST_PIN);
    rt_thread_mdelay(10U);
    GPIO_SetPins(JD9855_RST_PORT, JD9855_RST_PIN);
    rt_thread_mdelay(120U);

    for (i = 0U; i < (sizeof(s_jd9855_init_cmds) / sizeof(s_jd9855_init_cmds[0])); i++) {
        const jd9855_init_cmd_t *c = &s_jd9855_init_cmds[i];
        jd9855_cmd(c->cmd, (c->len != 0U) ? c->data : RT_NULL, c->len);
        if (c->delay_ms != 0U) {
            rt_thread_mdelay(c->delay_ms);
        }
    }

    jd9855_backlight(1U);
    s_jd9855_inited = 1U;
    rt_kprintf("[LCD] init done\r\n");
    return 0;
}

void jd9855_set_window(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1)
{
    uint16_t xs0 = (uint16_t)(x0 + JD9855_X_OFFSET);
    uint16_t ys0 = (uint16_t)(y0 + JD9855_Y_OFFSET);
    uint16_t xs1 = (uint16_t)(x1 + JD9855_X_OFFSET);
    uint16_t ys1 = (uint16_t)(y1 + JD9855_Y_OFFSET);
    uint8_t xs[4] = {(uint8_t)(xs0 >> 8), (uint8_t)xs0,
                     (uint8_t)(xs1 >> 8), (uint8_t)xs1};
    uint8_t ys[4] = {(uint8_t)(ys0 >> 8), (uint8_t)ys0,
                     (uint8_t)(ys1 >> 8), (uint8_t)ys1};

    jd9855_cmd(0x2AU, xs, sizeof(xs));
    jd9855_cmd(0x2BU, ys, sizeof(ys));
}

void jd9855_begin_pixels(void)
{
    uint8_t header[4];
    uint8_t use_4 = s_use_4line;

    if (use_4 != 0U) {
        /* 0x32 + 24bit 地址 0x002C00（四线写 GRAM） */
        header[0] = JD9855_CMD_QWRITE;
    } else {
        /* 1 线兼容路径：0x02 + 24bit 地址 0x002C00 */
        header[0] = JD9855_CMD_WRITE;
    }
    header[1] = 0x00U;
    header[2] = JD9855_ADDR_GRAM;
    header[3] = 0x00U;

    jd9855_qspi_begin(0U);
    jd9855_qspi_write(header, sizeof(header));
    if (use_4 != 0U) {
        jd9855_qspi_switch(1U);
    }
}

void jd9855_push_pixels(const uint16_t *pixels, uint32_t count)
{
    uint32_t i;

    for (i = 0U; i < count; i++) {
        uint16_t c = pixels[i];
        /* 直接写 DCOM，避免 -O0 下的函数调用开销 */
#if JD9855_SWAP_BYTES
        CM_QSPI->DCOM = (uint32_t)(uint8_t)(c >> 8);
        CM_QSPI->DCOM = (uint32_t)(uint8_t)c;
#else
        CM_QSPI->DCOM = (uint32_t)(uint8_t)c;
        CM_QSPI->DCOM = (uint32_t)(uint8_t)(c >> 8);
#endif
    }
}

void jd9855_end_pixels(void)
{
    jd9855_qspi_end();
}

void jd9855_write_pixels(const uint16_t *pixels, uint32_t count)
{
    jd9855_begin_pixels();
    jd9855_push_pixels(pixels, count);
    jd9855_end_pixels();
}

void jd9855_fill(uint16_t color)
{
    static uint16_t line[JD9855_WIDTH];
    uint32_t i;
    uint32_t y;

    for (i = 0U; i < JD9855_WIDTH; i++) {
        line[i] = color;
    }

    jd9855_set_window(0U, 0U, (uint16_t)(JD9855_WIDTH - 1U), (uint16_t)(JD9855_HEIGHT - 1U));
    jd9855_begin_pixels();
    for (y = 0U; y < JD9855_HEIGHT; y++) {
        jd9855_push_pixels(line, JD9855_WIDTH);
    }
    jd9855_end_pixels();
}

static void jd9855_fill_rect(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1, uint16_t color)
{
    static uint16_t line[JD9855_WIDTH];
    uint32_t w;
    uint32_t h;
    uint32_t i;

    if ((x0 >= JD9855_WIDTH) || (y0 >= JD9855_HEIGHT) || (x1 >= JD9855_WIDTH) || (y1 >= JD9855_HEIGHT) ||
        (x1 < x0) || (y1 < y0)) {
        return;
    }

    w = (uint32_t)(x1 - x0 + 1U);
    h = (uint32_t)(y1 - y0 + 1U);
    for (i = 0U; i < w; i++) {
        line[i] = color;
    }

    jd9855_set_window(x0, y0, x1, y1);
    jd9855_begin_pixels();
    for (i = 0U; i < h; i++) {
        jd9855_push_pixels(line, w);
    }
    jd9855_end_pixels();
}

uint8_t jd9855_te_level(void)
{
    return (GPIO_ReadInputPins(JD9855_TE_PORT, JD9855_TE_PIN) != 0U) ? 1U : 0U;
}

void jd9855_backlight(uint8_t on)
{
    if (on != 0U) {
        GPIO_SetPins(JD9855_BL_PORT, JD9855_BL_PIN);
    } else {
        GPIO_ResetPins(JD9855_BL_PORT, JD9855_BL_PIN);
    }
}

/* ============================================================
 * MSH 调试命令
 * ============================================================ */
static void cmd_lcd_init(int argc, char **argv)
{
    (void)argc;
    (void)argv;

    /* 强制回到 1 线并重新初始化，用于四线测试黑屏后的恢复 */
    s_use_4line = 0U;
    s_jd9855_inited = 0U;

    if (jd9855_init() == 0) {
        rt_kprintf("[LCD] JD9855 init OK, %ux%u QSPI 1-line\r\n", JD9855_WIDTH, JD9855_HEIGHT);
    } else {
        rt_kprintf("[LCD] JD9855 init FAILED\r\n");
    }
}
MSH_CMD_EXPORT_ALIAS(cmd_lcd_init, lcd_init, reinit JD9855 in 1-line mode);
MSH_CMD_EXPORT_ALIAS(cmd_lcd_init, lcd_reset, reinit JD9855 in 1-line mode);

static void cmd_lcd_fill(int argc, char **argv)
{
    uint16_t color = 0x0000U;

    if (argc >= 2) {
        color = (uint16_t)strtoul(argv[1], RT_NULL, 16);
    }
    if (jd9855_init() != 0) {
        rt_kprintf("[LCD] init failed\r\n");
        return;
    }
    jd9855_fill(color);
    rt_kprintf("[LCD] fill RGB565=0x%04X\r\n", color);
}
MSH_CMD_EXPORT_ALIAS(cmd_lcd_fill, lcd_fill, fill panel: lcd_fill <hex565>);

static void cmd_lcd_test(int argc, char **argv)
{
    (void)argc;
    (void)argv;

    if (jd9855_init() != 0) {
        rt_kprintf("[LCD] init failed\r\n");
        return;
    }

    jd9855_fill(0x0000U);
    /* 白色 2px 边框 */
    jd9855_fill_rect(0, 0, (uint16_t)(JD9855_WIDTH - 1U), 1U, 0xFFFFU);
    jd9855_fill_rect(0, (uint16_t)(JD9855_HEIGHT - 2U), (uint16_t)(JD9855_WIDTH - 1U), (uint16_t)(JD9855_HEIGHT - 1U), 0xFFFFU);
    jd9855_fill_rect(0, 0, 1U, (uint16_t)(JD9855_HEIGHT - 1U), 0xFFFFU);
    jd9855_fill_rect((uint16_t)(JD9855_WIDTH - 2U), 0, (uint16_t)(JD9855_WIDTH - 1U), (uint16_t)(JD9855_HEIGHT - 1U), 0xFFFFU);
    /* 中心十字：竖绿横红 */
    jd9855_fill_rect(178U, 0, 181U, (uint16_t)(JD9855_HEIGHT - 1U), 0x07E0U);
    jd9855_fill_rect(0, 178U, (uint16_t)(JD9855_WIDTH - 1U), 181U, 0xF800U);
    /* 四角 20x20 色块：红/绿/蓝/黄 */
    jd9855_fill_rect(20U, 20U, 39U, 39U, 0xF800U);
    jd9855_fill_rect(320U, 20U, 339U, 39U, 0x07E0U);
    jd9855_fill_rect(20U, 320U, 39U, 339U, 0x001FU);
    jd9855_fill_rect(320U, 320U, 339U, 339U, 0xFFE0U);

    rt_kprintf("[LCD] test pattern: %ux%u, border/cross/corners\r\n",
               JD9855_WIDTH, JD9855_HEIGHT);
}
MSH_CMD_EXPORT_ALIAS(cmd_lcd_test, lcd_test, draw screen geometry test pattern);

static void cmd_lcd_1line(int argc, char **argv)
{
    (void)argc;
    (void)argv;

    s_use_4line = 0U;
    s_jd9855_inited = 0U;
    if (jd9855_init() != 0) {
        rt_kprintf("[LCD] 1-line init failed\r\n");
        return;
    }
    jd9855_fill(0xF800U);
    rt_kprintf("[LCD] 1-line QSPI mode, fill red\r\n");
}
MSH_CMD_EXPORT_ALIAS(cmd_lcd_1line, lcd_1line, test hardware QSPI 1-line mode);

static void cmd_lcd_4line(int argc, char **argv)
{
    (void)argc;
    (void)argv;

    s_use_4line = 1U;
    s_jd9855_inited = 0U;
    if (jd9855_init() != 0) {
        rt_kprintf("[LCD] 4-line init failed\r\n");
        return;
    }
    jd9855_fill(0x001FU);
    rt_kprintf("[LCD] 4-line QSPI mode, fill blue (black screen -> run lcd_init)\r\n");
}
MSH_CMD_EXPORT_ALIAS(cmd_lcd_4line, lcd_4line, test hardware QSPI 4-line mode);

static void cmd_lcd_bl(int argc, char **argv)
{
    uint8_t on = 1U;

    if (argc >= 2) {
        on = (uint8_t)((atoi(argv[1]) != 0) ? 1U : 0U);
    }
    jd9855_backlight(on);
    rt_kprintf("[LCD] backlight %s\r\n", (on != 0U) ? "on" : "off");
}
MSH_CMD_EXPORT_ALIAS(cmd_lcd_bl, lcd_bl, backlight on/off: lcd_bl 0|1);

static void cmd_lcd_bench(int argc, char **argv)
{
    uint32_t frames = 20U;
    uint32_t t0;
    uint32_t t1;
    uint32_t i;

    if (argc >= 2) {
        frames = (uint32_t)strtoul(argv[1], RT_NULL, 0);
        if (frames == 0U) {
            frames = 1U;
        }
    }
    if (jd9855_init() != 0) {
        rt_kprintf("[LCD] init failed\r\n");
        return;
    }

    t0 = (uint32_t)rt_tick_get();
    for (i = 0U; i < frames; i++) {
        jd9855_fill((i & 1U) ? 0xF800U : 0x001FU);
    }
    t1 = (uint32_t)rt_tick_get();

    if (t1 > t0) {
        rt_kprintf("[LCD] %lu frames in %lu ms -> %lu fps, %lu ms/frame\r\n",
                   (unsigned long)frames, (unsigned long)(t1 - t0),
                   (unsigned long)(frames * 1000UL / (t1 - t0)),
                   (unsigned long)((t1 - t0) / frames));
    } else {
        rt_kprintf("[LCD] %lu frames < 1 ms (too fast to measure)\r\n", (unsigned long)frames);
    }
}
MSH_CMD_EXPORT_ALIAS(cmd_lcd_bench, lcd_bench, QSPI fill benchmark: lcd_bench [frames]);
