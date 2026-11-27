#ifndef __GRAYSENSOR_H__
#define __GRAYSENSOR_H__

#include "zf_common_headfile.h"

#define GRAY_SENSOR_PIN_0  (B3)
#define GRAY_SENSOR_PIN_1  (B10)
#define GRAY_SENSOR_PIN_2  (B5)
#define GRAY_SENSOR_PIN_3  (B24)
#define GRAY_SENSOR_PIN_4  (B27)
#define GRAY_SENSOR_PIN_5  (B18)
#define GRAY_SENSOR_PIN_6  (B19)
#define GRAY_SENSOR_PIN_7  (B2)

void graysensor_init(void);
void graysensor_read(void);
uint8 graysensor_get_data(void);

#endif