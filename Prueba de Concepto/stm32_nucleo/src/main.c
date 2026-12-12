#include "stm32l4xx_hal.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

#define MPU_ADDR        (0x68 << 1)
#define REG_WHO_AM_I    0x75
#define REG_PWR_MGMT_1  0x6B
#define REG_CONFIG      0x1A
#define REG_GYRO_CFG    0x1B
#define REG_ACCEL_CFG   0x1C
#define REG_ACCEL_XOUT  0x3B

#define CAL_SAMPLES     200
#define SAMPLE_MS       20      // 50 Hz
#define FILTER_ALPHA    0.98f
#define RAD_TO_DEG_F    57.2957795f

#define LAUNCH_G        1.60f   // Empujon para entrar a ASCENSO
#define DEPLOY_TILT_DEG 60.0f   // Inclinacion > 60 deg
#define DEPLOY_FREEFALL 0.35f   // |A| < 0.35 g
#define DEPLOY_DUR_MS   1000    // 1 segundo en DEPLOY
#define DESCENT_DUR_MS  10000   // 10 segundos en DESCENSO
#define SERVO_CLOSED    0
#define SERVO_OPEN      90

typedef enum {
    ST_BOOT = 0,
    ST_ARMED,
    ST_ASCENSO,
    ST_DEPLOY,
    ST_DESCENSO,
    ST_RECUPERACION
} MissionState;

static const char *state_name(MissionState s) {
    switch (s) {
        case ST_BOOT:         return "BOOT";
        case ST_ARMED:        return "ARMED";
        case ST_ASCENSO:      return "ASCENSO";
        case ST_DEPLOY:       return "DEPLOY";
        case ST_DESCENSO:     return "DESCENSO";
        case ST_RECUPERACION: return "RECUPERACION";
        default:              return "BOOT";
    }
}

static I2C_HandleTypeDef  hi2c1;
static UART_HandleTypeDef huart1;
static UART_HandleTypeDef huart2;
static TIM_HandleTypeDef  htim1;

static float gx_bias = 0.0f, gy_bias = 0.0f, gz_bias = 0.0f;

void SysTick_Handler(void) { HAL_IncTick(); }

static void uart_print(const char *msg) {
    HAL_UART_Transmit(&huart2, (uint8_t *)msg, (uint16_t)strlen(msg), 100);
}

static void SystemClock_Config(void) {
    RCC_OscInitTypeDef osc = {0};
    RCC_ClkInitTypeDef clk = {0};
    osc.OscillatorType = RCC_OSCILLATORTYPE_HSI;
    osc.HSIState = RCC_HSI_ON;
    osc.HSICalibrationValue = RCC_HSICALIBRATION_DEFAULT;
    osc.PLL.PLLState = RCC_PLL_NONE;
    HAL_RCC_OscConfig(&osc);

    clk.ClockType = RCC_CLOCKTYPE_HCLK | RCC_CLOCKTYPE_SYSCLK |
                    RCC_CLOCKTYPE_PCLK1 | RCC_CLOCKTYPE_PCLK2;
    clk.SYSCLKSource = RCC_SYSCLKSOURCE_HSI;
    clk.AHBCLKDivider = RCC_SYSCLK_DIV1;
    clk.APB1CLKDivider = RCC_HCLK_DIV1;
    clk.APB2CLKDivider = RCC_HCLK_DIV1;
    HAL_RCC_ClockConfig(&clk, FLASH_LATENCY_0);
}

static void GPIO_Init(void) {
    __HAL_RCC_GPIOA_CLK_ENABLE();
    __HAL_RCC_GPIOC_CLK_ENABLE();

    GPIO_InitTypeDef gpio = {0};
    gpio.Pin = GPIO_PIN_5;
    gpio.Mode = GPIO_MODE_OUTPUT_PP;
    gpio.Pull = GPIO_NOPULL;
    gpio.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(GPIOA, &gpio);

    gpio.Pin = GPIO_PIN_13; // Boton azul B1 (activo LOW)
    gpio.Mode = GPIO_MODE_INPUT;
    gpio.Pull = GPIO_NOPULL;
    HAL_GPIO_Init(GPIOC, &gpio);
}

