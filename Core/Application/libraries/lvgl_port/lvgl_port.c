/**
 * @file lvgl_port.c
 * @brief Drivers de display (LTDC/DMA2D) e touch (FT5336) para o LVGL.
 *
 * Placa: STM32F746G-DISCO (painel 480x272 RGB565).
 */

#include "lvgl_port.h"

#include "lvgl.h"
#include "main.h"   /* handles HAL + macros dos pinos (LCD_DISP, LCD_BL_CTRL...) */

/* ------------------------------------------------------------------ *
 *  Handles criados pelo CubeMX em main.c                              *
 * ------------------------------------------------------------------ */
extern DMA2D_HandleTypeDef hdma2d;   /* cópia draw-buffer -> framebuffer */
extern I2C_HandleTypeDef   hi2c3;    /* barramento do touch FT5336       */

/* ------------------------------------------------------------------ *
 *  Parâmetros do painel                                              *
 * ------------------------------------------------------------------ */
#define LCD_WIDTH        480
#define LCD_HEIGHT       272
#define LCD_FB_ADDRESS   0xC0000000U   /* layer 0 do LTDC (vide MX_LTDC_Init) */

/* Altura (em linhas) de cada draw buffer parcial. >= 1/10 da tela. */
#define DRAW_BUF_LINES   40

/* Endereço I2C (8 bits) da FT5336 na Discovery (7 bits = 0x38). */
#define FT5336_I2C_ADDR  (0x38 << 1)

/* Defina 1 caso habilite a D-Cache (SCB_EnableDCache) no projeto. */
#ifndef LVGL_PORT_USE_DCACHE
#define LVGL_PORT_USE_DCACHE 0
#endif

/* ================================================================== *
 *  DISPLAY                                                           *
 * ================================================================== */

static lv_disp_draw_buf_t s_draw_buf;
static lv_color_t s_buf_1[LCD_WIDTH * DRAW_BUF_LINES];
static lv_color_t s_buf_2[LCD_WIDTH * DRAW_BUF_LINES];
static lv_disp_drv_t s_disp_drv;

/**
 * @brief Copia a área renderizada pelo LVGL para o framebuffer do LTDC.
 *
 * Usa o DMA2D em modo memória-para-memória (RGB565). Reconfigura o
 * offset de saída para "pular" o restante de cada linha do framebuffer.
 */
static void disp_flush(lv_disp_drv_t *drv, const lv_area_t *area, lv_color_t *color_p)
{
    const uint32_t w = (uint32_t)(area->x2 - area->x1 + 1);
    const uint32_t h = (uint32_t)(area->y2 - area->y1 + 1);

    /* Endereço de destino: pixel (x1, y1) no framebuffer (2 bytes/pixel). */
    const uint32_t dst = LCD_FB_ADDRESS +
                         2U * ((uint32_t)area->y1 * LCD_WIDTH + (uint32_t)area->x1);

#if LVGL_PORT_USE_DCACHE
    /* Garante que o que a CPU escreveu no draw buffer esteja na RAM. */
    SCB_CleanDCache_by_Addr((uint32_t *)color_p, (int32_t)(w * h * sizeof(lv_color_t)));
#endif

    hdma2d.Init.Mode         = DMA2D_M2M;
    hdma2d.Init.ColorMode    = DMA2D_OUTPUT_RGB565;
    hdma2d.Init.OutputOffset = LCD_WIDTH - w;            /* resto da linha */
    hdma2d.LayerCfg[1].InputColorMode = DMA2D_INPUT_RGB565;
    hdma2d.LayerCfg[1].InputOffset    = 0;
    hdma2d.LayerCfg[1].AlphaMode      = DMA2D_NO_MODIF_ALPHA;
    hdma2d.LayerCfg[1].InputAlpha     = 0xFF;

    HAL_DMA2D_Init(&hdma2d);
    HAL_DMA2D_ConfigLayer(&hdma2d, 1);
    HAL_DMA2D_Start(&hdma2d, (uint32_t)color_p, dst, w, h);
    HAL_DMA2D_PollForTransfer(&hdma2d, 100);

    /* Avisa o LVGL que o buffer já pode ser reutilizado. */
    lv_disp_flush_ready(drv);
}

static void disp_init(void)
{
    /* Liga o painel e o backlight (pinos definidos em main.h). */
    HAL_GPIO_WritePin(LCD_DISP_GPIO_Port,    LCD_DISP_Pin,    GPIO_PIN_SET);
    HAL_GPIO_WritePin(LCD_BL_CTRL_GPIO_Port, LCD_BL_CTRL_Pin, GPIO_PIN_SET);

    lv_disp_draw_buf_init(&s_draw_buf, s_buf_1, s_buf_2,
                          LCD_WIDTH * DRAW_BUF_LINES);

    lv_disp_drv_init(&s_disp_drv);
    s_disp_drv.draw_buf  = &s_draw_buf;
    s_disp_drv.flush_cb  = disp_flush;
    s_disp_drv.hor_res   = LCD_WIDTH;
    s_disp_drv.ver_res   = LCD_HEIGHT;
    lv_disp_drv_register(&s_disp_drv);
}

/* ================================================================== *
 *  TOUCH (FT5336)                                                    *
 * ================================================================== */

static lv_indev_drv_t s_indev_drv;
static lv_coord_t s_last_x = 0;
static lv_coord_t s_last_y = 0;

/**
 * @brief Lê um ponto de toque do FT5336 e entrega ao LVGL.
 *
 * Registradores: 0x02 = nº de toques; 0x03..0x06 = X/Y do ponto 1.
 * Em repouso, reporta RELEASED mantendo a última coordenada (exigência
 * do LVGL para detectar o "soltar").
 */
static void touchpad_read(lv_indev_drv_t *drv, lv_indev_data_t *data)
{
    (void)drv;
    uint8_t buf[5];

    if (HAL_I2C_Mem_Read(&hi2c3, FT5336_I2C_ADDR, 0x02,
                         I2C_MEMADD_SIZE_8BIT, buf, sizeof(buf), 10) == HAL_OK)
    {
        const uint8_t touches = buf[0] & 0x0Fu;

        if (touches > 0 && touches != 0x0Fu)
        {
            s_last_x = (lv_coord_t)(((buf[1] & 0x0Fu) << 8) | buf[2]);
            s_last_y = (lv_coord_t)(((buf[3] & 0x0Fu) << 8) | buf[4]);

            /* Limita à tela (proteção contra leituras espúrias). */
            if (s_last_x >= LCD_WIDTH)  s_last_x = LCD_WIDTH - 1;
            if (s_last_y >= LCD_HEIGHT) s_last_y = LCD_HEIGHT - 1;

            data->state = LV_INDEV_STATE_PRESSED;
        }
        else
        {
            data->state = LV_INDEV_STATE_RELEASED;
        }
    }
    else
    {
        data->state = LV_INDEV_STATE_RELEASED;
    }

    data->point.x = s_last_x;
    data->point.y = s_last_y;
}

static void indev_init(void)
{
    lv_indev_drv_init(&s_indev_drv);
    s_indev_drv.type    = LV_INDEV_TYPE_POINTER;
    s_indev_drv.read_cb = touchpad_read;
    lv_indev_drv_register(&s_indev_drv);
}

/* ================================================================== *
 *  ENTRADA PÚBLICA                                                   *
 * ================================================================== */

void lvgl_port_init(void)
{
    lv_init();
    disp_init();
    indev_init();
}
