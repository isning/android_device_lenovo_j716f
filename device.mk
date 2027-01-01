#
# SPDX-FileCopyrightText: The LineageOS Project
# SPDX-License-Identifier: Apache-2.0
#

DEVICE_PATH := device/lenovo/j716f

# Mainline SoC & HAL options
AB_OTA_UPDATER := true
TARGET_QCOM_SOC := sm8250
TARGET_QCOM_SOC_FAMILY := sm8250

TARGET_AUDIO_EFFECT_HAL := none
TARGET_AUDIO_HAL := mainline
TARGET_AUDIO_MAINLINE_UCM_PROFILES := base
TARGET_BLUETOOTH_HAL := custom
TARGET_BOOT_HAL := qcom-caf-aidl
TARGET_GRAPHICS := mesa
TARGET_GRAPHICS_COMPOSER_HAL := custom
TARGET_HAS_VIBRATOR := true
TARGET_HEALTH_HAL := custom
TARGET_LIGHT_HAL := lineage
TARGET_LIGHT_HAL_SCAN_FOR_BACKLIGHT_DEVICES := true
TARGET_POWER_HAL := perfmgr-lineage
TARGET_SENSORS_HAL := mainline
TARGET_SUPPORTS_EXTERNAL_CAMERAS := true
TARGET_SUPPORTS_SUSPEND := true
TARGET_THERMAL_HAL := linaro-libpm
TARGET_USB_HAL := custom
TARGET_USES_TIMEKEEP := true
TARGET_VIBRATOR_HAL := mainline

