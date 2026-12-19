///////////////////////////////////////////////////////////////////////////////////////////////////////////
// main.c
///////////////////////////////////////////////////////////////////////////////////////////////////////////
#include "fsl_device_registers.h"
#include "CLK.h"
#include "PIT0.h"
#include "handle_cycle_1ms.h"
#include "uart_cli.h"
///////////////////////////////////////////////////////////////////////////////////////////////////////////

#define A_A0  0U

/***********************************************************************************************
*
* @brief    MAIN function
* @param    none
* @return   int
*
************************************************************************************************/  
int main(void)
{
   CLK_Init_8MHz_to_32MHz();
   PIT0_Init();
   UART_CLI_Init();
   
   GPIOA->PDDR |= (1U << A_A0);

   while(1){
     if(flag_1ms){
       flag_1ms = 0;
       handle_cycle_1ms();
       __WFI(); // Wait mode until next interrupt
     }
   }
   
   return 0;
} // End main function
