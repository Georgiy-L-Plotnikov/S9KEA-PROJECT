cmake_minimum_required(VERSION 3.20)

set(CMAKE_SYSTEM_NAME Generic)
set(CMAKE_SYSTEM_PROCESSOR arm)
set(CMAKE_C_COMPILER arm-none-eabi-gcc)
set(CMAKE_ASM_COMPILER arm-none-eabi-gcc)
set(CMAKE_OBJCOPY arm-none-eabi-objcopy)
set(CMAKE_SIZE arm-none-eabi-size)
set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON CACHE INTERNAL "Force JSON generation")

# 1. Hardware & Optimization Flags
set(MCU_FLAGS "-mcpu=cortex-m0plus -mthumb -mfloat-abi=soft")
set(OPT_FLAGS "-O2 -flto -ffunction-sections -fdata-sections")

set(CMAKE_C_FLAGS "${MCU_FLAGS} ${OPT_FLAGS} -Wall -Wextra -std=c99")
set(CMAKE_ASM_FLAGS "${MCU_FLAGS} -x assembler-with-cpp -D__STARTUP_CLEAR_BSS -D__START=main")
set(CMAKE_EXE_LINKER_FLAGS "${MCU_FLAGS} ${OPT_FLAGS} --specs=nano.specs -Wl,--gc-sections")

# 2. Project initialization
project(s9kea64_firmware C ASM)

# 3. NXP SDK definitions
add_compile_definitions(
  CPU_MKE02Z64VLH4
  DISABLE_WDOG=1
)

# 4. Include directories
include_directories(
  ${PROJECT_SOURCE_DIR}
  ${PROJECT_SOURCE_DIR}/periph1
  ${PROJECT_SOURCE_DIR}/cmsis
  ${PROJECT_SOURCE_DIR}/MKE02Z4
)

# 5. Executable target
add_executable(${PROJECT_NAME}.elf
  ${PROJECT_SOURCE_DIR}/main.c
  ${PROJECT_SOURCE_DIR}/CLK.c
  ${PROJECT_SOURCE_DIR}/PIT0.c
  ${PROJECT_SOURCE_DIR}/handle_cycle_1ms.c
  ${PROJECT_SOURCE_DIR}/uart_cli.c
  
  ${PROJECT_SOURCE_DIR}/MKE02Z4/system_MKE02Z4.c
  ${PROJECT_SOURCE_DIR}/MKE02Z4/gcc/startup_MKE02Z4.S
)

# 6. Linker script
set(LINKER_SCRIPT "${PROJECT_SOURCE_DIR}/MKE02Z4/gcc/MKE02Z64xxx4_flash.ld")
target_link_options(${PROJECT_NAME}.elf PRIVATE 
    "-T${LINKER_SCRIPT}"
    "-Wl,--defsym=__heap_size__=0"
)

# 7. Post-build: HEX generation, size report, and compile_commands.json symlink
add_custom_command(TARGET ${PROJECT_NAME}.elf POST_BUILD
  COMMAND ${CMAKE_OBJCOPY} -O ihex $<TARGET_FILE:${PROJECT_NAME}.elf> ${CMAKE_CURRENT_BINARY_DIR}/${PROJECT_NAME}.hex
  COMMAND ${CMAKE_SIZE} --format=berkeley $<TARGET_FILE:${PROJECT_NAME}.elf>
  COMMENT "Generating Intel HEX and printing memory usage"
)

add_custom_command(TARGET ${PROJECT_NAME}.elf POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E create_symlink
  ${CMAKE_CURRENT_BINARY_DIR}/compile_commands.json
  ${PROJECT_SOURCE_DIR}/compile_commands.json
  COMMENT "Linking compile_commands.json to project root"
)