static void USART2_Init(void) {
    __HAL_RCC_GPIOA_CLK_ENABLE();
    __HAL_RCC_USART2_CLK_ENABLE();
    GPIO_InitTypeDef gpio = {0};
    gpio.Pin = GPIO_PIN_2 | GPIO_PIN_3;
    gpio.Mode = GPIO_MODE_AF_PP;
    gpio.Pull = GPIO_NOPULL;
    gpio.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
    gpio.Alternate = GPIO_AF7_USART2;
    HAL_GPIO_Init(GPIOA, &gpio);

    huart2.Instance = USART2;
    huart2.Init.BaudRate = 115200;
    huart2.Init.WordLength = UART_WORDLENGTH_8B;
    huart2.Init.StopBits = UART_STOPBITS_1;
    huart2.Init.Parity = UART_PARITY_NONE;
    huart2.Init.Mode = UART_MODE_TX_RX;
    huart2.Init.HwFlowCtl = UART_HWCONTROL_NONE;
    huart2.Init.OverSampling = UART_OVERSAMPLING_16;
    HAL_UART_Init(&huart2);
}

static void USART1_Init(void) {
    __HAL_RCC_GPIOA_CLK_ENABLE();
    __HAL_RCC_USART1_CLK_ENABLE();
    GPIO_InitTypeDef gpio = {0};
    gpio.Pin = GPIO_PIN_9 | GPIO_PIN_10; // PA9=TX (D8), PA10=RX (D2)
    gpio.Mode = GPIO_MODE_AF_PP;
    gpio.Pull = GPIO_NOPULL;
    gpio.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
    gpio.Alternate = GPIO_AF7_USART1;
    HAL_GPIO_Init(GPIOA, &gpio);

    huart1.Instance = USART1;
    huart1.Init.BaudRate = 115200;
    huart1.Init.WordLength = UART_WORDLENGTH_8B;
    huart1.Init.StopBits = UART_STOPBITS_1;
    huart1.Init.Parity = UART_PARITY_NONE;
    huart1.Init.Mode = UART_MODE_TX_RX;
    huart1.Init.HwFlowCtl = UART_HWCONTROL_NONE;
    huart1.Init.OverSampling = UART_OVERSAMPLING_16;
    HAL_UART_Init(&huart1);
}

static void I2C1_Init(void) {
    __HAL_RCC_GPIOB_CLK_ENABLE();
    __HAL_RCC_I2C1_CLK_ENABLE();
    GPIO_InitTypeDef gpio = {0};
    gpio.Pin = GPIO_PIN_8 | GPIO_PIN_9;
    gpio.Mode = GPIO_MODE_AF_OD;
    gpio.Pull = GPIO_PULLUP;
    gpio.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
    gpio.Alternate = GPIO_AF4_I2C1;
    HAL_GPIO_Init(GPIOB, &gpio);

    hi2c1.Instance = I2C1;
    hi2c1.Init.Timing = 0x00303D5B;
    hi2c1.Init.AddressingMode = I2C_ADDRESSINGMODE_7BIT;
    HAL_I2C_Init(&hi2c1);
}

static void SERVO_TIM1_Init(void) {
    __HAL_RCC_GPIOA_CLK_ENABLE();
    __HAL_RCC_TIM1_CLK_ENABLE();
    GPIO_InitTypeDef gpio = {0};
    gpio.Pin = GPIO_PIN_8;
    gpio.Mode = GPIO_MODE_AF_PP;
    gpio.Pull = GPIO_NOPULL;
    gpio.Speed = GPIO_SPEED_FREQ_LOW;
    gpio.Alternate = GPIO_AF1_TIM1;
    HAL_GPIO_Init(GPIOA, &gpio);

    htim1.Instance = TIM1;
    htim1.Init.Prescaler = 16 - 1;
    htim1.Init.CounterMode = TIM_COUNTERMODE_UP;
    htim1.Init.Period = 20000 - 1;
    htim1.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
    htim1.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_ENABLE;
    HAL_TIM_PWM_Init(&htim1);

    TIM_OC_InitTypeDef oc = {0};
    oc.OCMode = TIM_OCMODE_PWM1;
    oc.Pulse = 500;
    oc.OCPolarity = TIM_OCPOLARITY_HIGH;
    HAL_TIM_PWM_ConfigChannel(&htim1, &oc, TIM_CHANNEL_1);
    HAL_TIM_PWM_Start(&htim1, TIM_CHANNEL_1);
}

static uint8_t servo_deg_current = SERVO_CLOSED;

static void servo_set_angle(uint8_t deg) {
    if (deg > 180) deg = 180;
    servo_deg_current = deg;
    uint32_t pulse_us = 500 + ((uint32_t)deg * 2000) / 180;
    __HAL_TIM_SET_COMPARE(&htim1, TIM_CHANNEL_1, pulse_us);
}

static int b1_pressed_edge(void) {
    static GPIO_PinState prev = GPIO_PIN_SET;
    static uint32_t last_press = 0;
    GPIO_PinState cur = HAL_GPIO_ReadPin(GPIOC, GPIO_PIN_13);
    int edge = 0;
    if (prev == GPIO_PIN_SET && cur == GPIO_PIN_RESET && (HAL_GetTick() - last_press) > 250) {
        edge = 1;
        last_press = HAL_GetTick();
    }
    prev = cur;
    return edge;
}

