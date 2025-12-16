################################################################################
# Automatically-generated file. Do not edit!
# Toolchain: GNU Tools for STM32 (13.3.rel1)
################################################################################

# Add inputs and outputs from these tool invocations to the build variables 
CPP_SRCS += \
../Core/Src/tflm_inference.cpp 

C_SRCS += \
../Core/Src/differential_privacy.c \
../Core/Src/fl_client.c \
../Core/Src/fl_protocol.c \
../Core/Src/fl_uart_rx.c \
../Core/Src/fl_uart_tx.c \
../Core/Src/gpio.c \
../Core/Src/i2c.c \
../Core/Src/i2c_diagnosis.c \
../Core/Src/led_display.c \
../Core/Src/main.c \
../Core/Src/mpu6050.c \
../Core/Src/ssd1306.c \
../Core/Src/stm32f1xx_hal_msp.c \
../Core/Src/stm32f1xx_it.c \
../Core/Src/syscalls.c \
../Core/Src/sysmem.c \
../Core/Src/system_stm32f1xx.c \
../Core/Src/tim.c \
../Core/Src/usart.c 

C_DEPS += \
./Core/Src/differential_privacy.d \
./Core/Src/fl_client.d \
./Core/Src/fl_protocol.d \
./Core/Src/fl_uart_rx.d \
./Core/Src/fl_uart_tx.d \
./Core/Src/gpio.d \
./Core/Src/i2c.d \
./Core/Src/i2c_diagnosis.d \
./Core/Src/led_display.d \
./Core/Src/main.d \
./Core/Src/mpu6050.d \
./Core/Src/ssd1306.d \
./Core/Src/stm32f1xx_hal_msp.d \
./Core/Src/stm32f1xx_it.d \
./Core/Src/syscalls.d \
./Core/Src/sysmem.d \
./Core/Src/system_stm32f1xx.d \
./Core/Src/tim.d \
./Core/Src/usart.d 

OBJS += \
./Core/Src/differential_privacy.o \
./Core/Src/fl_client.o \
./Core/Src/fl_protocol.o \
./Core/Src/fl_uart_rx.o \
./Core/Src/fl_uart_tx.o \
./Core/Src/gpio.o \
./Core/Src/i2c.o \
./Core/Src/i2c_diagnosis.o \
./Core/Src/led_display.o \
./Core/Src/main.o \
./Core/Src/mpu6050.o \
./Core/Src/ssd1306.o \
./Core/Src/stm32f1xx_hal_msp.o \
./Core/Src/stm32f1xx_it.o \
./Core/Src/syscalls.o \
./Core/Src/sysmem.o \
./Core/Src/system_stm32f1xx.o \
./Core/Src/tflm_inference.o \
./Core/Src/tim.o \
./Core/Src/usart.o 

CPP_DEPS += \
./Core/Src/tflm_inference.d 


# Each subdirectory must supply rules for building sources it contributes
Core/Src/%.o Core/Src/%.su Core/Src/%.cyclo: ../Core/Src/%.c Core/Src/subdir.mk
	arm-none-eabi-gcc "$<" -mcpu=cortex-m3 -std=gnu11 -g3 -DDEBUG -DTF_LITE_DISABLE_X86_NEON -DTF_LITE_STATIC_MEMORY -DUSE_HAL_DRIVER -DSTM32F103xB -c -I../Middlewares/tensorflow -I../Core/Inc -I../Drivers/STM32F1xx_HAL_Driver/Inc -I../Drivers/STM32F1xx_HAL_Driver/Inc/Legacy -I../Drivers/CMSIS/Device/ST/STM32F1xx/Include -I../Drivers/CMSIS/Include -O2 -ffunction-sections -fdata-sections -Wall -fstack-usage -fcyclomatic-complexity -MMD -MP -MF"$(@:%.o=%.d)" -MT"$@" --specs=nano.specs -mfloat-abi=soft -mthumb -o "$@"
