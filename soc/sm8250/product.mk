#
# SPDX-FileCopyrightText: 2026 The LineageOS Project
# SPDX-License-Identifier: Apache-2.0
#

# Mainline AIDL Audio HAL discovers endpoints via ALSA UCM2 (no XML policy needed)
$(call soong_config_set,mainline_qcom_common_soc,primary_audio_policy_configuration_variant,none)

# Bluetooth LE
ifneq ($(TARGET_BLUETOOTH_HAL),)
PRODUCT_PACKAGES += \
    android.hardware.bluetooth_le.prebuilt.xml
endif

# FastRPC DSP daemons (ADSP rootpd + SLPI/SDSP sensorspd via self-contained hexagonrpcd.j716f)
PRODUCT_PACKAGES += \
    hexagonrpcd.j716f \
    vendor_etc_hexagonrpcd-root_dsp_symlink \
    vendor_etc_hexagonrpcd-root_sensors_registry_symlink \
    pd-mapper \
    pd-mapper.rc \
    qrtr-cfg \
    tqftpserv \
    tqftpserv.rc

# Graphics (Mesa Adreno 650: OpenGL ES 3.2 + Turnip Vulkan 1.3 + SkiaVk)
ifeq ($(TARGET_GRAPHICS),mesa)
PRODUCT_COPY_FILES += \
    frameworks/native/data/etc/android.hardware.vulkan.compute-0.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.vulkan.compute.xml \
    frameworks/native/data/etc/android.hardware.vulkan.level-1.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.vulkan.level.xml \
    frameworks/native/data/etc/android.hardware.vulkan.version-1_3.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.vulkan.version.xml \
    frameworks/native/data/etc/android.software.opengles.deqp.level-2026-03-01.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.software.opengles.deqp.level.xml \
    frameworks/native/data/etc/android.software.vulkan.deqp.level-2026-03-01.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.software.vulkan.deqp.level.xml

PRODUCT_VENDOR_PROPERTIES += \
    ro.hardware.egl=mesa \
    ro.hardware.vulkan=freedreno \
    ro.opengles.version=196610 \
    debug.hwui.renderer=skiavk
endif

# Graphics allocator (minigbm UBWC / MSM alignment)
$(call soong_config_set_string_list,minigbm_upstream,cflags,-DSC_7280)

# Hardware Video Codec2 (Qualcomm Venus V4L2 stateful H.264/HEVC/VP9 4K60, self-contained in device/lenovo/j716f/media)
PRODUCT_PACKAGES += \
    android.hardware.media.c2-service-v4l2 \
    android.hardware.media.c2-extended-seccomp_policy.j716f \
    libc2plugin_store.vendor

PRODUCT_COPY_FILES += \
    device/lenovo/j716f/soc/sm8250/media/media_codecs_c2.xml:$(TARGET_COPY_OUT_VENDOR)/etc/media_codecs_c2.xml

PRODUCT_VENDOR_PROPERTIES += \
    media.c2.hal.selection=aidl \
    ro.vendor.v4l2_codec2.decoder.supported.h264=true \
    ro.vendor.v4l2_codec2.decoder.supported.hevc=true \
    ro.vendor.v4l2_codec2.decoder.supported.vp8=true \
    ro.vendor.v4l2_codec2.decoder.supported.vp9=true \
    ro.vendor.v4l2_codec2.encoder.supported.h264=true \
    ro.vendor.v4l2_codec2.encoder.supported.hevc=true \
    ro.vendor.v4l2_codec2.encoder.supported.vp8=true \
    ro.vendor.v4l2_codec2.decode_concurrent_instances=16 \
    ro.vendor.v4l2_codec2.encode_concurrent_instances=8 \
    debug.stagefright.c2-poolmask=0x1f50000