static HAL_StatusTypeDef mpu_write(uint8_t reg, uint8_t val) {
    return HAL_I2C_Mem_Write(&hi2c1, MPU_ADDR, reg, I2C_MEMADD_SIZE_8BIT, &val, 1, 100);
}

static HAL_StatusTypeDef mpu_read(uint8_t reg, uint8_t *buf, uint16_t len) {
    return HAL_I2C_Mem_Read(&hi2c1, MPU_ADDR, reg, I2C_MEMADD_SIZE_8BIT, buf, len, 100);
}

static int read_imu(float *ax, float *ay, float *az, float *gx, float *gy, float *gz) {
    uint8_t raw[14];
    if (mpu_read(REG_ACCEL_XOUT, raw, 14) != HAL_OK) return 0;
    *ax = (int16_t)((raw[0] << 8) | raw[1]) / 16384.0f;
    *ay = (int16_t)((raw[2] << 8) | raw[3]) / 16384.0f;
    *az = (int16_t)((raw[4] << 8) | raw[5]) / 16384.0f;
    *gx = (int16_t)((raw[8] << 8) | raw[9]) / 131.0f;
    *gy = (int16_t)((raw[10] << 8) | raw[11]) / 131.0f;
    *gz = (int16_t)((raw[12] << 8) | raw[13]) / 131.0f;
    return 1;
}

static void calibrate_gyro(void) {
    float ax, ay, az, gx, gy, gz, sx = 0, sy = 0, sz = 0;
    int valid = 0;
    uart_print("Calibrando giroscopio (2 s)...\r\n");
    for (int i = 0; i < CAL_SAMPLES; i++) {
        if (read_imu(&ax, &ay, &az, &gx, &gy, &gz)) { sx += gx; sy += gy; sz += gz; valid++; }
        if ((i % 10) == 0) HAL_GPIO_TogglePin(GPIOA, GPIO_PIN_5);
        HAL_Delay(10);
    }
    if (valid > 0) { gx_bias = sx / valid; gy_bias = sy / valid; gz_bias = sz / valid; }
    uart_print("STATE: BOOT. Presiona B1 para pasar a ARMED.\r\n");
}

