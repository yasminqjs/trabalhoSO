/*
 * LvglCpp.h
 *
 *  Created on: Jan 19, 2025
 *      Author: Samuel
 */

#ifndef _LVGL_LVGLCPP_H_
#define _LVGL_LVGLCPP_H_

#include "lvgl.h"
#include "BSP.hpp"
#include "selene.hpp"
#include "libraries.hpp"
#include "app/AppCommons.hpp"
#include "Devices/devices.hpp"

class LvglCpp
{
  using ReturnCode = selene::ReturnCode;
public:
  LvglCpp(lv_coord_t res_hor, lv_coord_t res_ver, lv_color_t *frame_1,
      lv_color_t *frame_2 = nullptr);
  ReturnCode initialize();

  void run()
  {
    lv_task_handler();
  }


private:
  lv_coord_t m_res_hor;
  lv_coord_t m_res_ver;
};

extern "C" void touchpad_read_cb(lv_indev_drv_t *indev_drv, lv_indev_data_t *indev_data);

#endif /* _LVGL_LVGLCPP_H_ */
