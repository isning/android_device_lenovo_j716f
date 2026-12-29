#
# SPDX-FileCopyrightText: 2026 The LineageOS Project
# SPDX-License-Identifier: Apache-2.0
#

DEVICE_PATH := device/lenovo/j716f
KERNEL_PREBUILT_DIR := device/lenovo/j716f-kernel/prebuilts
USES_DEVICE_LENOVO_J716F := true

# Toggle between GSI-ready lower-half vendor build (true: all 287 .ko in vendor_dlkm + single-system fstab)
# and full native LineageOS 24 multi-partition super.img/OTA build (false).
J716F_GSI_VENDOR_BUILD ?= false
$(call soong_config_set_bool,j716f_build,gsi_vendor_mode,$(J716F_GSI_VENDOR_BUILD))

# Prebuilt Strict-KMI android17-6.18 GKI Image + DTB + DTBO + Signed Modules
TARGET_PREBUILT_KERNEL := $(KERNEL_PREBUILT_DIR)/Image
ifeq ($(J716F_GSI_VENDOR_BUILD),true)
TARGET_KERNEL_MIXED_MODE := false
else
TARGET_KERNEL_MIXED_MODE := true
endif

BOOT_KERNEL_MODULES := $(strip $(shell cat $(KERNEL_PREBUILT_DIR)/first_stage.modules.load))
RECOVERY_KERNEL_MODULES := $(strip $(shell cat $(KERNEL_PREBUILT_DIR)/recovery.modules.load))