int main(void) {
    HAL_Init();
    SystemClock_Config();
    GPIO_Init();
    USART2_Init();
    USART1_Init();
    I2C1_Init();
    SERVO_TIM1_Init();

    servo_set_angle(SERVO_CLOSED);
    HAL_Delay(200);

    uint8_t who = 0;
    if (mpu_read(REG_WHO_AM_I, &who, 1) != HAL_OK) {
        uart_print("ERROR: IMU no responde.\r\n");
        while (1) { HAL_GPIO_TogglePin(GPIOA, GPIO_PIN_5); HAL_Delay(100); }
    }

    mpu_write(REG_PWR_MGMT_1, 0x01);
    HAL_Delay(50);
    mpu_write(REG_CONFIG, 0x03);
    mpu_write(REG_GYRO_CFG, 0x00);
    mpu_write(REG_ACCEL_CFG, 0x00);
    HAL_Delay(50);

    calibrate_gyro();

    MissionState state = ST_BOOT;
    uint32_t state_t0 = HAL_GetTick();
    float roll = 0.0f, pitch = 0.0f, yaw = 0.0f;
    int first = 1, trig_cnt = 0;
    uint8_t tx_div = 0;
    uint32_t last_ms = HAL_GetTick();
    char line[160];

    while (1) {
        uint32_t now = HAL_GetTick();
        int b1 = b1_pressed_edge();

        // Transiciones por boton B1
        if (state == ST_BOOT && b1) {
            state = ST_ARMED;
            state_t0 = now;
            trig_cnt = 0;
            servo_set_angle(SERVO_CLOSED);
            uart_print("STATE: ARMED\r\n");
        } else if (state == ST_RECUPERACION && b1) {
            state = ST_BOOT;
            state_t0 = now;
            trig_cnt = 0;
            servo_set_angle(SERVO_CLOSED);
            uart_print("STATE: BOOT\r\n");
        }

        // Transiciones temporizadas: DEPLOY (1 s) -> DESCENSO (10 s) -> RECUPERACION
        if (state == ST_DEPLOY && (now - state_t0) >= DEPLOY_DUR_MS) {
            state = ST_DESCENSO;
            state_t0 = now;
            uart_print("STATE: DESCENSO\r\n");
        } else if (state == ST_DESCENSO && (now - state_t0) >= DESCENT_DUR_MS) {
            state = ST_RECUPERACION;
            state_t0 = now;
            uart_print("STATE: RECUPERACION (Presiona B1 para volver a BOOT)\r\n");
        }

        // Patron del LED segun estado
        if (state == ST_DEPLOY) HAL_GPIO_WritePin(GPIOA, GPIO_PIN_5, GPIO_PIN_SET);
        else if (state == ST_ARMED) HAL_GPIO_WritePin(GPIOA, GPIO_PIN_5, GPIO_PIN_RESET);
        else if (state == ST_BOOT) HAL_GPIO_WritePin(GPIOA, GPIO_PIN_5, ((now / 500) % 2) ? GPIO_PIN_SET : GPIO_PIN_RESET);
        else if (state == ST_ASCENSO) HAL_GPIO_WritePin(GPIOA, GPIO_PIN_5, ((now / 100) % 2) ? GPIO_PIN_SET : GPIO_PIN_RESET);
        else if (state == ST_DESCENSO) HAL_GPIO_WritePin(GPIOA, GPIO_PIN_5, ((now / 250) % 2) ? GPIO_PIN_SET : GPIO_PIN_RESET);
        else HAL_GPIO_WritePin(GPIOA, GPIO_PIN_5, ((now % 1000) < 120) ? GPIO_PIN_SET : GPIO_PIN_RESET);

        if ((now - last_ms) < SAMPLE_MS) continue;
        float dt = (now - last_ms) / 1000.0f;
        last_ms = now;

        float ax, ay, az, gx, gy, gz;
        if (!read_imu(&ax, &ay, &az, &gx, &gy, &gz)) continue;
        gx -= gx_bias; gy -= gy_bias; gz -= gz_bias;

        float amag = sqrtf(ax * ax + ay * ay + az * az);
        float roll_acc  = atan2f(ay, az) * RAD_TO_DEG_F;
        float pitch_acc = atan2f(-ax, sqrtf(ay * ay + az * az)) * RAD_TO_DEG_F;

        if (first) { roll = roll_acc; pitch = pitch_acc; yaw = 0.0f; first = 0; }
        else {
            roll  = FILTER_ALPHA * (roll  + gx * dt) + (1.0f - FILTER_ALPHA) * roll_acc;
            pitch = FILTER_ALPHA * (pitch + gy * dt) + (1.0f - FILTER_ALPHA) * pitch_acc;
            yaw  += gz * dt;
        }

        // Deteccion inercial en ARMED / ASCENSO
        if (state == ST_ARMED && amag > LAUNCH_G) {
            state = ST_ASCENSO;
            state_t0 = now;
            uart_print("STATE: ASCENSO\r\n");
        }
        if (state == ST_ARMED || state == ST_ASCENSO) {
            int tilt = (fabsf(roll) > DEPLOY_TILT_DEG) || (fabsf(pitch) > DEPLOY_TILT_DEG);
            int fall = (amag < DEPLOY_FREEFALL);
            if (tilt || fall) {
                if (++trig_cnt >= 5) {
                    state = ST_DEPLOY;
                    state_t0 = now;
                    servo_set_angle(SERVO_OPEN);
                    uart_print("STATE: DEPLOY (Servo 90 deg)\r\n");
                }
            } else {
                trig_cnt = 0;
            }
        }

        // Trama USB para visor_imu.py (50 Hz)
        snprintf(line, sizeof(line), "IMU,%lu,%ld,%ld,%ld,%ld,%ld,%ld,%ld,%ld,%ld\r\n",
                 (unsigned long)now, lroundf(roll*1000.0f), lroundf(pitch*1000.0f), lroundf(yaw*1000.0f),
                 lroundf(ax*1000.0f), lroundf(ay*1000.0f), lroundf(az*1000.0f),
                 lroundf(gx*1000.0f), lroundf(gy*1000.0f), lroundf(gz*1000.0f));
        uart_print(line);

        // Telemetria 10 Hz a ESP32-S3: TEL,ms,STATE,servo_deg,roll*10,pitch*10,yaw*10,amag*1000
        if (++tx_div >= 5) {
            tx_div = 0;
            char tel[112];
            snprintf(tel, sizeof(tel), "TEL,%lu,%s,%u,%ld,%ld,%ld,%ld\n",
                     (unsigned long)now, state_name(state), (unsigned)servo_deg_current,
                     lroundf(roll*10.0f), lroundf(pitch*10.0f), lroundf(yaw*10.0f),
                     lroundf(amag*1000.0f));
            HAL_UART_Transmit(&huart1, (uint8_t *)tel, (uint16_t)strlen(tel), 50);
        }
    }
}
