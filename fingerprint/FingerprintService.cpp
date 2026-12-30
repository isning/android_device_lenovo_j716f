// SPDX-FileCopyrightText: 2026 The LineageOS Project
// SPDX-License-Identifier: Apache-2.0

#include <arpa/inet.h>
#include <dirent.h>
#include <dlfcn.h>
#include <endian.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#include <algorithm>
#include <chrono>
#include <cstdarg>
#include <cstddef>
#include <cstdio>
#include <cstring>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include <openssl/cmac.h>
#include <openssl/evp.h>
#include <openssl/hmac.h>

#include <aidl/android/hardware/biometrics/common/BnCancellationSignal.h>
#include <aidl/android/hardware/biometrics/common/ComponentInfo.h>
#include <aidl/android/hardware/biometrics/common/SensorStrength.h>
#include <aidl/android/hardware/biometrics/fingerprint/AcquiredInfo.h>
#include <aidl/android/hardware/biometrics/fingerprint/BnFingerprint.h>
#include <aidl/android/hardware/biometrics/fingerprint/BnSession.h>
#include <aidl/android/hardware/biometrics/fingerprint/Error.h>
#include <aidl/android/hardware/biometrics/fingerprint/FingerprintSensorType.h>
#include <aidl/android/hardware/biometrics/fingerprint/ISessionCallback.h>
#include <aidl/android/hardware/biometrics/fingerprint/PointerContext.h>
#include <aidl/android/hardware/biometrics/fingerprint/SensorLocation.h>
#include <aidl/android/hardware/biometrics/fingerprint/SensorProps.h>
#include <aidl/android/hardware/keymaster/HardwareAuthToken.h>
#include <aidl/android/hardware/keymaster/HardwareAuthenticatorType.h>
#include <aidl/android/hardware/keymaster/Timestamp.h>
#include <aidl/android/hardware/security/sharedsecret/ISharedSecret.h>
#include <aidl/android/hardware/security/sharedsecret/SharedSecretParameters.h>

#include <android/binder_manager.h>
#include <android/binder_process.h>
#include <binder/ProcessState.h>
#include <log/log.h>

/* Transparent Treble path redirection for stock libgf_hal.so / libgf_ca.so */
namespace {

thread_local char gPathBuf1[512];
thread_local char gPathBuf2[512];

const char* rewriteGfPath(const char* path, char* buf, size_t bufSz) {
    if (!path) return nullptr;
    if (std::strncmp(path, "/data/gf_data", 13) == 0) {
        std::snprintf(buf, bufSz, "/data/vendor/gf_data%s", path + 13);
        return buf;
    }
    if (std::strncmp(path, "/data/media/0/gf_otp_info", 25) == 0) {
        std::snprintf(buf, bufSz, "/data/vendor/gf_data/gf_otp_info%s", path + 25);
        return buf;
    }
    return path;
}

}  // namespace

