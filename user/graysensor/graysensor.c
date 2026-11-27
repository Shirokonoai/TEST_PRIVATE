#include "graysensor.h"

static uint8 gray_sensor_bits = 0;
void graysensor_init(void)
{
    gpio_init(GRAY_SENSOR_PIN_0, GPI, GPIO_HIGH, GPI_PULL_DOWN);
    gpio_init(GRAY_SENSOR_PIN_1, GPI, GPIO_HIGH, GPI_PULL_DOWN);
    gpio_init(GRAY_SENSOR_PIN_2, GPI, GPIO_HIGH, GPI_PULL_DOWN);
    gpio_init(GRAY_SENSOR_PIN_3, GPI, GPIO_HIGH, GPI_PULL_DOWN);
    gpio_init(GRAY_SENSOR_PIN_4, GPI, GPIO_HIGH, GPI_PULL_DOWN);
    gpio_init(GRAY_SENSOR_PIN_5, GPI, GPIO_HIGH, GPI_PULL_DOWN);
    gpio_init(GRAY_SENSOR_PIN_6, GPI, GPIO_HIGH, GPI_PULL_DOWN);
    gpio_init(GRAY_SENSOR_PIN_7, GPI, GPIO_HIGH, GPI_PULL_DOWN);
}

void graysensor_read(void)
{
    gray_sensor_bits = 0;
    gray_sensor_bits |= gpio_get_level(GRAY_SENSOR_PIN_0) << 0;
    gray_sensor_bits |= gpio_get_level(GRAY_SENSOR_PIN_1) << 1;
    gray_sensor_bits |= gpio_get_level(GRAY_SENSOR_PIN_2) << 2;
    gray_sensor_bits |= gpio_get_level(GRAY_SENSOR_PIN_3) << 3;
    gray_sensor_bits |= gpio_get_level(GRAY_SENSOR_PIN_4) << 4;
    gray_sensor_bits |= gpio_get_level(GRAY_SENSOR_PIN_5) << 5;
    gray_sensor_bits |= gpio_get_level(GRAY_SENSOR_PIN_6) << 6;
    gray_sensor_bits |= gpio_get_level(GRAY_SENSOR_PIN_7) << 7;
}

uint8 graysensor_get_data(void)
{
    return gray_sensor_bits;
}