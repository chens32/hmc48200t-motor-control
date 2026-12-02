# Firmware Tests

Host tests exercise `firmware/common/` without an MCU SDK, board binding, or
connected motor controller. They validate software state and configuration
rules only; they do not validate power-stage, PWM, ADC, protection, or thermal
behavior.