extern "C" {

__attribute__((visibility("default"))) int open(const char* pathname, int flags, ...) {
    mode_t mode = 0;
    if (flags & (O_CREAT | O_TMPFILE)) {
        va_list ap;
        va_start(ap, flags);
        mode = static_cast<mode_t>(va_arg(ap, int));
        va_end(ap);
    }
    using Fn = int (*)(const char*, int, ...);
    static Fn realFn = reinterpret_cast<Fn>(dlsym(RTLD_NEXT, "open"));
    return realFn(rewriteGfPath(pathname, gPathBuf1, sizeof(gPathBuf1)), flags, mode);
}

__attribute__((visibility("default"))) int __open_2(const char* pathname, int flags) {
    using Fn = int (*)(const char*, int);
    static Fn realFn = reinterpret_cast<Fn>(dlsym(RTLD_NEXT, "__open_2"));
    return realFn(rewriteGfPath(pathname, gPathBuf1, sizeof(gPathBuf1)), flags);
}

__attribute__((visibility("default"))) int openat(int dirfd, const char* pathname, int flags, ...) {
    mode_t mode = 0;
    if (flags & (O_CREAT | O_TMPFILE)) {
        va_list ap;
        va_start(ap, flags);
        mode = static_cast<mode_t>(va_arg(ap, int));
        va_end(ap);
    }
    using Fn = int (*)(int, const char*, int, ...);
    static Fn realFn = reinterpret_cast<Fn>(dlsym(RTLD_NEXT, "openat"));
    return realFn(dirfd, rewriteGfPath(pathname, gPathBuf1, sizeof(gPathBuf1)), flags, mode);
}

__attribute__((visibility("default"))) FILE* fopen(const char* pathname, const char* mode) {
    using Fn = FILE* (*)(const char*, const char*);
    static Fn realFn = reinterpret_cast<Fn>(dlsym(RTLD_NEXT, "fopen"));
    return realFn(rewriteGfPath(pathname, gPathBuf1, sizeof(gPathBuf1)), mode);
}

__attribute__((visibility("default"))) DIR* opendir(const char* name) {
    using Fn = DIR* (*)(const char*);
    static Fn realFn = reinterpret_cast<Fn>(dlsym(RTLD_NEXT, "opendir"));
    return realFn(rewriteGfPath(name, gPathBuf1, sizeof(gPathBuf1)));
}

__attribute__((visibility("default"))) int stat(const char* pathname, struct stat* statbuf) {
    using Fn = int (*)(const char*, struct stat*);
    static Fn realFn = reinterpret_cast<Fn>(dlsym(RTLD_NEXT, "stat"));
    return realFn(rewriteGfPath(pathname, gPathBuf1, sizeof(gPathBuf1)), statbuf);
}

__attribute__((visibility("default"))) int lstat(const char* pathname, struct stat* statbuf) {
    using Fn = int (*)(const char*, struct stat*);
    static Fn realFn = reinterpret_cast<Fn>(dlsym(RTLD_NEXT, "lstat"));
    return realFn(rewriteGfPath(pathname, gPathBuf1, sizeof(gPathBuf1)), statbuf);
}

__attribute__((visibility("default"))) int fstatat(int dirfd, const char* pathname,
                                                   struct stat* statbuf, int flags) {
    using Fn = int (*)(int, const char*, struct stat*, int);
    static Fn realFn = reinterpret_cast<Fn>(dlsym(RTLD_NEXT, "fstatat"));
    return realFn(dirfd, rewriteGfPath(pathname, gPathBuf1, sizeof(gPathBuf1)), statbuf, flags);
}

__attribute__((visibility("default"))) int access(const char* pathname, int mode) {
    using Fn = int (*)(const char*, int);
    static Fn realFn = reinterpret_cast<Fn>(dlsym(RTLD_NEXT, "access"));
    return realFn(rewriteGfPath(pathname, gPathBuf1, sizeof(gPathBuf1)), mode);
}

__attribute__((visibility("default"))) int mkdir(const char* pathname, mode_t mode) {
    using Fn = int (*)(const char*, mode_t);
    static Fn realFn = reinterpret_cast<Fn>(dlsym(RTLD_NEXT, "mkdir"));
    return realFn(rewriteGfPath(pathname, gPathBuf1, sizeof(gPathBuf1)), mode);
}

__attribute__((visibility("default"))) int mkdirat(int dirfd, const char* pathname, mode_t mode) {
    using Fn = int (*)(int, const char*, mode_t);
    static Fn realFn = reinterpret_cast<Fn>(dlsym(RTLD_NEXT, "mkdirat"));
    return realFn(dirfd, rewriteGfPath(pathname, gPathBuf1, sizeof(gPathBuf1)), mode);
}

__attribute__((visibility("default"))) int rename(const char* oldpath, const char* newpath) {
    using Fn = int (*)(const char*, const char*);
    static Fn realFn = reinterpret_cast<Fn>(dlsym(RTLD_NEXT, "rename"));
    return realFn(rewriteGfPath(oldpath, gPathBuf1, sizeof(gPathBuf1)),
                  rewriteGfPath(newpath, gPathBuf2, sizeof(gPathBuf2)));
}

__attribute__((visibility("default"))) int remove(const char* pathname) {
    using Fn = int (*)(const char*);
    static Fn realFn = reinterpret_cast<Fn>(dlsym(RTLD_NEXT, "remove"));
    return realFn(rewriteGfPath(pathname, gPathBuf1, sizeof(gPathBuf1)));
}

__attribute__((visibility("default"))) int unlink(const char* pathname) {
    using Fn = int (*)(const char*);
    static Fn realFn = reinterpret_cast<Fn>(dlsym(RTLD_NEXT, "unlink"));
    return realFn(rewriteGfPath(pathname, gPathBuf1, sizeof(gPathBuf1)));
}

}  // extern "C"

