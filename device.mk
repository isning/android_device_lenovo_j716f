#
# SPDX-FileCopyrightText: 2026 The LineageOS Project
# SPDX-License-Identifier: Apache-2.0
#

DEVICE_PATH := device/lenovo/j716f

# SoC & Mainline Stack Options (must precede mainline_qcom-common / mainline_common inherit)
AB_OTA_UPDATER := true
TARGET_QCOM_SOC := sm8250
TARGET_QCOM_SOC_FAMILY := sm8250

TARGET_BOOT_HAL := qcom-caf-aidl
TARGET_GRAPHICS := mesa
TARGET_GRAPHICS_COMPOSER_HAL := drm_hwcomposer
TARGET_AUDIO_HAL := mainline
TARGET_AUDIO_EFFECT_HAL := legacy
TARGET_AUDIO_MAINLINE_UCM_PROFILES := base
TARGET_BLUETOOTH_HAL := default-aidl
TARGET_HEALTH_HAL := custom
TARGET_LIGHT_HAL := lineage
TARGET_LIGHT_HAL_SCAN_FOR_BACKLIGHT_DEVICES := true
TARGET_POWER_HAL := default-aidl
TARGET_SENSORS_HAL := mainline
TARGET_THERMAL_HAL := linaro-libpm
TARGET_HAS_VIBRATOR := true
TARGET_VIBRATOR_HAL := mainline
TARGET_SUPPORTS_EXTERNAL_CAMERAS := true
TARGET_SUPPORTS_SUSPEND := true
TARGET_USES_TIMEKEEP := true

