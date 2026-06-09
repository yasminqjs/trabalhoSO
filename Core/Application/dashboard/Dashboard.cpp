#include "Dashboard.hpp"

#include <stdio.h>

#if APP_DASHBOARD_USE_LVGL
#include "lvgl.h"
#endif

/**
 * @file Dashboard.cpp
 * @brief Implementação da view. Construída e atualizada por uma única task.
 */

/* Hook de log fraco: o usuário pode redefinir (sem 'weak') em outro .cpp. */
extern "C" __attribute__((weak))
void Dashboard_LogHook(SensorId /*id*/, float /*value*/, uint32_t /*tick*/)
{
    /* vazio por padrão */
}

#if APP_DASHBOARD_USE_LVGL

void Dashboard::init()
{
    lv_obj_t* scr = lv_scr_act();

    /* ----- Título ----- */
    lv_obj_t* title = lv_label_create(scr);
    lv_label_set_text(title, "Estacao Meteorologica");
    lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 8);

    /* ----- Bloco Chuva ----- */
    lv_obj_t* rainName = lv_label_create(scr);
    lv_label_set_text(rainName, "Chuva (mm)");
    lv_obj_align(rainName, LV_ALIGN_TOP_LEFT, 12, 50);

    lv_obj_t* rainValue = lv_label_create(scr);
    lv_label_set_text(rainValue, "--.- mm");
    lv_obj_align(rainValue, LV_ALIGN_TOP_LEFT, 12, 72);

    lv_obj_t* rainBar = lv_bar_create(scr);
    lv_obj_set_size(rainBar, 200, 16);
    lv_obj_align(rainBar, LV_ALIGN_TOP_LEFT, 12, 96);
    lv_bar_set_range(rainBar, 0, 100);   /* 0..100 mm */
    lv_bar_set_value(rainBar, 0, LV_ANIM_OFF);

    /* ----- Bloco Vento ----- */
    lv_obj_t* windName = lv_label_create(scr);
    lv_label_set_text(windName, "Vento (m/s)");
    lv_obj_align(windName, LV_ALIGN_TOP_LEFT, 12, 140);

    lv_obj_t* windValue = lv_label_create(scr);
    lv_label_set_text(windValue, "--.- m/s");
    lv_obj_align(windValue, LV_ALIGN_TOP_LEFT, 12, 162);

    lv_obj_t* windBar = lv_bar_create(scr);
    lv_obj_set_size(windBar, 200, 16);
    lv_obj_align(windBar, LV_ALIGN_TOP_LEFT, 12, 186);
    lv_bar_set_range(windBar, 0, 60);    /* 0..60 m/s */
    lv_bar_set_value(windBar, 0, LV_ANIM_OFF);

    m_rainValue = rainValue;
    m_windValue = windValue;
    m_rainBar   = rainBar;
    m_windBar   = windBar;
    m_ready     = true;
}

/* Formata 1 casa decimal sem depender de printf-float (-u _printf_float). */
static void format1f(char* buf, int len, float v, const char* unit)
{
    int whole = (int)v;
    int frac  = (int)((v - (float)whole) * 10.0f + 0.5f);
    if (frac < 0) frac = -frac;
    snprintf(buf, len, "%d.%d %s", whole, frac, unit);
}

void Dashboard::setRainfall(float mm, uint32_t tick)
{
    char buf[24];
    format1f(buf, sizeof(buf), mm, "mm");
    lv_label_set_text(static_cast<lv_obj_t*>(m_rainValue), buf);
    lv_bar_set_value(static_cast<lv_obj_t*>(m_rainBar), (int32_t)mm, LV_ANIM_ON);
    Dashboard_LogHook(SensorId::Rainfall, mm, tick);
}

void Dashboard::setWindSpeed(float ms, uint32_t tick)
{
    char buf[24];
    format1f(buf, sizeof(buf), ms, "m/s");
    lv_label_set_text(static_cast<lv_obj_t*>(m_windValue), buf);
    lv_bar_set_value(static_cast<lv_obj_t*>(m_windBar), (int32_t)ms, LV_ANIM_ON);
    Dashboard_LogHook(SensorId::WindSpeed, ms, tick);
}

void Dashboard::tick()
{
    lv_task_handler();
}

#else /* APP_DASHBOARD_USE_LVGL == 0 : fallback sem tela */

void Dashboard::init()
{
    m_ready = true;
}

void Dashboard::setRainfall(float mm, uint32_t tick)
{
    Dashboard_LogHook(SensorId::Rainfall, mm, tick);
}

void Dashboard::setWindSpeed(float ms, uint32_t tick)
{
    Dashboard_LogHook(SensorId::WindSpeed, ms, tick);
}

void Dashboard::tick()
{
    /* nada a desenhar no fallback */
}

#endif

void Dashboard::update(const SensorSample& sample)
{
    if (!m_ready)
    {
        return;
    }

    switch (sample.id)
    {
        case SensorId::Rainfall:
            setRainfall(sample.value, sample.tick);
            break;

        case SensorId::WindSpeed:
            setWindSpeed(sample.value, sample.tick);
            break;

        default:
            break;
    }
}