namespace aidl::android::hardware::biometrics::fingerprint {
namespace {

using aidl::android::hardware::security::sharedsecret::ISharedSecret;
using aidl::android::hardware::security::sharedsecret::SharedSecretParameters;

struct __attribute__((packed)) RawHwAuthToken {
    uint8_t version;
    uint64_t challenge;
    uint64_t user_id;
    uint64_t authenticator_id;
    uint32_t authenticator_type;
    uint64_t timestamp;
    uint8_t hmac[32];
};

static_assert(sizeof(RawHwAuthToken) == 69, "RawHwAuthToken must be 69 bytes");
static_assert(offsetof(RawHwAuthToken, hmac) == 37, "RawHwAuthToken payload must be 37 bytes");

/* Note: stock Goodix libgf_hal.so follows fingerprint.h fingerprint_finger_id_t { gid, fid } */
struct alignas(8) GfFingerprintMsg {
    int32_t type;
    int32_t reserved0;
    union {
        int32_t error;
        int32_t acquired_info;
        struct {
            uint32_t gid;
            uint32_t fid;
            uint32_t samples_remaining;
        } enroll_remove;
        struct {
            uint32_t gid;
            uint32_t fid;
            uint8_t hat_raw[69];
        } authenticated;
        uint8_t raw[520];
    } data;
};

struct GfDev {
    void (*notify)(const GfFingerprintMsg* msg);
    void* pad[15];
};

struct GfHalApi {
    void* handle = nullptr;
    uint32_t (*open)(GfDev* dev) = nullptr;
    uint32_t (*close)(GfDev* dev) = nullptr;
    uint64_t (*pre_enroll)(GfDev* dev) = nullptr;
    uint32_t (*enroll)(GfDev* dev, const void* hat, uint32_t gid, uint32_t timeout_sec) = nullptr;
    uint32_t (*post_enroll)(GfDev* dev) = nullptr;
    uint64_t (*get_auth_id)(GfDev* dev) = nullptr;
    uint32_t (*authenticate)(GfDev* dev, uint64_t operation_id, uint32_t gid) = nullptr;
    uint32_t (*cancel)(GfDev* dev) = nullptr;
    uint32_t (*remove)(GfDev* dev, uint32_t gid, uint32_t fid) = nullptr;
    uint32_t (*set_active_group)(GfDev* dev, uint32_t gid) = nullptr;
    uint32_t (*enumerate_with_callback)(GfDev* dev) = nullptr;
};

GfHalApi gApi;
GfDev gGfDev{};
std::mutex gHalLock;
std::shared_ptr<ISessionCallback> gActiveCb;
std::vector<int32_t> gEnumIds;
std::vector<int32_t> gRemovedIds;
size_t gPendingRemoveCount = 0;
bool gEnumerating = false;

std::mutex gHmacLock;
bool gHmacReady = false;
uint8_t gHmacKey[32]{};

bool ensureSharedHmacKey(uint8_t outKey[32]) {
    std::lock_guard<std::mutex> lock(gHmacLock);
    if (gHmacReady) {
        std::memcpy(outKey, gHmacKey, 32);
        return true;
    }

    static constexpr const char* kInstances[] = {
            "android.hardware.security.sharedsecret.ISharedSecret/default",
            "android.hardware.security.sharedsecret.ISharedSecret/gatekeeper",
    };

    std::vector<SharedSecretParameters> params;
    bool gotKeyMint = false;
    for (size_t idx = 0; idx < 2; ++idx) {
        ndk::SpAIBinder binder(AServiceManager_checkService(kInstances[idx]));
        if (!binder.get()) continue;
        auto svc = ISharedSecret::fromBinder(binder);
        if (!svc) continue;
        SharedSecretParameters p;
        if (svc->getSharedSecretParameters(&p).isOk()) {
            params.push_back(std::move(p));
            if (idx == 0) gotKeyMint = true;
        }
    }

    if (!gotKeyMint || params.empty()) {
        ALOGW("ISharedSecret/default not ready yet");
        return false;
    }

    std::sort(params.begin(), params.end(),
              [](const SharedSecretParameters& a, const SharedSecretParameters& b) {
                  if (a.seed != b.seed) return a.seed < b.seed;
                  return a.nonce < b.nonce;
              });

    /* NIST SP 800-108 counter-mode AES-256-CMAC CKDF with pre-shared 32-byte zero key */
    static constexpr uint8_t kZeroKey[32] = {0};
    static constexpr char kLabel[] = "KeymasterSharedMac";
    const uint32_t netL = htonl(256u);

    std::vector<uint8_t> context;
    for (const auto& p : params) {
        context.insert(context.end(), p.seed.begin(), p.seed.end());
        context.insert(context.end(), p.nonce.begin(), p.nonce.end());
    }

    for (uint32_t i = 1; i <= 2; ++i) {
        uint32_t netI = htonl(i);
        std::vector<uint8_t> msg;
        msg.reserve(4 + (sizeof(kLabel) - 1) + 1 + context.size() + 4);
        const auto* iBytes = reinterpret_cast<const uint8_t*>(&netI);
        msg.insert(msg.end(), iBytes, iBytes + 4);
        msg.insert(msg.end(), reinterpret_cast<const uint8_t*>(kLabel),
                   reinterpret_cast<const uint8_t*>(kLabel) + (sizeof(kLabel) - 1));
        msg.push_back(0x00);
        msg.insert(msg.end(), context.begin(), context.end());
        const auto* lBytes = reinterpret_cast<const uint8_t*>(&netL);
        msg.insert(msg.end(), lBytes, lBytes + 4);

        if (AES_CMAC(gHmacKey + (i - 1) * 16, kZeroKey, sizeof(kZeroKey), msg.data(), msg.size()) !=
            1) {
            ALOGE("AES_CMAC CKDF block %u failed", i);
            return false;
        }
    }

    gHmacReady = true;
    std::memcpy(outKey, gHmacKey, 32);
    ALOGI("Derived KeyMint ISharedSecret HMAC key (%zu participants)", params.size());
    return true;
}

RawHwAuthToken toRawHat(const keymaster::HardwareAuthToken& hat) {
    RawHwAuthToken raw{};
    raw.version = 0;
    raw.challenge = static_cast<uint64_t>(hat.challenge);
    raw.user_id = static_cast<uint64_t>(hat.userId);
    raw.authenticator_id = static_cast<uint64_t>(hat.authenticatorId);
    raw.authenticator_type = htobe32(static_cast<uint32_t>(hat.authenticatorType));
    raw.timestamp = htobe64(static_cast<uint64_t>(hat.timestamp.milliSeconds));
    if (!hat.mac.empty()) {
        std::memcpy(raw.hmac, hat.mac.data(), std::min<size_t>(hat.mac.size(), 32));
    }
    return raw;
}

keymaster::HardwareAuthToken fromRawHat(const uint8_t bytes[69]) {
    RawHwAuthToken raw{};
    std::memcpy(&raw, bytes, sizeof(raw));
    raw.version = 0;
    raw.authenticator_type =
            htobe32(static_cast<uint32_t>(keymaster::HardwareAuthenticatorType::FINGERPRINT));

    keymaster::HardwareAuthToken hat{};
    hat.challenge = static_cast<int64_t>(raw.challenge);
    hat.userId = static_cast<int64_t>(raw.user_id);
    hat.authenticatorId = static_cast<int64_t>(raw.authenticator_id);
    hat.authenticatorType = keymaster::HardwareAuthenticatorType::FINGERPRINT;
    hat.timestamp.milliSeconds = static_cast<int64_t>(be64toh(raw.timestamp));

    uint8_t hmacKey[32]{};
    uint8_t computedMac[32]{};
    unsigned int macLen = 0;
    if (ensureSharedHmacKey(hmacKey) &&
        HMAC(EVP_sha256(), hmacKey, sizeof(hmacKey), reinterpret_cast<const uint8_t*>(&raw),
             offsetof(RawHwAuthToken, hmac), computedMac, &macLen) != nullptr &&
        macLen == 32) {
        hat.mac.assign(computedMac, computedMac + 32);
    } else {
        hat.mac.assign(raw.hmac, raw.hmac + 32);
    }
    return hat;
}

void onGfHalNotify(const GfFingerprintMsg* msg) {
    if (!msg) return;
    std::shared_ptr<ISessionCallback> cb;
    {
        std::lock_guard<std::mutex> l(gHalLock);
        cb = gActiveCb;
    }
    if (!cb) return;

    switch (msg->type) {
        case -1: { /* ERROR */
            int32_t err = msg->data.error;
            if (err == 1) {
                cb->onError(Error::HW_UNAVAILABLE, 0);
            } else if (err == 2) {
                cb->onError(Error::UNABLE_TO_PROCESS, 0);
            } else if (err == 3) {
                cb->onError(Error::TIMEOUT, 0);
            } else if (err == 4) {
                cb->onError(Error::NO_SPACE, 0);
            } else if (err == 5) {
                cb->onError(Error::CANCELED, 0);
            } else if (err == 6) {
                cb->onError(Error::UNABLE_TO_REMOVE, 0);
            } else if (err == 7) {
                cb->onLockoutTimed(30000);
            } else if (err == 8) {
                cb->onError(Error::VENDOR, 0);
            } else if (err == 9) {
                cb->onLockoutPermanent();
            } else if (err >= 1000) {
                cb->onError(Error::VENDOR, err - 1000);
            } else {
                cb->onError(Error::UNABLE_TO_PROCESS, err);
            }
            break;
        }
        case 1: { /* ACQUIRED */
            int32_t acq = msg->data.acquired_info;
            if (acq == 0) {
                cb->onAcquired(AcquiredInfo::GOOD, 0);
            } else if (acq == 1) {
                cb->onAcquired(AcquiredInfo::PARTIAL, 0);
            } else if (acq == 2) {
                cb->onAcquired(AcquiredInfo::INSUFFICIENT, 0);
            } else if (acq == 3) {
                cb->onAcquired(AcquiredInfo::SENSOR_DIRTY, 0);
            } else if (acq == 4) {
                cb->onAcquired(AcquiredInfo::TOO_SLOW, 0);
            } else if (acq == 5) {
                cb->onAcquired(AcquiredInfo::TOO_FAST, 0);
            } else if (acq == 6) {
                /* Legacy Goodix pre-good detected notification immediately preceding GOOD (0) */
            } else if (acq == 1002) {
                /* GF_FINGERPRINT_ACQUIRED_FINGER_DOWN */
                cb->onAcquired(AcquiredInfo::START, 0);
            } else if (acq == 1004) {
                cb->onAcquired(AcquiredInfo::TOO_SLOW, 0);
            } else if (acq == 1005) {
                cb->onAcquired(AcquiredInfo::INSUFFICIENT, 0);
            } else if (acq == 1006) {
                cb->onAcquired(AcquiredInfo::IMMOBILE, 0);
            } else if (acq >= 1000) {
                /* Suppress internal Goodix wait-finger (1001), finger-up (1003), not-match (1008)
                 */
            } else {
                cb->onAcquired(AcquiredInfo::GOOD, 0);
            }
            break;
        }
        case 3: { /* ENROLLING */
            cb->onEnrollmentProgress(
                    static_cast<int32_t>(msg->data.enroll_remove.fid),
                    static_cast<int32_t>(msg->data.enroll_remove.samples_remaining));
            break;
        }
        case 4: { /* REMOVED */
            uint32_t fid = msg->data.enroll_remove.fid;
            uint32_t rem = msg->data.enroll_remove.samples_remaining;
            bool isEnum = false;
            bool emitDone = false;
            std::vector<int32_t> doneIds;
            {
                std::lock_guard<std::mutex> l(gHalLock);
                if (gEnumerating) {
                    isEnum = true;
                    if (fid != 0) gEnumIds.push_back(static_cast<int32_t>(fid));
                    if (rem == 0) {
                        doneIds.swap(gEnumIds);
                        gEnumerating = false;
                        emitDone = true;
                    }
                } else {
                    if (fid != 0) gRemovedIds.push_back(static_cast<int32_t>(fid));
                    if (rem == 0) {
                        if (gPendingRemoveCount > 0) --gPendingRemoveCount;
                        if (gPendingRemoveCount == 0) {
                            doneIds.swap(gRemovedIds);
                            emitDone = true;
                        }
                    }
                }
            }
            if (emitDone) {
                if (isEnum) {
                    cb->onEnrollmentsEnumerated(doneIds);
                } else {
                    cb->onEnrollmentsRemoved(doneIds);
                }
            }
            break;
        }
        case 5: { /* AUTHENTICATED */
            uint32_t fid = msg->data.authenticated.fid;
            if (fid != 0) {
                cb->onAuthenticationSucceeded(static_cast<int32_t>(fid),
                                              fromRawHat(msg->data.authenticated.hat_raw));
            } else {
                cb->onAuthenticationFailed();
            }
            break;
        }
        case 6: { /* ENUMERATING */
            uint32_t fid = msg->data.enroll_remove.fid;
            uint32_t rem = msg->data.enroll_remove.samples_remaining;
            bool emitDone = false;
            std::vector<int32_t> doneIds;
            {
                std::lock_guard<std::mutex> l(gHalLock);
                if (fid != 0) gEnumIds.push_back(static_cast<int32_t>(fid));
                if (rem == 0) {
                    doneIds.swap(gEnumIds);
                    gEnumerating = false;
                    emitDone = true;
                }
            }
            if (emitDone) {
                cb->onEnrollmentsEnumerated(doneIds);
            }
            break;
        }
        default:
            break;
    }
}

class classGfCancel : public common::BnCancellationSignal {
  public:
    ndk::ScopedAStatus cancel() override {
        if (gApi.cancel) {
            gApi.cancel(&gGfDev);
        }
        return ndk::ScopedAStatus::ok();
    }
};

class J716fSession : public BnSession {
  public:
    J716fSession(int32_t userId, std::shared_ptr<ISessionCallback> cb)
        : mUserId(userId), mCb(std::move(cb)) {
        {
            std::lock_guard<std::mutex> l(gHalLock);
            gActiveCb = mCb;
        }
        if (gApi.set_active_group) {
            gApi.set_active_group(&gGfDev, static_cast<uint32_t>(mUserId));
        }
    }

