///////////////////////////////////////////////////////////////////////////////////////////////////////////
// PIT0.c
///////////////////////////////////////////////////////////////////////////////////////////////////////////
#include "fsl_device_registers.h"
#include "PIT0.h"
///////////////////////////////////////////////////////////////////////////////////////////////////////////
volatile uint8_t flag_1ms = 0;
///////////////////////////////////////////////////////////////////////////////////////////////////////////
/***********************************************************************************************
*
* @brief    Function for initialize PIT module (1 ms tick at 16 MHz bus clock)
* @param    none
* @return   none
*
************************************************************************************************/  
void PIT0_Init(void)
{
  SIM->SCGC |= SIM_SCGC_PIT_MASK;

  PIT->MCR = 0x00U;
  
  PIT->CHANNEL[0].LDVAL = 0x00003E7FU;               // setup timer 0 for 16 000 cycles (1 ms @ 16 MHz)
  
  PIT->CHANNEL[0].TFLG  = PIT_TFLG_TIF_MASK;         // clear pending flag
  PIT->CHANNEL[0].TCTRL = PIT_TCTRL_TIE_MASK |       // enable Timer 0 interrupts
                          PIT_TCTRL_TEN_MASK;        // start Timer 0  

  NVIC_ClearPendingIRQ(PIT_CH0_IRQn);
  NVIC_EnableIRQ(PIT_CH0_IRQn);
}
/***********************************************************************************************
*
* @brief    PIT_CH0_IRQHandler
* @param    none
* @return   none
*
************************************************************************************************/  
void PIT_CH0_IRQHandler(void)
{
   PIT->CHANNEL[0].TFLG = PIT_TFLG_TIF_MASK;
   
   flag_1ms = 1;
}
/***********************************************************************************************
*
* @brief    Generate Delay using nested loops
* @param    int loopCounter
* @return   none
*
************************************************************************************************/  
void delay(volatile int loopCounter)
{
  while(loopCounter--)
  {
    __NOP();
  }
}
///////////////////////////////////////////////////////////////////////////////////////////////////////////
