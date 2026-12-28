/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : Main program body
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2026 STMicroelectronics.
  * All rights reserved.
  *
  * This software is licensed under terms that can be found in the LICENSE file
  * in the root directory of this software component.
  * If no LICENSE file comes with this software, it is provided AS-IS.
  *
  ******************************************************************************
  */
/* USER CODE END Header */
/* Includes ------------------------------------------------------------------*/
#include "main.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include "string.h"
#include <stdio.h>
#include "max7219.h"
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */
#define EEPROM_MAGIC_ADDR   DATA_EEPROM_BASE
#define EEPROM_VAR_ADDR  (DATA_EEPROM_BASE + 0x04)
#define EEPROM_MAGIC_KEY    0xA85B1234UL
#define DEFAULT_VALUE   36000
#define DIGIT_BRIGHTNESS 15
/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/
ADC_HandleTypeDef hadc;

RTC_HandleTypeDef hrtc;

SPI_HandleTypeDef hspi1;

UART_HandleTypeDef huart2;

/* USER CODE BEGIN PV */
volatile bool RTC_Event = 0;
volatile uint8_t PowerFail_Event = 0;
uint16_t CDSecond = 0;
uint32_t t0,t1=0,t4=0,t5=0;
uint8_t msg[40]="";
uint8_t state = 0;
bool shortBeepOn = 0;
/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_ADC_Init(void);
static void MX_RTC_Init(void);
static void MX_SPI1_Init(void);
static void MX_USART2_UART_Init(void);
/* USER CODE BEGIN PFP */
uint8_t getSecond(void){
	return CDSecond % 60;
}

uint8_t getMinute(void){
	return (CDSecond%3600)/60;
}

uint8_t getHour(void){
	return CDSecond/3600;
}

void showTime(uint8_t hour, uint8_t minute, uint8_t second){
	  //max7219_Clean();
	  max7219_PrintDigit(1, second/10, false);
	  max7219_PrintDigit(2, second%10, false);
	  max7219_PrintDigit(3, minute/10, false);
	  max7219_PrintDigit(4, minute%10, false);
	  max7219_PrintDigit(5, hour/10, false);
	  max7219_PrintDigit(6, hour%10, false);
}

bool handleButton(void){
	//This function is called to know whether the button has been pressed or not
	//The on-board capacitor helps debounce but we add a digital debounce too
	const uint8_t debounceTime = 100;
	bool returnValue = false;
	static bool BP = 0;
	static bool lastBP = 0;
	static uint32_t t2,t3=0;

	BP = HAL_GPIO_ReadPin(START_STOP_BP_GPIO_Port, START_STOP_BP_Pin);

	t2 = HAL_GetTick();
	if(BP==0 && lastBP!=BP && t2-t3>debounceTime){
		returnValue = true;
		t3 = t2;
	}
	lastBP = BP;
	return returnValue;
}

HAL_StatusTypeDef EEPROM_WriteU32(uint32_t address, uint32_t value)
{
	//This function writes a value in the EEPROM
	//In our case, the address is either the magic word's address or the remaining seconds' address
    HAL_StatusTypeDef status;
    status = HAL_FLASHEx_DATAEEPROM_Unlock();
    if (status != HAL_OK)
        return status;

    __HAL_FLASH_CLEAR_FLAG(FLASH_FLAG_EOP |
                           FLASH_FLAG_WRPERR |
                           FLASH_FLAG_PGAERR |
                           FLASH_FLAG_SIZERR);

    status = HAL_FLASHEx_DATAEEPROM_Program(
        FLASH_TYPEPROGRAMDATA_WORD,
        address,
        value
    );

    HAL_FLASHEx_DATAEEPROM_Lock();
    return status;
}

uint32_t EEPROM_ReadU32(uint32_t address)
{
	//Not that hard to understand what this function does, it isn't even necessary but it makes the code pretty
    return *(__IO uint32_t *)address;
}