    bool isClosed() const { return mClosed; }

    ndk::ScopedAStatus generateChallenge() override {
        uint64_t ch = gApi.pre_enroll ? gApi.pre_enroll(&gGfDev) : 1ULL;
        mCb->onChallengeGenerated(static_cast<int64_t>(ch));
        return ndk::ScopedAStatus::ok();
    }

    ndk::ScopedAStatus revokeChallenge(int64_t challenge) override {
        if (gApi.post_enroll) gApi.post_enroll(&gGfDev);
        mCb->onChallengeRevoked(challenge);
        return ndk::ScopedAStatus::ok();
    }

    ndk::ScopedAStatus enroll(const keymaster::HardwareAuthToken& hat,
                              std::shared_ptr<common::ICancellationSignal>* out) override {
        *out = ndk::SharedRefBase::make<classGfCancel>();
        uint8_t dummyKey[32]{};
        ensureSharedHmacKey(dummyKey);
        RawHwAuthToken raw = toRawHat(hat);
        if (!gApi.enroll || gApi.enroll(&gGfDev, &raw, static_cast<uint32_t>(mUserId), 60) != 0) {
            mCb->onError(Error::UNABLE_TO_PROCESS, 0);
        }
        return ndk::ScopedAStatus::ok();
    }

    ndk::ScopedAStatus authenticate(int64_t operationId,
                                    std::shared_ptr<common::ICancellationSignal>* out) override {
        *out = ndk::SharedRefBase::make<classGfCancel>();
        uint8_t dummyKey[32]{};
        ensureSharedHmacKey(dummyKey);
        if (!gApi.authenticate || gApi.authenticate(&gGfDev, static_cast<uint64_t>(operationId),
                                                    static_cast<uint32_t>(mUserId)) != 0) {
            mCb->onError(Error::UNABLE_TO_PROCESS, 0);
        }
        return ndk::ScopedAStatus::ok();
    }

