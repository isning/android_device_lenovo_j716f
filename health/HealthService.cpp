//
// SPDX-FileCopyrightText: 2026 The LineageOS Project
// SPDX-License-Identifier: Apache-2.0
//

#include <algorithm>
#include <cerrno>
#include <cstdint>
#include <cstdlib>
#include <memory>
#include <sstream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <android-base/file.h>
#include <android-base/logging.h>
#include <android-base/strings.h>
#include <android/binder_interface_utils.h>
#include <health-impl/Health.h>
#include <health/utils.h>

#ifndef CHARGER_FORCE_NO_UI
#define CHARGER_FORCE_NO_UI 0
#endif

#if !CHARGER_FORCE_NO_UI
#include <health-impl/ChargerUtils.h>
#endif

namespace {

using aidl::android::hardware::health::BatteryChargingPolicy;
using aidl::android::hardware::health::BatteryChargingState;
using aidl::android::hardware::health::BatteryHealth;
using aidl::android::hardware::health::BatteryHealthData;
using aidl::android::hardware::health::BatteryPartStatus;
using aidl::android::hardware::health::DiskStats;
using aidl::android::hardware::health::HalHealthLoop;
using aidl::android::hardware::health::Health;
using aidl::android::hardware::health::HealthInfo;
using aidl::android::hardware::health::StorageInfo;

#if !CHARGER_FORCE_NO_UI
using aidl::android::hardware::health::charger::ChargerCallback;
using aidl::android::hardware::health::charger::ChargerModeMain;
#endif

constexpr const char* kInstanceName = "default";
constexpr std::string_view kChargerArg{"--charger"};

constexpr const char* kBq27541Dir = "/sys/class/power_supply/bq27541-0";
constexpr const char* kBq27541ChargeNow = "/sys/class/power_supply/bq27541-0/charge_now";
constexpr const char* kBq27541ChargeFull = "/sys/class/power_supply/bq27541-0/charge_full";
constexpr const char* kBq27541ChargeFullDesign =
        "/sys/class/power_supply/bq27541-0/charge_full_design";
constexpr const char* kBq27541Present = "/sys/class/power_supply/bq27541-0/present";
constexpr const char* kBq27541Manufacturer = "/sys/class/power_supply/bq27541-0/manufacturer";

constexpr const char* kUfsBaseDir = "/sys/devices/platform/soc@0/1d84000.ufshc";
constexpr const char* kUfsEolInfo =
        "/sys/devices/platform/soc@0/1d84000.ufshc/health_descriptor/eol_info";
constexpr const char* kUfsLifetimeA =
        "/sys/devices/platform/soc@0/1d84000.ufshc/health_descriptor/life_time_estimation_a";
constexpr const char* kUfsLifetimeB =
        "/sys/devices/platform/soc@0/1d84000.ufshc/health_descriptor/life_time_estimation_b";
constexpr const char* kUfsSpecVersion =
        "/sys/devices/platform/soc@0/1d84000.ufshc/device_descriptor/specification_version";
constexpr const char* kUfsManufacturer =
        "/sys/devices/platform/soc@0/1d84000.ufshc/string_descriptors/manufacturer_name";
constexpr const char* kUfsProductName =
        "/sys/devices/platform/soc@0/1d84000.ufshc/string_descriptors/product_name";
constexpr const char* kUfsProductRevision =
        "/sys/devices/platform/soc@0/1d84000.ufshc/string_descriptors/product_revision";
constexpr const char* kUfsBlockStatDirect =
        "/sys/devices/platform/soc@0/1d84000.ufshc/host0/target0:0:0/0:0:0:0/block/sda/stat";
constexpr const char* kUfsBlockStatFallback = "/sys/block/sda/stat";

bool ReadTrimmed(const char* path, std::string* out) {
    std::string raw;
    if (!android::base::ReadFileToString(path, &raw)) {
        return false;
    }
    *out = android::base::Trim(raw);
    return !out->empty();
}

bool ReadInt64AutoBase(const char* path, int64_t* out) {
    std::string text;
    if (!ReadTrimmed(path, &text)) {
        return false;
    }
    char* end = nullptr;
    errno = 0;
    long long val = std::strtoll(text.c_str(), &end, 0);
    if (errno != 0 || end == text.c_str() || *end != '\0') {
        return false;
    }
    *out = static_cast<int64_t>(val);
    return true;
}

std::string FormatUfsVersion() {
    std::string spec = "UFS";
    int64_t spec_ver = 0;
    if (ReadInt64AutoBase(kUfsSpecVersion, &spec_ver) && spec_ver > 0) {
        int major = static_cast<int>((spec_ver >> 8) & 0xff);
        int minor = static_cast<int>((spec_ver >> 4) & 0x0f);
        int suffix = static_cast<int>(spec_ver & 0x0f);
        spec = "UFS " + std::to_string(major) + "." + std::to_string(minor);
        if (suffix != 0) {
            spec += "." + std::to_string(suffix);
        }
    }

    std::string vendor;
    std::string model;
    std::string rev;
    std::string out = spec;
    if (ReadTrimmed(kUfsManufacturer, &vendor)) {
        out += " " + vendor;
    }
    if (ReadTrimmed(kUfsProductName, &model)) {
        out += " " + model;
    }
    if (ReadTrimmed(kUfsProductRevision, &rev)) {
        out += " rev " + rev;
    }
    return out;
}

class J716fHealth final : public Health {
  public:
    J716fHealth(std::string_view instance_name, std::unique_ptr<healthd_config>&& config)
        : Health(instance_name, std::move(config)) {}

