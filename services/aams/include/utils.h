/*
 * Copyright (C) 2022-2026 Huawei Device Co., Ltd.
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

#ifndef ACCESSIBILITY_UTILS_H
#define ACCESSIBILITY_UTILS_H

#include "accessibility_ability_info.h"
#include "element_name.h"
#include "extension_ability_info.h"
#include "accessibility_event_info.h"
#include "bundle_info.h"
#include <atomic>

namespace OHOS {
namespace Accessibility {
enum class TraceTaskId : int32_t {
    ACCESSIBLE_ABILITY_CONNECT = 0,
};

enum class A11yUnavailableEvent : uint32_t {
    READ_EVENT,
    CONNECT_EVENT,
    QUERY_EVENT,
};

enum class A11yDatashareValueType : uint32_t {
    GET,
    UPDATE,
};

enum class A11yError : uint32_t {
    ERROR_NEED_REPORT_BASE = 1000, // error code > 1000 means need report
    ERROR_READ_FAILED,
    ERROR_CONNECT_A11Y_APPLICATION_FAILED,
    ERROR_A11Y_APPLICATION_DISCONNECT_ABNORMALLY,
    ERROR_CONNECT_TARGET_APPLICATION_FAILED,
    ERROR_TARGET_APPLICATION_DISCONNECT_ABNORMALLY,
    ERROR_QUERY_WINDOW_INFO_FAILED,
    ERROR_QUERY_PACKAGE_INFO_FAILED,
    ERROR_NEED_REPORT_END,
};

class Utils {
public:
    static void Parse(const AppExecFwk::ExtensionAbilityInfo &abilityInfo, AccessibilityAbilityInitParams &initParams);
    static int64_t GetSystemTime();
    static std::string GetUri(const OHOS::AppExecFwk::ElementName &elementName);
    static std::string GetUri(const std::string &bundleName, const std::string &abilityName);
    static std::string GetAbilityAutoStartStateKey(const std::string &bundleName, const std::string &abilityName,
        int32_t accountId);
    static std::string GetBundleNameFromUri(const std::string &uri);
    static void SelectUsefulFromVecWithSameBundle(std::vector<std::string> &selectVec, std::vector<std::string> &cmpVec,
        bool &hasDif, const std::string &bundleName);
    static void RecordUnavailableEvent(A11yUnavailableEvent event, A11yError errCode,
        const std::string &bundleName = "", const std::string &abilityName = "");
    static void RecordStartingA11yEvent(uint32_t flag);
    static void RecordStartingA11yEvent(const std::string &name);
    static void RecordMSDPUnavailableEvent(const std::string &name);
    static void VectorToString(const std::vector<std::string> &vectorVal, std::string &stringOut);
    static void StringToVector(const std::string &stringIn, std::vector<std::string> &vectorResult);
    static int32_t GetUserIdByCallingUid();
    static bool GetBundleNameByCallingUid(std::string &bundleName);
    static void RecordEnableShortkeyAbilityEvent(const std::string &name, const bool &enableState);
    static void RecordOnRemoveSystemAbility(int32_t systemAbilityId,
        const std::string &bundleName = "", const std::string &abilityName = "");
    static void RecordDatashareInteraction(A11yDatashareValueType type, const std::string &businessName = "",
        const std::string &bundleName = "", const std::string &abilityName = "");
    static void RecordSetSeniorModeState(const std::map<std::string, int32_t> &seniorModeInfo);
    static bool UpdateColorModeConfiguration(int32_t accountId);
    static bool IsWideFold();
    static bool IsBigFold();
    static bool IsSmallFold();
    static bool IsOversea();
    static bool IsSupportVoiceRecognition();
    static std::string GetVoiceRecognitionMode();
    static std::string FormatString(const std::string& format, const std::string& value);
    static float StringToFloat(const std::string& value, const float& defaultValue);
    static int32_t GetTreeIdBySplitElementId(const int64_t elementId);
    static RetError GetResourceBundleInfo(AccessibilityEventInfo &eventInfo, int32_t userId);
    static std::string GetSeniorModeStateKey(const std::string& bundleName, int32_t appIndex);
    static bool ParseSeniorModeStateKey(const std::string& key, std::string& bundleName, int32_t& appIndex);
private:
    static std::string TransferUnavailableEventToString(A11yUnavailableEvent type);
    static RetError GetResourceValue(
        AccessibilityEventInfo &eventInfo, AppExecFwk::BundleInfo bundleInfo, int32_t userId, std::string &result);
};
} // namespace Accessibility
} // namespace OHOS
#endif // ACCESSIBILITY_UTILS_H