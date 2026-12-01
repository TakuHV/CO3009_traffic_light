#include "dht20.h"
#include "main.h"
#include "scheduler.h"

extern I2C_HandleTypeDef hi2c1;

#define DHT20_ADDR  (0x38 << 1)

static int16_t temp_x10, humi_x10;
static uint8_t valid = 0;
static uint8_t fail_cnt = 0;             /* số lần đọc lỗi liên tiếp */
#define DHT20_MAX_FAIL  3                /* 3 lần (~6 s) -> coi như mất cảm biến */

static void read_failed(void)
{
    if (fail_cnt < 255) fail_cnt++;
    if (fail_cnt >= DHT20_MAX_FAIL) valid = 0;   /* LCD sẽ hiện --.- */
}

static uint8_t crc8(const uint8_t *d, uint8_t n)
{
    uint8_t crc = 0xFF;
    for (uint8_t i = 0; i < n; i++) {
        crc ^= d[i];
        for (uint8_t b = 0; b < 8; b++)
            crc = (crc & 0x80) ? (uint8_t)((crc << 1) ^ 0x31) : (uint8_t)(crc << 1);
    }
    return crc;
}

static void dht20_read_result(void)      /* one-shot task */
{
    uint8_t d[7];
    if (HAL_I2C_Master_Receive(&hi2c1, DHT20_ADDR, d, 7, 20) != HAL_OK) { read_failed(); return; }
    if (d[0] & 0x80)                     { read_failed(); return; }   /* còn bận */
    if (crc8(d, 6) != d[6])              { read_failed(); return; }

    uint32_t raw_h = ((uint32_t)d[1] << 12) | ((uint32_t)d[2] << 4) | (d[3] >> 4);
    uint32_t raw_t = ((uint32_t)(d[3] & 0x0F) << 16) | ((uint32_t)d[4] << 8) | d[5];
    humi_x10 = (int16_t)((raw_h * 1000UL) >> 20);
    temp_x10 = (int16_t)(((raw_t * 2000UL) >> 20) - 500);
    valid = 1;
    fail_cnt = 0;
}

/* Khởi tạo lại thanh ghi hiệu chuẩn theo hướng dẫn của Aosong (chỉ khi status chưa đúng) */
static void reset_reg(uint8_t reg)
{
    uint8_t w[3] = {reg, 0x00, 0x00}, r[3];
    HAL_I2C_Master_Transmit(&hi2c1, DHT20_ADDR, w, 3, 20);
    HAL_Delay(5);
    HAL_I2C_Master_Receive(&hi2c1, DHT20_ADDR, r, 3, 20);
    HAL_Delay(10);
    w[0] = (uint8_t)(0xB0 | reg); w[1] = r[1]; w[2] = r[2];
    HAL_I2C_Master_Transmit(&hi2c1, DHT20_ADDR, w, 3, 20);
}

void dht20_init(void)
{
    HAL_Delay(100);                      /* DHT20 cần >= 100 ms sau khi cấp nguồn */
    uint8_t cmd = 0x71, st = 0;          /* đọc byte trạng thái */
    if (HAL_I2C_Master_Transmit(&hi2c1, DHT20_ADDR, &cmd, 1, 20) == HAL_OK &&
        HAL_I2C_Master_Receive(&hi2c1, DHT20_ADDR, &st, 1, 20) == HAL_OK &&
        (st & 0x18) != 0x18) {           /* chưa hiệu chuẩn: khởi tạo 3 thanh ghi */
        reset_reg(0x1B);
        reset_reg(0x1C);
        reset_reg(0x1E);
        HAL_Delay(10);
    }
}

void dht20_task(void)
{
    uint8_t cmd[3] = {0xAC, 0x33, 0x00}; /* trigger measurement */
    if (HAL_I2C_Master_Transmit(&hi2c1, DHT20_ADDR, cmd, 3, 20) == HAL_OK)
        SCH_Add_Task(dht20_read_result, 10, 0);   /* one-shot sau 100 ms (>= 80 ms) */
    else
        read_failed();
}

uint8_t dht20_is_valid(void)      { return valid; }
int16_t dht20_get_temp_x10(void)  { return temp_x10; }
int16_t dht20_get_humi_x10(void)  { return humi_x10; }