    ndk::ScopedAStatus detectInteraction(
            std::shared_ptr<common::ICancellationSignal>* out) override {
        *out = ndk::SharedRefBase::make<classGfCancel>();
        mCb->onError(Error::UNABLE_TO_PROCESS, 0);
        return ndk::ScopedAStatus::ok();
    }

    ndk::ScopedAStatus enumerateEnrollments() override {
        if (!gApi.enumerate_with_callback) {
            mCb->onEnrollmentsEnumerated({});
            return ndk::ScopedAStatus::ok();
        }
        {
            std::lock_guard<std::mutex> l(gHalLock);
            gEnumIds.clear();
            gEnumerating = true;
        }
        if (gApi.enumerate_with_callback(&gGfDev) != 0) {
            {
                std::lock_guard<std::mutex> l(gHalLock);
                gEnumerating = false;
                gEnumIds.clear();
            }
            mCb->onEnrollmentsEnumerated({});
        }
        return ndk::ScopedAStatus::ok();
    }

    ndk::ScopedAStatus removeEnrollments(const std::vector<int32_t>& enrollmentIds) override {
        if (!gApi.remove || enrollmentIds.empty()) {
            mCb->onEnrollmentsRemoved(enrollmentIds);
            return ndk::ScopedAStatus::ok();
        }
        {
            std::lock_guard<std::mutex> l(gHalLock);
            gRemovedIds.clear();
            gEnumerating = false;
            gPendingRemoveCount = enrollmentIds.size();
        }
        for (int32_t fid : enrollmentIds) {
            if (gApi.remove(&gGfDev, static_cast<uint32_t>(mUserId), static_cast<uint32_t>(fid)) !=
                0) {
                bool emitFallback = false;
                std::vector<int32_t> doneIds;
                {
                    std::lock_guard<std::mutex> l(gHalLock);
                    if (gPendingRemoveCount > 0) --gPendingRemoveCount;
                    if (gPendingRemoveCount == 0) {
                        doneIds.swap(gRemovedIds);
                        emitFallback = true;
                    }
                }
                if (emitFallback) {
                    mCb->onEnrollmentsRemoved(doneIds);
                }
            }
        }
        return ndk::ScopedAStatus::ok();
    }