Core/Src/%.o Core/Src/%.su Core/Src/%.cyclo: ../Core/Src/%.cpp Core/Src/subdir.mk
	arm-none-eabi-g++ "$<" -mcpu=cortex-m3 -std=gnu++14 -g3 -DDEBUG -DTF_LITE_STATIC_MEMORY -DTF_LITE_DISABLE_X86_NEON -DUSE_HAL_DRIVER -DSTM32F103xB -c -I../Middlewares/tensorflow -I../Core/Inc -I../Drivers/STM32F1xx_HAL_Driver/Inc -I../Drivers/STM32F1xx_HAL_Driver/Inc/Legacy -I../Drivers/CMSIS/Device/ST/STM32F1xx/Include -I../Drivers/CMSIS/Include -O0 -ffunction-sections -fdata-sections -fno-exceptions -fno-rtti -fno-use-cxa-atexit -Wall -fstack-usage -fcyclomatic-complexity -MMD -MP -MF"$(@:%.o=%.d)" -MT"$@" --specs=nano.specs -mfloat-abi=soft -mthumb -o "$@"

clean: clean-Core-2f-Src

clean-Core-2f-Src:
	-$(RM) ./Core/Src/differential_privacy.cyclo ./Core/Src/differential_privacy.d ./Core/Src/differential_privacy.o ./Core/Src/differential_privacy.su ./Core/Src/fl_client.cyclo ./Core/Src/fl_client.d ./Core/Src/fl_client.o ./Core/Src/fl_client.su ./Core/Src/fl_protocol.cyclo ./Core/Src/fl_protocol.d ./Core/Src/fl_protocol.o ./Core/Src/fl_protocol.su ./Core/Src/fl_uart_rx.cyclo ./Core/Src/fl_uart_rx.d ./Core/Src/fl_uart_rx.o ./Core/Src/fl_uart_rx.su ./Core/Src/fl_uart_tx.cyclo ./Core/Src/fl_uart_tx.d ./Core/Src/fl_uart_tx.o ./Core/Src/fl_uart_tx.su ./Core/Src/gpio.cyclo ./Core/Src/gpio.d ./Core/Src/gpio.o ./Core/Src/gpio.su ./Core/Src/i2c.cyclo ./Core/Src/i2c.d ./Core/Src/i2c.o ./Core/Src/i2c.su ./Core/Src/i2c_diagnosis.cyclo ./Core/Src/i2c_diagnosis.d ./Core/Src/i2c_diagnosis.o ./Core/Src/i2c_diagnosis.su ./Core/Src/led_display.cyclo ./Core/Src/led_display.d ./Core/Src/led_display.o ./Core/Src/led_display.su ./Core/Src/main.cyclo ./Core/Src/main.d ./Core/Src/main.o ./Core/Src/main.su ./Core/Src/mpu6050.cyclo ./Core/Src/mpu6050.d ./Core/Src/mpu6050.o ./Core/Src/mpu6050.su ./Core/Src/ssd1306.cyclo ./Core/Src/ssd1306.d ./Core/Src/ssd1306.o ./Core/Src/ssd1306.su ./Core/Src/stm32f1xx_hal_msp.cyclo ./Core/Src/stm32f1xx_hal_msp.d ./Core/Src/stm32f1xx_hal_msp.o ./Core/Src/stm32f1xx_hal_msp.su ./Core/Src/stm32f1xx_it.cyclo ./Core/Src/stm32f1xx_it.d ./Core/Src/stm32f1xx_it.o ./Core/Src/stm32f1xx_it.su ./Core/Src/syscalls.cyclo ./Core/Src/syscalls.d ./Core/Src/syscalls.o ./Core/Src/syscalls.su ./Core/Src/sysmem.cyclo ./Core/Src/sysmem.d ./Core/Src/sysmem.o ./Core/Src/sysmem.su ./Core/Src/system_stm32f1xx.cyclo ./Core/Src/system_stm32f1xx.d ./Core/Src/system_stm32f1xx.o ./Core/Src/system_stm32f1xx.su ./Core/Src/tflm_inference.cyclo ./Core/Src/tflm_inference.d ./Core/Src/tflm_inference.o ./Core/Src/tflm_inference.su ./Core/Src/tim.cyclo ./Core/Src/tim.d ./Core/Src/tim.o ./Core/Src/tim.su ./Core/Src/usart.cyclo ./Core/Src/usart.d ./Core/Src/usart.o ./Core/Src/usart.su

.PHONY: clean-Core-2f-Src