uint16_t EEPROM_Init_And_Read(void)
{
	//This function is run once at the beginning
	//It's used to know if the program is run for the first time,
	//if so, time is set to DEFAULT_VALUE, else, time is recovered from last extinction
	//To force the remaining time be DEFAULT_VALUE, just change EEPROM_MAGIC_KEY's value
    if (EEPROM_ReadU32(EEPROM_MAGIC_ADDR) != EEPROM_MAGIC_KEY)
    {
        EEPROM_WriteU32(EEPROM_VAR_ADDR, (uint32_t)DEFAULT_VALUE);
        EEPROM_WriteU32(EEPROM_MAGIC_ADDR, EEPROM_MAGIC_KEY);
    }
    return (uint16_t)EEPROM_ReadU32(EEPROM_VAR_ADDR);
}

void shortBeep(void){
	//Not the optimal way to do this, but it does work
	t4 = HAL_GetTick();
	shortBeepOn = 1;
	HAL_GPIO_WritePin(BUZZER_GPIO_Port, BUZZER_Pin, SET);
}

uint32_t analog_read(ADC_HandleTypeDef *hadc) {
	//Okay I'll admit it, I'm nostalgic from Arduino's simple analog_read() function
	//This is definitely not the best way to do this, but once again, it does work well enough in this case
	//The time is already handled by the RTC so we don't mind a little bit of code adding some ns to every loop iteration
    uint32_t value = 0;
    if (HAL_ADC_Start(hadc) != HAL_OK) return 0;
    if (HAL_ADC_PollForConversion(hadc, 100) == HAL_OK) {
        value = HAL_ADC_GetValue(hadc);
    }
    HAL_ADC_Stop(hadc);
    return value;
}
/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */

/* USER CODE END 0 */

/**
  * @brief  The application entry point.
  * @retval int
  */
int main(void)
{

  /* USER CODE BEGIN 1 */

  /* USER CODE END 1 */

  /* MCU Configuration--------------------------------------------------------*/

  /* Reset of all peripherals, Initializes the Flash interface and the Systick. */
  HAL_Init();

  /* USER CODE BEGIN Init */

  /* USER CODE END Init */

  /* Configure the system clock */
  SystemClock_Config();

  /* USER CODE BEGIN SysInit */

  /* USER CODE END SysInit */

  /* Initialize all configured peripherals */
  MX_GPIO_Init();
  MX_ADC_Init();
  MX_RTC_Init();
  MX_SPI1_Init();
  MX_USART2_UART_Init();
  /* USER CODE BEGIN 2 */
  max7219_Init(DIGIT_BRIGHTNESS);
  max7219_Turn_On();
  max7219_Clean();
  CDSecond = EEPROM_Init_And_Read();
  //CDSecond = 60;  //Use for testing
  showTime(getHour(), getMinute(), getSecond());
  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
	  t0 = HAL_GetTick();
	  bool BPPressed = handleButton();
	  if(shortBeepOn && t0-t4>100){
		  shortBeepOn = 0;
		  HAL_GPIO_WritePin(BUZZER_GPIO_Port, BUZZER_Pin, RESET);
	  }

	  switch (state){
		  case 0:
			  //Nothing happens, the clock is idling, waiting for the start/stop button to be pressed
			  if(BPPressed && CDSecond>0){
				  shortBeep();
				  state = 1;
			  }
			  break;
		  case 1:
			  //The clock is counting down
			  //If the start/stop button is pressed, or the power goes out, the clock saves the time and goes back to state 0
			  static bool powerFailDetected = false;
			  if(analog_read(&hadc)<2791 && !powerFailDetected){
				  powerFailDetected = true;
				  EEPROM_WriteU32(EEPROM_VAR_ADDR, (uint32_t)CDSecond);
				  state = 0;
			  }
			  if(RTC_Event){
				  //The countdown is handled by an RTC event, so that is stays accurate no matter what happens in the loop
				  RTC_Event = 0;
				  CDSecond--;
				  showTime(getHour(), getMinute(), getSecond());
			  }
			  if(BPPressed){
				  EEPROM_WriteU32(EEPROM_VAR_ADDR, (uint32_t)CDSecond);
				  shortBeep();
				  state = 0;
			  }
			  if(CDSecond==0){
				  EEPROM_WriteU32(EEPROM_VAR_ADDR, (uint32_t)CDSecond);
				  state = 2;
			  }
			  break;
		  case 2:
			  //What happens when the countdown reaches 0
			  //It just beep and stops when the button is pressed
			  static bool blinkState=0;
			  if(t0-t5>100){
				  t5 = t0;
				  if(blinkState){
					  shortBeep();
					  max7219_SetIntensivity(5);
					  blinkState = 0;
				  }
				  else {
					  max7219_SetIntensivity(0);
					  blinkState = 1;
				  }
			  }
			  if(BPPressed){
				  EEPROM_WriteU32(EEPROM_VAR_ADDR, (uint32_t)CDSecond);
				  shortBeep();
				  max7219_SetIntensivity(DIGIT_BRIGHTNESS);
				  state = 0;
			  }
			  break;
		  default :
			  state = 0;
			  break;
	  }
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
  }
  /* USER CODE END 3 */
}

