#
# SPDX-FileCopyrightText: 2026 The LineageOS Project
# SPDX-License-Identifier: Apache-2.0
#

# Architecture (Snapdragon 870 / SM8250-AC Kryo 585: ARMv8.2-A + DotProd)
TARGET_ARCH := arm64
TARGET_ARCH_VARIANT := armv8-2a-dotprod
TARGET_CPU_ABI := arm64-v8a
TARGET_CPU_ABI2 :=
ifeq ($(TARGET_CPU_VARIANT_RUNTIME_ENABLE),true)
TARGET_CPU_VARIANT := generic
TARGET_CPU_VARIANT_RUNTIME := kryo385
else
TARGET_CPU_VARIANT := kryo385
endif

ifneq ($(TARGET_SUPPORTS_32_BIT_APPS),false)
TARGET_2ND_ARCH := arm
TARGET_2ND_ARCH_VARIANT := armv8-2a
TARGET_2ND_CPU_ABI := armeabi-v7a
TARGET_2ND_CPU_ABI2 := armeabi
ifeq ($(TARGET_CPU_VARIANT_RUNTIME_ENABLE),true)
TARGET_2ND_CPU_VARIANT := generic
TARGET_2ND_CPU_VARIANT_RUNTIME := kryo385
else
TARGET_2ND_CPU_VARIANT := kryo385
endif
endif

# Boot parameters
MAINLINE_QCOM_SOC_ANDROIDBOOT_PARAMS := \
    androidboot.boot_devices=soc@0/1d84000.ufshc

ifneq ($(TARGET_SUPPORTS_32_BIT_APPS),false)
MAINLINE_QCOM_SOC_KERNEL_PARAMS += allow_mismatched_32bit_el0
endif

# Platform
BOARD_FLASH_BLOCK_SIZE := 262144