    ndk::ScopedAStatus getAuthenticatorId() override {
        uint64_t id = gApi.get_auth_id ? gApi.get_auth_id(&gGfDev) : 0ULL;
        mCb->onAuthenticatorIdRetrieved(static_cast<int64_t>(id));
        return ndk::ScopedAStatus::ok();
    }

    ndk::ScopedAStatus invalidateAuthenticatorId() override {
        uint64_t id = gApi.get_auth_id ? gApi.get_auth_id(&gGfDev) : 0ULL;
        mCb->onAuthenticatorIdInvalidated(static_cast<int64_t>(id));
        return ndk::ScopedAStatus::ok();
    }

    ndk::ScopedAStatus resetLockout(const keymaster::HardwareAuthToken&) override {
        mCb->onLockoutCleared();
        return ndk::ScopedAStatus::ok();
    }

    ndk::ScopedAStatus close() override {
        mClosed = true;
        if (gApi.cancel) gApi.cancel(&gGfDev);
        {
            std::lock_guard<std::mutex> l(gHalLock);
            if (gActiveCb == mCb) gActiveCb.reset();
        }
        mCb->onSessionClosed();
        return ndk::ScopedAStatus::ok();
    }

    ndk::ScopedAStatus onPointerDown(int32_t, int32_t, int32_t, float, float) override {
        return ndk::ScopedAStatus::ok();
    }
    ndk::ScopedAStatus onPointerUp(int32_t) override { return ndk::ScopedAStatus::ok(); }
    ndk::ScopedAStatus onUiReady() override { return ndk::ScopedAStatus::ok(); }
    ndk::ScopedAStatus authenticateWithContext(
            int64_t operationId, const common::OperationContext&,
            std::shared_ptr<common::ICancellationSignal>* out) override {
        return authenticate(operationId, out);
    }
    ndk::ScopedAStatus enrollWithContext(
            const keymaster::HardwareAuthToken& hat, const common::OperationContext&,
            std::shared_ptr<common::ICancellationSignal>* out) override {
        return enroll(hat, out);
    }
    ndk::ScopedAStatus detectInteractionWithContext(
            const common::OperationContext&,
            std::shared_ptr<common::ICancellationSignal>* out) override {
        return detectInteraction(out);
    }
    ndk::ScopedAStatus onPointerDownWithContext(const PointerContext&) override {
        return ndk::ScopedAStatus::ok();
    }
    ndk::ScopedAStatus onPointerUpWithContext(const PointerContext&) override {
        return ndk::ScopedAStatus::ok();
    }
    ndk::ScopedAStatus onContextChanged(const common::OperationContext&) override {
        return ndk::ScopedAStatus::ok();
    }
    ndk::ScopedAStatus onPointerCancelWithContext(const PointerContext&) override {
        return ndk::ScopedAStatus::ok();
    }
    ndk::ScopedAStatus setIgnoreDisplayTouches(bool) override { return ndk::ScopedAStatus::ok(); }

