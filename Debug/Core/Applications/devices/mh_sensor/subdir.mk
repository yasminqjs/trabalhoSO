################################################################################
# Automatically-generated file. Do not edit!
# Toolchain: GNU Tools for STM32 (12.3.rel1)
################################################################################

# Add inputs and outputs from these tool invocations to the build variables 
C_SRCS += \
../Core/Applications/devices/mh_sensor/mh.c 

OBJS += \
./Core/Applications/devices/mh_sensor/mh.o 

C_DEPS += \
./Core/Applications/devices/mh_sensor/mh.d 


# Each subdirectory must supply rules for building sources it contributes
Core/Applications/devices/mh_sensor/%.o Core/Applications/devices/mh_sensor/%.su Core/Applications/devices/mh_sensor/%.cyclo: ../Core/Applications/devices/mh_sensor/%.c Core/Applications/devices/mh_sensor/subdir.mk
	arm-none-eabi-gcc "$<" -mcpu=cortex-m7 -std=gnu11 -g3 -DDEBUG -DUSE_HAL_DRIVER -DSTM32F746xx -c -I../Core/Inc -I../FATFS/Target -I../FATFS/App -I../USB_HOST/App -I../USB_HOST/Target -I../Drivers/STM32F7xx_HAL_Driver/Inc -I../Drivers/STM32F7xx_HAL_Driver/Inc/Legacy -I../Middlewares/Third_Party/FreeRTOS/Source/include -I../Middlewares/Third_Party/FreeRTOS/Source/CMSIS_RTOS -I../Middlewares/Third_Party/FreeRTOS/Source/portable/GCC/ARM_CM7/r0p1 -I../Middlewares/Third_Party/FatFs/src -I../Middlewares/ST/STM32_USB_Host_Library/Core/Inc -I../Middlewares/ST/STM32_USB_Host_Library/Class/CDC/Inc -I../Drivers/CMSIS/Device/ST/STM32F7xx/Include -I../Drivers/CMSIS/Include -O0 -ffunction-sections -fdata-sections -Wall -fstack-usage -fcyclomatic-complexity -MMD -MP -MF"$(@:%.o=%.d)" -MT"$@" --specs=nano.specs -mfpu=fpv5-sp-d16 -mfloat-abi=hard -mthumb -o "$@"

clean: clean-Core-2f-Applications-2f-devices-2f-mh_sensor

clean-Core-2f-Applications-2f-devices-2f-mh_sensor:
	-$(RM) ./Core/Applications/devices/mh_sensor/mh.cyclo ./Core/Applications/devices/mh_sensor/mh.d ./Core/Applications/devices/mh_sensor/mh.o ./Core/Applications/devices/mh_sensor/mh.su

.PHONY: clean-Core-2f-Applications-2f-devices-2f-mh_sensor

