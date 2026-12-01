################################################################################
# Automatically-generated file. Do not edit!
################################################################################

# Add inputs and outputs from these tool invocations to the build variables 
C_SRCS += \
../src/effects/effects.c 

OBJS += \
./src/effects/effects.o 

C_DEPS += \
./src/effects/effects.d 


# Each subdirectory must supply rules for building sources it contributes
src/effects/%.o: ../src/effects/%.c
	@echo 'Building file: $<'
	@echo 'Invoking: ARM v7 gcc compiler'
	arm-none-eabi-gcc -Wall -O0 -g3 -c -fmessage-length=0 -MT"$@" -mcpu=cortex-a9 -mfpu=vfpv3 -mfloat-abi=hard -IC:/Users/benteslp/Documents/A/zybo-z7-10-guitar-pedal/vitis_workspace/guitar_pedal_platform/export/guitar_pedal_platform/sw/guitar_pedal_platform/standalone_domain/bspinclude/include -MMD -MP -MF"$(@:%.o=%.d)" -MT"$(@)" -o "$@" "$<"
	@echo 'Finished building: $<'
	@echo ' '