# Inherit mainline/common + mainline/qcom-common fragments cleanly with self-contained soc/sm8250
USES_DEVICE_MAINLINE_QCOM_COMMON := true
MAINLINE_COMMON_PATH := device/mainline/common
MAINLINE_QCOM_COMMON_PATH := device/mainline/qcom-common
include device/mainline/common/BoardConfigMainlineCommon.mk
-include $(MAINLINE_QCOM_COMMON_PATH)/optional/*/board.mk
include $(DEVICE_PATH)/soc/sm8250/board.mk

TARGET_BOARD_PLATFORM := qcom
BOARD_MESA3D_GALLIUM_DRIVERS += freedreno
BOARD_MESA3D_VULKAN_DRIVERS += freedreno
MAINLINE_QCOM_KERNEL_PARAMS := console=ttyMSM0,115200n8
TARGET_PRODUCT_PROP += $(MAINLINE_QCOM_COMMON_PATH)/properties/product.prop
TARGET_VENDOR_PROP += \
    $(MAINLINE_QCOM_COMMON_PATH)/properties/vendor.prop \
    $(MAINLINE_QCOM_COMMON_PATH)/properties/vendor_bluetooth.prop
BOARD_VENDOR_SEPOLICY_DIRS += $(MAINLINE_QCOM_COMMON_PATH)/sepolicy/vendor

# Wi-Fi only tablet (disable cellular RIL daemon)
ENABLE_VENDOR_RIL_SERVICE := false

# A/B & Native UFS Partition Layout (TB-J716F: Header v2, dedicated recovery_a/b, no vendor_boot)
AB_OTA_UPDATER := true
BOARD_USES_RECOVERY_AS_BOOT := false

ifeq ($(J716F_GSI_VENDOR_BUILD),true)
AB_OTA_PARTITIONS := \
    boot \
    dtbo \
    recovery \
    system \
    vendor \
    odm \
    vendor_dlkm \
    vbmeta \
    vbmeta_system
else
AB_OTA_PARTITIONS := \
    boot \
    dtbo \
    recovery \
    system \
    system_ext \
    product \
    vendor \
    odm \
    vendor_dlkm \
    system_dlkm \
    vbmeta \
    vbmeta_system
endif

# Boot / DTB / DTBO / Ramdisk (Boot Image Header v2, 4K page size)
BOARD_BOOT_HEADER_VERSION := 2
BOARD_INCLUDE_DTB_IN_BOOTIMG := true
BOARD_PREBUILT_DTBIMAGE_DIR := $(KERNEL_PREBUILT_DIR)/dtb/qcom
BOARD_PREBUILT_DTBOIMAGE := $(KERNEL_PREBUILT_DIR)/dtbo.img
BOARD_KERNEL_BASE := 0x00000000
BOARD_KERNEL_PAGESIZE := 4096
BOARD_RAMDISK_USE_LZ4 := true

BOARD_MKBOOTIMG_ARGS := \
    --kernel_offset 0x00008000 \
    --ramdisk_offset 0x01000000 \
    --tags_offset 0x00000100 \
    --dtb_offset 0x01f00000 \
    --header_version $(BOARD_BOOT_HEADER_VERSION)

ifeq ($(J716F_GSI_VENDOR_BUILD),true)
J716F_BOOT_DEVICES := soc@0/1d84000.ufshc,soc@0/8804000.mmc
else
J716F_BOOT_DEVICES := soc@0/1d84000.ufshc
endif

BOARD_KERNEL_CMDLINE := \
    $(MAINLINE_COMMON_ANDROIDBOOT_PARAMS) \
    $(MAINLINE_COMMON_KERNEL_PARAMS) \
    $(MAINLINE_QCOM_KERNEL_PARAMS) \
    $(MAINLINE_QCOM_SOC_KERNEL_PARAMS) \
    androidboot.bootdevice=1d84000.ufshc \
    androidboot.boot_devices=$(J716F_BOOT_DEVICES) \
    androidboot.fstab_suffix=j716f \
    androidboot.hardware=j716f \
    androidboot.usbcontroller=a600000.usb \
    console=tty0 \
    pstore.kmsg_bytes=131072 \
    swiotlb=2048

# Initial bring-up permissive toggle (flip to enforcing after SELinux audit pass)
BOARD_KERNEL_CMDLINE += \

# Strict-KMI GKI Two-Stage Module Packaging for Header v2 (no vendor_boot):
# 1) Stage-1 modules must reside inside boot.img generic/first_stage ramdisk so first_stage_init
#    probes RPMh/ICC/clocks/UFS (1d84000.ufshc) and mounts super logical partitions.
# 2) Stage-2 modules reside inside system_dlkm & vendor_dlkm logical partitions inside super.
# 3) Retain X.509 cryptographic signatures required by GKI CONFIG_MODULE_SIG_FORCE=y.
BOARD_DO_NOT_STRIP_GENERIC_RAMDISK_MODULES := true
BOARD_DO_NOT_STRIP_VENDOR_RAMDISK_MODULES := true
BOARD_DO_NOT_STRIP_RECOVERY_MODULES := true
BOARD_DO_NOT_STRIP_SYSTEM_MODULES := true
BOARD_DO_NOT_STRIP_VENDOR_MODULES := true

BOARD_VENDOR_RAMDISK_KERNEL_MODULES :=
BOARD_VENDOR_RAMDISK_KERNEL_MODULES_LOAD :=
BOARD_GENERIC_RAMDISK_KERNEL_MODULES := $(addprefix $(KERNEL_PREBUILT_DIR)/,$(BOOT_KERNEL_MODULES))
BOARD_GENERIC_RAMDISK_KERNEL_MODULES_LOAD := $(BOOT_KERNEL_MODULES)

BOARD_RECOVERY_KERNEL_MODULES := $(addprefix $(KERNEL_PREBUILT_DIR)/,$(RECOVERY_KERNEL_MODULES))
BOARD_RECOVERY_KERNEL_MODULES_LOAD := $(RECOVERY_KERNEL_MODULES)

ifeq ($(J716F_GSI_VENDOR_BUILD),true)
BOARD_SYSTEM_KERNEL_MODULES :=
BOARD_SYSTEM_KERNEL_MODULES_LOAD :=
ALL_UNIFIED_MODULES := $(strip $(shell awk 'FNR==NR{a[$$1]=1; print $$1; next} !($$1 in a){a[$$1]=1; print $$1}' $(KERNEL_PREBUILT_DIR)/full_ordered.modules.load $(KERNEL_PREBUILT_DIR)/system_dlkm.modules.load $(KERNEL_PREBUILT_DIR)/vendor_dlkm.modules.load))
BOARD_VENDOR_KERNEL_MODULES_LOAD := $(ALL_UNIFIED_MODULES)
BOARD_VENDOR_KERNEL_MODULES := $(addprefix $(KERNEL_PREBUILT_DIR)/,$(BOARD_VENDOR_KERNEL_MODULES_LOAD))
else
BOARD_SYSTEM_KERNEL_MODULES_LOAD := $(strip $(shell cat $(KERNEL_PREBUILT_DIR)/system_dlkm.modules.load))
BOARD_SYSTEM_KERNEL_MODULES := $(addprefix $(KERNEL_PREBUILT_DIR)/,$(BOARD_SYSTEM_KERNEL_MODULES_LOAD))

BOARD_VENDOR_KERNEL_MODULES_LOAD := $(strip $(shell cat $(KERNEL_PREBUILT_DIR)/vendor_dlkm.modules.load))
BOARD_VENDOR_KERNEL_MODULES := $(addprefix $(KERNEL_PREBUILT_DIR)/,$(BOARD_VENDOR_KERNEL_MODULES_LOAD))
endif

# Exact TB-J716F Physical UFS Partition Byte Sizes (verified via blockdev --getsize64)
BOARD_BOOTIMAGE_PARTITION_SIZE := 100663296
BOARD_RECOVERYIMAGE_PARTITION_SIZE := 104857600
BOARD_DTBOIMG_PARTITION_SIZE := 25165824
BOARD_USERDATAIMAGE_PARTITION_SIZE := 116237611008
BOARD_USES_METADATA_PARTITION := true

# Dynamic Partitions (8 GiB UFS super = 8,589,934,592 bytes, LP v10.2)
BOARD_SUPER_PARTITION_SIZE := 8589934592
BOARD_SUPER_PARTITION_GROUPS := qti_dynamic_partitions
BOARD_QTI_DYNAMIC_PARTITIONS_SIZE := 8585740288

ifeq ($(J716F_GSI_VENDOR_BUILD),true)
# Unified single-system layout for isolated microSD dual-boot (system/system_ext & system/product embedded in los24_system)
SSI_PARTITIONS := system
TREBLE_PARTITIONS := vendor odm
DLKM_PARTITIONS := vendor_dlkm
else
SSI_PARTITIONS := system system_ext product
TREBLE_PARTITIONS := vendor odm
DLKM_PARTITIONS := system_dlkm vendor_dlkm
endif
BOARD_QTI_DYNAMIC_PARTITIONS_PARTITION_LIST := $(SSI_PARTITIONS) $(TREBLE_PARTITIONS) $(DLKM_PARTITIONS)

TARGET_USERIMAGES_USE_EXT4 := true
TARGET_USERIMAGES_USE_F2FS := true
BOARD_USERDATAIMAGE_FILE_SYSTEM_TYPE := f2fs

ifeq ($(J716F_GSI_VENDOR_BUILD),true)
J716F_RO_FS_TYPE := ext4
else
J716F_RO_FS_TYPE := erofs
BOARD_EROFS_PCLUSTER_SIZE := 262144
AB_OTA_POSTINSTALL_CONFIG += FILESYSTEM_TYPE_system=erofs
endif

$(foreach p, $(call to-upper, $(SSI_PARTITIONS) $(TREBLE_PARTITIONS) $(DLKM_PARTITIONS)), \
    $(eval BOARD_$(p)IMAGE_FILE_SYSTEM_TYPE := $(J716F_RO_FS_TYPE)) \
    $(eval TARGET_COPY_OUT_$(p) := $(call to-lower, $(p))))

ifneq ($(J716F_GSI_VENDOR_BUILD),true)
BOARD_USES_SYSTEM_DLKMIMAGE := true
endif
BOARD_USES_VENDOR_DLKMIMAGE := true

ifeq ($(J716F_GSI_VENDOR_BUILD),true)
$(foreach p, $(call to-upper, $(SSI_PARTITIONS)), \
    $(eval BOARD_$(p)IMAGE_PARTITION_RESERVED_SIZE := 67108864))
$(foreach p, $(call to-upper, $(TREBLE_PARTITIONS)), \
    $(eval BOARD_$(p)IMAGE_PARTITION_RESERVED_SIZE := 67108864))
endif

# Android Verified Boot (AVB 2.0: --flags 1 disables hashtree/dm-verity while keeping hash descriptors so Qualcomm ABL loads exact boot/dtbo image sizes instead of raw 96M+24M partitions)
BOARD_AVB_ENABLE := true
BOARD_AVB_MAKE_VBMETA_IMAGE_ARGS += --flags 1

ifeq ($(J716F_GSI_VENDOR_BUILD),true)
BOARD_AVB_VBMETA_SYSTEM := $(SSI_PARTITIONS)
else
BOARD_AVB_VBMETA_SYSTEM := $(SSI_PARTITIONS) system_dlkm
endif
BOARD_AVB_VBMETA_SYSTEM_KEY_PATH := external/avb/test/data/testkey_rsa2048.pem
BOARD_AVB_VBMETA_SYSTEM_ALGORITHM := SHA256_RSA2048
BOARD_AVB_VBMETA_SYSTEM_ROLLBACK_INDEX := $(PLATFORM_SECURITY_PATCH_TIMESTAMP)
BOARD_AVB_VBMETA_SYSTEM_ROLLBACK_INDEX_LOCATION := 2

BOARD_AVB_RECOVERY_KEY_PATH := external/avb/test/data/testkey_rsa4096.pem
BOARD_AVB_RECOVERY_ALGORITHM := SHA256_RSA4096
BOARD_AVB_RECOVERY_ROLLBACK_INDEX := 1
BOARD_AVB_RECOVERY_ROLLBACK_INDEX_LOCATION := 1

# Display (11.5" 2560x1600@90Hz Dual-DSI AMOLED, 320 dpi)
TARGET_SCREEN_DENSITY := 320
TARGET_RECOVERY_PIXEL_FORMAT := RGBX_8888
ifeq ($(J716F_GSI_VENDOR_BUILD),true)
TARGET_RECOVERY_FSTAB := $(DEVICE_PATH)/fstab/fstab.gsi.j716f
else
TARGET_RECOVERY_FSTAB := $(DEVICE_PATH)/fstab/fstab.j716f
endif

# OTA Assert
TARGET_OTA_ASSERT_DEVICE := j716f,J716F,TB-J716F

# Properties
TARGET_PRODUCT_PROP += $(DEVICE_PATH)/properties/product.prop
TARGET_VENDOR_PROP += $(DEVICE_PATH)/properties/vendor.prop
TARGET_ODM_PROP += $(DEVICE_PATH)/properties/odm.prop

# VINTF & SELinux
DEVICE_MANIFEST_FILE += $(DEVICE_PATH)/vintf/manifest.xml
BOARD_VENDOR_SEPOLICY_DIRS += $(DEVICE_PATH)/sepolicy/vendor

# Allow stock Goodix GF3626 TEE/HAL ELF prebuilts in vendor PRODUCT_COPY_FILES
BUILD_BROKEN_ELF_PREBUILT_PRODUCT_COPY_FILES := true

-include vendor/lenovo/j716f/BoardConfigVendor.mk
