/*
 * LvglCpp.cpp
 *
 *  Created on: Jan 19, 2025
 *      Author: Samuel
 */

#include "LvglCpp.hpp"

using namespace selene;

extern LTDC_HandleTypeDef hltdc;

static lv_color_t *frame_buff_1 = nullptr;
static lv_color_t *frame_buff_2 = nullptr;

lv_indev_t *indev_touchpad;

static void disp_flush(lv_disp_drv_t * disp_drv, const lv_area_t * area, lv_color_t * color_p)
{
  HAL_LTDC_SetAddress(&hltdc, (uint32_t)color_p, 0);
  /*IMPORTANT!!!
   *Inform the graphics library that you are ready with the flushing*/
  lv_disp_flush_ready(disp_drv);
}


//extern "C" __weak void touchpad_read_cb(lv_indev_drv_t *indev_drv, lv_indev_data_t *indev_data)
//{
//  (void)indev_drv; // Unused parameter
//  (void)indev_data; // Unused parameter
//}

void touchpad_read_cb(lv_indev_drv_t *indev_drv, lv_indev_data_t *indev_data)
{
  static bool click = false;
  static int16_t x = 0, y = 0;

  //dev_touch_read(&click, &x, &y);

  if(click)
  {
    indev_data->state = LV_INDEV_STATE_PRESSED;
  }
  else {
    indev_data->state = LV_INDEV_STATE_RELEASED;
  }

  /*Set the last pressed coordinates*/
  indev_data->point.x = x;
  indev_data->point.y = y;
}

LvglCpp::LvglCpp(lv_coord_t res_hor, lv_coord_t res_ver, lv_color_t *frame_1,
    lv_color_t *frame_2)
{
  m_res_hor = res_hor;
  m_res_ver = res_ver;
  frame_buff_1 = frame_1;
  frame_buff_2 = frame_2;
}


ReturnCode LvglCpp::initialize()
{

  lv_init();

  /*Initialize the display buffer*/
  static lv_disp_draw_buf_t draw_buf_dsc;
  lv_disp_draw_buf_init(&draw_buf_dsc, frame_buff_1, frame_buff_2, m_res_hor * m_res_ver);

  static lv_disp_drv_t disp_drv;                         /*Descriptor of a display driver*/
  lv_disp_drv_init(&disp_drv);                    /*Basic initialization*/

  /*Set up the functions to access to your display*/

  /*Set the resolution of the display*/
  disp_drv.hor_res = m_res_hor;
  disp_drv.ver_res = m_res_ver;

  /*Used to copy the buffer's content to the display*/
  disp_drv.flush_cb = disp_flush;
  disp_drv.direct_mode = true;
  disp_drv.full_refresh = true;
  /*Set a display buffer*/
  disp_drv.draw_buf = &draw_buf_dsc;

  /*Finally register the driver*/
  lv_disp_drv_register(&disp_drv);

  static lv_indev_drv_t indev_drv;
  lv_indev_drv_init(&indev_drv);
  indev_drv.type = LV_INDEV_TYPE_POINTER;
  indev_drv.read_cb = touchpad_read_cb;
  indev_touchpad = lv_indev_drv_register(&indev_drv);

  return ReturnCode::ANSWERED_REQUEST;
}

