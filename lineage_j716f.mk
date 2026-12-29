#
# SPDX-FileCopyrightText: 2026 The LineageOS Project
# SPDX-License-Identifier: Apache-2.0
#

# Exclude deprecated 32-bit HIDL CAS 1.2 HAL before inheriting base_vendor.mk
TARGET_REQUIRES_HIDL_CAS_HAL := false

# Inherit from core AOSP Wi-Fi tablet configuration
$(call inherit-product, $(SRC_TARGET_DIR)/product/core_64_bit.mk)
$(call inherit-product, $(SRC_TARGET_DIR)/product/full_base.mk)

# Inherit from TB-J716F device configuration
$(call inherit-product, device/lenovo/j716f/device.mk)

# Inherit common LineageOS Wi-Fi tablet configuration
$(call inherit-product, vendor/lineage/config/common_full_tablet_wifionly.mk)

PRODUCT_NAME := lineage_j716f
PRODUCT_DEVICE := j716f
PRODUCT_BRAND := Lenovo
PRODUCT_MODEL := Lenovo TB-J716F
PRODUCT_MANUFACTURER := LENOVO
PRODUCT_CHARACTERISTICS := tablet

PRODUCT_GMS_CLIENTID_BASE := android-lenovo

PRODUCT_BUILD_PROP_OVERRIDES += \
    BuildDesc="LenovoTB-J716F_PRC-user 13 TKQ1.221013.002 15.0.485_240205 release-keys" \
    BuildFingerprint=Lenovo/LenovoTB-J716F_PRC/J716F:13/TKQ1.221013.002/15.0.485_240205:user/release-keys \
    DeviceProduct=LenovoTB-J716F_PRC
