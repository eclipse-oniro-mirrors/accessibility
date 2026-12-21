/*
 * Copyright (C) 2026-2026 Huawei Device Co., Ltd.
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

// LCOV_EXCL_START
#include "accessible_extend_manager_service_proxy.h"
#define private public
#define protected public
#include "accessible_ability_manager_service.h"
#include "accessibility_short_key_dialog.h"
#undef private
#undef protected
#include "accessibility_window_manager.h"
#include <dlfcn.h>
#include <shared_mutex>

namespace OHOS {
namespace Accessibility {
namespace {
    const std::string extendServiceName_ = "libaams_ext.z.so";
    const char* ZOOM_GESTURE_CONFLICT_DIALOG_OPEN = "accessibility_zoom_gesture_conflict_dialog_open";
}

ExtendManagerServiceProxy::ExtendManagerServiceProxy()
{
}

ExtendManagerServiceProxy::~ExtendManagerServiceProxy()
{
    RemoveExtProxy();
}

static void SendAccessibilityEventToAA(EventType eventType, GestureType gestureId, uint64_t displayId)
{
    Singleton<AccessibleAbilityManagerService>::GetInstance().SendAccessibilityEventToAA(
        eventType, gestureId, displayId);
}

static void SendTouchGuideGestureToAA(uint64_t displayId, const std::string gestureType)
{
    Singleton<AccessibleAbilityManagerService>::GetInstance().SendTouchGuideGestureToAA(
        displayId, gestureType);
}

static std::vector<int32_t> DispatchKeyEvent(MMI::KeyEvent &event, uint32_t sequenceNum)
{
    sptr<AccessibilityAccountData> accountData =
        Singleton<AccessibleAbilityManagerService>::GetInstance().GetCurrentAccountData();
    if (!accountData) {
        HILOG_ERROR("GetCurrentAccountData failed");
        return std::vector<int32_t>();
    }
    std::vector<int32_t> connctionIds {};
    std::map<std::string, sptr<AccessibleAbilityConnection>> connectionMaps = accountData->GetConnectedA11yAbilities();
    for (auto iter = connectionMaps.begin(); iter != connectionMaps.end(); iter++) {
        if (!iter->second) {
            HILOG_ERROR("connection is nullptr");
            continue;
        }
        if (iter->second->OnKeyPressEvent(event, sequenceNum)) {
            connctionIds.emplace_back(iter->second->GetChannelId());
        }
    }
    return connctionIds;
}

bool ExtendManagerServiceProxy::LoadExtProxy()
{
    {
        std::unique_lock<ffrt::shared_mutex> wLock(rwLock_);
        if (!handle_) {
            handle_ = dlopen(extendServiceName_.c_str(), RTLD_LAZY);
            SetSendAccessibilityEventToAACallback();
            SetSendTouchGuideGestureToAACallback();
            SetFindFocusedElementCallback();
            SetExecuteActionOnAccessibilityFocusedCallback();
            SetGetFocusedWindowIdCallback();
            SetGetAccessibilityFocusedWindowIdCallback();
            SetGetAccessibilityWindowCallback();
            SetSendPointerEventForHoverCallback();
            SetGetDelayTimeCallback();
            SetGetMagnificationStateCallback();
            ExtendGetMagnificationTriggerMethodCallback();
            ExtendGetMagnificationModeCallback();
            ExtendGetMagnificationScaleCallback();
            ExtendUpdateInputFilterCallback();
            SetMagnificationModeCallback();
            GetMagnificationTypeCallback();
            ExtendAnnouncedForMagnificationCallback();
            SetDispatchKeyEventCallback();
            SetMagnificationScaleCallback();
            ExtendGetAccessibilityWindowsCallback();
            ExtendSubscribeOsAccountCallback();
            SetCheckDisplayIdCallback();
            SetNotifyZoomGesutureConflictDialogCallback();
            SetGetNotifyZoomGestureConflictCallback();
        }
        if (!handle_) {
            HILOG_ERROR("dlopen error: %{public}s", dlerror());
            return false;
        }
    }
    int32_t accountId = Singleton<AccessibleAbilityManagerService>::GetInstance().GetCurrentAccountId();
    SetCurrentAccountId(accountId);
    return true;
}

bool ExtendManagerServiceProxy::RemoveExtProxy()
{
    std::unique_lock<ffrt::shared_mutex> wLock(rwLock_);
    readyFunc_.clear();
    if (!handle_) {
        return false;
    }
 
    int ret = dlclose(handle_);
    HILOG_DEBUG("dlclose ret: %{public}d", ret);
    char* error = dlerror();
    if (error) {
        HILOG_ERROR("dlclose error: %{public}s", error);
    }
    handle_ = nullptr;
    return true;
}

static int64_t GetDelayTime()
{
    sptr<AccessibilityAccountData> accountData =
        Singleton<AccessibleAbilityManagerService>::GetInstance().GetCurrentAccountData();
    if (!accountData) {
        HILOG_ERROR("GetCurrentAccountData failed");
        return 0;
    }
    if (!accountData->GetConfig()) {
        HILOG_ERROR("GetConfig failed");
        return 0;
    }
    int32_t delayTime = accountData->GetConfig()->GetMouseAutoClick();
    return delayTime;
}

static bool GetMagnificationEnabledState()
{
    return Singleton<AccessibleAbilityManagerService>::GetInstance().GetMagnificationState();
}

bool ExtendManagerServiceProxy::SetGetDelayTimeCallback()
{
    if (!handle_) {
        HILOG_ERROR("Extension Proxy is not load");
        return false;
    }
    using GetDelayTimeCallback = int64_t(*)();
    using SetCallback = void (*)(GetDelayTimeCallback cb);
    SetCallback setCallback = (SetCallback)GetFunc("SetGetDelayTimeCallback");
    if (!setCallback) {
        HILOG_ERROR("setCallback is null");
        return false;
    }
    setCallback(GetDelayTime);
    return true;
}

bool ExtendManagerServiceProxy::SetGetMagnificationStateCallback()
{
    if (!handle_) {
        HILOG_ERROR("Extension Proxy is not load");
        return false;
    }
    using GetMagnificationStateCallback = bool(*)();
    using SetCallback = void (*)(GetMagnificationStateCallback cb);
    SetCallback setCallback = (SetCallback)GetFunc("SetGetMagnificationStateCallback");
    if (!setCallback) {
        HILOG_ERROR("setCallback is null");
        return false;
    }
    setCallback(GetMagnificationEnabledState);
    return true;
}

static bool FindFocusedElement(AccessibilityElementInfo &elementInfo, uint32_t timeout, uint64_t displayId)
{
    int userId = Singleton<AccessibleAbilityManagerService>::GetInstance().GetUserIdByDisplayId(displayId);
    return Singleton<AccessibleAbilityManagerService>::GetInstance().FindFocusedElement(elementInfo, timeout, userId);
}

bool ExtendManagerServiceProxy::SetFindFocusedElementCallback()
{
    if (!handle_) {
        HILOG_ERROR("Extension Proxy is not load");
        return false;
    }
    using FindFocusedElementCallback =
        bool (*)(AccessibilityElementInfo &elementInfo, uint32_t timeout, uint64_t displayId);
    using SetCallback = void (*)(FindFocusedElementCallback cb);
    SetCallback setCallback = (SetCallback)GetFunc("SetFindFocusedElementCallback");
    if (!setCallback) {
        HILOG_ERROR("setCallback is null");
        return false;
    }
    setCallback(FindFocusedElement);
    return true;
}

static bool ExecuteActionOnAccessibilityFocused(const ActionType &action, uint64_t displayId)
{
    int userId = Singleton<AccessibleAbilityManagerService>::GetInstance().GetUserIdByDisplayId(displayId);
    return Singleton<AccessibleAbilityManagerService>::GetInstance().ExecuteActionOnAccessibilityFocused(
        action, userId);
}

bool ExtendManagerServiceProxy::SetExecuteActionOnAccessibilityFocusedCallback()
{
    if (!handle_) {
        HILOG_ERROR("Extension Proxy is not load");
        return false;
    }
    using ExecuteActionOnAccessibilityFocusedCallback = bool (*)(const ActionType &action, uint64_t displayId);
    using SetCallback = void (*)(ExecuteActionOnAccessibilityFocusedCallback cb);
    SetCallback setCallback = (SetCallback)GetFunc("SetExecuteActionOnAccessibilityFocusedCallback");
    if (!setCallback) {
        HILOG_ERROR("setCallback is null");
        return false;
    }
    setCallback(ExecuteActionOnAccessibilityFocused);
    return true;
}

static void GetFocusedWindowId(int32_t &focusedWindowId, uint64_t displayId)
{
    int userId = Singleton<AccessibleAbilityManagerService>::GetInstance().GetUserIdByDisplayId(displayId);
    Singleton<AccessibleAbilityManagerService>::GetInstance().InnerGetFocusedWindowId(focusedWindowId, userId);
}

bool ExtendManagerServiceProxy::SetGetFocusedWindowIdCallback()
{
    if (!handle_) {
        HILOG_ERROR("Extension Proxy is not load");
        return false;
    }
    using GetFocusedWindowIdCallback = void (*)(int32_t &focusedWindowId, uint64_t displayId);
    using SetCallback = void (*)(GetFocusedWindowIdCallback cb);
    SetCallback setCallback = (SetCallback)GetFunc("SetGetFocusedWindowIdCallback");
    if (!setCallback) {
        HILOG_ERROR("setCallback is null");
        return false;
    }
    setCallback(GetFocusedWindowId);
    return true;
}

static void GetAccessibilityFocusedWindowId(int32_t &focusedWindowId, uint64_t displayId)
{
    int userId = Singleton<AccessibleAbilityManagerService>::GetInstance().GetUserIdByDisplayId(displayId);
    Singleton<AccessibleAbilityManagerService>::GetInstance().GetAccessibilityFocusedWindowId(focusedWindowId, userId);
}

bool ExtendManagerServiceProxy::SetGetAccessibilityFocusedWindowIdCallback()
{
    if (!handle_) {
        HILOG_ERROR("Extension Proxy is not load");
        return false;
    }
    using GetAccessibilityFocusedWindowIdCallback = void (*)(int32_t &activeWindowId, uint64_t displayId);
    using SetCallback = void (*)(GetAccessibilityFocusedWindowIdCallback cb);
    SetCallback setCallback = (SetCallback)GetFunc("SetGetAccessibilityFocusedWindowIdCallback");
    if (!setCallback) {
        HILOG_ERROR("setCallback is null");
        return false;
    }
    setCallback(GetAccessibilityFocusedWindowId);
    return true;
}

static bool GetAccessibilityWindow(int32_t windowId, AccessibilityWindowInfo &window, uint64_t displayId)
{
    int userId = Singleton<AccessibleAbilityManagerService>::GetInstance().GetUserIdByDisplayId(displayId);
    return Singleton<AccessibleAbilityManagerService>::GetInstance().InnerGetAccessibilityWindow(
        windowId, window, userId);
}

bool ExtendManagerServiceProxy::SetGetAccessibilityWindowCallback()
{
    if (!handle_) {
        HILOG_ERROR("Extension Proxy is not load");
        return false;
    }
    using GetAccessibilityWindowCallback =
        bool (*)(int32_t windowId, AccessibilityWindowInfo &window, uint64_t displayId);
    using SetCallback = void (*)(GetAccessibilityWindowCallback cb);
    SetCallback setCallback = (SetCallback)GetFunc("SetGetAccessibilityWindowCallback");
    if (!setCallback) {
        HILOG_ERROR("setCallback is null");
        return false;
    }
    setCallback(GetAccessibilityWindow);
    return true;
}

static void SendPointerEventForHover(const std::shared_ptr<MMI::PointerEvent> &pointerEvent, uint64_t displayId)
{
    int userId = Singleton<AccessibleAbilityManagerService>::GetInstance().GetUserIdByDisplayId(displayId);
    sptr<AccessibilityAccountData> accountData =
        Singleton<AccessibleAbilityManagerService>::GetInstance().GetAccountData(userId);
    if (accountData) {
        accountData->GetWindowManager().SendPointerEventForHover(pointerEvent);
    }
}

bool ExtendManagerServiceProxy::SetSendPointerEventForHoverCallback()
{
    if (!handle_) {
        HILOG_ERROR("Extension Proxy is not load");
        return false;
    }
    using SendPointerEventForHoverCallback =
        void (*)(const std::shared_ptr<MMI::PointerEvent> &pointerEvent, uint64_t displayId);
    using SetCallback = void (*)(SendPointerEventForHoverCallback cb);
    SetCallback setCallback = (SetCallback)GetFunc("SetSendPointerEventForHoverCallback");
    if (!setCallback) {
        HILOG_ERROR("setCallback is null");
        return false;
    }
    setCallback(SendPointerEventForHover);
    return true;
}

static bool CheckDisplayId(uint64_t displayId)
{
    int userId = Singleton<AccessibleAbilityManagerService>::GetInstance().GetUserIdByDisplayId(displayId);
    sptr<AccessibilityAccountData> accountData =
        Singleton<AccessibleAbilityManagerService>::GetInstance().GetAccountData(userId);
    if (accountData) {
        return accountData != 0;
    }
    return false;
}
 
bool ExtendManagerServiceProxy::SetCheckDisplayIdCallback()
{
    if (!handle_) {
        HILOG_ERROR("Extension Proxy is not load");
        return false;
    }
    using CheckDisplayIdCallback = bool (*)(uint64_t displayId);
    using SetCallback = void (*)(CheckDisplayIdCallback cb);
    SetCallback setCallback = (SetCallback)GetFunc("SetCheckDisplayIdCallback");
    if (!setCallback) {
        HILOG_ERROR("setCallback is null");
        return false;
    }
    setCallback(CheckDisplayId);
    return true;
}

static bool NotifyZoomGesutureConflictDialog()
{
    std::shared_ptr<AccessibilityShortkeyDialog> shortkeyDialog = std::make_shared<AccessibilityShortkeyDialog>();
    if (shortkeyDialog) {
        if (shortkeyDialog->ConnectDialog(ShortKeyDialogType::ZOOM_GESTURE_CONFLICT)) {
            sptr<AccessibilityAccountData> accountData =
                Singleton<AccessibleAbilityManagerService>::GetInstance().GetCurrentAccountData();
            if (accountData && accountData->GetConfig() && accountData->GetConfig()->GetDbHandle()) {
                accountData->GetConfig()->GetDbHandle()->PutBoolValue(ZOOM_GESTURE_CONFLICT_DIALOG_OPEN, true);
            } else {
                HILOG_ERROR("accountData, config or dbHandle is nullptr");
            }
            return true;
        }
    }
    return false;
}

bool ExtendManagerServiceProxy::SetNotifyZoomGesutureConflictDialogCallback()
{
    if (!handle_) {
        HILOG_ERROR("Extension Proxy is not load");
        return false;
    }
    using NotifyZoomGesutureConflictDialogCallback = bool (*)();
    using SetCallback = void (*)(NotifyZoomGesutureConflictDialogCallback cb);
    SetCallback setCallback = (SetCallback)GetFunc("SetNotifyZoomGesutureConflictDialogCallback");
    if (!setCallback) {
        HILOG_ERROR("setCallback is null");
        return false;
    }
    setCallback(NotifyZoomGesutureConflictDialog);
    return true;
}

static bool GetNotifyZoomGestureConflict()
{
    HILOG_DEBUG();
    sptr<AccessibilityAccountData> accountData =
        Singleton<AccessibleAbilityManagerService>::GetInstance().GetCurrentAccountData();
    if (!accountData) {
        HILOG_ERROR("GetCurrentAccountData failed");
        return false;
    }
    if (!accountData->GetConfig()) {
        HILOG_ERROR("GetConfig failed");
        return false;
    }
    if (!accountData->GetConfig()->GetDbHandle()) {
        HILOG_ERROR("GetDbHandle failed");
        return false;
    }
    return accountData->GetConfig()->GetDbHandle()->GetBoolValue(ZOOM_GESTURE_CONFLICT_DIALOG_OPEN, false);
}

bool ExtendManagerServiceProxy::SetGetNotifyZoomGestureConflictCallback()
{
    if (!handle_) {
        HILOG_ERROR("Extension Proxy is not load");
        return false;
    }
    using GetNotifyZoomGestureConflictCallback = bool (*)();
    using SetCallback = void (*)(GetNotifyZoomGestureConflictCallback cb);
    SetCallback setCallback = (SetCallback)GetFunc("SetGetNotifyZoomGestureConflictCallback");
    if (!setCallback) {
        HILOG_ERROR("setCallback is null");
        return false;
    }
    setCallback(GetNotifyZoomGestureConflict);
    return true;
}

void *ExtendManagerServiceProxy::GetFunc(const std::string &funcName)
{
    HILOG_DEBUG("Get func start, %{public}s", funcName.c_str());
    void *func = dlsym(handle_, funcName.c_str());
    if (!func) {
        char *error = dlerror();
        if (error) {
            HILOG_ERROR(" %{public}s", error);
        } else {
            HILOG_ERROR("GetFunc %{public}s failed", funcName.c_str());
        }
    }

    HILOG_DEBUG("Get func end, %{public}s", funcName.c_str());
    return func;
}

bool ExtendManagerServiceProxy::SetSendAccessibilityEventToAACallback()
{
    if (!handle_) {
        HILOG_ERROR("Extension Proxy is not load");
        return false;
    }
    using SendAccessibilityEventToAACallback = void (*)(EventType eventType, GestureType gestureId, uint64_t displayId);
    using SetCallback = void (*)(SendAccessibilityEventToAACallback cb);
    SetCallback setCallback = (SetCallback)GetFunc("SetSendAccessibilityEventToAACallback");
    if (!setCallback) {
        HILOG_ERROR("setCallback is null");
        return false;
    }
    setCallback(SendAccessibilityEventToAA);
    return true;
}

bool ExtendManagerServiceProxy::SetSendTouchGuideGestureToAACallback()
{
    if (!handle_) {
        HILOG_ERROR("Extension Proxy is not load");
        return false;
    }
    using SendTouchGuideGestureToAACallback = void (*)(uint64_t displayId, const std::string gestureType);
    using SetCallback = void (*)(SendTouchGuideGestureToAACallback cb);
    SetCallback setCallback = (SetCallback)GetFunc("SetSendTouchGuideGestureToAACallback");
    if (!setCallback) {
        HILOG_ERROR("setCallback is null");
        return false;
    }
    setCallback(SendTouchGuideGestureToAA);
    return true;
}

bool ExtendManagerServiceProxy::SetDispatchKeyEventCallback()
{
    if (!handle_) {
        HILOG_ERROR("Extension Proxy is not load");
        return false;
    }
    using DispatchKeyEventCallback =  std::vector<int32_t> (*) (MMI::KeyEvent &event, uint32_t sequenceNum);
    using SetDispatchKeyEventCallback = void (*)(DispatchKeyEventCallback cb);
    SetDispatchKeyEventCallback setDispatchKeyEventCallback = (
        SetDispatchKeyEventCallback)GetFunc("SetDispatchKeyEventCallback");
    if (!setDispatchKeyEventCallback) {
        HILOG_ERROR("setDispatchKeyEventCallback is null");
        return false;
    }
    setDispatchKeyEventCallback(DispatchKeyEvent);
    return true;
}

RetError ExtendManagerServiceProxy::InjectEvents(const std::shared_ptr<AccessibilityGestureInjectPath>& gesturePath)
{
    using InjectEvents = RetError(*)(const std::shared_ptr<AccessibilityGestureInjectPath>& gesturePath);
    static InjectEvents func;
    // fast path: already loaded
    {
        std::shared_lock<ffrt::shared_mutex> rLock(rwLock_);
        if (func && readyFunc_.find(ExtMethod::INJECT_EVENTS) != readyFunc_.end()) {
            return func(gesturePath);
        }
    }
    // slow path: load and call
    {
        std::unique_lock<ffrt::shared_mutex> wLock(rwLock_);
        if (!handle_) {
            HILOG_ERROR("handle is null");
            return RET_ERR_NULLPTR;
        }
        if (!func || readyFunc_.find(ExtMethod::INJECT_EVENTS) == readyFunc_.end()) {
            func = (InjectEvents)GetFunc("InjectEvents");
            if (!func) {
                HILOG_ERROR("get InjectEvents func failed");
                return RET_ERR_NULLPTR;
            }
            readyFunc_.insert(ExtMethod::INJECT_EVENTS);
        }
        return func(gesturePath);
    }
}

void ExtendManagerServiceProxy::SetServiceOnKeyEventResult(int32_t connectionId, bool isHandled, uint32_t sequenceNum)
{
    using SetServiceOnKeyEventResult = void(*)(int32_t connectionId, bool isHandled, uint32_t sequenceNum);
    static SetServiceOnKeyEventResult func;
    {
        std::shared_lock<ffrt::shared_mutex> rLock(rwLock_);
        if (func && readyFunc_.find(ExtMethod::SET_SERVICE_ON_KEY_EVENT_RESULT) != readyFunc_.end()) {
            func(connectionId, isHandled, sequenceNum);
            return;
        }
    }
    {
        std::unique_lock<ffrt::shared_mutex> wLock(rwLock_);
        if (!handle_) {
            HILOG_ERROR("handle is null");
            return;
        }
        if (!func || readyFunc_.find(ExtMethod::SET_SERVICE_ON_KEY_EVENT_RESULT) == readyFunc_.end()) {
            func = (SetServiceOnKeyEventResult)GetFunc("SetServiceOnKeyEventResult");
            if (!func) {
                HILOG_ERROR("get SetServiceOnKeyEventResult func failed");
                return;
            }
            readyFunc_.insert(ExtMethod::SET_SERVICE_ON_KEY_EVENT_RESULT);
        }
        func(connectionId, isHandled, sequenceNum);
    }
}

RetError ExtendManagerServiceProxy::SetMouseAutoClick(int32_t time)
{
    using SetMouseAutoClick = RetError(*)(int32_t time);
    static SetMouseAutoClick func;
    {
        std::shared_lock<ffrt::shared_mutex> rLock(rwLock_);
        if (func && readyFunc_.find(ExtMethod::SET_MOUSE_AUTO_CLICK) != readyFunc_.end()) {
            return func(time);
        }
    }
    {
        std::unique_lock<ffrt::shared_mutex> wLock(rwLock_);
        if (!handle_) {
            HILOG_ERROR("handle is null");
            return RET_ERR_NULLPTR;
        }
        if (!func || readyFunc_.find(ExtMethod::SET_MOUSE_AUTO_CLICK) == readyFunc_.end()) {
            func = (SetMouseAutoClick)GetFunc("SetMouseAutoClick");
            if (!func) {
                HILOG_ERROR("get SetMouseAutoClick func failed");
                return RET_ERR_NULLPTR;
            }
            readyFunc_.insert(ExtMethod::SET_MOUSE_AUTO_CLICK);
        }
        return func(time);
    }
}

RetError ExtendManagerServiceProxy::SetClickConfig(AccessibilityConfig::IGNORE_REPEAT_CLICK_TIME clickTime, bool state,
        AccessibilityConfig::CLICK_RESPONSE_TIME responseTime)
{
    using SetClickConfig = RetError(*)(AccessibilityConfig::IGNORE_REPEAT_CLICK_TIME clickTime, bool state,
        AccessibilityConfig::CLICK_RESPONSE_TIME responseTime);
    static SetClickConfig func;
    {
        std::shared_lock<ffrt::shared_mutex> rLock(rwLock_);
        if (func && readyFunc_.find(ExtMethod::SET_CLICK_CONFIG) != readyFunc_.end()) {
            return func(clickTime, state, responseTime);
        }
    }
    {
        std::unique_lock<ffrt::shared_mutex> wLock(rwLock_);
        if (!handle_) {
            HILOG_ERROR("handle is null");
            return RET_ERR_NULLPTR;
        }
        if (!func || readyFunc_.find(ExtMethod::SET_CLICK_CONFIG) == readyFunc_.end()) {
            func = (SetClickConfig)GetFunc("SetClickConfig");
            if (!func) {
                HILOG_ERROR("get SetClickConfig func failed");
                return RET_ERR_NULLPTR;
            }
            readyFunc_.insert(ExtMethod::SET_CLICK_CONFIG);
        }
        return func(clickTime, state, responseTime);
    }
}

void ExtendManagerServiceProxy::SetMagnificationMode(uint32_t mode)
{
    using SetMagnificationMode = void(*)(uint32_t mode);
    static SetMagnificationMode func;
    {
        std::shared_lock<ffrt::shared_mutex> rLock(rwLock_);
        if (func && readyFunc_.find(ExtMethod::SET_MAGNIFICATION_MODE) != readyFunc_.end()) {
            func(mode);
            return;
        }
    }
    {
        std::unique_lock<ffrt::shared_mutex> wLock(rwLock_);
        if (!handle_) {
            HILOG_ERROR("handle is null");
            return;
        }
        if (!func || readyFunc_.find(ExtMethod::SET_MAGNIFICATION_MODE) == readyFunc_.end()) {
            func = (SetMagnificationMode)GetFunc("SetMagnificationMode");
            if (!func) {
                HILOG_ERROR("get SetMagnificationMode func failed");
                return;
            }
            readyFunc_.insert(ExtMethod::SET_MAGNIFICATION_MODE);
        }
        func(mode);
    }
}

void ExtendManagerServiceProxy::SetMagnificationType(uint32_t type)
{
    using SetMagnificationType = void(*)(uint32_t type);
    static SetMagnificationType func;
    {
        std::shared_lock<ffrt::shared_mutex> rLock(rwLock_);
        if (func && readyFunc_.find(ExtMethod::SET_MAGNIFICATION_TYPE) != readyFunc_.end()) {
            func(type);
            return;
        }
    }
    {
        std::unique_lock<ffrt::shared_mutex> wLock(rwLock_);
        if (!handle_) {
            HILOG_ERROR("handle is null");
            return;
        }
        if (!func || readyFunc_.find(ExtMethod::SET_MAGNIFICATION_TYPE) == readyFunc_.end()) {
            func = (SetMagnificationType)GetFunc("SetMagnificationType");
            if (!func) {
                HILOG_ERROR("get SetMagnificationType func failed");
                return;
            }
            readyFunc_.insert(ExtMethod::SET_MAGNIFICATION_TYPE);
        }
        func(type);
    }
}

void ExtendManagerServiceProxy::SetMagnificationScale(float scale)
{
    using SetMagnificationScale = void(*)(float scale);
    static SetMagnificationScale func;
    {
        std::shared_lock<ffrt::shared_mutex> rLock(rwLock_);
        if (func && readyFunc_.find(ExtMethod::SET_MAGNIFICATION_SCALE) != readyFunc_.end()) {
            func(scale);
            return;
        }
    }
    {
        std::unique_lock<ffrt::shared_mutex> wLock(rwLock_);
        if (!handle_) {
            HILOG_ERROR("handle is null");
            return;
        }
        if (!func || readyFunc_.find(ExtMethod::SET_MAGNIFICATION_SCALE) == readyFunc_.end()) {
            func = (SetMagnificationScale)GetFunc("SetMagnificationScale");
            if (!func) {
                HILOG_ERROR("get SetMagnificationScale func failed");
                return;
            }
            readyFunc_.insert(ExtMethod::SET_MAGNIFICATION_SCALE);
        }
        func(scale);
    }
}

void ExtendManagerServiceProxy::UpdateInputFilter(uint32_t flag)
{
    using UpdateInputFilter = void(*)(uint32_t flag);
    static UpdateInputFilter func;
    {
        std::shared_lock<ffrt::shared_mutex> rLock(rwLock_);
        if (func && readyFunc_.find(ExtMethod::UPDATE_INPUT_FILTER) != readyFunc_.end()) {
            func(flag);
            return;
        }
    }
    {
        std::unique_lock<ffrt::shared_mutex> wLock(rwLock_);
        if (!handle_) {
            HILOG_ERROR("handle is null");
            return;
        }
        if (!func || readyFunc_.find(ExtMethod::UPDATE_INPUT_FILTER) == readyFunc_.end()) {
            func = (UpdateInputFilter)GetFunc("UpdateInputFilter");
            if (!func) {
                HILOG_ERROR("get UpdateInputFilter func failed");
                return;
            }
            readyFunc_.insert(ExtMethod::UPDATE_INPUT_FILTER);
        }
        func(flag);
    }
}

RetError ExtendManagerServiceProxy::SetCurtainScreenUsingStatus(bool isEnable)
{
    using SetCurtainScreenUsingStatus = RetError(*)(bool isEnable);
    static SetCurtainScreenUsingStatus func;
    {
        std::shared_lock<ffrt::shared_mutex> rLock(rwLock_);
        if (func && readyFunc_.find(ExtMethod::SET_CURTAIN_SCREEN_USING_STATUS) != readyFunc_.end()) {
            return func(isEnable);
        }
    }
    {
        std::unique_lock<ffrt::shared_mutex> wLock(rwLock_);
        if (!handle_) {
            HILOG_ERROR("handle is null");
            return RET_ERR_NULLPTR;
        }
        if (!func || readyFunc_.find(ExtMethod::SET_CURTAIN_SCREEN_USING_STATUS) == readyFunc_.end()) {
            func = (SetCurtainScreenUsingStatus)GetFunc("SetCurtainScreenUsingStatus");
            if (!func) {
                HILOG_ERROR("get SetCurtainScreenUsingStatus func failed");
                return RET_ERR_NULLPTR;
            }
            readyFunc_.insert(ExtMethod::SET_CURTAIN_SCREEN_USING_STATUS);
        }
        return func(isEnable);
    }
}

uint64_t ExtendManagerServiceProxy::GetDefaultDisplayId()
{
    using GetDefaultDisplayId = uint64_t(*)();
    static GetDefaultDisplayId func;
    {
        std::shared_lock<ffrt::shared_mutex> rLock(rwLock_);
        if (func && readyFunc_.find(ExtMethod::GET_DEFAULT_DISPLAY_ID) != readyFunc_.end()) {
            return func();
        }
    }
    {
        std::unique_lock<ffrt::shared_mutex> wLock(rwLock_);
        if (!handle_) {
            HILOG_ERROR("handle is null");
            return 0;
        }
        if (!func || readyFunc_.find(ExtMethod::GET_DEFAULT_DISPLAY_ID) == readyFunc_.end()) {
            func = (GetDefaultDisplayId)GetFunc("GetDefaultDisplayId");
            if (!func) {
                HILOG_ERROR("get GetDefaultDisplayId func failed");
                return 0;
            }
            readyFunc_.insert(ExtMethod::GET_DEFAULT_DISPLAY_ID);
        }
        return func();
    }
}

int32_t ExtendManagerServiceProxy::PublishIgnoreRepeatClickReminder()
{
    using PublishIgnoreRepeatClickReminder = int32_t(*)();
    static PublishIgnoreRepeatClickReminder func;
    {
        std::shared_lock<ffrt::shared_mutex> rLock(rwLock_);
        if (func && readyFunc_.find(ExtMethod::PUBLISH_IGNORE_REPEAT_CLICK_REMINDER) != readyFunc_.end()) {
            return func();
        }
    }
    {
        std::unique_lock<ffrt::shared_mutex> wLock(rwLock_);
        if (!handle_) {
            HILOG_ERROR("handle is null");
            return RET_ERR_NULLPTR;
        }
        if (!func || readyFunc_.find(ExtMethod::PUBLISH_IGNORE_REPEAT_CLICK_REMINDER) == readyFunc_.end()) {
            func = (PublishIgnoreRepeatClickReminder)GetFunc("PublishIgnoreRepeatClickReminder");
            if (!func) {
                HILOG_ERROR("get PublishIgnoreRepeatClickReminder func failed");
                return RET_ERR_NULLPTR;
            }
            readyFunc_.insert(ExtMethod::PUBLISH_IGNORE_REPEAT_CLICK_REMINDER);
        }
        return func();
    }
}

void ExtendManagerServiceProxy::CancelNotification()
{
    using CancelNotification = void(*)();
    static CancelNotification func;
    {
        std::shared_lock<ffrt::shared_mutex> rLock(rwLock_);
        if (func && readyFunc_.find(ExtMethod::CANCEl_NOTIFICATION) != readyFunc_.end()) {
            func();
            return;
        }
    }
    {
        std::unique_lock<ffrt::shared_mutex> wLock(rwLock_);
        if (!handle_) {
            HILOG_ERROR("handle is null");
            return;
        }
        if (!func || readyFunc_.find(ExtMethod::CANCEl_NOTIFICATION) == readyFunc_.end()) {
            func = (CancelNotification)GetFunc("CancelNotification");
            if (!func) {
                HILOG_ERROR("get CancelNotification func failed");
                return;
            }
            readyFunc_.insert(ExtMethod::CANCEl_NOTIFICATION);
        }
        func();
    }
}

int32_t ExtendManagerServiceProxy::RegisterTimers(uint64_t beginTime)
{
    using RegisterTimers = int32_t(*)(uint64_t beginTime);
    static RegisterTimers func;
    {
        std::shared_lock<ffrt::shared_mutex> rLock(rwLock_);
        if (func && readyFunc_.find(ExtMethod::REGISTER_TIMERS) != readyFunc_.end()) {
            return func(beginTime);
        }
    }
    {
        std::unique_lock<ffrt::shared_mutex> wLock(rwLock_);
        if (!handle_) {
            HILOG_ERROR("handle is null");
            return RET_ERR_NULLPTR;
        }
        if (!func || readyFunc_.find(ExtMethod::REGISTER_TIMERS) == readyFunc_.end()) {
            func = (RegisterTimers)GetFunc("RegisterTimers");
            if (!func) {
                HILOG_ERROR("get RegisterTimers func failed");
                return RET_ERR_NULLPTR;
            }
            readyFunc_.insert(ExtMethod::REGISTER_TIMERS);
        }
        return func(beginTime);
    }
}

void ExtendManagerServiceProxy::DestroyTimers()
{
    using DestroyTimers = void(*)();
    static DestroyTimers func;
    {
        std::shared_lock<ffrt::shared_mutex> rLock(rwLock_);
        if (func && readyFunc_.find(ExtMethod::DESTORY_TIMERS) != readyFunc_.end()) {
            func();
            return;
        }
    }
    {
        std::unique_lock<ffrt::shared_mutex> wLock(rwLock_);
        if (!handle_) {
            HILOG_ERROR("handle is null");
            return;
        }
        if (!func || readyFunc_.find(ExtMethod::DESTORY_TIMERS) == readyFunc_.end()) {
            func = (DestroyTimers)GetFunc("DestroyTimers");
            if (!func) {
                HILOG_ERROR("get DestroyTimers func failed");
                return;
            }
            readyFunc_.insert(ExtMethod::DESTORY_TIMERS);
        }
        func();
    }
}

int64_t ExtendManagerServiceProxy::GetWallTimeMs()
{
    using GetWallTimeMs = int64_t(*)();
    static GetWallTimeMs func;
    {
        std::shared_lock<ffrt::shared_mutex> rLock(rwLock_);
        if (func && readyFunc_.find(ExtMethod::GET_WALL_TIME_MS) != readyFunc_.end()) {
            return func();
        }
    }
    {
        std::unique_lock<ffrt::shared_mutex> wLock(rwLock_);
        if (!handle_) {
            HILOG_ERROR("handle is null");
            return 0;
        }
        if (!func || readyFunc_.find(ExtMethod::GET_WALL_TIME_MS) == readyFunc_.end()) {
            func = (GetWallTimeMs)GetFunc("GetWallTimeMs");
            if (!func) {
                HILOG_ERROR("get GetWallTimeMs func failed");
                return 0;
            }
            readyFunc_.insert(ExtMethod::GET_WALL_TIME_MS);
        }
        return func();
    }
}

int32_t ExtendManagerServiceProxy::PublishTransitionAnimationsReminder()
{
    using PublishTransitionAnimationsReminder = int32_t(*)();
    static PublishTransitionAnimationsReminder func;
    {
        std::shared_lock<ffrt::shared_mutex> rLock(rwLock_);
        if (func && readyFunc_.find(ExtMethod::PUBLISH_TRANSITION_ANIMATIONS_REMINDER) != readyFunc_.end()) {
            return func();
        }
    }
    {
        std::unique_lock<ffrt::shared_mutex> wLock(rwLock_);
        if (!handle_) {
            HILOG_ERROR("handle is null");
            return 0;
        }
        if (!func || readyFunc_.find(ExtMethod::PUBLISH_TRANSITION_ANIMATIONS_REMINDER) == readyFunc_.end()) {
            func = (PublishTransitionAnimationsReminder)GetFunc("PublishTransitionAnimationsReminder");
            if (!func) {
                HILOG_ERROR("get PublishTransitionAnimationsReminder func failed");
                return 0;
            }
            readyFunc_.insert(ExtMethod::PUBLISH_TRANSITION_ANIMATIONS_REMINDER);
        }
        return func();
    }
}

void ExtendManagerServiceProxy::TransitionAnimationsCancelNotification()
{
    using TransitionAnimationsCancelNotification = void(*)();
    static TransitionAnimationsCancelNotification func;
    {
        std::shared_lock<ffrt::shared_mutex> rLock(rwLock_);
        if (func && readyFunc_.find(ExtMethod::TRANSITION_ANIMATIONS_CANCEL_NOTIFICATION) != readyFunc_.end()) {
            func();
            return;
        }
    }
    {
        std::unique_lock<ffrt::shared_mutex> wLock(rwLock_);
        if (!handle_) {
            HILOG_ERROR("handle is null");
            return;
        }
        if (!func || readyFunc_.find(ExtMethod::TRANSITION_ANIMATIONS_CANCEL_NOTIFICATION) == readyFunc_.end()) {
            func = (TransitionAnimationsCancelNotification)GetFunc("TransitionAnimationsCancelNotification");
            if (!func) {
                HILOG_ERROR("get TransitionAnimationsCancelNotification func failed");
                return;
            }
            readyFunc_.insert(ExtMethod::TRANSITION_ANIMATIONS_CANCEL_NOTIFICATION);
        }
        func();
    }
}

int32_t ExtendManagerServiceProxy::TransitionAnimationsRegisterTimers(uint64_t beginTime)
{
    using TransitionAnimationsRegisterTimers = int32_t(*)(uint64_t beginTime);
    static TransitionAnimationsRegisterTimers func;
    {
        std::shared_lock<ffrt::shared_mutex> rLock(rwLock_);
        if (func && readyFunc_.find(ExtMethod::TRANSITION_ANIMATIONS_REGISTER_TIMERS) != readyFunc_.end()) {
            return func(beginTime);
        }
    }
    {
        std::unique_lock<ffrt::shared_mutex> wLock(rwLock_);
        if (!handle_) {
            HILOG_ERROR("handle is null");
            return 0;
        }
        if (!func || readyFunc_.find(ExtMethod::TRANSITION_ANIMATIONS_REGISTER_TIMERS) == readyFunc_.end()) {
            func = (TransitionAnimationsRegisterTimers)GetFunc("TransitionAnimationsRegisterTimers");
            if (!func) {
                HILOG_ERROR("get TransitionAnimationsRegisterTimers func failed");
                return 0;
            }
            readyFunc_.insert(ExtMethod::TRANSITION_ANIMATIONS_REGISTER_TIMERS);
        }
        return func(beginTime);
    }
}

void ExtendManagerServiceProxy::TransitionAnimationsDestroyTimers()
{
    using TransitionAnimationsDestroyTimers = void(*)();
    static TransitionAnimationsDestroyTimers func;
    {
        std::shared_lock<ffrt::shared_mutex> rLock(rwLock_);
        if (func && readyFunc_.find(ExtMethod::TRANSITION_ANIMATIONS_DESTROY_TIMERS) != readyFunc_.end()) {
            func();
            return;
        }
    }
    {
        std::unique_lock<ffrt::shared_mutex> wLock(rwLock_);
        if (!handle_) {
            HILOG_ERROR("handle is null");
            return;
        }
        if (!func || readyFunc_.find(ExtMethod::TRANSITION_ANIMATIONS_DESTROY_TIMERS) == readyFunc_.end()) {
            func = (TransitionAnimationsDestroyTimers)GetFunc("TransitionAnimationsDestroyTimers");
            if (!func) {
                HILOG_ERROR("get TransitionAnimationsDestroyTimers func failed");
                return;
            }
            readyFunc_.insert(ExtMethod::TRANSITION_ANIMATIONS_DESTROY_TIMERS);
        }
        func();
    }
}

int32_t ExtendManagerServiceProxy::PublishZoomGestureReminder()
{
    using PublishZoomGestureReminder = int32_t(*)();
    static PublishZoomGestureReminder func;
    {
        std::shared_lock<ffrt::shared_mutex> rLock(rwLock_);
        if (func && readyFunc_.find(ExtMethod::PUBLISH_ZOOM_GESTURE_REMINDER) != readyFunc_.end()) {
            return func();
        }
    }
    {
        std::unique_lock<ffrt::shared_mutex> wLock(rwLock_);
        if (!handle_) {
            HILOG_ERROR("handle is null");
            return 0;
        }
        if (!func || readyFunc_.find(ExtMethod::PUBLISH_ZOOM_GESTURE_REMINDER) == readyFunc_.end()) {
            func = (PublishZoomGestureReminder)GetFunc("PublishZoomGestureReminder");
            if (!func) {
                HILOG_ERROR("get PublishZoomGestureReminder func failed");
                return 0;
            }
            readyFunc_.insert(ExtMethod::PUBLISH_ZOOM_GESTURE_REMINDER);
        }
        return func();
    }
}

void ExtendManagerServiceProxy::ZoomGestureCancelNotification()
{
    using ZoomGestureCancelNotification = void(*)();
    static ZoomGestureCancelNotification func;
    {
        std::shared_lock<ffrt::shared_mutex> rLock(rwLock_);
        if (func && readyFunc_.find(ExtMethod::ZOOM_GESTURE_CANCEL_NOTIFICATION) != readyFunc_.end()) {
            func();
            return;
        }
    }
    {
        std::unique_lock<ffrt::shared_mutex> wLock(rwLock_);
        if (!handle_) {
            HILOG_ERROR("handle is null");
            return;
        }
        if (!func || readyFunc_.find(ExtMethod::ZOOM_GESTURE_CANCEL_NOTIFICATION) == readyFunc_.end()) {
            func = (ZoomGestureCancelNotification)GetFunc("ZoomGestureCancelNotification");
            if (!func) {
                HILOG_ERROR("get ZoomGestureCancelNotification func failed");
                return;
            }
            readyFunc_.insert(ExtMethod::ZOOM_GESTURE_CANCEL_NOTIFICATION);
        }
        func();
    }
}

int32_t ExtendManagerServiceProxy::ZoomGestureRegisterTimers(uint64_t beginTime)
{
    using ZoomGestureRegisterTimers = int32_t(*)(uint64_t beginTime);
    static ZoomGestureRegisterTimers func;
    {
        std::shared_lock<ffrt::shared_mutex> rLock(rwLock_);
        if (func && readyFunc_.find(ExtMethod::ZOOM_GESTURE_REGISTER_TIMERS) != readyFunc_.end()) {
            return func(beginTime);
        }
    }
    {
        std::unique_lock<ffrt::shared_mutex> wLock(rwLock_);
        if (!handle_) {
            HILOG_ERROR("handle is null");
            return 0;
        }
        if (!func || readyFunc_.find(ExtMethod::ZOOM_GESTURE_REGISTER_TIMERS) == readyFunc_.end()) {
            func = (ZoomGestureRegisterTimers)GetFunc("ZoomGestureRegisterTimers");
            if (!func) {
                HILOG_ERROR("get ZoomGestureRegisterTimers func failed");
                return 0;
            }
            readyFunc_.insert(ExtMethod::ZOOM_GESTURE_REGISTER_TIMERS);
        }
        return func(beginTime);
    }
}

void ExtendManagerServiceProxy::ZoomGestureDestroyTimers()
{
    using ZoomGestureDestroyTimers = void(*)();
    static ZoomGestureDestroyTimers func;
    {
        std::shared_lock<ffrt::shared_mutex> rLock(rwLock_);
        if (func && readyFunc_.find(ExtMethod::ZOOM_GESTURE_DESTROY_TIMERS) != readyFunc_.end()) {
            func();
            return;
        }
    }
    {
        std::unique_lock<ffrt::shared_mutex> wLock(rwLock_);
        if (!handle_) {
            HILOG_ERROR("handle is null");
            return;
        }
        if (!func || readyFunc_.find(ExtMethod::ZOOM_GESTURE_DESTROY_TIMERS) == readyFunc_.end()) {
            func = (ZoomGestureDestroyTimers)GetFunc("ZoomGestureDestroyTimers");
            if (!func) {
                HILOG_ERROR("get ZoomGestureDestroyTimers func failed");
                return;
            }
            readyFunc_.insert(ExtMethod::ZOOM_GESTURE_DESTROY_TIMERS);
        }
        func();
    }
}

void ExtendManagerServiceProxy::SoundRecognitionRemoveNotification()
{
    using SoundRecognitionRemoveNotification = void(*)();
    static SoundRecognitionRemoveNotification func;
    {
        std::shared_lock<ffrt::shared_mutex> rLock(rwLock_);
        if (func && readyFunc_.find(ExtMethod::SOUND_RECOGNITION_REMOVE_NOTIFICATION) != readyFunc_.end()) {
            func();
            return;
        }
    }
    {
        std::unique_lock<ffrt::shared_mutex> wLock(rwLock_);
        if (!handle_) {
            HILOG_ERROR("handle is null");
            return;
        }
        if (!func || readyFunc_.find(ExtMethod::SOUND_RECOGNITION_REMOVE_NOTIFICATION) == readyFunc_.end()) {
            func = (SoundRecognitionRemoveNotification)GetFunc("SoundRecognitionRemoveNotification");
            if (!func) {
                HILOG_ERROR("get SoundRecognitionRemoveNotification func failed");
                return;
            }
            readyFunc_.insert(ExtMethod::SOUND_RECOGNITION_REMOVE_NOTIFICATION);
        }
        func();
    }
}

void ExtendManagerServiceProxy::OnScreenMagnificationTriggerMethodChanged(int32_t screenMagnificationTriggerMethod)
{
    using OnScreenMagnificationTriggerMethodChanged = void(*)(int32_t screenMagnificationTriggerMethod);
    static OnScreenMagnificationTriggerMethodChanged func;
    {
        std::shared_lock<ffrt::shared_mutex> rLock(rwLock_);
        if (func && readyFunc_.find(ExtMethod::ON_SCREEN_MAGNIFICATION_TRIGGER_METHOD_CHANGE) != readyFunc_.end()) {
            func(screenMagnificationTriggerMethod);
            return;
        }
    }
    {
        std::unique_lock<ffrt::shared_mutex> wLock(rwLock_);
        if (!handle_) {
            HILOG_ERROR("handle is null");
            return;
        }
        if (!func || readyFunc_.find(ExtMethod::ON_SCREEN_MAGNIFICATION_TRIGGER_METHOD_CHANGE) == readyFunc_.end()) {
            func = (OnScreenMagnificationTriggerMethodChanged)GetFunc("OnScreenMagnificationTriggerMethodChanged");
            if (!func) {
                HILOG_ERROR("get OnScreenMagnificationTriggerMethodChanged func failed");
                return;
            }
            readyFunc_.insert(ExtMethod::ON_SCREEN_MAGNIFICATION_TRIGGER_METHOD_CHANGE);
        }
        func(screenMagnificationTriggerMethod);
    }
}

void ExtendManagerServiceProxy::OnScreenMagnificationTypeChanged(uint32_t screenMagnificationType)
{
    using OnScreenMagnificationTypeChanged = void(*)(uint32_t screenMagnificationType);
    static OnScreenMagnificationTypeChanged func;
    {
        std::shared_lock<ffrt::shared_mutex> rLock(rwLock_);
        if (func && readyFunc_.find(ExtMethod::ON_SCREEN_MAGNIFICATION_TYPE_CHANGED) != readyFunc_.end()) {
            func(screenMagnificationType);
            return;
        }
    }
    {
        std::unique_lock<ffrt::shared_mutex> wLock(rwLock_);
        if (!handle_) {
            HILOG_ERROR("handle is null");
            return;
        }
        if (!func || readyFunc_.find(ExtMethod::ON_SCREEN_MAGNIFICATION_TYPE_CHANGED) == readyFunc_.end()) {
            func = (OnScreenMagnificationTypeChanged)GetFunc("OnScreenMagnificationTypeChanged");
            if (!func) {
                HILOG_ERROR("get OnScreenMagnificationTypeChanged func failed");
                return;
            }
            readyFunc_.insert(ExtMethod::ON_SCREEN_MAGNIFICATION_TYPE_CHANGED);
        }
        func(screenMagnificationType);
    }
}

void ExtendManagerServiceProxy::OnScreenMagnificationStateChanged()
{
    using OnScreenMagnificationStateChanged = void(*)();
    static OnScreenMagnificationStateChanged func;
    {
        std::shared_lock<ffrt::shared_mutex> rLock(rwLock_);
        if (func && readyFunc_.find(ExtMethod::ON_SCREEN_MAGNIFICATION_STATE_CHANGED) != readyFunc_.end()) {
            func();
            return;
        }
    }
    {
        std::unique_lock<ffrt::shared_mutex> wLock(rwLock_);
        if (!handle_) {
            HILOG_ERROR("handle is null");
            return;
        }
        if (!func || readyFunc_.find(ExtMethod::ON_SCREEN_MAGNIFICATION_STATE_CHANGED) == readyFunc_.end()) {
            func = (OnScreenMagnificationStateChanged)GetFunc("OnScreenMagnificationStateChanged");
            if (!func) {
                HILOG_ERROR("get OnScreenMagnificationStateChanged func failed");
                return;
            }
            readyFunc_.insert(ExtMethod::ON_SCREEN_MAGNIFICATION_STATE_CHANGED);
        }
        func();
    }
}

void ExtendManagerServiceProxy::UnregisterDisplayListener()
{
    using UnregisterDisplayListener = void(*)();
    static UnregisterDisplayListener func;
    {
        std::shared_lock<ffrt::shared_mutex> rLock(rwLock_);
        if (func && readyFunc_.find(ExtMethod::UNREGISTER_DISPLAY_LISTENER) != readyFunc_.end()) {
            func();
            return;
        }
    }
    {
        std::unique_lock<ffrt::shared_mutex> wLock(rwLock_);
        if (!handle_) {
            HILOG_ERROR("handle is null");
            return;
        }
        if (!func || readyFunc_.find(ExtMethod::UNREGISTER_DISPLAY_LISTENER) == readyFunc_.end()) {
            func = (UnregisterDisplayListener)GetFunc("UnregisterDisplayListener");
            if (!func) {
                HILOG_ERROR("UnregisterDisplayListener func failed");
                return;
            }
            readyFunc_.insert(ExtMethod::UNREGISTER_DISPLAY_LISTENER);
        }
        func();
    }
}

void ExtendManagerServiceProxy::GetClickPosition(int32_t &xPos, int32_t &yPos)
{
    using GetClickPosition = void(*)(int32_t &xPos, int32_t &yPos);
    static GetClickPosition func;
    {
        std::shared_lock<ffrt::shared_mutex> rLock(rwLock_);
        if (func && readyFunc_.find(ExtMethod::GET_CLICK_POSITION) != readyFunc_.end()) {
            func(xPos, yPos);
            return;
        }
    }
    {
        std::unique_lock<ffrt::shared_mutex> wLock(rwLock_);
        if (!handle_) {
            HILOG_ERROR("handle is null");
            return;
        }
        if (!func || readyFunc_.find(ExtMethod::GET_CLICK_POSITION) == readyFunc_.end()) {
            func = (GetClickPosition)GetFunc("GetClickPosition");
            if (!func) {
                HILOG_ERROR("GetClickPosition func failed");
                return;
            }
            readyFunc_.insert(ExtMethod::GET_CLICK_POSITION);
        }
        func(xPos, yPos);
    }
}

bool ExtendManagerServiceProxy::CheckExtProxyStatus()
{
    if (!handle_) {
        HILOG_ERROR("Extension Proxy is not load");
        return false;
    }
    return true;
}

bool ExtendManagerServiceProxy::IsMagnificationWindowActivate()
{
    using IsMagnificationWindowActivate = bool (*)();
    static IsMagnificationWindowActivate func = nullptr;
    {
        std::shared_lock<ffrt::shared_mutex> rLock(rwLock_);
        if (func && readyFunc_.find(ExtMethod::IS_MAGNIFICATION_WINDOW_ACTIVATE) != readyFunc_.end()) {
            return func();
        }
    }
    {
        std::unique_lock<ffrt::shared_mutex> wLock(rwLock_);
        if (!handle_) {
            HILOG_ERROR("handle is null");
            return false;
        }
        if (!func || readyFunc_.find(ExtMethod::IS_MAGNIFICATION_WINDOW_ACTIVATE) == readyFunc_.end()) {
            func = (IsMagnificationWindowActivate)GetFunc("IsMagnificationWindowActivate");
            if (!func) {
                HILOG_ERROR("IsMagnificationWindowActivate func failed");
                return false;
            }
            readyFunc_.insert(ExtMethod::IS_MAGNIFICATION_WINDOW_ACTIVATE);
        }
        return func();
    }
}

bool ExtendManagerServiceProxy::GetMagnificationState()
{
    using GetMagnificationStateFunc = bool (*)();
    static GetMagnificationStateFunc func = nullptr;
    {
        std::shared_lock<ffrt::shared_mutex> rLock(rwLock_);
        if (func && readyFunc_.find(ExtMethod::GET_MAGNIFICATION_STATE) != readyFunc_.end()) {
            return func();
        }
    }
    {
        std::unique_lock<ffrt::shared_mutex> wLock(rwLock_);
        if (!handle_) {
            HILOG_ERROR("handle is null");
            return false;
        }
        if (!func || readyFunc_.find(ExtMethod::GET_MAGNIFICATION_STATE) == readyFunc_.end()) {
            func = (GetMagnificationStateFunc)GetFunc("GetMagnificationState");
            if (!func) {
                HILOG_ERROR("GetMagnificationState func failed");
                return false;
            }
            readyFunc_.insert(ExtMethod::GET_MAGNIFICATION_STATE);
        }
        return func();
    }
}

static int32_t GetMagnificationTriggerMethodCallback()
{
    return Singleton<AccessibleAbilityManagerService>::GetInstance().GetMagnificationTriggerMethod();
}
 
bool ExtendManagerServiceProxy::ExtendGetMagnificationTriggerMethodCallback()
{
    using GetMagnificationTriggerMethod = int32_t(*)();
    using SetCallback = void(*)(GetMagnificationTriggerMethod cb);
    SetCallback setCallbackFun = (SetCallback)GetFunc("ExtendGetMagnificationTriggerMethodCallback");
    if (!setCallbackFun) {
        HILOG_ERROR("setCallbackFun is null");
        return false;
    }
    setCallbackFun(GetMagnificationTriggerMethodCallback);
    return true;
}

static uint32_t GetMagnificationModeCallback() {
    return Singleton<AccessibleAbilityManagerService>::GetInstance().GetMagnificationMode();
}

bool ExtendManagerServiceProxy::ExtendGetMagnificationModeCallback() {
    using GetMagnificationMode = uint32_t(*)();
    using SetCallback = void(*)(GetMagnificationMode cb);
    SetCallback setCallbackFun = (SetCallback)GetFunc("ExtendGetMagnificationModeCallback");
    if (!setCallbackFun) {
        HILOG_ERROR("setCallbackFun is null");
        return false;
    }
    setCallbackFun(GetMagnificationModeCallback);
    return true;
}

static float GetMagnificationScaleCallback() {
    return Singleton<AccessibleAbilityManagerService>::GetInstance().GetMagnificationScale();
}

bool ExtendManagerServiceProxy::ExtendGetMagnificationScaleCallback() {
    using GetMagnificationScale = float(*)();
    using SetCallback = void(*)(GetMagnificationScale cb);
    SetCallback setCallbackFun = (SetCallback)GetFunc("ExtendGetMagnificationScaleCallback");
    if (!setCallbackFun) {
        HILOG_ERROR("setCallbackFun is null");
        return false;
    }
    setCallbackFun(GetMagnificationScaleCallback);
    return true;
}

static void UpdateInputFilterCallback() {
    Singleton<AccessibleAbilityManagerService>::GetInstance().UpdateInputFilter();
}

bool ExtendManagerServiceProxy::ExtendUpdateInputFilterCallback() {
    using UpdateInputFilter = void(*)();
    using SetCallback = void(*)(UpdateInputFilter);
    SetCallback setCallbackFun = (SetCallback)GetFunc("ExtendUpdateInputFilterCallback");
    if (!setCallbackFun) {
        HILOG_ERROR("setCallbackFun is null");
        return false;
    }
    setCallbackFun(UpdateInputFilterCallback);
    return true;
}

static void MagnificationModeCallback(int32_t mode) {
    Singleton<AccessibleAbilityManagerService>::GetInstance().SetMagnificationMode(mode);
}

bool ExtendManagerServiceProxy::SetMagnificationModeCallback() {
    using SetMagnificationMode = void(*)(int32_t mode);
    using SetCallback = void(*)(SetMagnificationMode cb);
    SetCallback setCallbackFun = (SetCallback)GetFunc("SetMagnificationModeCallback");
    if (!setCallbackFun) {
        HILOG_ERROR("setCallbackFun is null");
        return false;
    }
    setCallbackFun(MagnificationModeCallback);
    return true;
}

static uint32_t MagnificationTypeCallback() {
    return Singleton<AccessibleAbilityManagerService>::GetInstance().GetMagnificationType();
}

bool ExtendManagerServiceProxy::GetMagnificationTypeCallback() {
    using GetMagnificationType = uint32_t(*)();
    using SetCallback = void(*)(GetMagnificationType cb);
    SetCallback setCallbackFun = (SetCallback)GetFunc("GetMagnificationTypeCallback");
    if (!setCallbackFun) {
        HILOG_ERROR("setCallbackFun is null");
        return false;
    }
    setCallbackFun(MagnificationTypeCallback);
    return true;
}

static void AnnouncedForMagnificationCallback(AnnounceType announceType) {
    HILOG_INFO("AnnouncedForMagnificationCallback start");
    Singleton<AccessibleAbilityManagerService>::GetInstance().AnnouncedForMagnification(announceType);
}

bool ExtendManagerServiceProxy::ExtendAnnouncedForMagnificationCallback() {
    using AnnouncedForMagnification = void(*)(AnnounceType announceType);
    using SetCallback = void(*)(AnnouncedForMagnification cb);
    SetCallback setCallbackFun = (SetCallback)GetFunc("ExtendAnnouncedForMagnificationCallback");
    if (!setCallbackFun) {
        HILOG_ERROR("setCallbackFun is null");
        return false;
    }
    setCallbackFun(AnnouncedForMagnificationCallback);
    return true;
}

bool ExtendManagerServiceProxy::DiscountBrightness(const float discount)
{
    using DiscountBrightness = bool(*)(const float discount);
    static DiscountBrightness func;
    {
        std::shared_lock<ffrt::shared_mutex> rLock(rwLock_);
        if (func && readyFunc_.find(ExtMethod::DISCOUNT_BRIGHTNESS) != readyFunc_.end()) {
            return func(discount);
        }
    }
    {
        std::unique_lock<ffrt::shared_mutex> wLock(rwLock_);
        if (!handle_) {
            HILOG_ERROR("handle is null");
            return false;
        }
        if (!func || readyFunc_.find(ExtMethod::DISCOUNT_BRIGHTNESS) == readyFunc_.end()) {
            func = (DiscountBrightness)GetFunc("DiscountBrightness");
            if (!func) {
                HILOG_ERROR("get DiscountBrightness func failed");
                return false;
            }
            readyFunc_.insert(ExtMethod::DISCOUNT_BRIGHTNESS);
        }
        return func(discount);
    }
}

static void MagnificationScaleCallback(float scale) {
    Singleton<AccessibleAbilityManagerService>::GetInstance().SetMagnificationScale(scale);
}

bool ExtendManagerServiceProxy::SetMagnificationScaleCallback() {
    using SetMagnificationScale = void(*)(float scale);
    using SetCallback = void(*)(SetMagnificationScale cb);
    SetCallback setCallbackFun = (SetCallback)GetFunc("SetMagnificationScaleCallback");
    if (!setCallbackFun) {
        HILOG_ERROR("setCallbackFun is null");
        return false;
    }
    setCallbackFun(MagnificationScaleCallback);
    return true;
}

static std::vector<AccessibilityWindowInfo> GetAccessibilityWindowsCallback(uint64_t displayId) {
    int userId = Singleton<AccessibleAbilityManagerService>::GetInstance().GetUserIdByDisplayId(displayId);
    return Singleton<AccessibleAbilityManagerService>::GetInstance().GetAccessibilityWindows(userId);
}

bool ExtendManagerServiceProxy::ExtendGetAccessibilityWindowsCallback() {
    using GetAccessibilityWindows = std::vector<AccessibilityWindowInfo>(*)(uint64_t displayId);
    using SetCallback = void(*)(GetAccessibilityWindows cb);
    SetCallback setCallbackFun = (SetCallback)GetFunc("ExtendGetAccessibilityWindowsCallback");
    if (!setCallbackFun) {
        HILOG_ERROR("setCallbackFun is null");
        return false;
    }
    setCallbackFun(GetAccessibilityWindowsCallback);
    return true;
}

void ExtendManagerServiceProxy::FollowFocuseElement(const int32_t centerX, const int32_t centerY)
{
    using FollowFocuseElement = void(*)(const int32_t centerX, const int32_t centerY);
    static FollowFocuseElement func;
    {
        std::shared_lock<ffrt::shared_mutex> rLock(rwLock_);
        if (func && readyFunc_.find(ExtMethod::FOLLOW_FOCUSE_ELEMENT) != readyFunc_.end()) {
            func(centerX, centerY);
            return;
        }
    }
    {
        std::unique_lock<ffrt::shared_mutex> wLock(rwLock_);
        if (!handle_) {
            HILOG_ERROR("handle is null");
            return;
        }
        if (!func || readyFunc_.find(ExtMethod::FOLLOW_FOCUSE_ELEMENT) == readyFunc_.end()) {
            func = (FollowFocuseElement)GetFunc("FollowFocuseElement");
            if (!func) {
                HILOG_ERROR("get FollowFocuseElement func failed");
                return;
            }
            readyFunc_.insert(ExtMethod::FOLLOW_FOCUSE_ELEMENT);
        }
        func(centerX, centerY);
    }
}

void ExtendManagerServiceProxy::OffZoomGesture()
{
    using OffZoomGesture = void(*)();
    static OffZoomGesture func;
    {
        std::shared_lock<ffrt::shared_mutex> rLock(rwLock_);
        if (func && readyFunc_.find(ExtMethod::OFF_ZOOM_GESTURE) != readyFunc_.end()) {
            func();
            return;
        }
    }
    {
        std::unique_lock<ffrt::shared_mutex> wLock(rwLock_);
        if (!handle_) {
            HILOG_ERROR("handle is null");
            return;
        }
        if (!func || readyFunc_.find(ExtMethod::OFF_ZOOM_GESTURE) == readyFunc_.end()) {
            func = (OffZoomGesture)GetFunc("OffZoomGesture");
            if (!func) {
                HILOG_ERROR("get OffZoomGesture func failed");
                return;
            }
            readyFunc_.insert(ExtMethod::OFF_ZOOM_GESTURE);
        }
        func();
    }
}

static void SubscribeOsAccountCallback() {
    Singleton<AccessibleAbilityManagerService>::GetInstance().SubscribeOsAccount();
}

bool ExtendManagerServiceProxy::ExtendSubscribeOsAccountCallback() {
    using SubscribeOsAccount = void(*)();
    using SetCallback = void(*)(SubscribeOsAccount cb);
    SetCallback setCallbackFun = (SetCallback)GetFunc("ExtendSubscribeOsAccountCallback");
    if (!setCallbackFun) {
        HILOG_ERROR("setCallbackFun is null");
        return false;
    }
    setCallbackFun(SubscribeOsAccountCallback);
    return true;
}

void ExtendManagerServiceProxy::SetMagnificationState(const bool state, const uint32_t type, const uint32_t mode)
{
    using SetMagnificationState = void(*)(const bool state, const uint32_t type, const uint32_t mode);
    static SetMagnificationState func;
    {
        std::shared_lock<ffrt::shared_mutex> rLock(rwLock_);
        if (func && readyFunc_.find(ExtMethod::SET_MAGNIFICATION_STATE) != readyFunc_.end()) {
            func(state, type, mode);
            return;
        }
    }
    {
        std::unique_lock<ffrt::shared_mutex> wLock(rwLock_);
        if (!handle_) {
            HILOG_ERROR("handle is null");
            return;
        }
        if (!func || readyFunc_.find(ExtMethod::SET_MAGNIFICATION_STATE) == readyFunc_.end()) {
            func = (SetMagnificationState)GetFunc("SetMagnificationState");
            if (!func) {
                HILOG_ERROR("get SetMagnificationState func failed");
                return;
            }
            readyFunc_.insert(ExtMethod::SET_MAGNIFICATION_STATE);
        }
        func(state, type, mode);
    }
}

void ExtendManagerServiceProxy::SetCurrentAccountId(int32_t accountId)
{
    HILOG_DEBUG();
    using SetCurrentAccountIdFunc = void(*)(int32_t accountId);
    static SetCurrentAccountIdFunc func = nullptr;
    {
        std::shared_lock<ffrt::shared_mutex> rLock(rwLock_);
        if (func && readyFunc_.find(ExtMethod::SET_CURRENT_ACCOUNT_ID) != readyFunc_.end()) {
            func(accountId);
            return;
        }
    }
    {
        std::unique_lock<ffrt::shared_mutex> wLock(rwLock_);
        if (!handle_) {
            HILOG_ERROR("handle is null");
            return;
        }
        if (!func || readyFunc_.find(ExtMethod::SET_CURRENT_ACCOUNT_ID) == readyFunc_.end()) {
            func = (SetCurrentAccountIdFunc)GetFunc("SetCurrentAccountId");
            if (!func) {
                HILOG_ERROR("get SetCurrentAccountId func failed");
                return;
            }
            readyFunc_.insert(ExtMethod::SET_CURRENT_ACCOUNT_ID);
        }
        func(accountId);
    }
}
} // namespace Accessibility
} // namespace OHOS
// LCOV_EXCL_STOP
