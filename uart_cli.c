///////////////////////////////////////////////////////////////////////////////////////////////////////////
// uart_cli.c
///////////////////////////////////////////////////////////////////////////////////////////////////////////
#include "fsl_device_registers.h"
#include "uart_cli.h"

///////////////////////////////////////////////////////////////////////////////////////////////////////////
// НАСТРОЙКИ И КОНСТАНТЫ
///////////////////////////////////////////////////////////////////////////////////////////////////////////
#define CLI_RX_BUF_SIZE         64U
#define FLASH_CLK_DIV           15U          // 16 МГц / (15 + 1) = 1.0 МГц для FTMRH

// Команды контроллера памяти FTMRH
#define FTMRH_CMD_ERASE_SECTOR  0x0AU        // Стирание сектора Flash (512 байт)
#define FTMRH_CMD_PROGRAM_FLASH 0x06U        // Запись 4 байт во Flash
#define FTMRH_CMD_PROGRAM_EEP   0x11U        // Запись 1 байта в EEPROM

// Карта памяти S9KEAZN64AMLH
#define EEPROM_BASE_ADDR        0x10000000UL
#define EEPROM_SIZE_BYTES       256U
#define FLASH_BASE_ADDR         0x00000000UL
#define FLASH_TOTAL_SIZE        0x00010000UL // 64 КБ
#define FLASH_USER_AREA_START   0x00008000UL // Свободная область Flash (верхние 32 КБ)

///////////////////////////////////////////////////////////////////////////////////////////////////////////
// БУФЕР ПРИЕМА ПО ПРЕРЫВАНИЮ
///////////////////////////////////////////////////////////////////////////////////////////////////////////
static volatile char    rx_buf[CLI_RX_BUF_SIZE];
static volatile uint8_t rx_len    = 0U;
static volatile bool    cmd_ready = false;

///////////////////////////////////////////////////////////////////////////////////////////////////////////
// РАЗДЕЛ 1: ПЕРЕДАЧА ПО UART1 (ОБЫЧНЫЕ ФУНКЦИИ)
///////////////////////////////////////////////////////////////////////////////////////////////////////////

void UART_SendChar(uint8_t ch)
{
  while ((UART1->S1 & UART_S1_TDRE_MASK) == 0U) {
    /* Ждем освобождения регистра передачи */
  }
  UART1->D = ch;
}

void UART_SendStr(const char *str)
{
  while (*str != '\0') {
    UART_SendChar((uint8_t)(*str++));
  }
}

void UART_SendHex8(uint8_t val)
{
  const char hex[] = "0123456789ABCDEF";
  UART_SendChar((uint8_t)hex[(val >> 4) & 0x0FU]);
  UART_SendChar((uint8_t)hex[val & 0x0FU]);
}