/**
  * @brief System Clock Configuration
  * @retval None
  */
void SystemClock_Config(void)
{
  RCC_OscInitTypeDef RCC_OscInitStruct = {0};
  RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};
  RCC_PeriphCLKInitTypeDef PeriphClkInit = {0};

  /** Configure the main internal regulator output voltage
  */
  __HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE1);

  /** Configure LSE Drive Capability
  */
  HAL_PWR_EnableBkUpAccess();
  __HAL_RCC_LSEDRIVE_CONFIG(RCC_LSEDRIVE_LOW);

  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_LSE|RCC_OSCILLATORTYPE_MSI;
  RCC_OscInitStruct.LSEState = RCC_LSE_ON;
  RCC_OscInitStruct.MSIState = RCC_MSI_ON;
  RCC_OscInitStruct.MSICalibrationValue = 0;
  RCC_OscInitStruct.MSIClockRange = RCC_MSIRANGE_5;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_NONE;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  /** Initializes the CPU, AHB and APB buses clocks
  */
  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK
                              |RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_MSI;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV1;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_0) != HAL_OK)
  {
    Error_Handler();
  }
  PeriphClkInit.PeriphClockSelection = RCC_PERIPHCLK_USART2|RCC_PERIPHCLK_RTC;
  PeriphClkInit.Usart2ClockSelection = RCC_USART2CLKSOURCE_PCLK1;
  PeriphClkInit.RTCClockSelection = RCC_RTCCLKSOURCE_LSE;
  if (HAL_RCCEx_PeriphCLKConfig(&PeriphClkInit) != HAL_OK)
  {
    Error_Handler();
  }
}

/**
  * @brief ADC Initialization Function
  * @param None
  * @retval None
  */