  private:
    int32_t mUserId = 0;
    std::shared_ptr<ISessionCallback> mCb;
    bool mClosed = false;
};

class J716fFingerprint : public BnFingerprint {
  public:
    ndk::ScopedAStatus getSensorProps(std::vector<SensorProps>* out) override {
        common::ComponentInfo hwInfo{"goodix_gf3626", "GF3626", "1.0", "", ""};
        common::ComponentInfo swInfo{"goodix_ta", "", "", "", "1.0"};
        SensorProps props{};
        props.commonProps.sensorId = 0;
        props.commonProps.sensorStrength = common::SensorStrength::STRONG;
        props.commonProps.maxEnrollmentsPerUser = 5;
        props.commonProps.componentInfo = {hwInfo, swInfo};
        props.sensorType = FingerprintSensorType::POWER_BUTTON;
        SensorLocation loc{};
        /*
         * TB-J716F physical Goodix GF3626 power/fingerprint combo button sits on
         * the LEFT short edge (x = 0) near the top in natural 2560x1600 ROTATION_0
         * (~20..36 mm below top active display edge => [210..370] px, 160 px = 80 dp).
         */
        loc.sensorLocationX = 0;
        loc.sensorLocationY = 210;
        loc.sensorRadius = 80;
        props.sensorLocations = {loc};
        props.supportsNavigationGestures = false;
        props.supportsDetectInteraction = false;
        props.halHandlesDisplayTouches = false;
        props.halControlsIllumination = false;
        *out = {props};
        return ndk::ScopedAStatus::ok();
    }

    ndk::ScopedAStatus createSession(int32_t /*sensorId*/, int32_t userId,
                                     const std::shared_ptr<ISessionCallback>& cb,
                                     std::shared_ptr<ISession>* out) override;