# Inherit mainline/common + mainline/qcom-common fragments cleanly without patching upstream qcom-common
$(call inherit-product, device/mainline/common/mainline_common.mk)
MAINLINE_QCOM_COMMON_PATH := device/mainline/qcom-common
include $(MAINLINE_QCOM_COMMON_PATH)/optional/options.mk
include $(MAINLINE_QCOM_COMMON_PATH)/optional/*/product.mk
include $(DEVICE_PATH)/soc/sm8250/product.mk

# Bundle self-contained QRTR-reconnecting libsensors_libssc_j716f backend into com.android.hardware.sensors.mainline
$(call soong_config_set_bool,libsensors_libssc,enabled,false)
$(call soong_config_set_string_list,sensors_hal_mainline,include_custom_backends,//device/lenovo/j716f:libsensors_libssc_j716f)
$(call soong_config_set,sensors_hal_mainline,load_custom_backends,libssc_j716f$(comma)iio)

ifeq ($(wildcard hardware/qcom-caf/common/Android.bp),)
$(call soong_config_set_bool,mainline_qcom_common,path_hardware_qcom_caf_common_is_absent,true)
PRODUCT_PACKAGES += \
    mainline_qcom-common_vendor_dsp_mountpoint \
    mainline_qcom-common_vendor_firmware_mnt_mountpoint
else
PRODUCT_PACKAGES += \
    vendor_dsp_mountpoint \
    vendor_firmware_mnt_mountpoint
endif

TARGET_MINIGBM_PLATFORM ?= msm

PRODUCT_PACKAGES += \
    init.mainline.qcom.rc \
    init.recovery.mainline.qcom.rc \
    init.mainline.qcom.sh \
    init.mainline.qcom.start_remoteproc.sh \
    media_profiles.xml \
    ueventd.qcom.rc \
    pil-squasher

PRODUCT_VENDOR_PROPERTIES += \
    ro.vendor.qcom.soc.family=sm8250 \
    ro.surface_flinger.supports_background_blur=1

PRODUCT_SOONG_NAMESPACES += \
    device/mainline/qcom-common \
    hardware/mainline/qcom

# Soong namespaces
PRODUCT_SOONG_NAMESPACES += \
    $(DEVICE_PATH) \
    vendor/lenovo/sm8250-opensource/v4l2_codec2

# Dynamic Partitions & Virtual A/B (Boot Header v2 without vendor_boot)
PRODUCT_USE_DYNAMIC_PARTITIONS := true
$(call inherit-product, $(SRC_TARGET_DIR)/product/virtual_ab_ota/launch.mk)
PRODUCT_PACKAGES += \
    fsck.f2fs_ramdisk

# Device-specific AIDL Health V5 HAL (TI BQ27541-G1 SoH/charge_now + UFS 3.1 lifetime & disk stats)
PRODUCT_PACKAGES += \
    android.hardware.health-service.j716f \
    android.hardware.health-service.j716f_recovery \
    charger_res_images_vendor

# Display & Dalvik Heap (6GB / 8GB LPDDR4X Tablet, 2560x1600 @ 320dpi)
PRODUCT_AAPT_CONFIG := normal large xlarge
PRODUCT_AAPT_PREF_CONFIG := xhdpi
TARGET_SCREEN_WIDTH := 2560
TARGET_SCREEN_HEIGHT := 1600
TARGET_BOOTANIMATION_HALF_RES := true
$(call inherit-product, frameworks/native/build/tablet-10in-xhdpi-2048-dalvik-heap.mk)

# Scoped Storage
$(call inherit-product, $(SRC_TARGET_DIR)/product/emulated_storage.mk)

# Shipping API & VINTF (FCM target-level 8 via vintf/manifest.xml)
PRODUCT_SHIPPING_API_LEVEL := 30
TARGET_REQUIRES_HIDL_CAS_HAL := false
PRODUCT_OTA_ENFORCE_VINTF_KERNEL_REQUIREMENTS := false

# Init, Fstab & Ueventd
PRODUCT_PACKAGES += \
    fstab.j716f \
    fstab.j716f.ramdisk \
    init.j716f.rc \
    init.mainline.qcom.sm8250.rc \
    init.recovery.j716f.rc \
    init.j716f.cs35l41.sh \
    tinymix.vendor \
    ueventd.j716f.rc

# Audio: ALSA UCM2 profiles for Quad CS35L41 Speakers + VA-DMIC/ES7210 4-Mic + FSA4480 USB-C Jack
PRODUCT_COPY_FILES += \
    $(DEVICE_PATH)/audio/ucm2/Qualcomm/sm8250/J716F-HiFi.conf:$(TARGET_COPY_OUT_VENDOR)/etc/alsa/ucm2/Qualcomm/sm8250/J716F-HiFi.conf \
    $(DEVICE_PATH)/audio/ucm2/conf.d/sm8250/Lenovo-Xiaoxin-Pad-Pro-2021.conf:$(TARGET_COPY_OUT_VENDOR)/etc/alsa/ucm2/conf.d/sm8250/sm8250.conf \
    $(DEVICE_PATH)/audio/ucm2/conf.d/sm8250/Lenovo-Xiaoxin-Pad-Pro-2021.conf:$(TARGET_COPY_OUT_VENDOR)/etc/alsa/ucm2/conf.d/sm8250/Lenovo-Xiaoxin-Pad-Pro-2021.conf

# Input Configurations (Goodix Touchscreen, Magnetic Pogo Keyboard/Trackpad, Folio Hall Lid Switch)
PRODUCT_PACKAGES += \
    Goodix_Capacitive_TouchScreen.idc \
    Vendor_17ef_Product_610b.idc \
    Vendor_04f3_Product_3164.idc \
    Lenovo_Folio_Hall_Switch.kl

# Thermal Configuration (linaro-libpm AIDL Thermal HAL mapped to SM8250/J716F thermal_zones)
PRODUCT_PACKAGES += \
    sensors.j716f.conf \
    thermal-j716f.json \
    vendor_etc_hexagonrpcd-root_sensors_sns_reg_version_symlink

# RRO Overlays (2560x1600@90Hz, AMOLED 2047-step brightness, audio jack devinput, Hall lid sleep, Wi-Fi 6, left-edge SFPS UI)
PRODUCT_PACKAGES += \
    FrameworksResOverlayJ716F \
    SettingsOverlayJ716F \
    SystemUIOverlayJ716F \
    WifiOverlayJ716F

# DRM (Android 17 AIDL ClearKey DRM APEX)
PRODUCT_PACKAGES += \
    com.android.hardware.drm.clearkey

# Cameras (MIPI CSI qcom-camss + libcamera SwIspConverter + AIDL ICameraProvider/internal/0)
PRODUCT_PACKAGES += \
    android.hardware.camera.provider-V3-j716f-service \
    camera.libcamera.j716f \
    libcamera_camera_hal_j716f.yaml

# Biometrics (Side Power-Button Goodix GF3626 + Mainline QSEECOM TEE + AIDL IFingerprint V5)
PRODUCT_PACKAGES += \
    android.hardware.biometrics.fingerprint-service.j716f \
    libQSEEComAPI \
    libion.j716f

# Hardware Feature Permissions (Tablet, Wi-Fi, BT, USB Host/Accessory, Sensors, Multi-touch, Camera, Fingerprint)
PRODUCT_COPY_FILES += \
    frameworks/native/data/etc/tablet_core_hardware.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/tablet_core_hardware.xml \
    frameworks/native/data/etc/android.hardware.touchscreen.multitouch.jazzhand.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.touchscreen.multitouch.jazzhand.xml \
    frameworks/native/data/etc/android.hardware.sensor.accelerometer.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.sensor.accelerometer.xml \
    frameworks/native/data/etc/android.hardware.sensor.compass.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.sensor.compass.xml \
    frameworks/native/data/etc/android.hardware.sensor.gyroscope.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.sensor.gyroscope.xml \
    frameworks/native/data/etc/android.hardware.sensor.light.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.sensor.light.xml \
    frameworks/native/data/etc/android.hardware.usb.accessory.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.usb.accessory.xml \
    frameworks/native/data/etc/android.hardware.wifi.direct.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.wifi.direct.xml \
    frameworks/native/data/etc/android.hardware.wifi.passpoint.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.wifi.passpoint.xml \
    frameworks/native/data/etc/android.hardware.camera.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.camera.xml \
    frameworks/native/data/etc/android.hardware.camera.full.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.camera.full.xml \
    frameworks/native/data/etc/android.hardware.camera.autofocus.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.camera.autofocus.xml \
    frameworks/native/data/etc/android.hardware.camera.front.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.camera.front.xml \
    frameworks/native/data/etc/android.hardware.fingerprint.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.fingerprint.xml

# Pure Firmware & SLPI Sensor Config Vendor Tree
$(call inherit-product, vendor/lenovo/j716f/j716f-vendor.mk)
