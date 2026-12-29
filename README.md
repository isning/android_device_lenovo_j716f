# Android Device Tree for Lenovo Xiaoxin Pad Pro 2021 (`TB-J716F` / `j716f`)

LineageOS 24.0 (Android 17) & Strict-KMI GKI `6.18.39` (`android17-6.18`) 主线化设备树说明，继承自 `isning/android_device_lenovo_J716F` 原 `master` (`dfed6e4`) 历史并演进至 `lineage-24.0` 分支。

## 一、设备硬件规格 (Device Specifications)

| 项目 | 规格参数 | 
| ----- | ----- | 
| SoC | Qualcomm SM8250-AC Snapdragon 870 (7 nm) | 
| CPU | Octa-core (1×3.2 GHz Kryo 585 & 3×2.42 GHz Kryo 585 & 4×1.80 GHz Kryo 585) | 
| GPU | Adreno 650 (Mesa Turnip Vulkan + Freedreno Gallium + `drm_hwcomposer`) | 
| 存储与内存 | 6GB / 8GB LPDDR4X + 128GB / 256GB UFS 3.1 | 
| 屏幕 | 11.5" 2560×1600 90Hz OLED (Raydium `RM69380`, HDR10 / Dolby Vision, 2047 级硬件背光) | 
| 电池与充电 | 8600 mAh 典型值 / 8400 mAh 额定容量 (TI `BQ27541-G1` 电量计 + `PM8150B` / `SMB1390` 快充) | 
| 音频与振动 | JBL 四扬声器 (4× Cirrus Logic `CS35L41`) + 四麦克风阵列 (VA-DMIC + `ES7210`) + `PM8150B` ERM 振动马达 | 
| 生物识别与外设 | 侧边电源键指纹 (Goodix `GF3626`)、原厂 Pogo-pin 磁吸键盘触控板（支持热插拔自动切换软键盘）、霍尔皮套休眠、USB 3.1 / DP 视频输出 | 
| 出厂系统 -> 当前基线 | Android 11 (ZUI 12.5) -> **LineageOS 24.0 (Android 17 / SDK 37, GKI 6.18.39, EROFS + F2FS)** | 

## 二、GitHub 仓库拓扑与继承关系（分支：`lineage-24.0`）

| GitHub 仓库 | 本地同步路径 | 演进方式与职责边界 | 
| ----- | ----- | ----- | 
| `isning/android_device_lenovo_J716F` | `device/lenovo/j716f` | **主仓库（直接 rebase 继承 `dfed6e4`）**：保留仓库 Stars/Forks/Issues 并承载 GitHub Releases；切入零上游补丁的主线化 `j716f` 设备树（AIDL Health V5 / Fingerprint V5 / Camera V3 / Mainline Vibrator V4、Sensors `libssc_j716f`、ALSA UCM2、磁吸键盘/触控板外置 IDC、RRO Overlays、Vendor/ODM SELinux） | 
| `isning/android_device_lenovo_j716f-kernel` | `device/lenovo/j716f-kernel` | **预编译内核与模块树**：原厂未修改 Strict-KMI GKI `6.18.39-4k` `Image`、290 个签名 `.ko` 模块、分阶段 `*.modules.load`、`sm8250-lenovo-j716f.dtb` 与 `dtbo.img` | 
| `isning/android_kernel_lenovo_sm8250` | `kernel/lenovo/sm8250` | **GKI 6.18 驱动与设备树源码树**：基于 `android17-6.18` (`6.18.39-4k-g48a0ac47d03c`) 按子系统拆分的 Topic Atomic Commits（全部模块化驱动修改、新增板级外设驱动与 DTS 源码） | 
| `isning/android_vendor_lenovo_sm8250-opensource` | `vendor/lenovo/sm8250-opensource` | **开源硬件编解码 HAL 树**：针对 SM8250 Venus V4L2 驱动适配的开源 Stateful `v4l2_codec2` 硬件视频编解码组件 | 
| `isning/proprietary_vendor_lenovo_j716f` | `vendor/lenovo/j716f` | **板级专有固件树（可选公开或私有）**：ADSP/CDSP/SLPI、`CS35L41` 校准固件、`QCA6390` WLAN/BT、Venus、传感器配置与 Goodix TA 固件 | 

> **路径大小写注意**：GitHub 既有主仓库 URL 大小写不敏感（`android_device_lenovo_J716F` / `android_device_lenovo_j716f`），但在 `.repo/local_manifests/j716f.xml` 中本地 `path` 必须映射为小写 `device/lenovo/j716f`（匹配 `PRODUCT_DEVICE := j716f` 与 Soong namespace）。

配套 `.repo/local_manifests/j716f.xml`（完整源码树亦可直接使用仓库内 `local_manifests/j716f_los24.xml`）：