  private:
    std::shared_ptr<J716fSession> mSession;
};

static bool gHalReady = false;
static std::mutex gOpenLock;

bool ensureGoodixHalOpen() {
    std::lock_guard<std::mutex> l(gOpenLock);
    if (gHalReady) return true;
    if (!gApi.open) return false;

    for (int attempt = 0; attempt < 3; ++attempt) {
        gGfDev.notify = &onGfHalNotify;
        uint32_t rc = gApi.open(&gGfDev);
        ALOGI("gf_hal_open(attempt=%d) returned %u", attempt, rc);
        if (rc == 0) {
            gHalReady = true;
            return true;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(250));
    }
    return false;
}

ndk::ScopedAStatus J716fFingerprint::createSession(int32_t /*sensorId*/, int32_t userId,
                                                   const std::shared_ptr<ISessionCallback>& cb,
                                                   std::shared_ptr<ISession>* out) {
    if (!cb) return ndk::ScopedAStatus::fromExceptionCode(EX_ILLEGAL_ARGUMENT);
    if (!ensureGoodixHalOpen()) {
        ALOGE("createSession aborted: Goodix HAL failed to open");
        return ndk::ScopedAStatus::fromServiceSpecificError(-1);
    }
    mSession = ndk::SharedRefBase::make<J716fSession>(userId, cb);
    *out = mSession;
    return ndk::ScopedAStatus::ok();
}

bool initGoodixHal() {
    for (int i = 0; i < 75; ++i) {
        if (::access("/dev/goodix_fp", R_OK | W_OK) == 0 &&
            ::access("/dev/tee0", R_OK | W_OK) == 0 &&
            ::access("/dev/teepriv0", R_OK | W_OK) == 0 &&
            ::access("/vendor/firmware/goodixfp.mdt", R_OK) == 0 &&
            ::access("/data/vendor/gf_data", R_OK | W_OK) == 0) {
            break;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(200));
    }

    if (!dlopen("/vendor/lib64/gf_j716f/libion.so", RTLD_NOW | RTLD_GLOBAL)) {
        ALOGE("dlopen gf_j716f/libion.so failed: %s", dlerror());
        return false;
    }
    if (!dlopen("/vendor/lib64/libQSEEComAPI.so", RTLD_NOW | RTLD_GLOBAL)) {
        ALOGE("dlopen libQSEEComAPI.so failed: %s", dlerror());
        return false;
    }

    gApi.handle = dlopen("/vendor/lib64/libgf_hal.so", RTLD_NOW);
    if (!gApi.handle) {
        ALOGE("dlopen libgf_hal.so failed: %s", dlerror());
        return false;
    }

#define LOAD_SYM(field, sym) \
    gApi.field = reinterpret_cast<decltype(gApi.field)>(dlsym(gApi.handle, sym))

    LOAD_SYM(open, "gf_hal_open");
    LOAD_SYM(close, "gf_hal_close");
    LOAD_SYM(pre_enroll, "gf_hal_pre_enroll");
    LOAD_SYM(enroll, "gf_hal_enroll");
    LOAD_SYM(post_enroll, "gf_hal_post_enroll");
    LOAD_SYM(get_auth_id, "gf_hal_get_auth_id");
    LOAD_SYM(authenticate, "gf_hal_authenticate");
    LOAD_SYM(cancel, "gf_hal_cancel");
    LOAD_SYM(remove, "gf_hal_remove");
    LOAD_SYM(set_active_group, "gf_hal_set_active_group");
    LOAD_SYM(enumerate_with_callback, "gf_hal_enumerate_with_callback");
#undef LOAD_SYM

    if (!gApi.open) {
        ALOGE("Missing gf_hal_open symbol");
        return false;
    }

    return ensureGoodixHalOpen();
}

}  // namespace
}  // namespace aidl::android::hardware::biometrics::fingerprint

int main() {
    android::ProcessState::initWithDriver("/dev/vndbinder");
    ABinderProcess_setThreadPoolMaxThreadCount(2);
    ABinderProcess_startThreadPool();

    using aidl::android::hardware::biometrics::fingerprint::initGoodixHal;
    using aidl::android::hardware::biometrics::fingerprint::J716fFingerprint;

    initGoodixHal();

    auto hal = ndk::SharedRefBase::make<J716fFingerprint>();
    const std::string instance = std::string(J716fFingerprint::descriptor) + "/default";
    binder_status_t st = AServiceManager_addService(hal->asBinder().get(), instance.c_str());
    if (st != STATUS_OK) {
        ALOGE("Failed to register %s: %d", instance.c_str(), st);
        return EXIT_FAILURE;
    }

    ALOGI("Registered %s", instance.c_str());
    ABinderProcess_joinThreadPool();
    return EXIT_FAILURE;
}
