#include "main.h"
#include "cmsis_gcc.h"
#include "stm32f446xx.h"
#include "stm32f4xx_hal_cortex.h"
#include <stdint.h>
#include <stdbool.h>

#define SYSTEM_CLOCK_MHZ 84000000UL 
#define TIMER_TICK_FREQ 10000UL // 10khz
#define PWM true
#define PWM_DC 30UL // Duty Cycle

void SystemClock_Config(void);

static void Led_init() {
  RCC->AHB1ENR |= RCC_AHB1ENR_GPIOAEN;
  (void)RCC->AHB1ENR;
  // Set mode AF
  if(PWM) {
  GPIOA->MODER &= ~GPIO_MODER_MODER5_Msk;
  GPIOA->MODER |= GPIO_MODER_MODER5_1;
  // Select AF
  // Register AFR[0] (AFRL) controls 0-7 pins. 
  // Each pin is 4 bits i.e. for 5 pin offset = 5 * 4
  // AF1 for TIM2_CH1 — 0001 in binary.
  // GPIOA->AFR[0] &= ~GPIO_AFRL_AFSEL5_Msk;
  // GPIOA->AFR[0] |= GPIO_AFRL_AFSEL5_0;
  GPIOA->AFR[0] &= ~(0xFUL << (5 * 4)); // Сначала очищаем 4 бита (обязательно!)
  GPIOA->AFR[0] |= (0x1UL << (5 * 4));  // Записываем 0001 (AF1)
  } else {
    // Set mode output
    GPIOA->MODER &= ~GPIO_MODER_MODER5_Msk;
    GPIOA->MODER |= GPIO_MODER_MODER5_0;
  }
}

static void Tim2_init() {
  RCC->APB1ENR |= RCC_APB1ENR_TIM2EN;
  (void)RCC->APB1ENR;
  // CPU = 84Mhz
  // Prescaler = 8400 - 1 -> 84 000 000 / 8400 = 10 000 hz -> 10 000 in one sec
  TIM2->PSC = (SYSTEM_CLOCK_MHZ / TIMER_TICK_FREQ) - 1UL;
  TIM2->ARR = 100UL - 1UL;  // Auto-Reload Register time reset

  if(PWM) {
    HAL_NVIC_DisableIRQ(TIM2_IRQn);
    TIM2->CCMR1 &= ~TIM_CCMR1_OC1M_Msk; // Select CCMR1 channel 1
    // Mode output is 0x00 [1:0]byte by default
    // Enable PWM MODE 1 (110) "while CNT < CCR" output 1.
    TIM2->CCMR1 &= ~0xFFFF; // reset
    TIM2->CCMR1 |= (0x6UL << TIM_CCMR1_OC1M_Pos);
    TIM2->CCMR1 |= TIM_CCMR1_OC1PE; // Enable preload
    TIM2->CCER |= TIM_CCER_CC1E; // Enable Capture/Compare Enable Register
    TIM2->CCR1 = PWM_DC; // Duty Cycle
  } else {
    TIM2->DIER &= ~TIM_DIER_UIE_Msk;
    TIM2->DIER |= TIM_DIER_UIE; // enable interrupt if CNT == ARR
    HAL_NVIC_EnableIRQ(TIM2_IRQn); // enable interrupt in NVIC
  }
  // enable timer
  TIM2->CR1 &= ~TIM_CR1_CEN_Msk;
  TIM2->CR1 |= TIM_CR1_CEN;
}

void TIM2_IRQHandler(void) {
  if(TIM2->SR & TIM_SR_UIF) {
    if(PWM) {
      TIM2->DIER &= ~TIM_DIER_UIE;
    } else {
      GPIOA->ODR ^= GPIO_ODR_ODR_5;
    }
  }

  TIM2->SR &= ~TIM_SR_UIF_Msk; // reset flag in status register
}

int main(void) {
  SystemClock_Config();
  Led_init();
  Tim2_init();
  while (1) {
    __NOP();
  }
}

/**
  * @brief System Clock Configuration
  * @retval None
  */
void SystemClock_Config(void) {
  RCC_OscInitTypeDef RCC_OscInitStruct = {0};
  RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};

  /** Configure the main internal regulator output voltage
  */
  __HAL_RCC_PWR_CLK_ENABLE();
  __HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE3);

  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSI;
  RCC_OscInitStruct.HSIState = RCC_HSI_ON;
  RCC_OscInitStruct.HSICalibrationValue = RCC_HSICALIBRATION_DEFAULT;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSI;
  RCC_OscInitStruct.PLL.PLLM = 16;
  RCC_OscInitStruct.PLL.PLLN = 336;
  RCC_OscInitStruct.PLL.PLLP = RCC_PLLP_DIV4;
  RCC_OscInitStruct.PLL.PLLQ = 2;
  RCC_OscInitStruct.PLL.PLLR = 2;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  /** Initializes the CPU, AHB and APB buses clocks
  */
  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK
                              |RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV2;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_2) != HAL_OK)
  {
    Error_Handler();
  }
}

/**
  * @brief  This function is executed in case of error occurrence.
  * @retval None
  */
void Error_Handler(void) {
  __disable_irq();
  while (1){
  }
}