```
<?xml version="1.0" encoding="UTF-8"?>
<manifest>
  <remote name="me-cafebabe-aosp-mainline" fetch="https://github.com/me-cafebabe-aosp-mainline" />

  <!-- TB-J716F Device (inherited repo), Prebuilt GKI 6.18 Modules, Kernel Source & Open-Source Venus C2 -->
  <project name="isning/android_device_lenovo_J716F" path="device/lenovo/j716f" remote="github" revision="lineage-24.0" />
  <project name="isning/android_device_lenovo_j716f-kernel" path="device/lenovo/j716f-kernel" remote="github" revision="lineage-24.0" />
  <project name="isning/android_kernel_lenovo_sm8250" path="kernel/lenovo/sm8250" remote="github" revision="lineage-24.0" />
  <project name="isning/android_vendor_lenovo_sm8250-opensource" path="vendor/lenovo/sm8250-opensource" remote="github" revision="lineage-24.0" />
  <project name="isning/proprietary_vendor_lenovo_j716f" path="vendor/lenovo/j716f" remote="github" revision="lineage-24.0" />

  <!-- Upstream Mainline Common & Open-Source HAL Dependencies (100% Unmodified) -->
  <project name="LineageOS/android_device_mainline_common" path="device/mainline/common" remote="github" revision="lineage-24.0" />
  <project name="LineageOS/android_device_mainline_qcom-common" path="device/mainline/qcom-common" remote="github" revision="lineage-24.0" />
  <project name="LineageOS/android_hardware_mainline_common" path="hardware/mainline/common" remote="github" revision="lineage-24.0" />
  <project name="LineageOS/android_hardware_mainline_qcom" path="hardware/mainline/qcom" remote="github" revision="lineage-24.0" />
  <project name="LineageOS/android_vendor_mainline" path="vendor/mainline" remote="github" revision="lineage-24.0" />
  <project name="LineageOS/android_external_linux-firmware-mainline" path="external/linux-firmware-mainline" remote="github" revision="lineage-24.0" />
  <project name="LineageOS/android_external_drm_hwcomposer-upstream" path="external/drm_hwcomposer-upstream" remote="github" revision="lineage-24.0" />
  <project name="LineageOS/android_external_libdisplay-info-upstream" path="external/libdisplay-info-upstream" remote="github" revision="lineage-24.0" />
  <project name="LineageOS/android_external_minigbm-upstream" path="external/minigbm-upstream" remote="github" revision="lineage-24.0" />
  <project name="LineageOS/android_external_mesa" path="external/mesa" remote="github" revision="lineage-24.0" />
  <project name="LineageOS/android_prebuilts_mesa-build-dep" path="prebuilts/mesa-build-dep" remote="github" revision="lineage-24.0" />
  <project name="LineageOS/android_external_alsa-lib" path="external/alsa-lib" remote="github" revision="lineage-24.0" />
  <project name="LineageOS/android_external_alsa-ucm-conf" path="external/alsa-ucm-conf" remote="github" revision="lineage-24.0" />
  <project name="LineageOS/android_external_tinyhal" path="external/tinyhal" remote="github" revision="lineage-24.0" />
  <project name="LineageOS/android_hardware_sony_timekeep" path="hardware/sony/timekeep" remote="github" revision="lineage-24.0" />
  <project name="LineageOS/android_hardware_linaro_libpm" path="hardware/linaro/libpm" remote="github" revision="lineage-24.0" />
  <project name="LineageOS/android_hardware_qcom_bootctrl" path="hardware/qcom-caf/bootctrl" remote="github" revision="lineage-24.0-caf" />

  <!-- Qualcomm SLPI Sensor Core (libssc + QRTR/QMI + GLib + Protobuf-C) -->
  <project name="android_external_glib" path="external/mainline-hw-deps/glib" remote="me-cafebabe-aosp-mainline" revision="lineage-24.0" />
  <project name="android_external_libqmi" path="external/mainline-hw-deps/libqmi" remote="me-cafebabe-aosp-mainline" revision="lineage-24.0" />
  <project name="android_external_libqrtr-glib" path="external/mainline-hw-deps/libqrtr-glib" remote="me-cafebabe-aosp-mainline" revision="lineage-24.0" />
  <project name="android_external_libssc" path="external/mainline-hw-deps/libssc" remote="me-cafebabe-aosp-mainline" revision="lineage-24.0" />
  <project name="android_external_protobuf-c" path="external/mainline-hw-deps/protobuf-c" remote="me-cafebabe-aosp-mainline" revision="lineage-24.0" />
</manifest>

```

## 三、分层上游侵入边界

