#
# SPDX-FileCopyrightText: The LineageOS Project
# SPDX-License-Identifier: Apache-2.0
#

# Audio
$(call soong_config_set,mainline_qcom_common_soc,primary_audio_policy_configuration_variant,none)

# Bluetooth LE
ifneq ($(TARGET_BLUETOOTH_HAL),)
PRODUCT_PACKAGES += \
    android.hardware.bluetooth_le.prebuilt.xml
endif

# FastRPC DSP daemons
PRODUCT_PACKAGES += \
    hexagonrpcd.sm8250 \
    pd-mapper \
    pd-mapper.rc \
    qrtr-cfg \
    tqftpserv \
    tqftpserv.rc \
    vendor_etc_hexagonrpcd-root_dsp_symlink \
    vendor_etc_hexagonrpcd-root_sensors_registry_symlink

# Graphics
ifeq ($(TARGET_GRAPHICS),mesa)
PRODUCT_COPY_FILES += \
    frameworks/native/data/etc/android.hardware.vulkan.compute-0.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.vulkan.compute.xml \
    frameworks/native/data/etc/android.hardware.vulkan.level-1.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.vulkan.level.xml \
    frameworks/native/data/etc/android.hardware.vulkan.version-1_3.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.vulkan.version.xml \
    frameworks/native/data/etc/android.software.opengles.deqp.level-2026-03-01.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.software.opengles.deqp.level.xml \
    frameworks/native/data/etc/android.software.vulkan.deqp.level-2026-03-01.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.software.vulkan.deqp.level.xml

PRODUCT_VENDOR_PROPERTIES += \
    debug.hwui.renderer=skiavk \
    ro.hardware.egl=mesa \
    ro.hardware.vulkan=freedreno \
    ro.opengles.version=196610
endif

# Gralloc
$(call soong_config_set_string_list,minigbm_upstream,cflags,-DSC_7280)

# Media
PRODUCT_PACKAGES += \
    android.hardware.media.c2-service-v4l2 \
    libc2plugin_store.vendor \
    libchrome.vendor

PRODUCT_COPY_FILES += \
    $(DEVICE_PATH)/soc/sm8250/media/media_codecs_c2.xml:$(TARGET_COPY_OUT_VENDOR)/etc/media_codecs_c2.xml

PRODUCT_VENDOR_PROPERTIES += \
    debug.stagefright.c2-poolmask=0x1f50000 \
    media.c2.hal.selection=aidl \
    ro.vendor.v4l2_codec2.decode_concurrent_instances=16 \
    ro.vendor.v4l2_codec2.decoder.supported.h264=true \
    ro.vendor.v4l2_codec2.decoder.supported.hevc=true \
    ro.vendor.v4l2_codec2.decoder.supported.vp8=true \
    ro.vendor.v4l2_codec2.decoder.supported.vp9=true \
    ro.vendor.v4l2_codec2.encode_concurrent_instances=8 \
    ro.vendor.v4l2_codec2.encoder.supported.h264=true \
    ro.vendor.v4l2_codec2.encoder.supported.hevc=true \
    ro.vendor.v4l2_codec2.encoder.supported.vp8=true
