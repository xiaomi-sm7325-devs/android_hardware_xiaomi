/*
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include <hardware/hardware.h>

namespace aidl::android::hardware::biometrics::fingerprint {

/*
 * Swipe gestures on the sensor. Goodix sensors report swipes through their
 * uinput_nav input device, but only while the HAL is in navigation mode, which
 * the vendor HAL enters only when asked. Ask for it whenever no fingerprint
 * operation is running, and stop asking once one starts.
 */
void navigationInit(const hw_module_t* module);
void navigationBegin();
void navigationEnd();

}  // namespace aidl::android::hardware::biometrics::fingerprint