| 层级 | 基线 | 修改状态 | 设计约束 | 
| ----- | ----- | ----- | ----- | 
| AOSP / LineageOS 用户态（含 `mainline/*`） | LineageOS 24.0 (`CP2A.260605.016`) | **0 处修改** | 所有适配通过 `soong_namespace`、`soong_config_set` 自定义后端注入、设备专属 HAL 二进制、Vendor RRO Overlay 及 Vendor SELinux 完成 | 
| GKI 核心内核镜像 (`Image`) | `android17-6.18` (`6.18.39-4k-g48a0ac47d03c`) | **0 处修改** | 严格保持原厂 GKI `Image` 与 KMI 符号 ABI 不变，所有改动仅存在于可加载 `.ko` 模块与 `dtb`/`dtbo` | 
| Linux 6.18 树内上游驱动 | `48a0ac47d` 树内驱动源码与 `pm8150b.dtsi` | **模块化修改** | 仅修改构建为 `.ko` 的 SoC/外设驱动与 1 处 PMIC 节点，不修改 `vmlinux` 核心代码 | 
| 板级专有外设驱动 | 独立 `.c` 驱动与 `sm8250-lenovo-j716f.dts` | **纯新增文件** | 仅在父目录 `Kconfig` 与 `Makefile` 增加编译条目，后续跟进 GKI `6.18.y` 小版本升级时几乎零冲突 | 

## 四、对 Linux 6.18 树内上游驱动（In-Tree Drivers）的修改清单

1. **显示、面板与 DisplayPort (`drivers/gpu/drm/{msm,panel}/*`, `drivers/clk/qcom/dispcc-sm8250.c`)**

   * `panel/panel-raydium-rm69380.c`、`dsi/dsi_host.c`、`dsi/dsi_manager.c`、`dsi/phy/dsi_phy*.c`、`dispcc-sm8250.c`：适配 2560×1600 90Hz OLED 面板时序与 2047 级背光，消除快速开关屏时的 DSI 总线挂死与时钟复位竞态。

   * `disp/dpu1/dpu_*`、`disp/mdp_format.c`、`msm_{atomic.c,drv.h,fbdev.c,kms.c}`：接入 J716F 原厂 QDCM DSPP/PCC 色彩查找表，修复外接高刷 `4K@160Hz` 显示器时 `atomic_check` 带宽超限失败污染全局状态导致内屏黑屏的问题。

   * `dp/dp_{audio,ctrl,debug,display,drm,panel,utils}.*`：修复 USB-C DisplayPort DPMS 唤醒恢复、链路重训练与 DP 音频输出。

2. **音频子系统 (`sound/soc/{qcom,codecs}/*`, `drivers/pinctrl/qcom/pinctrl-lpass-lpi.c`)**

   * `qdsp6/q6asm.c`、`qdsp6/q6asm-dai.c`、`qdsp6/q6asm.h`：实现自旋锁保护的 `.ack` 全周期多缓冲入队（对齐 `FastMixer` `10 ms` / `480-frame` 周期）；在 `CMD_FLUSH` 重置 `port->dsp_buf = 0` 并归一化异步 `__q6asm_cmd` 返回值；活动流欠载 `prepare` 改为 `<0.5 ms` 原地 `CMD_PAUSE + CMD_FLUSH`（避免 `CMD_CLOSE` 导致四功放静音）；将播放最小缓冲设为 `6` 周期（`60 ms`）并要求启动前 `4` 周期（`40 ms`）预填充（配 `45 ms` `hrtimer` 兜底），彻底根除视频播放中途无声死循环。

   * `qdsp6/{q6afe*.c,q6dsp-lpass-clocks.c,q6dsp-lpass-ports.c,q6routing.c}`、`include/dt-bindings/sound/qcom,q6dsp-lpass-ports.h`、`qcom/{sm8250.c,common.*,sdw.*}`、`codecs/{cs35l41*,lpass-tx-macro.c,lpass-va-macro.c}`、`pinctrl-lpass-lpi.c`：适配四颗 `CS35L41` I2C 扬声器功放固件校准加载、VA-DMIC + `ES7210` 四麦阵列及 Type-C 耳机通路。

3. **TrustZone / SCM / TEE 与协处理器 (`drivers/firmware/qcom/*`, `drivers/tee/*`, `drivers/misc/fastrpc.c`, `drivers/soc/qcom/*`)**

   * `firmware/qcom/{qcom_scm.c,qcom_scm-smc.c,qcom_qseecom.c}`、`include/linux/firmware/qcom/qcom_scm.h`、`tee/tee_shm.c`：修复 `s2idle` 休眠唤醒期间 TZ/QSCRATCH 竞态，支持 `order:0` `vmalloc_user` 离散页 TEE 共享内存映射以消除长时间运行内存碎片化引发的指纹失效。

   * `misc/fastrpc.c`、`soc/qcom/{mdt_loader.c,icc-bwmon.c}`、`include/linux/soc/qcom/mdt_loader.h`：修复 `s2idle` 期间 SLPI FastRPC 与内核进程冻结器冲突崩溃，兼容分段 MDT 固件加载。

