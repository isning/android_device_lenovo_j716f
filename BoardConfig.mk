#
# SPDX-FileCopyrightText: The LineageOS Project
# SPDX-License-Identifier: Apache-2.0
#

DEVICE_PATH := device/lenovo/j716f
USES_DEVICE_LENOVO_J716F := true

# Power HAL (must be set before BoardConfigMainlineQcomCommon.mk for libperfmgr sepolicy)
TARGET_POWER_HAL := perfmgr-lineage

# Inherit from mainline/qcom-common
MAINLINE_COMMON_PATH := device/mainline/common
MAINLINE_QCOM_COMMON_PATH := device/mainline/qcom-common
MAINLINE_QCOM_COMMON_SOC_PATH := $(DEVICE_PATH)/soc/sm8250
include $(MAINLINE_QCOM_COMMON_PATH)/BoardConfigMainlineQcomCommon.mk

# Bootloader
TARGET_BOOTLOADER_BOARD_NAME := kona

# A/B
AB_OTA_UPDATER := true
BOARD_USES_RECOVERY_AS_BOOT := false

AB_OTA_PARTITIONS := \
    boot \
    dtbo \
    odm \
    product \
    recovery \
    system \
    system_dlkm \
    system_ext \
    vbmeta \
    vbmeta_system \
    vendor \
    vendor_dlkm

# Boot
BOARD_BOOT_HEADER_VERSION := 2
BOARD_INCLUDE_DTB_IN_BOOTIMG := true
BOARD_KERNEL_BASE := 0x00000000
BOARD_KERNEL_PAGESIZE := 4096
BOARD_RAMDISK_USE_LZ4 := true

BOARD_MKBOOTIMG_ARGS := \
    --kernel_offset 0x00008000 \
    --ramdisk_offset 0x01000000 \
    --tags_offset 0x00000100 \
    --dtb_offset 0x01f00000 \
    --header_version $(BOARD_BOOT_HEADER_VERSION)

BOARD_KERNEL_CMDLINE := \
    $(MAINLINE_COMMON_ANDROIDBOOT_PARAMS) \
    $(MAINLINE_COMMON_KERNEL_PARAMS) \
    $(MAINLINE_QCOM_KERNEL_PARAMS) \
    $(MAINLINE_QCOM_SOC_ANDROIDBOOT_PARAMS) \
    $(MAINLINE_QCOM_SOC_KERNEL_PARAMS) \
    androidboot.bootdevice=1d84000.ufshc \
    androidboot.fstab_suffix=j716f \
    androidboot.hardware=j716f \
    androidboot.usbcontroller=a600000.usb \
    androidboot.wificountrycode=CN \
    console=tty0 \
    pstore.kmsg_bytes=131072 \
    swiotlb=2048

# Display
TARGET_SCREEN_DENSITY := 320

# DTB / DTBO
BOARD_KERNEL_SEPARATED_DTBO := true
TARGET_NEEDS_DTBOIMAGE := true
TARGET_KERNEL_DTB := \
    qcom/sm8250-lenovo-j716f.dtb \
    qcom/sm8250-lenovo-j716f-overlay.dtbo
TARGET_DTB_LIST_WILDCARD := qcom/sm8250-lenovo-j716f

# Kernel
BOARD_KERNEL_IMAGE_NAME := Image
TARGET_KERNEL_SOURCE := kernel/lenovo/sm8250
TARGET_KERNEL_RUST_VERSION := 1.91.1
TARGET_KERNEL_CONFIG := \
    gki_defconfig \
    j716f_GKI.config
TARGET_KERNEL_ADDITIONAL_FLAGS := KCFLAGS="-D__ANDROID_COMMON_KERNEL__"
TARGET_AUTO_COLLECT_KERNEL_MODULE_DEPS := true

# Kernel modules
BOARD_VENDOR_RAMDISK_KERNEL_MODULES_LOAD := \
    $(strip $(shell cat $(DEVICE_PATH)/modprobe/modules.load.vendor_ramdisk))
BOOT_KERNEL_MODULES := $(BOARD_VENDOR_RAMDISK_KERNEL_MODULES_LOAD)

BOARD_RECOVERY_RAMDISK_KERNEL_MODULES_LOAD := \
    $(strip $(shell cat $(DEVICE_PATH)/modprobe/modules.load.recovery))
RECOVERY_KERNEL_MODULES := $(BOARD_RECOVERY_RAMDISK_KERNEL_MODULES_LOAD)

SYSTEM_KERNEL_MODULES := \
    $(strip $(shell cat $(DEVICE_PATH)/modprobe/modules.load.system_dlkm))
BOARD_SYSTEM_KERNEL_MODULES_LOAD := \
    rust_binder.ko \
    zsmalloc.ko \
    zram.ko \
    rfkill.ko \
    bluetooth.ko \
    btqca.ko \
    pwrseq-core.ko \
    hci_uart.ko \
    hidp.ko \
    rfcomm.ko

