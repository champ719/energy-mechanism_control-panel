cmake_minimum_required(VERSION 3.21)

set(CMAKE_TOOLCHAIN_FILE "${CMAKE_CURRENT_SOURCE_DIR}/cmake/arm-none-eabi.cmake"
    CACHE FILEPATH "ARM GNU toolchain file")

project(can LANGUAGES C ASM)

set(hal_dir Drivers/STM32F4xx_HAL_Driver)
set(cmsis_dir Drivers/CMSIS)
set(linker_script "${CMAKE_CURRENT_SOURCE_DIR}/cmake/STM32F407IGHx_FLASH.ld")
set(cpu_options -mcpu=cortex-m4 -mthumb -mfpu=fpv4-sp-d16 -mfloat-abi=hard)

add_executable(can
    cmake/startup_stm32f407xx.s
    Src/main.c
    Src/can.c
    Src/dma.c
    Src/gpio.c
    Src/tim.c
    Src/usart.c
    Src/stm32f4xx_it.c
    Src/stm32f4xx_hal_msp.c
    Src/system_stm32f4xx.c
    application/CAN_receive.c
    application/energy_mechanism/big_energy.c
    application/energy_mechanism/energy_mechanism.c
    application/energy_mechanism/small_energy.c
    bsp/boards/bsp_can.c
    MDK-ARM/pid.c
    MDK-ARM/remote.c
    ws2812/ws2812.c
    ${hal_dir}/Src/stm32f4xx_hal.c
    ${hal_dir}/Src/stm32f4xx_hal_can.c
    ${hal_dir}/Src/stm32f4xx_hal_cortex.c
    ${hal_dir}/Src/stm32f4xx_hal_dma.c
    ${hal_dir}/Src/stm32f4xx_hal_dma_ex.c
    ${hal_dir}/Src/stm32f4xx_hal_exti.c
    ${hal_dir}/Src/stm32f4xx_hal_flash.c
    ${hal_dir}/Src/stm32f4xx_hal_flash_ex.c
    ${hal_dir}/Src/stm32f4xx_hal_flash_ramfunc.c
    ${hal_dir}/Src/stm32f4xx_hal_gpio.c
    ${hal_dir}/Src/stm32f4xx_hal_pwr.c
    ${hal_dir}/Src/stm32f4xx_hal_pwr_ex.c
    ${hal_dir}/Src/stm32f4xx_hal_rcc.c
    ${hal_dir}/Src/stm32f4xx_hal_rcc_ex.c
    ${hal_dir}/Src/stm32f4xx_hal_tim.c
    ${hal_dir}/Src/stm32f4xx_hal_tim_ex.c
    ${hal_dir}/Src/stm32f4xx_hal_uart.c
)

set_target_properties(can PROPERTIES
    C_STANDARD 11
    C_STANDARD_REQUIRED YES
    SUFFIX ".elf"
    LINK_DEPENDS "${linker_script}"
)

target_compile_definitions(can PRIVATE USE_HAL_DRIVER STM32F407xx)
target_include_directories(can PRIVATE
    Inc
    application
    bsp/boards
    MDK-ARM
    ws2812
    ${hal_dir}/Inc
    ${hal_dir}/Inc/Legacy
    ${cmsis_dir}/Device/ST/STM32F4xx/Include
    ${cmsis_dir}/Include
)
target_compile_options(can PRIVATE
    ${cpu_options}
    $<$<COMPILE_LANGUAGE:C>:-ffunction-sections;-fdata-sections>
)
target_link_options(can PRIVATE
    ${cpu_options}
    --specs=nano.specs
    --specs=nosys.specs
    "-T${linker_script}"
    "-Wl,-Map,can.map,--gc-sections,--print-memory-usage"
)
target_link_libraries(can PRIVATE m)

add_custom_command(TARGET can POST_BUILD
    BYPRODUCTS
        "${CMAKE_CURRENT_BINARY_DIR}/can.hex"
        "${CMAKE_CURRENT_BINARY_DIR}/can.bin"
    COMMAND "${CMAKE_OBJCOPY}" -O ihex "$<TARGET_FILE_NAME:can>" can.hex
    COMMAND "${CMAKE_OBJCOPY}" -O binary "$<TARGET_FILE_NAME:can>" can.bin
    VERBATIM
)