4. **USB / Type-C 复用器与 Combo PHY (`drivers/phy/qualcomm/phy-qcom-qmp-combo.c`, `drivers/usb/typec/mux/{fsa4480.c,nb7vpq904m.c}`)**

   * 修复退出 USB-C DP 投屏后 USB 3.1 SuperSpeed 重新枚举问题，完善 `NB7VPQ904M` 通道切换与 `FSA4480` 模拟音频复用。

5. **电源、电量计、输入、无线与多媒体 (`drivers/power/supply/*`, `drivers/regulator/*`, `drivers/input/*`, `drivers/hid/*`, `drivers/net/wireless/ath/ath11k/*`, `drivers/media/*`)**

   * **电源与稳压**：`bq27xxx_battery.c`（TI `BQ27541-G1` 属性上报）、`qcom_smbx.c`（保持 `TLMM GPIO 25` `pogo-pwr` 板载 Pogo Host MCU 供电轨常开，独立于 `GPIO 24` 充电底座 `VBUS_IN` 检测并解除 `vdd_5v_boost` OTG 误绑）、`qcom-rpmh-regulator.c`（`vdd_tof` 等电源轨）、`qcom_usb_vbus-regulator.c`。

   * **输入与磁吸键盘热插拔**：`touchscreen/goodix.{c,h}`（扩展 Goodix `GT738x` `0x8050`/`0x824e` J716F 触控与主动笔压感/倾角协议）、`misc/pm8941-pwrkey.c`（休眠唤醒竞态修复）、`hid/i2c-hid/i2c-hid-core.c`（对板载 Pogo Host MCU `4-0061` `17EF:610B` 拦截私有 `Input Report 0x06`，未吸附时延迟注册 `hid_device` 以免屏蔽 Android 软键盘，吸附/拔下时动态增删键盘 HID 并联动绑定/解绑 `1-0060` `04F3:3164` 触控板，配合 `Vendor_17ef_Product_610b.idc` / `Vendor_04f3_Product_3164.idc` `device.internal = 0` 解决竖屏面板横屏模式下的 90° 坐标/方向键旋转，同时跳过 `s2idle` 唤醒冗余 `SET_POWER` 消除 `-ENXIO`）。

   * **Wi-Fi 6**：`ath11k/{core.*,mac.*,pci.c,wmi.c}`（`QCA6390` 板级 BDF/固件匹配与 `s2idle` 挂起恢复）。

   * **相机与解码**：`camss/{camss.c,camss-video.c}`、`i2c/ov13b10.c`（对接用户态 `libcamera`）与 `venus/*`（SM8250 V4L2 硬件视频解码 HFI 与电源管理修复）。

   * **PMIC 公共设备树**：`arch/arm64/boot/dts/qcom/pm8150b.dtsi` 补充 `haptics@c000` (`qcom,pm8150b-haptics`) 节点（默认 `disabled`）。

## 五、新增的板级/树外驱动模块清单

* `drivers/input/misc/qti-haptics.c`：PM8150B SPMI ERM/LRA `EV_FF` 硬件振动驱动（Stage-1 与 `vendor_dlkm` 加载）

* `drivers/input/misc/goodix_fp_spi.c`：电源键侧边 Goodix GF3626 指纹复位与中断驱动

* `drivers/input/misc/lenovo_hall_switch.c`：磁吸保护套霍尔休眠唤醒驱动

* `drivers/hid/hid-lenovo-j716f.c`：联想原厂磁吸键盘多媒体功能键与 Elan Clickpad 右键/描述符修正驱动

* `drivers/tee/qseecom/`：主线化 `qseecom_tee.ko`（`order:0` `vmalloc_user` 共享内存 + TZ 内存池复用 + TA 加载串行化）

* `drivers/power/supply/{qcom_smb1390.c,hl6111r_charger.c}`：电荷泵快充与配件供电驱动

* `drivers/usb/dwc3/dwc3-qcom-j716f.c`、`drivers/bluetooth/bt_qca6390_quirk.c`

* `drivers/media/i2c/{gc5035.c,s5k4h7.c}`、`drivers/media/radio/radio-rtc6226.c`、`sound/soc/codecs/es7210.c`

* `arch/arm64/boot/dts/qcom/sm8250-lenovo-j716f.dts`、`drivers/gpu/drm/msm/disp/dpu1/dpu_j716f_qdcm_lut.h`

## 六、本地复现构建命令

```
source build/envsetup.sh
lunch lineage_j716f-cp2a-userdebug
mka J716F_GSI_VENDOR_BUILD=false bacon

```