static void MX_ADC_Init(void)
{

  /* USER CODE BEGIN ADC_Init 0 */

  /* USER CODE END ADC_Init 0 */

  ADC_ChannelConfTypeDef sConfig = {0};
  ADC_AnalogWDGConfTypeDef AnalogWDGConfig = {0};

  /* USER CODE BEGIN ADC_Init 1 */

  /* USER CODE END ADC_Init 1 */

  /** Configure the global features of the ADC (Clock, Resolution, Data Alignment and number of conversion)
  */
  hadc.Instance = ADC1;
  hadc.Init.OversamplingMode = DISABLE;
  hadc.Init.ClockPrescaler = ADC_CLOCK_SYNC_PCLK_DIV1;
  hadc.Init.Resolution = ADC_RESOLUTION_12B;
  hadc.Init.SamplingTime = ADC_SAMPLETIME_1CYCLE_5;
  hadc.Init.ScanConvMode = ADC_SCAN_DIRECTION_FORWARD;
  hadc.Init.DataAlign = ADC_DATAALIGN_RIGHT;
  hadc.Init.ContinuousConvMode = DISABLE;
  hadc.Init.DiscontinuousConvMode = DISABLE;
  hadc.Init.ExternalTrigConvEdge = ADC_EXTERNALTRIGCONVEDGE_NONE;
  hadc.Init.ExternalTrigConv = ADC_SOFTWARE_START;
  hadc.Init.DMAContinuousRequests = DISABLE;
  hadc.Init.EOCSelection = ADC_EOC_SINGLE_CONV;
  hadc.Init.Overrun = ADC_OVR_DATA_PRESERVED;
  hadc.Init.LowPowerAutoWait = DISABLE;
  hadc.Init.LowPowerFrequencyMode = ENABLE;
  hadc.Init.LowPowerAutoPowerOff = DISABLE;
  if (HAL_ADC_Init(&hadc) != HAL_OK)
  {
    Error_Handler();
  }

  /** Configure for the selected ADC regular channel to be converted.
  */
  sConfig.Channel = ADC_CHANNEL_1;
  sConfig.Rank = ADC_RANK_CHANNEL_NUMBER;
  if (HAL_ADC_ConfigChannel(&hadc, &sConfig) != HAL_OK)
  {
    Error_Handler();
  }

  /** Configure the analog watchdog
  */
  AnalogWDGConfig.WatchdogMode = ADC_ANALOGWATCHDOG_SINGLE_REG;
  AnalogWDGConfig.Channel = ADC_CHANNEL_1;
  AnalogWDGConfig.ITMode = ENABLE;
  AnalogWDGConfig.HighThreshold = 4095;
  AnalogWDGConfig.LowThreshold = 0;
  if (HAL_ADC_AnalogWDGConfig(&hadc, &AnalogWDGConfig) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN ADC_Init 2 */

  /* USER CODE END ADC_Init 2 */

}

/**
  * @brief RTC Initialization Function
  * @param None
  * @retval None
  */
static void MX_RTC_Init(void)
{

  /* USER CODE BEGIN RTC_Init 0 */

  /* USER CODE END RTC_Init 0 */

  /* USER CODE BEGIN RTC_Init 1 */

  /* USER CODE END RTC_Init 1 */

  /** Initialize RTC Only
  */
  hrtc.Instance = RTC;
  hrtc.Init.HourFormat = RTC_HOURFORMAT_24;
  hrtc.Init.AsynchPrediv = 127;
  hrtc.Init.SynchPrediv = 255;
  hrtc.Init.OutPut = RTC_OUTPUT_DISABLE;
  hrtc.Init.OutPutRemap = RTC_OUTPUT_REMAP_NONE;
  hrtc.Init.OutPutPolarity = RTC_OUTPUT_POLARITY_HIGH;
  hrtc.Init.OutPutType = RTC_OUTPUT_TYPE_OPENDRAIN;
  if (HAL_RTC_Init(&hrtc) != HAL_OK)
  {
    Error_Handler();
  }

  /** Enable the WakeUp
  */
  if (HAL_RTCEx_SetWakeUpTimer_IT(&hrtc, 0, RTC_WAKEUPCLOCK_CK_SPRE_16BITS) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN RTC_Init 2 */

  /* USER CODE END RTC_Init 2 */

}

/**
  * @brief SPI1 Initialization Function
  * @param None
  * @retval None
  */
static void MX_SPI1_Init(void)
{

  /* USER CODE BEGIN SPI1_Init 0 */

  /* USER CODE END SPI1_Init 0 */

  /* USER CODE BEGIN SPI1_Init 1 */

  /* USER CODE END SPI1_Init 1 */
  /* SPI1 parameter configuration*/
  hspi1.Instance = SPI1;
  hspi1.Init.Mode = SPI_MODE_MASTER;
  hspi1.Init.Direction = SPI_DIRECTION_2LINES;
  hspi1.Init.DataSize = SPI_DATASIZE_8BIT;
  hspi1.Init.CLKPolarity = SPI_POLARITY_LOW;
  hspi1.Init.CLKPhase = SPI_PHASE_1EDGE;
  hspi1.Init.NSS = SPI_NSS_SOFT;
  hspi1.Init.BaudRatePrescaler = SPI_BAUDRATEPRESCALER_2;
  hspi1.Init.FirstBit = SPI_FIRSTBIT_MSB;
  hspi1.Init.TIMode = SPI_TIMODE_DISABLE;
  hspi1.Init.CRCCalculation = SPI_CRCCALCULATION_DISABLE;
  hspi1.Init.CRCPolynomial = 7;
  if (HAL_SPI_Init(&hspi1) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN SPI1_Init 2 */

  /* USER CODE END SPI1_Init 2 */

}

/**
  * @brief USART2 Initialization Function
  * @param None
  * @retval None
  */
static void MX_USART2_UART_Init(void)
{

  /* USER CODE BEGIN USART2_Init 0 */

  /* USER CODE END USART2_Init 0 */

  /* USER CODE BEGIN USART2_Init 1 */

  /* USER CODE END USART2_Init 1 */
  huart2.Instance = USART2;
  huart2.Init.BaudRate = 9600;
  huart2.Init.WordLength = UART_WORDLENGTH_8B;
  huart2.Init.StopBits = UART_STOPBITS_1;
  huart2.Init.Parity = UART_PARITY_NONE;
  huart2.Init.Mode = UART_MODE_TX_RX;
  huart2.Init.HwFlowCtl = UART_HWCONTROL_NONE;
  huart2.Init.OverSampling = UART_OVERSAMPLING_16;
  huart2.Init.OneBitSampling = UART_ONE_BIT_SAMPLE_DISABLE;
  huart2.AdvancedInit.AdvFeatureInit = UART_ADVFEATURE_NO_INIT;
  if (HAL_UART_Init(&huart2) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN USART2_Init 2 */

  /* USER CODE END USART2_Init 2 */

}

/**
  * @brief GPIO Initialization Function
  * @param None
  * @retval None
  */
static void MX_GPIO_Init(void)
{
  GPIO_InitTypeDef GPIO_InitStruct = {0};
  /* USER CODE BEGIN MX_GPIO_Init_1 */

  /* USER CODE END MX_GPIO_Init_1 */

  /* GPIO Ports Clock Enable */
  __HAL_RCC_GPIOC_CLK_ENABLE();
  __HAL_RCC_GPIOA_CLK_ENABLE();

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(GPIOA, MAX7219_LOAD_Pin|BUZZER_Pin, GPIO_PIN_RESET);

  /*Configure GPIO pins : MAX7219_LOAD_Pin BUZZER_Pin */
  GPIO_InitStruct.Pin = MAX7219_LOAD_Pin|BUZZER_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

  /*Configure GPIO pin : START_STOP_BP_Pin */
  GPIO_InitStruct.Pin = START_STOP_BP_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
  GPIO_InitStruct.Pull = GPIO_PULLUP;
  HAL_GPIO_Init(START_STOP_BP_GPIO_Port, &GPIO_InitStruct);

  /* USER CODE BEGIN MX_GPIO_Init_2 */

  /* USER CODE END MX_GPIO_Init_2 */
}

/* USER CODE BEGIN 4 */
void HAL_RTCEx_WakeUpTimerEventCallback(RTC_HandleTypeDef *hrtc)
{
	RTC_Event = 1;
}
/* USER CODE END 4 */

/**
  * @brief  This function is executed in case of error occurrence.
  * @retval None
  */
void Error_Handler(void)
{
  /* USER CODE BEGIN Error_Handler_Debug */
  /* User can add his own implementation to report the HAL error return state */
  __disable_irq();
  while (1)
  {
  }
  /* USER CODE END Error_Handler_Debug */
}
#ifdef USE_FULL_ASSERT
/**
  * @brief  Reports the name of the source file and the source line number
  *         where the assert_param error has occurred.
  * @param  file: pointer to the source file name
  * @param  line: assert_param error line source number
  * @retval None
  */
void assert_failed(uint8_t *file, uint32_t line)
{
  /* USER CODE BEGIN 6 */
  /* User can add his own implementation to report the file name and line number,
     ex: printf("Wrong parameters value: file %s on line %d\r\n", file, line) */
  /* USER CODE END 6 */
}
#endif /* USE_FULL_ASSERT */