    static std::unique_ptr<healthd_config> CreateConfig() {
        auto config = std::make_unique<healthd_config>();
        ::android::hardware::health::InitHealthdConfig(config.get());
        // TI BQ27541-G1 reports remaining coulomb charge in charge_now (uAh).
        config->batteryChargeCounterPath = ::android::String8(kBq27541ChargeNow);
        (void)kBq27541Dir;
        (void)kUfsBaseDir;
        return config;
    }

    ndk::ScopedAStatus getChargingPolicy(BatteryChargingPolicy* out) override {
        *out = BatteryChargingPolicy::DEFAULT;
        return ndk::ScopedAStatus::ok();
    }

    ndk::ScopedAStatus getBatteryHealthData(BatteryHealthData* out) override {
        *out = BatteryHealthData{};
        out->batteryManufacturingDateSeconds = 0;
        out->batteryFirstUsageSeconds = 0;
        out->batterySerialNumber = std::nullopt;
        // BQ27541-G1 has no pack-replacement authentication; report UNSUPPORTED honestly.
        out->batteryPartStatus = BatteryPartStatus::UNSUPPORTED;

        std::string manufacturer;
        if (ReadTrimmed(kBq27541Manufacturer, &manufacturer) && manufacturer.size() >= 2) {
            out->batteryManufacturer = manufacturer;
        } else {
            out->batteryManufacturer = std::string("Texas Instruments");
        }
        out->batteryModelName = std::string("BQ27541-G1");
        out->batteryVoltageMinDesignUv = 3400000;

        int64_t present = 0;
        int64_t full_uah = 0;
        int64_t design_uah = 0;
        if (ReadInt64AutoBase(kBq27541Present, &present) && present == 1 &&
            ReadInt64AutoBase(kBq27541ChargeFull, &full_uah) && full_uah > 0 &&
            ReadInt64AutoBase(kBq27541ChargeFullDesign, &design_uah) && design_uah > 0) {
            int64_t soh = (full_uah * 100LL + design_uah / 2) / design_uah;
            out->batteryStateOfHealth = std::clamp<int64_t>(soh, 1, 100);
        } else {
            out->batteryStateOfHealth = 0;
        }

        return ndk::ScopedAStatus::ok();
    }