# Inherit from mainline/common and mainline/qcom-common fragments
$(call inherit-product, device/mainline/common/mainline_common.mk)
MAINLINE_QCOM_COMMON_PATH := device/mainline/qcom-common
include $(MAINLINE_QCOM_COMMON_PATH)/optional/options.mk
include $(MAINLINE_QCOM_COMMON_PATH)/optional/*/product.mk
include $(DEVICE_PATH)/soc/sm8250/product.mk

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
    init.mainline.qcom.sh \
    init.mainline.qcom.start_remoteproc.sh \
    init.recovery.mainline.qcom.rc \
    media_profiles.xml \
    pil-squasher \
    ueventd.qcom.rc

PRODUCT_VENDOR_PROPERTIES += \
    ro.surface_flinger.supports_background_blur=1 \
    ro.vendor.qcom.soc.family=sm8250

# AAPT & Display
PRODUCT_AAPT_CONFIG := normal large xlarge
PRODUCT_AAPT_PREF_CONFIG := xhdpi
TARGET_BOOTANIMATION_HALF_RES := true
TARGET_SCREEN_HEIGHT := 1600
TARGET_SCREEN_WIDTH := 2560

PRODUCT_PACKAGES += \
    android.hardware.composer.hwc3-service.lenovo \
    displayconfig_default_j716f.xml \
    displayconfig_port_0_j716f.xml

# Audio & Dolby Atmos (DAX3)
PRODUCT_PACKAGES += \
    LenovoDolbyAtmos \
    android.hardware.audio.effect.service-aidl.j716f \
    android.hardware.media.c2@1.0.vendor \
    android.hardware.media.c2@1.1.vendor \
    android.hardware.media.c2@1.2.vendor \
    audio_effects_config.j716f.xml \
    libbundleaidl \
    libcodec2_hidl@1.0.vendor \
    libcodec2_hidl@1.1.vendor \
    libcodec2_hidl@1.2.vendor \
    libcodec2_soft_common.vendor \
    libdownmixaidl \
    libdynamicsprocessingaidl \
    libhapticgeneratoraidl \
    libloudnessenhanceraidl \
    libpreprocessingaidl \
    libreverbaidl \
    libsfplugin_ccodec_utils.vendor \
    libvisualizeraidl \
    tinymix.vendor \
    vendor.dolby.audio.effect-service

PRODUCT_COPY_FILES += \
    $(DEVICE_PATH)/audio/ucm2/Qualcomm/sm8250/J716F-HiFi.conf:$(TARGET_COPY_OUT_VENDOR)/etc/alsa/ucm2/Qualcomm/sm8250/J716F-HiFi.conf \
    $(DEVICE_PATH)/audio/ucm2/conf.d/sm8250/Lenovo-Xiaoxin-Pad-Pro-2021.conf:$(TARGET_COPY_OUT_VENDOR)/etc/alsa/ucm2/conf.d/sm8250/Lenovo-Xiaoxin-Pad-Pro-2021.conf \
    $(DEVICE_PATH)/audio/ucm2/conf.d/sm8250/Lenovo-Xiaoxin-Pad-Pro-2021.conf:$(TARGET_COPY_OUT_VENDOR)/etc/alsa/ucm2/conf.d/sm8250/sm8250.conf

# Bluetooth
PRODUCT_PACKAGES += \
    android.hardware.bluetooth.prebuilt.xml \
    android.hardware.bluetooth_le.prebuilt.xml \
    android.hardware.bluetooth-service.lenovo

# Camera
PRODUCT_PACKAGES += \
    android.hardware.camera.provider-V3-sm8250-service \
    camera.libcamera.sm8250 \
    libcamera_camera_hal_j716f.yaml

# Dalvik
$(call inherit-product, frameworks/native/build/tablet-10in-xhdpi-2048-dalvik-heap.mk)

# DRM
PRODUCT_PACKAGES += \
    com.android.hardware.drm.clearkey

# Dynamic Partitions & Virtual A/B
PRODUCT_USE_DYNAMIC_PARTITIONS := true
$(call inherit-product, $(SRC_TARGET_DIR)/product/virtual_ab_ota/launch.mk)

PRODUCT_PACKAGES += \
    fsck.f2fs_ramdisk

# Fingerprint
PRODUCT_PACKAGES += \
    android.hardware.biometrics.fingerprint-service.j716f \
    libQSEEComAPI \
    libion.j716f

# Firmware & Hexagon socinfo
PRODUCT_PACKAGES += \
    all_symlink_firmware_j716f

PRODUCT_COPY_FILES += \
    $(call find-copy-subdir-files,*,$(DEVICE_PATH)/socinfo/,$(TARGET_COPY_OUT_VENDOR)/etc/hexagonrpcd-root/socinfo/)

# Health & Charging Control
PRODUCT_PACKAGES += \
    android.hardware.health-service.j716f \
    android.hardware.health-service.j716f_recovery \
    charger_res_images_vendor \
    vendor.lineage.health-service.j716f

# Init
PRODUCT_PACKAGES += \
    fstab.j716f \
    fstab.j716f.ramdisk \
    init.j716f.cs35l41.sh \
    init.j716f.rc \
    init.recovery.j716f.rc \
    ueventd.j716f.rc

# Input
PRODUCT_PACKAGES += \
    Goodix_Capacitive_TouchScreen.idc \
    Lenovo_Folio_Hall_Switch.kl \
    Vendor_04f3_Product_3164.idc \
    Vendor_17ef_Product_610b.idc

# Additional Platform & Lineage AIDL HALs
PRODUCT_PACKAGES += \
    android.hardware.dumpstate-service.lenovo \
    android.hardware.oemlock-service.lenovo \
    android.hardware.power.stats-service.lenovo \
    android.hardware.rebootescrow-service.lenovo \
    android.hardware.usb-service.lenovo \
    vendor.lineage.livedisplay-service.lenovo

# Overlays
PRODUCT_PACKAGES += \
    ApertureResTargetJ716F \
    FrameworksResTargetJ716F \
    LineageSDKResTargetJ716F \
    SettingsProviderResTargetJ716F \
    SettingsResTargetJ716F \
    SystemUIResTargetJ716F \
    WifiResTargetJ716F

# Permissions
PRODUCT_COPY_FILES += \
    frameworks/native/data/etc/android.hardware.audio.low_latency.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.audio.low_latency.xml \
    frameworks/native/data/etc/android.hardware.camera.autofocus.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.camera.autofocus.xml \
    frameworks/native/data/etc/android.hardware.camera.flash-autofocus.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.camera.flash-autofocus.xml \
    frameworks/native/data/etc/android.hardware.opengles.aep.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.opengles.aep.xml \
    frameworks/native/data/etc/android.hardware.sensor.proximity.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.sensor.proximity.xml \
    frameworks/native/data/etc/android.software.verified_boot.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.software.verified_boot.xml \
    frameworks/native/data/etc/android.hardware.camera.front.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.camera.front.xml \
    frameworks/native/data/etc/android.hardware.camera.full.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.camera.full.xml \
    frameworks/native/data/etc/android.hardware.camera.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.camera.xml \
    frameworks/native/data/etc/android.hardware.fingerprint.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.fingerprint.xml \
    frameworks/native/data/etc/android.hardware.sensor.accelerometer.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.sensor.accelerometer.xml \
    frameworks/native/data/etc/android.hardware.sensor.compass.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.sensor.compass.xml \
    frameworks/native/data/etc/android.hardware.sensor.gyroscope.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.sensor.gyroscope.xml \
    frameworks/native/data/etc/android.hardware.sensor.light.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.sensor.light.xml \
    frameworks/native/data/etc/android.hardware.touchscreen.multitouch.jazzhand.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.touchscreen.multitouch.jazzhand.xml \
    frameworks/native/data/etc/android.hardware.usb.accessory.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.usb.accessory.xml \
    frameworks/native/data/etc/android.hardware.wifi.direct.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.wifi.direct.xml \
    frameworks/native/data/etc/android.hardware.wifi.passpoint.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.wifi.passpoint.xml \
    frameworks/native/data/etc/android.software.freeform_window_management.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.software.freeform_window_management.xml \
    frameworks/native/data/etc/tablet_core_hardware.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/tablet_core_hardware.xml

# Scoped Storage
$(call inherit-product, $(SRC_TARGET_DIR)/product/emulated_storage.mk)

# Sensors
$(call soong_config_set_bool,libsensors_libssc,enabled,false)
$(call soong_config_set_string_list,sensors_hal_mainline,include_custom_backends,//hardware/lenovo:libsensors_libssc_sm8250)
$(call soong_config_set,sensors_hal_mainline,load_custom_backends,libssc_sm8250$(comma)iio)

PRODUCT_PACKAGES += \
    sensors.j716f.conf

# Shipping API & VINTF
PRODUCT_OTA_ENFORCE_VINTF_KERNEL_REQUIREMENTS := false
PRODUCT_SHIPPING_API_LEVEL := 30

# Soong namespaces
PRODUCT_SOONG_NAMESPACES += \
    $(DEVICE_PATH) \
    device/mainline/qcom-common \
    hardware/lenovo \
    hardware/lenovo/v4l2_codec2 \
    hardware/mainline/qcom \
    hardware/qcom/wlan \
    hardware/qcom/wlan/legacy

# Thermal
PRODUCT_PACKAGES += \
    thermal-j716f.json

# Wi-Fi
PRODUCT_PACKAGES += \
    android.hardware.wifi-service

# Inherit the proprietary files
$(call inherit-product, vendor/lenovo/j716f/j716f-vendor.mk)
