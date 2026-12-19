# NXP S9KEAZN64 Bare-Metal Firmware (`s9kea64_firmware`)

Bare-metal C firmware template and runtime framework for the **NXP S9KEAZN64** (ARM Cortex-M0+ / `MKE02Z64VLH4`) microcontroller. Built with CMake and `arm-none-eabi-gcc`, featuring external crystal clock configuration (32 MHz core / 16 MHz bus), a deterministic 1 ms Periodic Interrupt Timer (`PIT0`) scheduler, low-power sleep (`__WFI`), and a UART CLI interface.

## Hardware & Clock Architecture
* **Target MCU:** NXP S9KEAZN64xxxx (`CPU_MKE02Z64VLH4`, ARM Cortex-M0+, 64 KB Flash, 4 KB RAM).
* **Clock Tree (`CLK.c`):** Configures the external 8 MHz crystal oscillator on `PTB6` (`EXTAL`) and `PTB7` (`XTAL`) in high-gain range mode, locking the FLL (`RDIV = /256`) to **32 MHz Core Clock** and **16 MHz Bus Clock** (`BUSDIV = /2`).
* **Scheduler & Power Management (`main.c`, `PIT0`, `handle_cycle_1ms.c`):** Driven by a 1 ms periodic interrupt flag (`flag_1ms`), executing cyclic tasks (`UART_CLI_Task_1ms()` and status LED toggling on `PTA0`) before entering Wait-For-Interrupt (`__WFI()`) sleep mode.
* **Watchdog:** Disabled at startup via `DISABLE_WDOG=1`.

---

## Project Structure
* `main.c` — System initialization (`CLK`, `PIT0`, `UART_CLI`, `GPIOA`) and the main 1 ms `__WFI()` superloop.
* `CLK.h` / `CLK.c` — External 8 MHz crystal oscillator and 32 MHz FLL clock setup.
* `handle_cycle_1ms.h` / `handle_cycle_1ms.c` — 1 ms cyclic task handler (UART CLI polling and `PTA0` GPIO toggle).
* `PIT0.h` / `PIT0.c` — Periodic Interrupt Timer driver generating the 1 ms system tick.
* `uart_cli.h` / `uart_cli.c` — Non-blocking UART command-line interface task.
* `CMakeLists.txt` — Cross-compilation build script generating `.elf`, Intel `.hex`, memory usage reports, and `compile_commands.json` for IDE/LSP integration.
* `MKE02Z4/` & `cmsis/` — NXP device headers, startup assembly (`startup_MKE02Z4.S`), and linker script (`MKE02Z64xxx4_flash.ld`).
* `*.jflash` — SEGGER J-Flash production project configured for SWD programming of `NXP S9KEAZN64xxxx`.

---

## Prerequisites
* **Toolchain:** `arm-none-eabi-gcc`, `arm-none-eabi-objcopy`, `arm-none-eabi-size`
* **Build System:** `cmake` (version 3.20 or newer) and `make` / `ninja`
* **Flashing Tool:** SEGGER J-Link / J-Flash (`TargetIF = SWD`, CoreID `0x4BA00477`)

---

## Building the Firmware

1. Configure the CMake build directory:
   ```bash
   cmake -B build
   ```
2. Compile the firmware (automatically generates `build/s9kea64_firmware.elf`, `build/s9kea64_firmware.hex`, prints Flash/RAM usage, and symlinks `compile_commands.json` to the project root):
   ```bash
   cmake --build build
   ```

### Compiler & Linker Configuration
* **Architecture Flags:** `-mcpu=cortex-m0plus -mthumb -mfloat-abi=soft`
* **Optimization:** `-O2 -flto -ffunction-sections -fdata-sections -Wl,--gc-sections`
* **Runtime:** Newlib-nano (`--specs=nano.specs`) with dynamic heap disabled (`__heap_size__=0`).

---

## Flashing to Target (SEGGER J-Flash)
1. Connect your SEGGER J-Link debugger to the target board via **SWD**.
2. Open the included `.jflash` project file in **SEGGER J-Flash** (preconfigured for `NXP S9KEAZN64xxxx`, base address `0x00000000`, auto-erase, program, verify, and start).
3. Load `build/s9kea64_firmware.hex` and press **F7** (*Auto*) to flash and run the application.
