#
# SPDX-FileCopyrightText: The LineageOS Project
# SPDX-License-Identifier: Apache-2.0
#

$(call inherit-product, $(SRC_TARGET_DIR)/product/core_64_bit.mk)
$(call inherit-product, $(SRC_TARGET_DIR)/product/full_base.mk)

# Inherit from j716f device
$(call inherit-product, device/lenovo/j716f/device.mk)

PRODUCT_NAME := aosp_j716f
PRODUCT_DEVICE := j716f
PRODUCT_BRAND := Lenovo
PRODUCT_MODEL := Lenovo TB-J716F
PRODUCT_MANUFACTURER := LENOVO
PRODUCT_CHARACTERISTICS := tablet
