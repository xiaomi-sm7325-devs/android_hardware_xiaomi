/*
 * SPDX-License-Identifier: Apache-2.0
 */

#define LOG_TAG "FingerprintNavigation"

#include "Navigation.h"

#include <chrono>
#include <dlfcn.h>
#include <mutex>
#include <thread>

#include <log/log.h>

namespace aidl::android::hardware::biometrics::fingerprint {

namespace {

// Goodix libgf_hal: int gf_hal_navigate(gf_fingerprint_device_t* dev, gf_nav_mode_t mode)
typedef int (*gf_hal_navigate_t)(void* device, int mode);
// GF_NAV_MODE_X: swipes along the long axis of the sensor. A sensor in the power key is a
// narrow strip along the frame, so that is the only axis it can tell; the HAL reports a swipe
// towards the bottom of the phone as KEY_DOWN and one towards the top as KEY_UP. In the XY
// mode it reports every swipe as KEY_DOWN, and in the Y mode it hardly reports any.
constexpr int GF_NAV_MODE_X = 1;
// Give the vendor HAL time to finish the operation that just ended
constexpr auto kResumeDelay = std::chrono::milliseconds(200);

std::mutex sLock;
gf_hal_navigate_t sNavigate;
// The vendor HAL keeps its device, which gf_hal_navigate takes, in gpDevice
void** sDevice;
bool sBusy;
unsigned sGeneration;

void resume() {
    std::lock_guard<std::mutex> lock(sLock);
    if (!sNavigate || sBusy || !*sDevice) return;
    int err = sNavigate(*sDevice, GF_NAV_MODE_X);
    ALOGD("navigation mode: %d", err);
}

}  // namespace

void navigationInit(const hw_module_t* module) {
    if (!module || !module->dso) return;
    auto navigate = reinterpret_cast<gf_hal_navigate_t>(dlsym(module->dso, "gf_hal_navigate"));
    auto device = reinterpret_cast<void**>(dlsym(module->dso, "gpDevice"));
    if (!navigate || !device) {
        ALOGI("No navigation mode in this fingerprint HAL");
        return;
    }
    {
        std::lock_guard<std::mutex> lock(sLock);
        sNavigate = navigate;
        sDevice = device;
    }
    navigationEnd();
}

void navigationBegin() {
    std::lock_guard<std::mutex> lock(sLock);
    sBusy = true;
    sGeneration++;
}

void navigationEnd() {
    unsigned generation;
    {
        std::lock_guard<std::mutex> lock(sLock);
        if (!sNavigate) return;
        sBusy = false;
        generation = ++sGeneration;
    }
    // Not from here: the vendor HAL may call back with its own lock held
    std::thread([generation] {
        std::this_thread::sleep_for(kResumeDelay);
        {
            std::lock_guard<std::mutex> lock(sLock);
            if (generation != sGeneration) return;
        }
        resume();
    }).detach();
}

}  // namespace aidl::android::hardware::biometrics::fingerprint
