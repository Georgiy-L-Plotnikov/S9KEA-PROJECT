#include "fsl_device_registers.h"

#define BOARD_XTAL_HZ   8000000UL
#define PTB6_PIN        14U /* EXTAL */
#define PTB7_PIN        15U /* XTAL */

void CLK_Init_8MHz_to_32MHz(void)
{
    /* Отключаем подтяжки и цифровые буферы на выводах кварца PTB6 и PTB7 */
    PORT->PUEL &= ~((1U << PTB6_PIN) | (1U << PTB7_PIN));
    GPIOA->PDDR &= ~((1U << PTB6_PIN) | (1U << PTB7_PIN));
    GPIOA->PIDR |= ((1U << PTB6_PIN) | (1U << PTB7_PIN));

    /* Включаем внешний генератор: высокочастотный диапазон (>4 МГц), High Gain */
    OSC->CR = OSC_CR_OSCEN_MASK | OSC_CR_OSCOS_MASK | OSC_CR_RANGE_MASK | OSC_CR_HGO_MASK;
    while ((OSC->CR & OSC_CR_OSCINIT_MASK) == 0U) {}

    /* Временный делитель BDIV = /2 на время переключения */
    ICS->C2 = ICS_C2_BDIV(1U);

    /* Выбираем внешний кварц для FLL: RDIV = 3 (/256) -> 8 МГц / 256 = 31.25 кГц */
    ICS->C1 = ICS_C1_CLKS(0U) | ICS_C1_RDIV(3U);

    /* Ждем переключения FLL на внешний кварц и стабилизации частоты (32 МГц) */
    while ((ICS->S & ICS_S_IREFST_MASK) != 0U) {}
    while ((ICS->S & ICS_S_LOCK_MASK) == 0U) {}

    /* Настраиваем шину на 16 МГц (Core / 2) и снимаем делитель BDIV */
    SIM->BUSDIV = SIM_BUSDIV_BUSDIV_MASK;
    ICS->C2 = ICS_C2_BDIV(0U);

    SystemCoreClock = 32000000UL;
}