    ndk::ScopedAStatus getStorageInfo(std::vector<StorageInfo>* out) override {
        out->clear();
        int64_t eol = 0;
        int64_t lifetime_a = 0;
        int64_t lifetime_b = 0;
        if (!ReadInt64AutoBase(kUfsEolInfo, &eol) ||
            !ReadInt64AutoBase(kUfsLifetimeA, &lifetime_a) ||
            !ReadInt64AutoBase(kUfsLifetimeB, &lifetime_b)) {
            return ndk::ScopedAStatus::fromExceptionCode(EX_UNSUPPORTED_OPERATION);
        }

        StorageInfo info{};
        info.eol = static_cast<int32_t>(std::max<int64_t>(0, eol));
        info.lifetimeA = static_cast<int32_t>(std::max<int64_t>(0, lifetime_a));
        info.lifetimeB = static_cast<int32_t>(std::max<int64_t>(0, lifetime_b));
        info.version = FormatUfsVersion();
        out->push_back(std::move(info));
        return ndk::ScopedAStatus::ok();
    }

    ndk::ScopedAStatus getDiskStats(std::vector<DiskStats>* out) override {
        out->clear();
        std::string line;
        if (!ReadTrimmed(kUfsBlockStatDirect, &line) &&
            !ReadTrimmed(kUfsBlockStatFallback, &line)) {
            return ndk::ScopedAStatus::fromExceptionCode(EX_UNSUPPORTED_OPERATION);
        }

        std::istringstream iss(line);
        uint64_t fields[11] = {};
        for (uint64_t& field : fields) {
            if (!(iss >> field)) {
                return ndk::ScopedAStatus::fromExceptionCode(EX_UNSUPPORTED_OPERATION);
            }
        }

        DiskStats stats{};
        stats.reads = static_cast<int64_t>(fields[0]);
        stats.readMerges = static_cast<int64_t>(fields[1]);
        stats.readSectors = static_cast<int64_t>(fields[2]);
        stats.readTicks = static_cast<int64_t>(fields[3]);
        stats.writes = static_cast<int64_t>(fields[4]);
        stats.writeMerges = static_cast<int64_t>(fields[5]);
        stats.writeSectors = static_cast<int64_t>(fields[6]);
        stats.writeTicks = static_cast<int64_t>(fields[7]);
        stats.ioInFlight = static_cast<int64_t>(fields[8]);
        stats.ioTicks = static_cast<int64_t>(fields[9]);
        stats.ioInQueue = static_cast<int64_t>(fields[10]);
        out->push_back(stats);
        return ndk::ScopedAStatus::ok();
    }

  protected:
    void UpdateHealthInfo(HealthInfo* info) override {
        info->chargingPolicy = BatteryChargingPolicy::DEFAULT;
        switch (info->batteryHealth) {
            case BatteryHealth::COLD:
                info->chargingState = BatteryChargingState::TOO_COLD;
                break;
            case BatteryHealth::OVERHEAT:
                info->chargingState = BatteryChargingState::TOO_HOT;
                break;
            default:
                info->chargingState = BatteryChargingState::NORMAL;
                break;
        }

        BatteryHealthData bhd;
        if (getBatteryHealthData(&bhd).isOk()) {
            info->batteryHealthData = std::move(bhd);
        }
    }
};

}  // namespace

int main(int argc, char** argv) {
#ifdef __ANDROID_RECOVERY__
    android::base::InitLogging(argv, android::base::KernelLogger);
#endif

    auto binder = ndk::SharedRefBase::make<J716fHealth>(kInstanceName, J716fHealth::CreateConfig());

    if (argc >= 2 && argv[1] == kChargerArg) {
#if !CHARGER_FORCE_NO_UI
        return ChargerModeMain(binder, std::make_shared<ChargerCallback>(binder));
#endif
        LOG(INFO) << "Starting charger mode without UI.";
    } else {
        LOG(INFO) << "Starting J716F health HAL.";
    }

    auto hal_health_loop = std::make_shared<HalHealthLoop>(binder, binder);
    return hal_health_loop->StartLoop();
}
