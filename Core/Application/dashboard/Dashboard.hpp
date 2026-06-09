#ifndef APP_DASHBOARD_DASHBOARD_HPP_
#define APP_DASHBOARD_DASHBOARD_HPP_

#include "SensorSample.hpp"

/**
 * @file Dashboard.hpp
 * @brief A VIEW da aplicação (consumidor único da fila).
 *
 * Apenas a task consumidora cria e atualiza estes widgets. Como o LVGL
 * NÃO é thread-safe, manter um único "dono" da UI é o que evita
 * concorrência no lado da tela: nenhuma outra task toca em objetos LVGL.
 *
 * Compilação:
 *   - Defina APP_DASHBOARD_USE_LVGL=1 (padrão) para usar widgets LVGL reais.
 *   - Defina APP_DASHBOARD_USE_LVGL=0 para um fallback que só registra os
 *     valores via Dashboard_LogHook (útil enquanto a tela não está ligada).
 */

#ifndef APP_DASHBOARD_USE_LVGL
#define APP_DASHBOARD_USE_LVGL 1
#endif

class Dashboard
{
public:
    Dashboard() = default;

    /** Cria os widgets na tela ativa. Chamar UMA vez, na task consumidora. */
    void init();

    /** Atualiza o campo correspondente à amostra. Só a task consumidora chama. */
    void update(const SensorSample& sample);

    /** Faz o LVGL desenhar. Chamar periodicamente na MESMA task consumidora. */
    void tick();

private:
    void setRainfall(float mm, uint32_t tick);
    void setWindSpeed(float ms, uint32_t tick);

#if APP_DASHBOARD_USE_LVGL
    void* m_rainValue = nullptr;  ///< lv_obj_t* label do valor de chuva.
    void* m_windValue = nullptr;  ///< lv_obj_t* label do valor de vento.
    void* m_rainBar   = nullptr;  ///< lv_obj_t* barra de chuva.
    void* m_windBar   = nullptr;  ///< lv_obj_t* barra de vento.
#endif
    bool  m_ready = false;
};

/**
 * @brief Hook fraco de log, sobrescrevível pelo usuário.
 *
 * Usado pelo fallback (APP_DASHBOARD_USE_LVGL=0) e também emitido junto
 * com a atualização da UI para facilitar depuração. Implementação padrão
 * é vazia; redefina em qualquer .cpp para enviar à UART, ITM, etc.
 */
extern "C" void Dashboard_LogHook(SensorId id, float value, uint32_t tick);

#endif /* APP_DASHBOARD_DASHBOARD_HPP_ */