void UART_SendHex32(uint32_t val)
{
  UART_SendStr("0x");
  UART_SendHex8((uint8_t)(val >> 24));
  UART_SendHex8((uint8_t)(val >> 16));
  UART_SendHex8((uint8_t)(val >> 8));
  UART_SendHex8((uint8_t)(val));
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////
// РАЗДЕЛ 2: ПРИЕМ БАЙТОВ ПО ПРЕРЫВАНИЮ В БУФЕР
///////////////////////////////////////////////////////////////////////////////////////////////////////////

void UART1_IRQHandler(void)
{
  uint8_t status = UART1->S1;

  if ((status & UART_S1_RDRF_MASK) != 0U) {
    char ch = (char)UART1->D;

    /* Принимаем новые символы, только пока предыдущая команда не ждет обработки */
    if (!cmd_ready) {
      if (ch == '\r' || ch == '\n') {
	if (rx_len > 0U) {
	  rx_buf[rx_len] = '\0';
	  cmd_ready = true;
	  UART_SendStr("\r\n");
	}
      } else if (ch == '\b' || ch == 0x7FU) {
	if (rx_len > 0U) {
	  rx_len--;
	  UART_SendStr("\b \b");
	}
      } else if (rx_len < (CLI_RX_BUF_SIZE - 1U)) {
	rx_buf[rx_len++] = ch;
	UART_SendChar((uint8_t)ch); // Эхо в терминал
      }
    }
  }

  /* Сброс флагов ошибок линии (Overrun, Noise, Framing, Parity) */
  if ((status & (UART_S1_OR_MASK | UART_S1_NF_MASK | UART_S1_FE_MASK | UART_S1_PF_MASK)) != 0U) {
    (void)UART1->D;
  }
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////
// РАЗДЕЛ 3: РАБОТА С EEPROM И FLASH (КОНТРОЛЛЕР FTMRH)
///////////////////////////////////////////////////////////////////////////////////////////////////////////

static void FTMRH_Init(void)
{
  while ((FTMRH->FSTAT & FTMRH_FSTAT_CCIF_MASK) == 0U) {}

  if ((FTMRH->FCLKDIV & FTMRH_FCLKDIV_FDIVLCK_MASK) == 0U) {
    FTMRH->FCLKDIV = (FTMRH->FCLKDIV & ~FTMRH_FCLKDIV_FDIV_MASK) | FTMRH_FCLKDIV_FDIV(FLASH_CLK_DIV);
  }
}

/* Исполняется строго из RAM (.data), пока контроллер Flash занят записью/стиранием */
__attribute__((noinline, section(".data")))
static void FTMRH_LaunchCommand(void)
{
  __disable_irq();
  MCM->PLACR |= MCM_PLACR_ESFC_MASK;
  FTMRH->FSTAT = FTMRH_FSTAT_CCIF_MASK;

  while ((FTMRH->FSTAT & FTMRH_FSTAT_CCIF_MASK) == 0U) {}
  __enable_irq();
}

static bool FTMRH_IsSuccess(void)
{
  uint8_t err_mask = FTMRH_FSTAT_ACCERR_MASK | FTMRH_FSTAT_FPVIOL_MASK | FTMRH_FSTAT_MGSTAT_MASK;
  return ((FTMRH->FSTAT & err_mask) == 0U);
}

static bool EEPROM_WriteByte(uint8_t offset, uint8_t data)
{
  uint32_t addr = EEPROM_BASE_ADDR + offset;
  FTMRH->FSTAT = FTMRH_FSTAT_ACCERR_MASK | FTMRH_FSTAT_FPVIOL_MASK;

  FTMRH->FCCOBIX = 0x0U;
  FTMRH->FCCOBHI = FTMRH_CMD_PROGRAM_EEP;
  FTMRH->FCCOBLO = (uint8_t)(addr >> 16);

  FTMRH->FCCOBIX = 0x1U;
  FTMRH->FCCOBHI = (uint8_t)(addr >> 8);
  FTMRH->FCCOBLO = (uint8_t)(addr);

  FTMRH->FCCOBIX = 0x2U;
  FTMRH->FCCOBLO = data;

  FTMRH_LaunchCommand();
  return FTMRH_IsSuccess();
}

static uint8_t EEPROM_ReadByte(uint8_t offset)
{
  return *((volatile uint8_t *)(EEPROM_BASE_ADDR + offset));
}

static bool Flash_EraseSector(uint32_t addr)
{
  /* Разрешаем стирать только свободную область (>= 0x8000) с выравниванием по 512 байт */
  if ((addr < FLASH_USER_AREA_START) || (addr >= FLASH_TOTAL_SIZE) || ((addr & 0x1FFU) != 0U)) {
    return false;
  }

  FTMRH->FSTAT = FTMRH_FSTAT_ACCERR_MASK | FTMRH_FSTAT_FPVIOL_MASK;

  FTMRH->FCCOBIX = 0x0U;
  FTMRH->FCCOBHI = FTMRH_CMD_ERASE_SECTOR;
  FTMRH->FCCOBLO = (uint8_t)(addr >> 16);

  FTMRH->FCCOBIX = 0x1U;
  FTMRH->FCCOBHI = (uint8_t)(addr >> 8);
  FTMRH->FCCOBLO = (uint8_t)(addr);

  FTMRH_LaunchCommand();
  return FTMRH_IsSuccess();
}

static bool Flash_WriteWord(uint32_t addr, uint32_t data)
{
  /* Разрешаем писать только в свободную область (>= 0x8000) с выравниванием по 4 байта */
  if ((addr < FLASH_USER_AREA_START) || (addr >= FLASH_TOTAL_SIZE) || ((addr & 0x3U) != 0U)) {
    return false;
  }

  FTMRH->FSTAT = FTMRH_FSTAT_ACCERR_MASK | FTMRH_FSTAT_FPVIOL_MASK;

  FTMRH->FCCOBIX = 0x0U;
  FTMRH->FCCOBHI = FTMRH_CMD_PROGRAM_FLASH;
  FTMRH->FCCOBLO = (uint8_t)(addr >> 16);

  FTMRH->FCCOBIX = 0x1U;
  FTMRH->FCCOBHI = (uint8_t)(addr >> 8);
  FTMRH->FCCOBLO = (uint8_t)(addr);

  FTMRH->FCCOBIX = 0x2U;
  FTMRH->FCCOBHI = (uint8_t)(data >> 8);
  FTMRH->FCCOBLO = (uint8_t)(data);

  FTMRH->FCCOBIX = 0x3U;
  FTMRH->FCCOBHI = (uint8_t)(data >> 24);
  FTMRH->FCCOBLO = (uint8_t)(data >> 16);

  FTMRH_LaunchCommand();
  return FTMRH_IsSuccess();
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////
// РАЗДЕЛ 4: ВЫЧИСЛЕНИЕ КОНТРОЛЬНОЙ СУММЫ ПРОШИВКИ (CRC32)
///////////////////////////////////////////////////////////////////////////////////////////////////////////

static uint32_t Calc_Firmware_CRC32(void)
{
  uint32_t crc = 0xFFFFFFFFUL;
  const uint8_t *flash = (const uint8_t *)FLASH_BASE_ADDR;

  for (uint32_t i = 0U; i < FLASH_TOTAL_SIZE; i++) {
    crc ^= flash[i];
    for (uint8_t bit = 0U; bit < 8U; bit++) {
      crc = ((crc & 1UL) != 0UL) ? ((crc >> 1) ^ 0xEDB88320UL) : (crc >> 1);
    }
  }
  return ~crc;
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////
// РАЗДЕЛ 5: САМОПИСНЫЙ ПАРСЕР СТРОК И ВЫПОЛНЕНИЕ КОМАНД (БЕЗ STDLIB)
///////////////////////////////////////////////////////////////////////////////////////////////////////////

static char ToUpper(char c)
{
  return (c >= 'a' && c <= 'z') ? (char)(c - ('a' - 'A')) : c;
}

static bool StrEq(const char *a, const char *b)
{
  while (*a != '\0' && *b != '\0') {
    if (ToUpper(*a++) != ToUpper(*b++)) {
      return false;
    }
  }
  return (*a == '\0' && *b == '\0');
}

static const char *SkipSpaces(const char *p)
{
  while (*p == ' ' || *p == '\t') {
    p++;
  }
  return p;
}

static bool ParseHex(const char **str_ptr, uint32_t *result)
{
  const char *p = SkipSpaces(*str_ptr);
  if (*p == '\0') {
    return false;
  }

  if (p[0] == '0' && (p[1] == 'x' || p[1] == 'X')) {
    p += 2;
  }

  uint32_t val = 0U;
  uint8_t digits = 0U;

  while (*p != '\0' && *p != ' ' && *p != '\t') {
    char c = ToUpper(*p);
    uint8_t nibble;

    if (c >= '0' && c <= '9') {
      nibble = (uint8_t)(c - '0');
    } else if (c >= 'A' && c <= 'F') {
      nibble = (uint8_t)(c - 'A' + 10);
    } else {
      return false;
    }

    if (digits >= 8U) {
      return false;
    }

    val = (val << 4) | nibble;
    digits++;
    p++;
  }

  if (digits == 0U) {
    return false;
  }

  *result = val;
  *str_ptr = p;
  return true;
}

static void PrintHelp(void)
{
    UART_SendStr("Available commands (all numbers in HEX):\r\n"
                 "  RREG8  <addr>        - Read 8-bit register (e.g. UART, ICS)\r\n"
                 "  WREG8  <addr> <val>  - Write 8-bit register\r\n"
                 "  RREG32 <addr>        - Read 32-bit register (e.g. GPIO, SIM)\r\n"
                 "  WREG32 <addr> <val>  - Write 32-bit register\r\n"
                 "  REEP   <off>         - Read EEPROM byte (00..FF)\r\n"
                 "  WEEP   <off> <val>   - Write EEPROM byte (00..FF)\r\n"
                 "  RFLS   <addr>        - Read 32-bit Flash word\r\n"
                 "  EFLS   <addr>        - Erase 512B Flash sector (>= 8000)\r\n"
                 "  WFLS   <addr> <val>  - Write 32-bit Flash word (>= 8000)\r\n"
                 "  CRC                  - Calculate 64KB Firmware CRC32\r\n");
}
static void ProcessCommand(const char *line)
{
  char cmd[12];
  uint8_t i = 0U;
  const char *p = SkipSpaces(line);
  while (*p != '\0' && *p != ' ' && *p != '\t' && i < (sizeof(cmd) - 1U)) {
    cmd[i++] = *p++;
  }
  cmd[i] = '\0';
  uint32_t arg1 = 0U;
  uint32_t arg2 = 0U;
  if (StrEq(cmd, "HELP")) {
    PrintHelp();
  }
  else if (StrEq(cmd, "RREG8")) {
    if (ParseHex(&p, &arg1)) {
      uint8_t val = *((volatile uint8_t *)arg1);
      UART_SendStr("REG8[");
      UART_SendHex32(arg1);
      UART_SendStr("] = 0x");
      UART_SendHex8(val);
      UART_SendStr("\r\n");
    } else {
      UART_SendStr("ERR: Usage RREG8 \r\n");
    }
  }
  else if (StrEq(cmd, "WREG8")) {
    if (ParseHex(&p, &arg1) && ParseHex(&p, &arg2) && (arg2 <= 0xFFU)) {
      *((volatile uint8_t *)arg1) = (uint8_t)arg2;
      UART_SendStr("OK\r\n");
    } else {
      UART_SendStr("ERR: Usage WREG8  \r\n");
    }
  }
  else if (StrEq(cmd, "RREG32")) {
    if (ParseHex(&p, &arg1) && ((arg1 & 0x3U) == 0U)) {
      uint32_t val = *((volatile uint32_t *)arg1);
      UART_SendStr("REG32[");
      UART_SendHex32(arg1);
      UART_SendStr("] = ");
      UART_SendHex32(val);
      UART_SendStr("\r\n");
    } else {
      UART_SendStr("ERR: Addr must be 4-byte aligned\r\n");
    }
  }
  else if (StrEq(cmd, "WREG32")) {
    if (ParseHex(&p, &arg1) && ParseHex(&p, &arg2) && ((arg1 & 0x3U) == 0U)) {
      *((volatile uint32_t *)arg1) = arg2;
      UART_SendStr("OK\r\n");
    } else {
      UART_SendStr("ERR: Usage WREG32  \r\n");
    }
  }
  else if (StrEq(cmd, "REEP")) {
    if (ParseHex(&p, &arg1) && (arg1 < EEPROM_SIZE_BYTES)) {
      UART_SendStr("EEP[0x");
      UART_SendHex8((uint8_t)arg1);
      UART_SendStr("] = 0x");
      UART_SendHex8(EEPROM_ReadByte((uint8_t)arg1));
      UART_SendStr("\r\n");
    } else {
      UART_SendStr("ERR: Offset 00..FF\r\n");
    }
  }
  else if (StrEq(cmd, "WEEP")) {
    if (ParseHex(&p, &arg1) && ParseHex(&p, &arg2) && (arg1 < EEPROM_SIZE_BYTES) && (arg2 <= 0xFFU)) {
      UART_SendStr(EEPROM_WriteByte((uint8_t)arg1, (uint8_t)arg2) ? "OK\r\n" : "ERR: EEPROM fail\r\n");
    } else {
      UART_SendStr("ERR: Usage WEEP <00..FF> <00..FF>\r\n");
    }
  }
  else if (StrEq(cmd, "RFLS")) {
    if (ParseHex(&p, &arg1) && (arg1 < FLASH_TOTAL_SIZE) && ((arg1 & 0x3U) == 0U)) {
      UART_SendStr("FLS[");
      UART_SendHex32(arg1);
      UART_SendStr("] = ");
      UART_SendHex32(*((volatile uint32_t *)arg1));
      UART_SendStr("\r\n");
    } else {
      UART_SendStr("ERR: Invalid Flash addr\r\n");
    }
  }
  else if (StrEq(cmd, "EFLS")) {
    if (ParseHex(&p, &arg1) && Flash_EraseSector(arg1)) {
      UART_SendStr("OK\r\n");
    } else {
      UART_SendStr("ERR: Addr >= 0x8000 and 512B aligned\r\n");
    }
  }
  else if (StrEq(cmd, "WFLS")) {
    if (ParseHex(&p, &arg1) && ParseHex(&p, &arg2) && Flash_WriteWord(arg1, arg2)) {
      UART_SendStr("OK\r\n");
    } else {
      UART_SendStr("ERR: Flash write fail\r\n");
    }
  }
  else if (StrEq(cmd, "CRC")) {
    UART_SendStr("FW CRC32: ");
    UART_SendHex32(Calc_Firmware_CRC32());
    UART_SendStr("\r\n");
  }
  else {
    UART_SendStr("ERR: Unknown command (type HELP)\r\n");
  }
}
///////////////////////////////////////////////////////////////////////////////////////////////////////////
// РАЗДЕЛ 6: ПУБЛИЧНЫЕ ФУНКЦИИ ИНИЦИАЛИЗАЦИИ И ЗАДАЧИ 1 МС
///////////////////////////////////////////////////////////////////////////////////////////////////////////
void UART_CLI_Init(void)
{
  FTMRH_Init();
  SIM->SCGC |= SIM_SCGC_UART1_MASK;
  /* 9600 бод при тактовой частоте шины 16 МГц: 16000000 / (16 * 9600) = 104 */
  UART1->BDH = 0x00U;
  UART1->BDL = 104U;
  UART1->C1  = 0x00U;
  UART1->C2  = UART_C2_TE_MASK | UART_C2_RE_MASK | UART_C2_RIE_MASK;
  NVIC_ClearPendingIRQ(UART1_IRQn);
  NVIC_EnableIRQ(UART1_IRQn);
  UART_SendStr("\r\n=== S9KEAZN64 CLI Ready (9600 8N1) ===\r\n> ");
}
void UART_CLI_Task_1ms(void)
{
  if (cmd_ready) {
    ProcessCommand((const char *)rx_buf);
    rx_len = 0U;
    cmd_ready = false;
    UART_SendStr("> ");
  }
}
