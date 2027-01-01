//
// SPDX-FileCopyrightText: 2026 The LineageOS Project
// SPDX-License-Identifier: Apache-2.0
//

#define LOG_TAG "vendor.lineage.health-service.j716f"

#include <string>

#include <aidl/vendor/lineage/health/BnChargingControl.h>
#include <aidl/vendor/lineage/health/ChargingControlSupportedMode.h>
#include <aidl/vendor/lineage/health/ChargingLimitInfo.h>
#include <android-base/file.h>
#include <android-base/logging.h>
#include <android-base/strings.h>
#include <android/binder_manager.h>
#include <android/binder_process.h>

namespace {

using aidl::vendor::lineage::health::BnChargingControl;
using aidl::vendor::lineage::health::ChargingControlSupportedMode;
using aidl::vendor::lineage::health::ChargingLimitInfo;

constexpr const char* kChargingEnabledPath =
        "/sys/class/power_supply/pm8150b-charger/charging_enabled";

class J716fChargingControl final : public BnChargingControl {
  public:
    ndk::ScopedAStatus getChargingEnabled(bool* out) override {
        std::string raw;
        if (!android::base::ReadFileToString(kChargingEnabledPath, &raw)) {
            return ndk::ScopedAStatus::fromExceptionCode(EX_ILLEGAL_STATE);
        }
        *out = android::base::Trim(raw) != "0";
        return ndk::ScopedAStatus::ok();
    }

    ndk::ScopedAStatus setChargingEnabled(bool enabled) override {
        if (!android::base::WriteStringToFile(enabled ? "1" : "0", kChargingEnabledPath)) {
            return ndk::ScopedAStatus::fromExceptionCode(EX_ILLEGAL_STATE);
        }
        return ndk::ScopedAStatus::ok();
    }

    ndk::ScopedAStatus setChargingDeadline(int64_t) override {
        return ndk::ScopedAStatus::fromExceptionCode(EX_UNSUPPORTED_OPERATION);
    }

    ndk::ScopedAStatus getSupportedMode(int32_t* out) override {
        *out = static_cast<int32_t>(ChargingControlSupportedMode::TOGGLE) |
               static_cast<int32_t>(ChargingControlSupportedMode::BYPASS);
        return ndk::ScopedAStatus::ok();
    }

    ndk::ScopedAStatus getChargingDeadline(int64_t*) override {
        return ndk::ScopedAStatus::fromExceptionCode(EX_UNSUPPORTED_OPERATION);
    }

    ndk::ScopedAStatus getChargingLimit(ChargingLimitInfo*) override {
        return ndk::ScopedAStatus::fromExceptionCode(EX_UNSUPPORTED_OPERATION);
    }

    ndk::ScopedAStatus setChargingLimit(const ChargingLimitInfo&) override {
        return ndk::ScopedAStatus::fromExceptionCode(EX_UNSUPPORTED_OPERATION);
    }
};

}  // namespace

int main() {
    ABinderProcess_setThreadPoolMaxThreadCount(0);
    auto cc = ndk::SharedRefBase::make<J716fChargingControl>();
    const std::string instance = std::string(J716fChargingControl::descriptor) + "/default";
    CHECK_EQ(AServiceManager_addService(cc->asBinder().get(), instance.c_str()), STATUS_OK);
    LOG(INFO) << "J716F Lineage ChargingControl HAL started (without unbacked IFastCharge).";
    ABinderProcess_joinThreadPool();
    return EXIT_FAILURE;
}