BOARD_VENDOR_KERNEL_MODULES_LOAD := \
    $(strip $(shell cat $(DEVICE_PATH)/modprobe/modules.load.vendor_dlkm))

# Lineage Health (Charging Control)
$(call soong_config_set,lineage_health,charging_control_charging_disabled,0)
$(call soong_config_set,lineage_health,charging_control_charging_enabled,1)
$(call soong_config_set,lineage_health,charging_control_charging_path,/sys/class/power_supply/pm8150b-charger/charging_enabled)
$(call soong_config_set_bool,lineage_health,charging_control_supports_bypass,true)
$(call soong_config_set_bool,lineage_health,charging_control_supports_toggle,true)

# Metadata
BOARD_USES_METADATA_PARTITION := true

# OTA
TARGET_OTA_ASSERT_DEVICE := j716f,J716F,p11_pro_plus

# Partitions
BOARD_BOOTIMAGE_PARTITION_SIZE := 100663296
BOARD_DTBOIMG_PARTITION_SIZE := 25165824
BOARD_RECOVERYIMAGE_PARTITION_SIZE := 104857600
BOARD_SUPER_PARTITION_SIZE := 8589934592
BOARD_USERDATAIMAGE_PARTITION_SIZE := 116237611008

BOARD_SUPER_PARTITION_GROUPS := qti_dynamic_partitions
BOARD_QTI_DYNAMIC_PARTITIONS_SIZE := 8585740288

SSI_PARTITIONS := product system system_ext
TREBLE_PARTITIONS := odm vendor
DLKM_PARTITIONS := system_dlkm vendor_dlkm
BOARD_QTI_DYNAMIC_PARTITIONS_PARTITION_LIST := $(SSI_PARTITIONS) $(TREBLE_PARTITIONS) $(DLKM_PARTITIONS)

BOARD_EROFS_PCLUSTER_SIZE := 262144
AB_OTA_POSTINSTALL_CONFIG += FILESYSTEM_TYPE_system=erofs

$(foreach p, $(call to-upper, $(SSI_PARTITIONS) $(TREBLE_PARTITIONS) $(DLKM_PARTITIONS)), \
    $(eval BOARD_$(p)IMAGE_FILE_SYSTEM_TYPE := erofs) \
    $(eval TARGET_COPY_OUT_$(p) := $(call to-lower, $(p))))

BOARD_USES_SYSTEM_DLKMIMAGE := true
BOARD_USES_VENDOR_DLKMIMAGE := true

BOARD_USERDATAIMAGE_FILE_SYSTEM_TYPE := f2fs
TARGET_USERIMAGES_USE_EXT4 := true
TARGET_USERIMAGES_USE_F2FS := true

# Properties
TARGET_PRODUCT_PROP += $(DEVICE_PATH)/properties/product.prop
TARGET_VENDOR_PROP += $(DEVICE_PATH)/properties/vendor.prop

# Recovery
TARGET_RECOVERY_FSTAB := $(DEVICE_PATH)/fstab/fstab.j716f

# RIL
ENABLE_VENDOR_RIL_SERVICE := false

# SELinux
BOARD_VENDOR_SEPOLICY_DIRS += $(DEVICE_PATH)/sepolicy/vendor

# Verified Boot
BOARD_AVB_ENABLE := true
BOARD_AVB_MAKE_VBMETA_IMAGE_ARGS += --flags 1

BOARD_AVB_RECOVERY_ALGORITHM := SHA256_RSA4096
BOARD_AVB_RECOVERY_KEY_PATH := external/avb/test/data/testkey_rsa4096.pem
BOARD_AVB_RECOVERY_ROLLBACK_INDEX := 1
BOARD_AVB_RECOVERY_ROLLBACK_INDEX_LOCATION := 1

BOARD_AVB_VBMETA_SYSTEM := $(SSI_PARTITIONS) system_dlkm
BOARD_AVB_VBMETA_SYSTEM_ALGORITHM := SHA256_RSA2048
BOARD_AVB_VBMETA_SYSTEM_KEY_PATH := external/avb/test/data/testkey_rsa2048.pem
BOARD_AVB_VBMETA_SYSTEM_ROLLBACK_INDEX := $(PLATFORM_SECURITY_PATCH_TIMESTAMP)
BOARD_AVB_VBMETA_SYSTEM_ROLLBACK_INDEX_LOCATION := 2

# VINTF
DEVICE_FRAMEWORK_COMPATIBILITY_MATRIX_FILE += $(DEVICE_PATH)/vintf/framework_compatibility_matrix.xml
DEVICE_MANIFEST_FILE += $(DEVICE_PATH)/vintf/manifest.xml

# Wi-Fi
BOARD_HOSTAPD_CONFIG_80211W_MFP_OPTIONAL := true
BOARD_WLAN_DEVICE := qcwcn
WIFI_FEATURE_HOSTAPD_11AX := true
WIFI_FEATURE_SUPPLICANT_11AX := true
WIFI_HIDL_FEATURE_DUAL_INTERFACE := true

# Inherit the proprietary files
include vendor/lenovo/j716f/BoardConfigVendor.mk
