# Importação e configuração do LVGL — STM32F746G-DISCO

Passos para o LVGL v8.4.0 compilar e rodar depois de reimportar a pasta.

## 1. Layout de pastas

```
Core/Application/libraries/
├── lv_conf.h            <- configuração (FICA AO LADO da pasta LVGL)
├── LVGL/                <- repositório do LVGL (use apenas src/)
│   ├── lvgl.h
│   └── src/...
└── lvgl_port/           <- porte criado para esta placa
    ├── lvgl_port.h
    └── lvgl_port.c
```

O `lvgl.h` procura o `lv_conf.h` em `../../lv_conf.h` (ou seja,
`libraries/lv_conf.h`). Por isso o arquivo **precisa** ficar em
`libraries/`, e não dentro de `LVGL/`.

## 2. Source folders (o que compilar)

No STM32CubeIDE, marque como *source folder* (Properties → C/C++ General →
Paths and Symbols → Source Location), ou garanta que o build inclua:

- `Core/Application/libraries/LVGL/src`   ✅ (todo o núcleo do LVGL)
- `Core/Application/libraries/lvgl_port`  ✅
- `Core/Application/dashboard`            ✅

**Exclua do build** (clique direito → Resource Configurations → Exclude
from Build) para evitar erros de compilação e gasto de memória:

- `Core/Application/libraries/LVGL/demos`
- `Core/Application/libraries/LVGL/examples`
- `Core/Application/libraries/LVGL/tests`

## 3. Include paths (-I)

Adicione (Paths and Symbols → Includes → GNU C **e** GNU C++):

- `Core/Application/libraries`            (para achar `lv_conf.h` e `LVGL/...`)
- `Core/Application/libraries/LVGL`       (para `#include "lvgl.h"`)
- `Core/Application/libraries/lvgl_port`
- `Core/Application/dashboard`
- `Core/Application`                      (para `BSP.hpp`)

## 4. lv_conf.h — já ajustado

- `LV_COLOR_DEPTH 16` (RGB565, casa com o LTDC).
- `LV_TICK_CUSTOM 1` usando `HAL_GetTick()` — não é preciso chamar
  `lv_tick_inc()` manualmente.

## 5. Pré-requisitos no main() (já gerados pelo CubeMX)

`lvgl_port_init()` assume que já rodaram, nesta ordem, antes dele:
`SystemClock_Config`, `MX_FMC_Init` (SDRAM), `MX_LTDC_Init`,
`MX_DMA2D_Init` e `MX_I2C3_Init` (touch). O wiring já chama
`lvgl_port_init()` em `StartDefaultTask`, antes de `Application_Start`.

## 6. Memória

- Draw buffers: 2 × (480 × 40 × 2 B) ≈ 75 KB em RAM interna.
- `LV_MEM_SIZE` = 48 KB (pool de objetos do LVGL).
- Se faltar RAM no link, reduza `DRAW_BUF_LINES` em `lvgl_port.c` ou
  `LV_MEM_SIZE` em `lv_conf.h`.

## 7. Se a D-Cache estiver ligada

Este projeto não habilita a D-Cache. Caso você ligue
(`SCB_EnableDCache()`), compile o porte com `-DLVGL_PORT_USE_DCACHE=1`
para limpar o cache do draw buffer antes do DMA2D.

## 8. Ajustes finos de touch

Se o toque aparecer espelhado/trocado, ajuste o mapeamento de X/Y em
`touchpad_read()` (`lvgl_port.c`). O endereço I2C da FT5336 nesta placa
é 0x38 (7 bits).
