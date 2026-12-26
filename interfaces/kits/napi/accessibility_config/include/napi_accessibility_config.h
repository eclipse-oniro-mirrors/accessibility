/*
 * Copyright (C) 2022-2025 Huawei Device Co., Ltd.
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

#ifndef NAPI_ACCESSIBILITY_CONFIG_H
#define NAPI_ACCESSIBILITY_CONFIG_H

#include <vector>
#include <map>
#include "accessibility_config.h"
#include "accessibility_config_observer.h"
#include "accessibility_utils.h"
#include "ffrt.h"
#include "napi/native_api.h"
#include "napi/native_node_api.h"

struct EnableAbilityListsObserver {
    EnableAbilityListsObserver(napi_env env, napi_ref callback) : env_(env), callback_(callback) {};
    void OnEnableAbilityListsStateChanged();
    napi_env env_ = nullptr;
    napi_ref callback_ = nullptr;
};

struct EnableAbilityCallbackObserver {
    EnableAbilityCallbackObserver(
        napi_env env, napi_ref notifyCallback) : env_(env), notifyCallback_(notifyCallback) {};
    void OnEnableAbilityRemoteDied(const std::string& name);
    napi_env env_ = nullptr;
    napi_ref notifyCallback_ = nullptr;
};

struct SeniorModeStateObserver {
    SeniorModeStateObserver(napi_env env, napi_ref callback) : env_(env), callback_(callback) {};
    void OnSeniorModeStateChanged(const std::string& bundleName, int32_t appIndex, bool state);
    napi_env env_ = nullptr;
    napi_ref callback_ = nullptr;
};

class EnableAbilityListsObserverImpl : public OHOS::AccessibilityConfig::AccessibilityEnableAbilityListsObserver,
    public std::enable_shared_from_this<EnableAbilityListsObserverImpl> {
public:
    EnableAbilityListsObserverImpl() = default;
    void OnEnableAbilityListsStateChanged() override;
    void OnInstallAbilityListsStateChanged() override;
    void SubscribeToFramework();
    void UnsubscribeFromFramework();
    void SubscribeObserver(napi_env env, napi_value observer);
    void SubscribeInstallObserver(napi_env env, napi_value observer);
    void UnsubscribeObserver(napi_env env, napi_value observer);
    void UnsubscribeObservers();
    void UnsubscribeInstallObserver(napi_env env, napi_value observer);
    void UnsubscribeInstallObservers();
    void DeleteObserverReference(napi_env env, std::shared_ptr<EnableAbilityListsObserver> observer);

private:
    ffrt::mutex mutex_;
    std::vector<std::shared_ptr<EnableAbilityListsObserver>> enableAbilityListsObservers_ = {};
    std::vector<std::shared_ptr<EnableAbilityListsObserver>> installAbilityListsObservers_ = {};
};

class EnableAbilityCallbackObserverImpl :
public OHOS::AccessibilityConfig::AccessibilityEnableAbilityCallbackObserver,
    public std::enable_shared_from_this<EnableAbilityCallbackObserverImpl> {
public:
    EnableAbilityCallbackObserverImpl() = default;
    void OnEnableAbilityRemoteDied(const std::string& name) override;
    void SubscribeToFramework();
    void UnsubscribeFromFramework();
    void SubscribeObserver(napi_env env, const std::string& name, napi_value observer);
    void UnsubscribeObserver(napi_env env, const std::string& name);
    void DeleteObserverReference(napi_env env, std::shared_ptr<EnableAbilityCallbackObserver> observer);

private:
    ffrt::mutex mutex_;
    std::map<std::string, std::shared_ptr<EnableAbilityCallbackObserver>> enableAbilityCallbackObservers_ = {};
};

class SeniorModeStateObserverImpl : public OHOS::AccessibilityConfig::AccessibilityAppSeniorModeStateObserver,
    public std::enable_shared_from_this<SeniorModeStateObserverImpl> {
public:
    SeniorModeStateObserverImpl() = default;
    void OnSeniorModeStateChanged(const std::string& bundleName, int32_t appIndex, bool state) override;
    void SubscribeToFramework();
    void UnsubscribeFromFramework();
    void SubscribeObserver(napi_env env, napi_value observer);
    void UnsubscribeObserver(napi_env env, napi_value observer);
    void UnsubscribeObservers();
    void DeleteObserverReference(napi_env env, std::shared_ptr<SeniorModeStateObserver> observer);

private:
    ffrt::mutex mutex_;
    std::vector<std::shared_ptr<SeniorModeStateObserver>> observers_ = {};
};

struct NAccessibilityConfigData {
    napi_async_work work_ {};
    napi_deferred deferred_ {};
    napi_ref callback_ {};
    napi_ref notifyCallback_ {};
    std::string abilityName_ = "";
    uint32_t capabilities_ = 0;
    std::string stringConfig_ = "";
    uint32_t uint32Config_ = 0;
    int32_t int32Config_ = 0;
    float floatConfig_ = 0;
    std::vector<std::string> stringVectorConfig_ {};
    OHOS::AccessibilityConfig::CaptionProperty captionProperty_ {};
    OHOS::AccessibilityConfig::CONFIG_ID id_ = OHOS::AccessibilityConfig::CONFIG_ID::CONFIG_ID_MAX;
    bool boolConfig_ = false;
    OHOS::Accessibility::RetError ret_ = OHOS::Accessibility::RET_ERR_FAILED;
    std::vector<OHOS::AccessibilityConfig::AccessibilityBundleSeniorModeInfo> seniorModeInfos_ {};
};

class NAccessibilityConfigClass {
public:
    NAccessibilityConfigClass(OHOS::AccessibilityConfig::CONFIG_ID id)
        : id_(id) {}
    ~NAccessibilityConfigClass()
    {
        napi_delete_reference(env_, wrapper_);
    }

    static void Destructor(napi_env env, void* nativeObject, void*)
    {
        NAccessibilityConfigClass* obj = static_cast<NAccessibilityConfigClass*>(nativeObject);
        obj->~NAccessibilityConfigClass();
        delete obj;
        nativeObject = nullptr;
    }

    OHOS::AccessibilityConfig::CONFIG_ID GetConfigId() const
    {
        return id_;
    }

    void SetEnv(const napi_env env)
    {
        env_ = env;
    }

    napi_env GetEnv() const
    {
        return env_;
    }

    napi_ref* GetWrapper()
    {
        return &wrapper_;
    }
private:
    OHOS::AccessibilityConfig::CONFIG_ID id_;
    napi_env env_ = nullptr;
    napi_ref wrapper_ = nullptr;
};

class NAccessibilityConfig {
public:
    static napi_value EnableAbility(napi_env env, napi_callback_info info);
    static napi_value EnableAbilityWithCallback(napi_env env, napi_callback_info info);
    static napi_value DisableAbility(napi_env env, napi_callback_info info);
    static napi_value SubscribeState(napi_env env, napi_callback_info info);
    static napi_value UnsubscribeState(napi_env env, napi_callback_info info);
    static napi_value StartBlinking(napi_env env, napi_callback_info info);
    static napi_value StopBlinking(napi_env env, napi_callback_info info);
    static napi_value SetMagnificationState(napi_env env, napi_callback_info info);
    static napi_value GetMagnificationState(napi_env env, napi_callback_info info);
    static napi_value SetConfig(napi_env env, napi_callback_info info);
    static napi_value GetConfig(napi_env env, napi_callback_info info);
    static napi_value SubscribeConfigObserver(napi_env env, napi_callback_info info);
    static napi_value UnSubscribeConfigObserver(napi_env env, napi_callback_info info);
    static napi_value SubscribeSelfSeniorMode(napi_env env, napi_callback_info info);
    static napi_value UnsubscribeSelfSeniorMode(napi_env env, napi_callback_info info);
    static napi_value GetSeniorModeStateForApp(napi_env env, napi_callback_info info);
    static napi_value SetSeniorModeStateForApp(napi_env env, napi_callback_info info);
    static std::shared_ptr<SeniorModeStateObserverImpl> seniorModeStateObservers_;
    static std::shared_ptr<NAccessibilityConfigObserverImpl> configObservers_;
    static std::shared_ptr<EnableAbilityListsObserverImpl> enableAbilityListsObservers_;
    static std::shared_ptr<EnableAbilityCallbackObserverImpl> enableAbilityCallbackObservers_;
    static inline napi_value ConfigCreateJsUndefined(napi_env env)
    {
        napi_value result = nullptr;
        napi_get_undefined(env, &result);
        return result;
    }
private:
    static void AsyncWorkComplete(napi_env env, napi_status status, void* data);
    static void SetConfigExecute(napi_env env, void* data);
    static void SetScreenTouchConfigExecute(NAccessibilityConfigData* callbackInfo);
    static void GetConfigComplete(napi_env env, napi_status status, void* data);
    static void GetConfigExecute(napi_env env, void* data);
    static bool CheckReadPermission(const std::string &permission);
    static bool IsAvailable(napi_env env, napi_callback_info info);
    static void GetScreenTouchConfigExecute(NAccessibilityConfigData* callbackInfo);
    static void EnableAbilityError(size_t& argc, OHOS::Accessibility::RetError& errCode,
        napi_env env, napi_value* parameters, NAccessibilityConfigData* callbackInfo);
    static void EnableAbilityWithCallbackError(size_t& argc, OHOS::Accessibility::RetError& errCode,
        napi_env env, napi_value* parameters, NAccessibilityConfigData* callbackInfo);
    static void DisableAbilityError(size_t& argc, OHOS::Accessibility::RetError& errCode,
        napi_env env, napi_value* parameters, NAccessibilityConfigData* callbackInfo);
    static void ConfigCompleteInfoById(napi_env env, NAccessibilityConfigData* callbackInfo,
        napi_value* result, size_t len);
    static NAccessibilityConfigData* GetCallbackInfo(napi_env env, napi_callback_info info,
        napi_value* parameters, size_t& argc, NAccessibilityConfigClass*& obj);
    static bool ParseConnectTimeoutData(napi_env env, NAccessibilityConfigData* callbackInfo,
        napi_value* parameters);
    static bool ParseMouseAutoClickData(napi_env env, NAccessibilityConfigData* callbackInfo,
        napi_value* parameters);
    static bool SetConfigParseBoolData(napi_env env, NAccessibilityConfigData* callbackInfo,
        napi_value* parameters);
    static bool SetConfigParseData(napi_env env, NAccessibilityConfigClass* obj,
        NAccessibilityConfigData* callbackInfo, napi_value* parameters, size_t argc);
    static void EnableAbilityWithCallbackExecute(napi_env env, void* data);
    static void EnableAbilityWithCallbackComplete(napi_env env, napi_status status, void* data);
    static OHOS::Accessibility::RetError ParseSeniorModeInfos(napi_env env, napi_callback_info info,
        std::vector<OHOS::AccessibilityConfig::AccessibilityBundleSeniorModeInfo> &seniorModeInfos);
    static void SetSeniorModeStateComplete(napi_env env, napi_status status, void* data);
    static void GetSeniorModeStateComplete(napi_env env, napi_status status, void* data);
    static bool ParseGetSeniorModeParam(napi_env env, napi_callback_info info,
        std::string &bundleName, int32_t &appIndex);
    NAccessibilityConfig() = default;
    ~NAccessibilityConfig() = default;
};

#endif // NAPI_ACCESSIBILITY_CONFIG_H