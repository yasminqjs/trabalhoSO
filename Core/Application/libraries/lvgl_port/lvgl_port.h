#ifndef LVGL_PORT_H_
#define LVGL_PORT_H_

/**
 * @file lvgl_port.h
 * @brief Camada de portabilidade do LVGL para a placa STM32F746G-DISCO.
 *
 * Conecta o LVGL ao hardware da Discovery:
 *   - Display : painel RK043FN48H 480x272 RGB565 via LTDC, com o
 *               framebuffer em SDRAM (0xC0000000) e cópia por DMA2D.
 *   - Touch   : controladora capacitiva FT5336 via I2C3.
 *
 * Pré-requisitos (já feitos pelo CubeMX em main()):
 *   - SystemClock_Config, MX_FMC_Init (SDRAM), MX_LTDC_Init,
 *     MX_DMA2D_Init e MX_I2C3_Init devem ter rodado ANTES.
 *
 * Uso:
 *   lvgl_port_init();          // 1x, dentro de StartDefaultTask
 *   ... lv_task_handler() ...  // chamada periódica (feita pela DashboardTask)
 */

#ifdef __cplusplus
extern "C" {
#endif

/** Inicializa o LVGL e registra os drivers de display e de touch. */
void lvgl_port_init(void);

#ifdef __cplusplus
}
#endif

#endif /* LVGL_PORT_H_ */
