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

#include "napi_accessibility_config.h"

#include <uv.h>
#include "hilog_wrapper.h"
#include "ipc_skeleton.h"
#include "accessibility_utils.h"
#include "accesstoken_kit.h"
#include "api_reporter_helper.h"

using namespace OHOS;
using namespace OHOS::Accessibility;
using namespace OHOS::AccessibilityNapi;
using namespace OHOS::AccessibilityConfig;
using namespace Security::AccessToken;

namespace OHOS {
namespace Accessibility {
namespace {
    constexpr int ROUND_STEP = 10;
    constexpr int32_t REPORTER_THRESHOLD_VALUE = 10;
    constexpr int32_t SET_FLAG = 0;
    constexpr int32_t GET_FLAG = 1;
    const int32_t ENABLE_ABILITY_CALLBACK_TIMEOUT = 1 * 1000; // ms

    static std::map<OHOS::AccessibilityConfig::CONFIG_ID, std::vector<std::string>> configApiMap = {
        {OHOS::AccessibilityConfig::CONFIG_ID::CONFIG_HIGH_CONTRAST_TEXT,
            {"AccessibilityConfig.Impl.SetHighContrastTextState", "AccessibilityConfig.Impl.GetHighContrastTextState"}},
        {OHOS::AccessibilityConfig::CONFIG_ID::CONFIG_DALTONIZATION_STATE,
            {"AccessibilityConfig.Impl.SetDaltonizationState", "AccessibilityConfig.Impl.GetDaltonizationState"}},
        {OHOS::AccessibilityConfig::CONFIG_ID::CONFIG_INVERT_COLOR,
            {"AccessibilityConfig.Impl.SetInvertColorState", "AccessibilityConfig.Impl.GetInvertColorState"}},
        {OHOS::AccessibilityConfig::CONFIG_ID::CONFIG_ANIMATION_OFF,
            {"AccessibilityConfig.Impl.SetAnimationOffState", "AccessibilityConfig.Impl.GetAnimationOffState"}},
        {OHOS::AccessibilityConfig::CONFIG_ID::CONFIG_SCREEN_MAGNIFICATION,
            {"AccessibilityConfig.Impl.SetScreenMagnificationState",
                "AccessibilityConfig.Impl.GetScreenMagnificationState"}},
        {OHOS::AccessibilityConfig::CONFIG_ID::CONFIG_AUDIO_MONO,
            {"AccessibilityConfig.Impl.SetAudioMonoState", "AccessibilityConfig.Impl.GetAudioMonoState"}},
        {OHOS::AccessibilityConfig::CONFIG_ID::CONFIG_MOUSE_KEY,
            {"AccessibilityConfig.Impl.SetMouseKeyState", "AccessibilityConfig.Impl.GetMouseKeyState"}},
        {OHOS::AccessibilityConfig::CONFIG_ID::CONFIG_SHORT_KEY,
            {"AccessibilityConfig.Impl.SetShortKeyState", "AccessibilityConfig.Impl.GetShortKeyState"}},
        {OHOS::AccessibilityConfig::CONFIG_ID::CONFIG_CAPTION_STATE,
            {"AccessibilityConfig.Impl.SetCaptionsState", "AccessibilityConfig.Impl.GetCaptionsState"}},
        {OHOS::AccessibilityConfig::CONFIG_ID::CONFIG_CONTENT_TIMEOUT,
            {"AccessibilityConfig.Impl.SetContentTimeout", "AccessibilityConfig.Impl.GetContentTimeout"}},
        {OHOS::AccessibilityConfig::CONFIG_ID::CONFIG_MOUSE_AUTOCLICK,
            {"AccessibilityConfig.Impl.SetMouseAutoClick", "AccessibilityConfig.Impl.GetMouseAutoClick"}},
        {OHOS::AccessibilityConfig::CONFIG_ID::CONFIG_AUDIO_BALANCE,
            {"AccessibilityConfig.Impl.SetAudioBalance", "AccessibilityConfig.Impl.GetAudioBalance"}},
        {OHOS::AccessibilityConfig::CONFIG_ID::CONFIG_BRIGHTNESS_DISCOUNT,
            {"AccessibilityConfig.Impl.SetBrightnessDiscount", "AccessibilityConfig.Impl.GetBrightnessDiscount"}},
        {OHOS::AccessibilityConfig::CONFIG_ID::CONFIG_SHORT_KEY_TARGET,
            {"AccessibilityConfig.Impl.SetShortkeyTarget", "AccessibilityConfig.Impl.GetShortkeyTarget"}},
        {OHOS::AccessibilityConfig::CONFIG_ID::CONFIG_SHORT_KEY_MULTI_TARGET,
            {"AccessibilityConfig.Impl.SetShortkeyMultiTarget", "AccessibilityConfig.Impl.GetShortkeyMultiTarget"}},
        {OHOS::AccessibilityConfig::CONFIG_ID::CONFIG_CAPTION_STYLE,
            {"AccessibilityConfig.Impl.SetCaptionsProperty", "AccessibilityConfig.Impl.GetCaptionsProperty"}},
        {OHOS::AccessibilityConfig::CONFIG_ID::CONFIG_DALTONIZATION_COLOR_FILTER,
            {"AccessibilityConfig.Impl.SetDaltonizationColorFilter",
                "AccessibilityConfig.Impl.GetDaltonizationColorFilter"}},
        {OHOS::AccessibilityConfig::CONFIG_ID::CONFIG_CLICK_RESPONSE_TIME,
            {"AccessibilityConfig.Impl.SetClickResponseTime", "AccessibilityConfig.Impl.GetClickResponseTime"}},
        {OHOS::AccessibilityConfig::CONFIG_ID::CONFIG_IGNORE_REPEAT_CLICK_STATE,
            {"AccessibilityConfig.Impl.SetIgnoreRepeatClickState",
                "AccessibilityConfig.Impl.GetIgnoreRepeatClickState"}},
        {OHOS::AccessibilityConfig::CONFIG_ID::CONFIG_IGNORE_REPEAT_CLICK_TIME,
            {"AccessibilityConfig.Impl.SetIgnoreRepeatClickTime",
                "AccessibilityConfig.Impl.GetIgnoreRepeatClickTime"}}};
}

static napi_handle_scope TmpOpenScope(napi_env env)
{
    napi_handle_scope scope = nullptr;
    NAPI_CALL(env, napi_open_handle_scope(env, &scope));
    return scope;
}

static void SendDeleteReferenceEvent(napi_env env, napi_env refEnv, napi_ref ref, const char* eventName)
{
    std::shared_ptr<AccessibilityCallbackInfo> callbackInfo = std::make_shared<AccessibilityCallbackInfo>();
    if (callbackInfo == nullptr) {
        HILOG_ERROR("failed to create callbackInfo");
        return;
    }
    callbackInfo->env_ = refEnv;
    callbackInfo->ref_ = ref;
    auto task = [callbackInfo]() {
        if (callbackInfo == nullptr) {
            return;
        }
        napi_env tmpEnv = callbackInfo->env_;
        auto closeScope = [tmpEnv](napi_handle_scope scope) {
            napi_close_handle_scope(tmpEnv, scope);
        };
        std::unique_ptr<napi_handle_scope__, decltype(closeScope)> scope(
            OHOS::Accessibility::TmpOpenScope(callbackInfo->env_), closeScope);
        napi_delete_reference(tmpEnv, callbackInfo->ref_);
    };
    if (napi_send_event(env, task, napi_eprio_high, eventName) != napi_status::napi_ok) {
        HILOG_ERROR("failed to send event");
    }
}
} // namespace Accessibility
} // namespace OHOS

std::shared_ptr<NAccessibilityConfigObserverImpl> NAccessibilityConfig::configObservers_ =
    std::make_shared<NAccessibilityConfigObserverImpl>();
std::shared_ptr<EnableAbilityListsObserverImpl> NAccessibilityConfig::enableAbilityListsObservers_ =
    std::make_shared<EnableAbilityListsObserverImpl>();
std::shared_ptr<EnableAbilityCallbackObserverImpl> NAccessibilityConfig::enableAbilityCallbackObservers_ =
    std::make_shared<EnableAbilityCallbackObserverImpl>();
std::shared_ptr<SeniorModeStateObserverImpl> NAccessibilityConfig::seniorModeStateObservers_ =
    std::make_shared<SeniorModeStateObserverImpl>();

void NAccessibilityConfig::EnableAbilityError(size_t& argc, OHOS::Accessibility::RetError& errCode,
    napi_env env, napi_value* parameters, NAccessibilityConfigData* callbackInfo)
{
    if (argc < ARGS_SIZE_THREE - 1) {
        HILOG_ERROR("argc is invalid: %{public}zu", argc);
        errCode = OHOS::Accessibility::RET_ERR_INVALID_PARAM;
    }

    if (errCode == OHOS::Accessibility::RET_OK) {
        // parse name
        std::string ability = "";
        if (ParseString(env, ability, parameters[PARAM0])) {
            HILOG_DEBUG("ability = %{private}s", ability.c_str());
            callbackInfo->abilityName_ = ability;
        } else {
            errCode = OHOS::Accessibility::RET_ERR_INVALID_PARAM;
        }

        // parse capability
        if (!ConvertJSToCapabilities(env, parameters[PARAM1], callbackInfo->capabilities_)) {
            HILOG_ERROR("convert capabilities failed");
            errCode = OHOS::Accessibility::RET_ERR_INVALID_PARAM;
        }
    }
}

void NAccessibilityConfig::EnableAbilityWithCallbackError(size_t& argc, OHOS::Accessibility::RetError& errCode,
    napi_env env, napi_value* parameters, NAccessibilityConfigData* callbackInfo)
{
    if (argc != ARGS_SIZE_THREE) {
        HILOG_ERROR("argc is invalid: %{public}zu", argc);
        errCode = OHOS::Accessibility::RET_ERR_INVALID_PARAM;
        return;
    }

    //parse name & capability
    EnableAbilityError(argc, errCode, env, parameters, callbackInfo);
    if (errCode != OHOS::Accessibility::RET_OK) {
        return;
    }

    //parse connectCallback
    napi_valuetype valueType = napi_null;
    napi_status status = napi_typeof(env, parameters[PARAM2], &valueType);
    if (status != napi_ok) {
        HILOG_ERROR("napi_typeof status is %{public}d", status);
        errCode = OHOS::Accessibility::RET_ERR_INVALID_PARAM;
        return;
    }
    if (valueType != napi_object) {
        HILOG_ERROR("valueType %{public}d is not napi_object", valueType);
        errCode = OHOS::Accessibility::RET_ERR_INVALID_PARAM;
        return;
    }
    napi_value propertyNameValue = nullptr;
    napi_create_string_utf8(env, "onDisconnect", NAPI_AUTO_LENGTH, &propertyNameValue);
    bool hasProperty = false;
    napi_has_property(env, parameters[PARAM2], propertyNameValue, &hasProperty);
    if (!hasProperty) {
        HILOG_ERROR("no onDisconnect");
        errCode = OHOS::Accessibility::RET_ERR_INVALID_PARAM;
        return;
    }
    napi_value itemValue = nullptr;
    napi_get_property(env, parameters[PARAM2], propertyNameValue, &itemValue);
    if (!CheckJsFunction(env, itemValue)) {
        errCode = OHOS::Accessibility::RET_ERR_INVALID_PARAM;
        return;
    }
    napi_create_reference(env, itemValue, 1, &callbackInfo->notifyCallback_);
}

void NAccessibilityConfig::DisableAbilityError(size_t& argc, OHOS::Accessibility::RetError& errCode,
    napi_env env, napi_value* parameters, NAccessibilityConfigData* callbackInfo)
{
    if (argc < ARGS_SIZE_TWO - 1) {
        HILOG_ERROR("argc is invalid: %{public}zu", argc);
        errCode = OHOS::Accessibility::RET_ERR_INVALID_PARAM;
    }

    if (errCode == OHOS::Accessibility::RET_OK) {
        // parse name
        std::string ability = "";
        if (ParseString(env, ability, parameters[PARAM0])) {
            HILOG_DEBUG("ability = %{private}s", ability.c_str());
            callbackInfo->abilityName_ = ability;
        } else {
            errCode = OHOS::Accessibility::RET_ERR_INVALID_PARAM;
        }
    }
}

napi_value NAccessibilityConfig::EnableAbility(napi_env env, napi_callback_info info)
{
    HILOG_DEBUG();
    NAccessibilityConfigData* callbackInfo = new(std::nothrow) NAccessibilityConfigData();
    if (callbackInfo == nullptr) {
        HILOG_ERROR("callbackInfo is nullptr");
        napi_value err = CreateBusinessError(env, OHOS::Accessibility::RET_ERR_NULLPTR);
        napi_throw(env, err);
        return nullptr;
    }

    size_t argc = ARGS_SIZE_THREE;
    napi_value parameters[ARGS_SIZE_THREE] = {0};
    napi_get_cb_info(env, info, &argc, parameters, nullptr, nullptr);

    OHOS::Accessibility::RetError errCode = OHOS::Accessibility::RET_OK;
    EnableAbilityError(argc, errCode, env, parameters, callbackInfo);

    if (errCode == OHOS::Accessibility::RET_ERR_INVALID_PARAM) {
        delete callbackInfo;
        callbackInfo = nullptr;
        napi_value err = CreateBusinessError(env, errCode);
        HILOG_ERROR("invalid param");
        napi_throw(env, err);
        return nullptr;
    }

    napi_value promise = nullptr;
    if (argc > ARGS_SIZE_THREE - 1 && CheckJsFunction(env, parameters[PARAM2])) {
        napi_create_reference(env, parameters[PARAM2], 1, &callbackInfo->callback_);
        napi_get_undefined(env, &promise);
    } else {
        napi_create_promise(env, &callbackInfo->deferred_, &promise);
    }

    napi_value resource = nullptr;
    napi_create_string_utf8(env, "EnableAbility", NAPI_AUTO_LENGTH, &resource);

    auto ret = napi_create_async_work(env, nullptr, resource,
        // Execute async to call c++ function
        [](napi_env env, void* data) {
            NAccessibilityConfigData* callbackInfo = static_cast<NAccessibilityConfigData*>(data);
            auto &instance = OHOS::AccessibilityConfig::AccessibilityConfig::GetInstance();
            if (callbackInfo->capabilities_ != 0) {
#ifdef ACCESSIBILITY_EMULATOR_DEFINED
                Accessibility::ApiReportHelper reporter(
                    "AccessibilityConfig.Impl.EnableAbility", REPORTER_THRESHOLD_VALUE);
#endif // ACCESSIBILITY_EMULATOR_DEFINED
                callbackInfo->ret_ = instance.EnableAbility(
                    callbackInfo->abilityName_, callbackInfo->capabilities_, false);
#ifdef ACCESSIBILITY_EMULATOR_DEFINED
                reporter.setResult(callbackInfo->ret_);
#endif // ACCESSIBILITY_EMULATOR_DEFINED
            }
        }, NAccessibilityConfig::AsyncWorkComplete, reinterpret_cast<void*>(callbackInfo), &callbackInfo->work_);
    if (ret != napi_ok) {
        delete callbackInfo;
        callbackInfo = nullptr;
        HILOG_ERROR("Failed to create async work for EnableAbility");
        return nullptr;
    }
    napi_queue_async_work_with_qos(env, callbackInfo->work_, napi_qos_user_initiated);
    return promise;
}

napi_value NAccessibilityConfig::EnableAbilityWithCallback(napi_env env, napi_callback_info info)
{
    HILOG_DEBUG();
    NAccessibilityConfigData* callbackInfo = new(std::nothrow) NAccessibilityConfigData();
    if (callbackInfo == nullptr) {
        HILOG_ERROR("callbackInfo is nullptr");
        napi_value err = CreateBusinessError(env, OHOS::Accessibility::RET_ERR_NULLPTR);
        napi_throw(env, err);
        return nullptr;
    }

    size_t argc = ARGS_SIZE_THREE;
    napi_value parameters[ARGS_SIZE_THREE] = {0};
    napi_get_cb_info(env, info, &argc, parameters, nullptr, nullptr);

    OHOS::Accessibility::RetError errCode = OHOS::Accessibility::RET_OK;
    EnableAbilityWithCallbackError(argc, errCode, env, parameters, callbackInfo);

    if (errCode == OHOS::Accessibility::RET_ERR_INVALID_PARAM) {
        delete callbackInfo;
        callbackInfo = nullptr;
        napi_value err = CreateBusinessError(env, errCode);
        HILOG_ERROR("invalid param");
        napi_throw(env, err);
        return nullptr;
    }

    napi_value promise = nullptr;
    napi_create_promise(env, &callbackInfo->deferred_, &promise);
  
    napi_value resource = nullptr;
    napi_create_string_utf8(env, "EnableAbilityWithCallback", NAPI_AUTO_LENGTH, &resource);

    napi_value param = parameters[PARAM2];
    auto ret = napi_create_async_work(env, nullptr, resource, NAccessibilityConfig::EnableAbilityWithCallbackExecute,
        NAccessibilityConfig::EnableAbilityWithCallbackComplete, reinterpret_cast<void*>(callbackInfo),
        &callbackInfo->work_);
    if (ret != napi_ok) {
        delete callbackInfo;
        callbackInfo = nullptr;
        HILOG_ERROR("Failed to create async work for EnableAbilityWithCallback");
        return nullptr;
    }
    napi_queue_async_work_with_qos(env, callbackInfo->work_, napi_qos_user_initiated);

    return promise;
}

void NAccessibilityConfig::EnableAbilityWithCallbackExecute(napi_env env, void* data)
{
    HILOG_DEBUG();
    NAccessibilityConfigData* callbackInfo = static_cast<NAccessibilityConfigData*>(data);
    auto &instance = OHOS::AccessibilityConfig::AccessibilityConfig::GetInstance();
    if (callbackInfo->capabilities_ != 0) {
#ifdef ACCESSIBILITY_EMULATOR_DEFINED
        Accessibility::ApiReportHelper reporter(
            "AccessibilityConfig.Impl.EnableAbility", REPORTER_THRESHOLD_VALUE);
#endif // ACCESSIBILITY_EMULATOR_DEFINED
        callbackInfo->ret_ = instance.EnableAbility(callbackInfo->abilityName_,
            callbackInfo->capabilities_, true);
#ifdef ACCESSIBILITY_EMULATOR_DEFINED
        reporter.setResult(callbackInfo->ret_);
#endif // ACCESSIBILITY_EMULATOR_DEFINED
    }
}

void NAccessibilityConfig::EnableAbilityWithCallbackComplete(napi_env env, napi_status status, void* data)
{
    NAccessibilityConfigData* callbackInfo = static_cast<NAccessibilityConfigData*>(data);
    if (callbackInfo == nullptr) {
        HILOG_ERROR("callbackInfo is nullptr");
        return;
    }
    napi_value result[ARGS_SIZE_ONE] = {0};
    napi_value undefined = 0;
    napi_get_undefined(env, &undefined);
    result[PARAM0] = CreateBusinessError(env, callbackInfo->ret_);
    if (callbackInfo->ret_ == OHOS::Accessibility::RET_OK) {
        napi_value callback = nullptr;
        napi_get_reference_value(env, callbackInfo->notifyCallback_, &callback);
        enableAbilityCallbackObservers_->SubscribeObserver(env, callbackInfo->abilityName_, callback);
        napi_resolve_deferred(env, callbackInfo->deferred_, undefined);
    } else {
        napi_reject_deferred(env, callbackInfo->deferred_, result[PARAM0]);
    }
    HILOG_DEBUG("complete function promise mode");
    napi_delete_async_work(env, callbackInfo->work_);
    delete callbackInfo;
    callbackInfo = nullptr;
}

napi_value NAccessibilityConfig::DisableAbility(napi_env env, napi_callback_info info)
{
    HILOG_DEBUG();
    NAccessibilityConfigData* callbackInfo = new(std::nothrow) NAccessibilityConfigData();
    if (callbackInfo == nullptr) {
        HILOG_ERROR("DisableAbility callbackInfo is nullptr");
        napi_value err = CreateBusinessError(env, OHOS::Accessibility::RET_ERR_NULLPTR);
        napi_throw(env, err);
        return nullptr;
    }

    size_t argc = ARGS_SIZE_TWO;
    napi_value parameters[ARGS_SIZE_TWO] = {0};
    napi_get_cb_info(env, info, &argc, parameters, nullptr, nullptr);

    OHOS::Accessibility::RetError errCode = OHOS::Accessibility::RET_OK;
    DisableAbilityError(argc, errCode, env, parameters, callbackInfo);

    if (errCode == OHOS::Accessibility::RET_ERR_INVALID_PARAM) {
        delete callbackInfo;
        callbackInfo = nullptr;
        napi_value err = CreateBusinessError(env, errCode);
        HILOG_ERROR("DisableAbility invalid param");
        napi_throw(env, err);
        return nullptr;
    }

    napi_value promise = nullptr;
    if (argc > ARGS_SIZE_TWO - 1 && CheckJsFunction(env, parameters[PARAM1])) {
        napi_create_reference(env, parameters[PARAM1], 1, &callbackInfo->callback_);
        napi_get_undefined(env, &promise);
    } else {
        napi_create_promise(env, &callbackInfo->deferred_, &promise);
    }

    napi_value resource = nullptr;
    napi_create_string_utf8(env, "DisableAbility", NAPI_AUTO_LENGTH, &resource);

    auto ret = napi_create_async_work(env, nullptr, resource,
        // Execute async to call c++ function
        [](napi_env env, void* data) {
            NAccessibilityConfigData* callbackInfo = static_cast<NAccessibilityConfigData*>(data);
            auto &instance = OHOS::AccessibilityConfig::AccessibilityConfig::GetInstance();
            if (callbackInfo) {
#ifdef ACCESSIBILITY_EMULATOR_DEFINED
    Accessibility::ApiReportHelper reporter("AccessibilityConfig.Impl.DisableAbility", REPORTER_THRESHOLD_VALUE);
#endif // ACCESSIBILITY_EMULATOR_DEFINED
                callbackInfo->ret_ = instance.DisableAbility(callbackInfo->abilityName_);
#ifdef ACCESSIBILITY_EMULATOR_DEFINED
                reporter.setResult(callbackInfo->ret_);
#endif // ACCESSIBILITY_EMULATOR_DEFINED
            }
        }, NAccessibilityConfig::AsyncWorkComplete,
        reinterpret_cast<void*>(callbackInfo), &callbackInfo->work_);
    if (ret != napi_ok) {
        delete callbackInfo;
        callbackInfo = nullptr;
        HILOG_ERROR("Failed to create async work for DisableAbility");
        return nullptr;
    }
    napi_queue_async_work_with_qos(env, callbackInfo->work_, napi_qos_user_initiated);
    return promise;
}

napi_value NAccessibilityConfig::SetMagnificationState(napi_env env, napi_callback_info info)
{
    HILOG_INFO();
    OHOS::Accessibility::RetError errCode = OHOS::Accessibility::RET_OK;

    size_t argc = ARGS_SIZE_TWO;
    napi_value parameters[ARGS_SIZE_TWO] = {0};
    napi_get_cb_info(env, info, &argc, parameters, nullptr, nullptr);

    if (argc != ARGS_SIZE_TWO - 1) {
        HILOG_ERROR("invalid param");
        errCode = OHOS::Accessibility::RET_ERR_INVALID_PARAM;
    }

    if (errCode == OHOS::Accessibility::RET_ERR_INVALID_PARAM) {
        napi_value err = CreateBusinessError(env, errCode);
        napi_throw(env, err);
        return ConfigCreateJsUndefined(env);
    }

    bool state = false;
    bool ret = ParseBool(env, state, parameters[PARAM0]);
    if (!ret) {
        errCode = OHOS::Accessibility::RET_ERR_INVALID_PARAM;
        HILOG_ERROR("invalid param");
    }

    if (errCode == OHOS::Accessibility::RET_ERR_INVALID_PARAM) {
        napi_value err = CreateBusinessError(env, errCode);
        napi_throw(env, err);
        return ConfigCreateJsUndefined(env);
    }
    auto &instance = OHOS::AccessibilityConfig::AccessibilityConfig::GetInstance();
    OHOS::Accessibility::RetError result = instance.SetMagnificationState(state);
    if (result != OHOS::Accessibility::RET_OK) {
        napi_value err = CreateBusinessError(env, result);
        napi_throw(env, err);
    }
    return ConfigCreateJsUndefined(env);
}

napi_value NAccessibilityConfig::GetMagnificationState(napi_env env, napi_callback_info info)
{
    HILOG_INFO();
#ifdef ACCESSIBILITY_EMULATOR_DEFINED
    Accessibility::ApiReportHelper reporter("AccessibilityConfig.GetMagnificationState");
#endif // ACCESSIBILITY_EMULATOR_DEFINED
    bool state = false;
    do {
        if (!AccessTokenKit::IsSystemAppByFullTokenID(IPCSkeleton::GetCallingFullTokenID())) {
            HILOG_ERROR("is not system app");
            napi_value err = CreateBusinessError(env, OHOS::Accessibility::RET_ERR_NOT_SYSTEM_APP);
            napi_throw(env, err);
            break;
        }
        auto &instance = OHOS::AccessibilityConfig::AccessibilityConfig::GetInstance();
        OHOS::Accessibility::RetError result = instance.GetMagnificationState(state);
        if (result != OHOS::Accessibility::RET_OK) {
            HILOG_ERROR("GetMagnificationState failed, result = %{public}d", result);
            napi_value err = CreateBusinessError(env, result);
            napi_throw(env, err);
            break;
        }
    } while (0);
    napi_value jsState = nullptr;
    napi_get_boolean(env, state, &jsState);
    return jsState;
}

bool NAccessibilityConfig::CheckReadPermission(const std::string &permission)
{
    HILOG_DEBUG();
    uint32_t tokenId = IPCSkeleton::GetCallingTokenID();
    int result = TypePermissionState::PERMISSION_GRANTED;
    ATokenTypeEnum tokenType = AccessTokenKit::GetTokenTypeFlag(tokenId);
    if (tokenType == TOKEN_INVALID) {
        HILOG_WARN("AccessToken type invalid!");
        return false;
    } else {
        result = AccessTokenKit::VerifyAccessToken(tokenId, permission);
    }
    if (result == TypePermissionState::PERMISSION_DENIED) {
        HILOG_WARN("AccessTokenID denied!");
        return false;
    }
    HILOG_DEBUG("tokenType %{private}d dAccessTokenID:%{private}u, permission:%{private}s matched!",
        tokenType, tokenId, permission.c_str());
    return true;
}

bool NAccessibilityConfig::IsAvailable(napi_env env, napi_callback_info info)
{
    HILOG_DEBUG();
    if (!AccessTokenKit::IsSystemAppByFullTokenID(IPCSkeleton::GetCallingFullTokenID())) {
        napi_value err = CreateBusinessError(env, OHOS::Accessibility::RET_ERR_NOT_SYSTEM_APP);
        napi_throw(env, err);
        HILOG_ERROR("is not system app");
        return false;
    }

    if (!CheckReadPermission(OHOS_PERMISSION_READ_ACCESSIBILITY_CONFIG)) {
        napi_value err = CreateBusinessError(env, OHOS::Accessibility::RET_ERR_NO_PERMISSION);
        napi_throw(env, err);
        HILOG_ERROR("have no read permission");
        return false;
    }
    
    return true;
}

napi_value NAccessibilityConfig::SubscribeState(napi_env env, napi_callback_info info)
{
    HILOG_DEBUG();
#ifdef ACCESSIBILITY_EMULATOR_DEFINED
    ApiReportHelper reporter("NAccessibilityConfig.SubscribeState");
#endif // ACCESSIBILITY_EMULATOR_DEFINED
    if (!IsAvailable(env, info)) {
        return nullptr;
    }
    size_t argc = ARGS_SIZE_TWO;
    napi_value args[ARGS_SIZE_TWO] = {0};
    napi_get_cb_info(env, info, &argc, args, nullptr, nullptr);
    OHOS::Accessibility::RetError errCode = OHOS::Accessibility::RET_OK;
    if (argc < ARGS_SIZE_TWO) {
        HILOG_ERROR("argc is invalid: %{public}zu", argc);
        errCode = OHOS::Accessibility::RET_ERR_INVALID_PARAM;
    }
    std::string observerType = "";
    if (errCode == OHOS::Accessibility::RET_OK) {
        if (!ParseString(env, observerType, args[PARAM0])) {
            HILOG_ERROR("observer type parse failed");
            errCode = OHOS::Accessibility::RET_ERR_INVALID_PARAM;
        } else {
            if (std::strcmp(observerType.c_str(), "enabledAccessibilityExtensionListChange") != 0 &&
                std::strcmp(observerType.c_str(), "installedAccessibilityListChange") != 0) {
                HILOG_ERROR("args[PARAM0] is wrong[%{public}s", observerType.c_str());
                errCode = OHOS::Accessibility::RET_ERR_INVALID_PARAM;
            }
        }
    }

    if (errCode == OHOS::Accessibility::RET_OK) {
        napi_valuetype valueType = napi_null;
        napi_typeof(env, args[PARAM1], &valueType);
        if (valueType != napi_function) {
            HILOG_ERROR("SubscribeState args[PARAM1] format is wrong");
            errCode = OHOS::Accessibility::RET_ERR_INVALID_PARAM;
        }
    }

    if (errCode == OHOS::Accessibility::RET_ERR_INVALID_PARAM) {
        napi_value err = CreateBusinessError(env, errCode);
        HILOG_ERROR("invalid param");
        napi_throw(env, err);
        return nullptr;
    }
    if (enableAbilityListsObservers_ == nullptr) {
        HILOG_ERROR("enableAbilityListsObservers_ is null");
        return nullptr;
    }
    if (std::strcmp(observerType.c_str(), "enabledAccessibilityExtensionListChange") == 0) {
#ifdef ACCESSIBILITY_EMULATOR_DEFINED
        reporter.setApiName("NAccessibilityConfig.SubscribeState.enabledAccessibilityExtensionListChange");
#endif // ACCESSIBILITY_EMULATOR_DEFINED
        enableAbilityListsObservers_->SubscribeObserver(env, args[PARAM1]);
    }
    if (std::strcmp(observerType.c_str(), "installedAccessibilityListChange") == 0) {
#ifdef ACCESSIBILITY_EMULATOR_DEFINED
        reporter.setApiName("NAccessibilityConfig.SubscribeState.installedAccessibilityListChange");
#endif // ACCESSIBILITY_EMULATOR_DEFINED
        enableAbilityListsObservers_->SubscribeInstallObserver(env, args[PARAM1]);
    }
    return nullptr;
}

napi_value NAccessibilityConfig::UnsubscribeState(napi_env env, napi_callback_info info)
{
    HILOG_DEBUG();
#ifdef ACCESSIBILITY_EMULATOR_DEFINED
    ApiReportHelper reporter("NAccessibilityConfig.UnsubscribeState");
#endif // ACCESSIBILITY_EMULATOR_DEFINED
    if (!IsAvailable(env, info)) {
        return nullptr;
    }
    size_t argc = ARGS_SIZE_TWO;
    napi_value args[ARGS_SIZE_TWO] = {0};
    napi_get_cb_info(env, info, &argc, args, nullptr, nullptr);

    OHOS::Accessibility::RetError errCode = OHOS::Accessibility::RET_OK;
    if (argc < ARGS_SIZE_TWO - 1) {
        HILOG_ERROR("argc is invalid: %{public}zu", argc);
        errCode = OHOS::Accessibility::RET_ERR_INVALID_PARAM;
    }
    std::string observerType = "";
    if (errCode == OHOS::Accessibility::RET_OK) {
        if (!ParseString(env, observerType, args[PARAM0])) {
            HILOG_ERROR("observer type parse failed");
            errCode = OHOS::Accessibility::RET_ERR_INVALID_PARAM;
        } else {
            if (std::strcmp(observerType.c_str(), "enabledAccessibilityExtensionListChange") != 0 &&
                std::strcmp(observerType.c_str(), "installedAccessibilityListChange") != 0) {
                HILOG_ERROR("args[PARAM0] is wrong[%{public}s", observerType.c_str());
                errCode = OHOS::Accessibility::RET_ERR_INVALID_PARAM;
            }
        }
    }

    if (errCode == OHOS::Accessibility::RET_ERR_INVALID_PARAM) {
        napi_value err = CreateBusinessError(env, errCode);
        HILOG_ERROR("UnsubscribeState invalid param");
        napi_throw(env, err);
        return nullptr;
    }
    if (enableAbilityListsObservers_ == nullptr) {
        HILOG_ERROR("enableAbilityListsObservers_ is null");
        return nullptr;
    }
    if (argc > ARGS_SIZE_TWO - 1 && CheckJsFunction(env, args[PARAM1])) {
        if (std::strcmp(observerType.c_str(), "enabledAccessibilityExtensionListChange") == 0) {
#ifdef ACCESSIBILITY_EMULATOR_DEFINED
            reporter.setApiName("NAccessibilityConfig.UnsubscribeState.enabledAccessibilityExtensionListChange");
#endif // ACCESSIBILITY_EMULATOR_DEFINED
            enableAbilityListsObservers_->UnsubscribeObserver(env, args[PARAM1]);
        } else {
#ifdef ACCESSIBILITY_EMULATOR_DEFINED
            reporter.setApiName("NAccessibilityConfig.UnsubscribeState.installedAccessibilityListChange");
#endif // ACCESSIBILITY_EMULATOR_DEFINED
            enableAbilityListsObservers_->UnsubscribeInstallObserver(env, args[PARAM1]);
        }
    } else {
        if (std::strcmp(observerType.c_str(), "enabledAccessibilityExtensionListChange") == 0) {
#ifdef ACCESSIBILITY_EMULATOR_DEFINED
            reporter.setApiName("NAccessibilityConfig.UnsubscribeState.enabledAccessibilityExtensionListChange");
#endif // ACCESSIBILITY_EMULATOR_DEFINED
            enableAbilityListsObservers_->UnsubscribeObservers();
        } else {
#ifdef ACCESSIBILITY_EMULATOR_DEFINED
            reporter.setApiName("NAccessibilityConfig.UnsubscribeState.installedAccessibilityListChange");
#endif // ACCESSIBILITY_EMULATOR_DEFINED
            enableAbilityListsObservers_->UnsubscribeInstallObservers();
        }
    }
    return nullptr;
}

void NAccessibilityConfig::AsyncWorkComplete(napi_env env, napi_status status, void* data)
{
    HILOG_DEBUG();
    NAccessibilityConfigData* callbackInfo = static_cast<NAccessibilityConfigData*>(data);
    if (callbackInfo == nullptr) {
        HILOG_ERROR("callbackInfo is nullptr");
        return;
    }
    napi_value result[ARGS_SIZE_ONE] = {0};
    napi_value callback = 0;
    napi_value returnVal = 0;
    napi_value undefined = 0;
    napi_get_undefined(env, &undefined);
    result[PARAM0] = CreateBusinessError(env, callbackInfo->ret_);
    if (callbackInfo->callback_) {
        napi_get_reference_value(env, callbackInfo->callback_, &callback);
        napi_call_function(env, undefined, callback, ARGS_SIZE_ONE, result, &returnVal);
        napi_delete_reference(env, callbackInfo->callback_);
        HILOG_DEBUG("complete function callback mode");
    } else {
        if (callbackInfo->ret_ == OHOS::Accessibility::RET_OK) {
            napi_resolve_deferred(env, callbackInfo->deferred_, undefined);
        } else {
            napi_reject_deferred(env, callbackInfo->deferred_, result[PARAM0]);
        }
        HILOG_DEBUG("complete function promise mode");
    }
    napi_delete_async_work(env, callbackInfo->work_);
    delete callbackInfo;
    callbackInfo = nullptr;
}

void NAccessibilityConfig::SetScreenTouchConfigExecute(NAccessibilityConfigData* callbackInfo)
{
    auto &instance = OHOS::AccessibilityConfig::AccessibilityConfig::GetInstance();
    if (callbackInfo->id_ == OHOS::AccessibilityConfig::CONFIG_ID::CONFIG_CLICK_RESPONSE_TIME) {
        auto time = ConvertStringToClickResponseTimeTypes(callbackInfo->stringConfig_);
        callbackInfo->ret_ = instance.SetClickResponseTime(time);
    } else if (callbackInfo->id_ == OHOS::AccessibilityConfig::CONFIG_ID::CONFIG_IGNORE_REPEAT_CLICK_TIME) {
        auto time = ConvertStringToIgnoreRepeatClickTimeTypes(callbackInfo->stringConfig_);
        callbackInfo->ret_ = instance.SetIgnoreRepeatClickTime(time);
    } else if (callbackInfo->id_ == OHOS::AccessibilityConfig::CONFIG_ID::CONFIG_IGNORE_REPEAT_CLICK_STATE) {
        callbackInfo->ret_ = instance.SetIgnoreRepeatClickState(callbackInfo->boolConfig_);
    }
}

static std::string GetConfigApiTag(OHOS::AccessibilityConfig::CONFIG_ID configId, int32_t flag)
{
    if (flag > 1) {
        return "";
    }
    auto iter = configApiMap.find(configId);
    if (iter == configApiMap.end()) {
        return flag == 0 ? "AccessibilityConfig.Impl.Setter" : "AccessibilityConfig.Impl.Getter";
    } else {
        return iter->second[flag];
    }
}

void NAccessibilityConfig::SetConfigExecute(napi_env env, void* data)
{
    NAccessibilityConfigData* callbackInfo = static_cast<NAccessibilityConfigData*>(data);
    if (callbackInfo == nullptr) {
        HILOG_ERROR("callbackInfo is nullptr");
        return;
    }

    HILOG_DEBUG("callbackInfo->id_ = %{public}d", callbackInfo->id_);
    auto &instance = OHOS::AccessibilityConfig::AccessibilityConfig::GetInstance();
#ifdef ACCESSIBILITY_EMULATOR_DEFINED
    Accessibility::ApiReportHelper reporter(GetConfigApiTag(callbackInfo->id_, SET_FLAG), REPORTER_THRESHOLD_VALUE);
#endif // ACCESSIBILITY_EMULATOR_DEFINED

    if (callbackInfo->id_ == OHOS::AccessibilityConfig::CONFIG_ID::CONFIG_HIGH_CONTRAST_TEXT) {
        callbackInfo->ret_ = instance.SetHighContrastTextState(callbackInfo->boolConfig_);
    } else if (callbackInfo->id_ == OHOS::AccessibilityConfig::CONFIG_ID::CONFIG_DALTONIZATION_STATE) {
        callbackInfo->ret_ = instance.SetDaltonizationState(callbackInfo->boolConfig_);
    } else if (callbackInfo->id_ == OHOS::AccessibilityConfig::CONFIG_ID::CONFIG_INVERT_COLOR) {
        callbackInfo->ret_ = instance.SetInvertColorState(callbackInfo->boolConfig_);
    } else if (callbackInfo->id_ == OHOS::AccessibilityConfig::CONFIG_ID::CONFIG_ANIMATION_OFF) {
        callbackInfo->ret_ = instance.SetAnimationOffState(callbackInfo->boolConfig_);
    } else if (callbackInfo->id_ == OHOS::AccessibilityConfig::CONFIG_ID::CONFIG_SCREEN_MAGNIFICATION) {
        callbackInfo->ret_ = instance.SetScreenMagnificationState(callbackInfo->boolConfig_);
    } else if (callbackInfo->id_ == OHOS::AccessibilityConfig::CONFIG_ID::CONFIG_AUDIO_MONO) {
        callbackInfo->ret_ = instance.SetAudioMonoState(callbackInfo->boolConfig_);
    } else if (callbackInfo->id_ == OHOS::AccessibilityConfig::CONFIG_ID::CONFIG_MOUSE_KEY) {
        callbackInfo->ret_ = instance.SetMouseKeyState(callbackInfo->boolConfig_);
    } else if (callbackInfo->id_ == OHOS::AccessibilityConfig::CONFIG_ID::CONFIG_SHORT_KEY) {
        callbackInfo->ret_ = instance.SetShortKeyState(callbackInfo->boolConfig_);
    } else if (callbackInfo->id_ == OHOS::AccessibilityConfig::CONFIG_ID::CONFIG_CAPTION_STATE) {
        callbackInfo->ret_ = instance.SetCaptionsState(callbackInfo->boolConfig_, true);
    } else if (callbackInfo->id_ == OHOS::AccessibilityConfig::CONFIG_ID::CONFIG_CONTENT_TIMEOUT) {
        callbackInfo->ret_ = instance.SetContentTimeout(callbackInfo->uint32Config_);
    } else if (callbackInfo->id_ == OHOS::AccessibilityConfig::CONFIG_ID::CONFIG_MOUSE_AUTOCLICK) {
        callbackInfo->ret_ = instance.SetMouseAutoClick(callbackInfo->int32Config_);
    } else if (callbackInfo->id_ == OHOS::AccessibilityConfig::CONFIG_ID::CONFIG_AUDIO_BALANCE) {
        callbackInfo->ret_ = instance.SetAudioBalance(callbackInfo->floatConfig_);
    } else if (callbackInfo->id_ == OHOS::AccessibilityConfig::CONFIG_ID::CONFIG_BRIGHTNESS_DISCOUNT) {
        callbackInfo->ret_ = instance.SetBrightnessDiscount(callbackInfo->floatConfig_);
    } else if (callbackInfo->id_ == OHOS::AccessibilityConfig::CONFIG_ID::CONFIG_SHORT_KEY_TARGET) {
        callbackInfo->ret_ = instance.SetShortkeyTarget(callbackInfo->stringConfig_);
    } else if (callbackInfo->id_ == OHOS::AccessibilityConfig::CONFIG_ID::CONFIG_SHORT_KEY_MULTI_TARGET) {
        callbackInfo->ret_ = instance.SetShortkeyMultiTarget(callbackInfo->stringVectorConfig_);
    }  else if (callbackInfo->id_ == OHOS::AccessibilityConfig::CONFIG_ID::CONFIG_CAPTION_STYLE) {
        callbackInfo->ret_ = instance.SetCaptionsProperty(callbackInfo->captionProperty_, true);
    } else if (callbackInfo->id_ == OHOS::AccessibilityConfig::CONFIG_ID::CONFIG_DALTONIZATION_COLOR_FILTER) {
        auto filter = ConvertStringToDaltonizationTypes(callbackInfo->stringConfig_);
        callbackInfo->ret_ = instance.SetDaltonizationColorFilter(filter);
    }
#ifdef ACCESSIBILITY_EMULATOR_DEFINED
    reporter.setResult(callbackInfo->ret_);
#endif // ACCESSIBILITY_EMULATOR_DEFINED
    SetScreenTouchConfigExecute(callbackInfo);
}

void NAccessibilityConfig::ConfigCompleteInfoById(napi_env env, NAccessibilityConfigData* callbackInfo,
    napi_value* result, size_t len)
{
    double value = 0.0;
    switch (callbackInfo->id_) {
        case OHOS::AccessibilityConfig::CONFIG_ID::CONFIG_HIGH_CONTRAST_TEXT:
        case OHOS::AccessibilityConfig::CONFIG_ID::CONFIG_INVERT_COLOR:
        case OHOS::AccessibilityConfig::CONFIG_ID::CONFIG_ANIMATION_OFF:
        case OHOS::AccessibilityConfig::CONFIG_ID::CONFIG_SCREEN_MAGNIFICATION:
        case OHOS::AccessibilityConfig::CONFIG_ID::CONFIG_AUDIO_MONO:
        case OHOS::AccessibilityConfig::CONFIG_ID::CONFIG_MOUSE_KEY:
        case OHOS::AccessibilityConfig::CONFIG_ID::CONFIG_SHORT_KEY:
        case OHOS::AccessibilityConfig::CONFIG_ID::CONFIG_CAPTION_STATE:
        case OHOS::AccessibilityConfig::CONFIG_ID::CONFIG_DALTONIZATION_STATE:
        case OHOS::AccessibilityConfig::CONFIG_ID::CONFIG_IGNORE_REPEAT_CLICK_STATE:
            napi_get_boolean(env, callbackInfo->boolConfig_, &result[PARAM1]);
            break;
        case OHOS::AccessibilityConfig::CONFIG_ID::CONFIG_CONTENT_TIMEOUT:
        case OHOS::AccessibilityConfig::CONFIG_ID::CONFIG_MOUSE_AUTOCLICK:
            napi_create_int32(env, callbackInfo->int32Config_, &result[PARAM1]);
            break;
        case OHOS::AccessibilityConfig::CONFIG_ID::CONFIG_AUDIO_BALANCE:
            value = static_cast<double>(callbackInfo->floatConfig_);
            value = round(value * ROUND_STEP) / ROUND_STEP;
            napi_create_double(env, value, &result[PARAM1]);
            break;
        case OHOS::AccessibilityConfig::CONFIG_ID::CONFIG_BRIGHTNESS_DISCOUNT:
            napi_create_double(env, static_cast<double>(callbackInfo->floatConfig_), &result[PARAM1]);
            break;
        case OHOS::AccessibilityConfig::CONFIG_ID::CONFIG_DALTONIZATION_COLOR_FILTER:
        case OHOS::AccessibilityConfig::CONFIG_ID::CONFIG_SHORT_KEY_TARGET:
        case OHOS::AccessibilityConfig::CONFIG_ID::CONFIG_CLICK_RESPONSE_TIME:
        case OHOS::AccessibilityConfig::CONFIG_ID::CONFIG_IGNORE_REPEAT_CLICK_TIME:
            napi_create_string_utf8(env, callbackInfo->stringConfig_.c_str(), NAPI_AUTO_LENGTH, &result[PARAM1]);
            break;
        case OHOS::AccessibilityConfig::CONFIG_ID::CONFIG_SHORT_KEY_MULTI_TARGET:
            napi_create_array(env, &result[PARAM1]);
            ConvertStringVecToJS(env, result[PARAM1], callbackInfo->stringVectorConfig_);
            break;
        case OHOS::AccessibilityConfig::CONFIG_ID::CONFIG_CAPTION_STYLE:
            napi_create_object(env, &result[PARAM1]);
            ConvertCaptionPropertyToJS(env, result[PARAM1], callbackInfo->captionProperty_);
            break;
        default:
            break;
    }
}

void NAccessibilityConfig::GetConfigComplete(napi_env env, napi_status status, void* data)
{
    HILOG_DEBUG();
    NAccessibilityConfigData* callbackInfo = static_cast<NAccessibilityConfigData*>(data);
    if (callbackInfo == nullptr) {
        HILOG_ERROR("callbackInfo is nullptr");
        return;
    }
    HILOG_DEBUG("callbackInfo->id_ = %{public}d", callbackInfo->id_);
    napi_value result[ARGS_SIZE_TWO] = {0};
    ConfigCompleteInfoById(env, callbackInfo, result, ARGS_SIZE_TWO);

    napi_value returnVal = 0;
    napi_value callback = 0;
    napi_value undefined = 0;
    napi_get_undefined(env, &undefined);
    result[PARAM0] = CreateBusinessError(env, callbackInfo->ret_);
    if (callbackInfo->callback_) {
        napi_get_reference_value(env, callbackInfo->callback_, &callback);
        napi_call_function(env, undefined, callback, ARGS_SIZE_TWO, result, &returnVal);
        napi_delete_reference(env, callbackInfo->callback_);
        HILOG_DEBUG("complete function callback mode");
    } else {
        if (callbackInfo->ret_ == OHOS::Accessibility::RET_OK) {
            HILOG_DEBUG("GetConfigComplete callbackInfo->ret_ is RET_OK");
            napi_resolve_deferred(env, callbackInfo->deferred_, result[PARAM1]);
        } else {
            HILOG_DEBUG("GetConfigComplete callbackInfo->ret_ is not RET_OK");
            napi_reject_deferred(env, callbackInfo->deferred_, result[PARAM0]);
        }
    }
    napi_delete_async_work(env, callbackInfo->work_);
    delete callbackInfo;
    callbackInfo = nullptr;
}

void NAccessibilityConfig::GetScreenTouchConfigExecute(NAccessibilityConfigData* callbackInfo)
{
    auto &instance = OHOS::AccessibilityConfig::AccessibilityConfig::GetInstance();
    if (callbackInfo->id_ == OHOS::AccessibilityConfig::CONFIG_ID::CONFIG_CLICK_RESPONSE_TIME) {
        OHOS::AccessibilityConfig::CLICK_RESPONSE_TIME time;
        callbackInfo->ret_ = instance.GetClickResponseTime(time);
        callbackInfo->stringConfig_ = ConvertClickResponseTimeTypeToString(time);
    } else if (callbackInfo->id_ == OHOS::AccessibilityConfig::CONFIG_ID::CONFIG_IGNORE_REPEAT_CLICK_TIME) {
        OHOS::AccessibilityConfig::IGNORE_REPEAT_CLICK_TIME time;
        callbackInfo->ret_ = instance.GetIgnoreRepeatClickTime(time);
        callbackInfo->stringConfig_ = ConvertIgnoreRepeatClickTimeTypeToString(time);
    } else if (callbackInfo->id_ == OHOS::AccessibilityConfig::CONFIG_ID::CONFIG_IGNORE_REPEAT_CLICK_STATE) {
        callbackInfo->ret_ = instance.GetIgnoreRepeatClickState(callbackInfo->boolConfig_);
    }
}

void NAccessibilityConfig::GetConfigExecute(napi_env env, void* data)
{
    NAccessibilityConfigData* callbackInfo = static_cast<NAccessibilityConfigData*>(data);
    if (callbackInfo == nullptr) {
        HILOG_ERROR("callbackInfo is nullptr");
        return;
    }

    HILOG_DEBUG("callbackInfo->id_ = %{public}d", callbackInfo->id_);
#ifdef ACCESSIBILITY_EMULATOR_DEFINED
    Accessibility::ApiReportHelper reporter(GetConfigApiTag(callbackInfo->id_, GET_FLAG), REPORTER_THRESHOLD_VALUE);
#endif // ACCESSIBILITY_EMULATOR_DEFINED
    auto &instance = OHOS::AccessibilityConfig::AccessibilityConfig::GetInstance();
    if (callbackInfo->id_ == OHOS::AccessibilityConfig::CONFIG_ID::CONFIG_HIGH_CONTRAST_TEXT) {
        callbackInfo->ret_ = instance.GetHighContrastTextState(callbackInfo->boolConfig_);
    } else if (callbackInfo->id_ == OHOS::AccessibilityConfig::CONFIG_ID::CONFIG_DALTONIZATION_STATE) {
        callbackInfo->ret_ = instance.GetDaltonizationState(callbackInfo->boolConfig_);
    } else if (callbackInfo->id_ == OHOS::AccessibilityConfig::CONFIG_ID::CONFIG_INVERT_COLOR) {
        callbackInfo->ret_ = instance.GetInvertColorState(callbackInfo->boolConfig_);
    } else if (callbackInfo->id_ == OHOS::AccessibilityConfig::CONFIG_ID::CONFIG_ANIMATION_OFF) {
        callbackInfo->ret_ = instance.GetAnimationOffState(callbackInfo->boolConfig_);
    } else if (callbackInfo->id_ == OHOS::AccessibilityConfig::CONFIG_ID::CONFIG_SCREEN_MAGNIFICATION) {
        callbackInfo->ret_ = instance.GetScreenMagnificationState(callbackInfo->boolConfig_);
    } else if (callbackInfo->id_ == OHOS::AccessibilityConfig::CONFIG_ID::CONFIG_AUDIO_MONO) {
        callbackInfo->ret_ = instance.GetAudioMonoState(callbackInfo->boolConfig_);
    } else if (callbackInfo->id_ == OHOS::AccessibilityConfig::CONFIG_ID::CONFIG_MOUSE_KEY) {
        callbackInfo->ret_ = instance.GetMouseKeyState(callbackInfo->boolConfig_);
    } else if (callbackInfo->id_ == OHOS::AccessibilityConfig::CONFIG_ID::CONFIG_SHORT_KEY) {
        callbackInfo->ret_ = instance.GetShortKeyState(callbackInfo->boolConfig_);
    } else if (callbackInfo->id_ == OHOS::AccessibilityConfig::CONFIG_ID::CONFIG_CAPTION_STATE) {
        callbackInfo->ret_ = instance.GetCaptionsState(callbackInfo->boolConfig_, true);
    } else if (callbackInfo->id_ == OHOS::AccessibilityConfig::CONFIG_ID::CONFIG_MOUSE_AUTOCLICK) {
        callbackInfo->ret_ = instance.GetMouseAutoClick(callbackInfo->int32Config_);
    } else if (callbackInfo->id_ == OHOS::AccessibilityConfig::CONFIG_ID::CONFIG_AUDIO_BALANCE) {
        callbackInfo->ret_ = instance.GetAudioBalance(callbackInfo->floatConfig_);
    } else if (callbackInfo->id_ == OHOS::AccessibilityConfig::CONFIG_ID::CONFIG_BRIGHTNESS_DISCOUNT) {
        callbackInfo->ret_ = instance.GetBrightnessDiscount(callbackInfo->floatConfig_);
    } else if (callbackInfo->id_ == OHOS::AccessibilityConfig::CONFIG_ID::CONFIG_SHORT_KEY_TARGET) {
        callbackInfo->ret_ = instance.GetShortkeyTarget(callbackInfo->stringConfig_);
    } else if (callbackInfo->id_ == OHOS::AccessibilityConfig::CONFIG_ID::CONFIG_SHORT_KEY_MULTI_TARGET) {
        callbackInfo->ret_ = instance.GetShortkeyMultiTarget(callbackInfo->stringVectorConfig_);
    } else if (callbackInfo->id_ == OHOS::AccessibilityConfig::CONFIG_ID::CONFIG_CAPTION_STYLE) {
        callbackInfo->ret_ = instance.GetCaptionsProperty(callbackInfo->captionProperty_, true);
    } else if (callbackInfo->id_ == OHOS::AccessibilityConfig::CONFIG_ID::CONFIG_CONTENT_TIMEOUT) {
        uint32_t timeout = 0;
        callbackInfo->ret_ = instance.GetContentTimeout(timeout);
        callbackInfo->int32Config_ = static_cast<int32_t>(timeout);
    } else if (callbackInfo->id_ == OHOS::AccessibilityConfig::CONFIG_ID::CONFIG_DALTONIZATION_COLOR_FILTER) {
        OHOS::AccessibilityConfig::DALTONIZATION_TYPE type;
        callbackInfo->ret_ = instance.GetDaltonizationColorFilter(type);
        callbackInfo->stringConfig_ = ConvertDaltonizationTypeToString(type);
    }
#ifdef ACCESSIBILITY_EMULATOR_DEFINED
    reporter.setResult(callbackInfo->ret_);
#endif // ACCESSIBILITY_EMULATOR_DEFINED
    GetScreenTouchConfigExecute(callbackInfo);
}

NAccessibilityConfigData* NAccessibilityConfig::GetCallbackInfo(napi_env env, napi_callback_info info,
    napi_value* parameters, size_t& argc, NAccessibilityConfigClass*& obj)
{
    napi_value jsthis = nullptr;
    napi_get_cb_info(env, info, &argc, parameters, &jsthis, nullptr);

    napi_status status = napi_unwrap(env, jsthis, reinterpret_cast<void**>(&obj));
    if (status != napi_ok) {
        HILOG_ERROR("Failed to get unwrap obj");
        napi_value err = CreateBusinessError(env, OHOS::Accessibility::RET_ERR_FAILED);
        napi_throw(env, err);
        return nullptr;
    }
    if (!obj) {
        HILOG_ERROR("obj is nullptr");
        napi_value err = CreateBusinessError(env, OHOS::Accessibility::RET_ERR_NULLPTR);
        napi_throw(env, err);
        return nullptr;
    }
    HILOG_DEBUG("ConfigID = %{public}d", obj->GetConfigId());
    NAccessibilityConfigData* callbackInfo = new(std::nothrow) NAccessibilityConfigData();
    if (callbackInfo == nullptr) {
        HILOG_ERROR("callbackInfo is nullptr");
        napi_value err = CreateBusinessError(env, OHOS::Accessibility::RET_ERR_NULLPTR);
        napi_throw(env, err);
        return nullptr;
    }
    return callbackInfo;
}

bool NAccessibilityConfig::ParseConnectTimeoutData(napi_env env, NAccessibilityConfigData* callbackInfo,
    napi_value* parameters)
{
    int32_t timeout = 0;
    bool ret = ParseInt32(env, timeout, parameters[PARAM0]);
    callbackInfo->uint32Config_ = static_cast<uint32_t>(timeout);
    return ret;
}

bool NAccessibilityConfig::ParseMouseAutoClickData(napi_env env, NAccessibilityConfigData* callbackInfo,
    napi_value* parameters)
{
    int32_t time = 0;
    bool ret = ParseInt32(env, time, parameters[PARAM0]);
    callbackInfo->int32Config_ = time;
    return ret;
}

bool NAccessibilityConfig::SetConfigParseBoolData(napi_env env, NAccessibilityConfigData* callbackInfo,
    napi_value* parameters)
{
    bool state = false;
    bool ret = ParseBool(env, state, parameters[PARAM0]);
    callbackInfo->boolConfig_ = state;
    return ret;
}

bool NAccessibilityConfig::SetConfigParseData(napi_env env, NAccessibilityConfigClass* obj,
    NAccessibilityConfigData* callbackInfo, napi_value* parameters, size_t argc)
{
    bool ret = false;
    switch (obj->GetConfigId()) {
        case OHOS::AccessibilityConfig::CONFIG_ID::CONFIG_HIGH_CONTRAST_TEXT:
        case OHOS::AccessibilityConfig::CONFIG_ID::CONFIG_INVERT_COLOR:
        case OHOS::AccessibilityConfig::CONFIG_ID::CONFIG_ANIMATION_OFF:
        case OHOS::AccessibilityConfig::CONFIG_ID::CONFIG_SCREEN_MAGNIFICATION:
        case OHOS::AccessibilityConfig::CONFIG_ID::CONFIG_AUDIO_MONO:
        case OHOS::AccessibilityConfig::CONFIG_ID::CONFIG_MOUSE_KEY:
        case OHOS::AccessibilityConfig::CONFIG_ID::CONFIG_SHORT_KEY:
        case OHOS::AccessibilityConfig::CONFIG_ID::CONFIG_CAPTION_STATE:
        case OHOS::AccessibilityConfig::CONFIG_ID::CONFIG_DALTONIZATION_STATE:
        case OHOS::AccessibilityConfig::CONFIG_ID::CONFIG_IGNORE_REPEAT_CLICK_STATE:
            return SetConfigParseBoolData(env, callbackInfo, parameters);
        case OHOS::AccessibilityConfig::CONFIG_ID::CONFIG_CONTENT_TIMEOUT:
            return ParseConnectTimeoutData(env, callbackInfo, parameters);
        case OHOS::AccessibilityConfig::CONFIG_ID::CONFIG_MOUSE_AUTOCLICK:
            return ParseMouseAutoClickData(env, callbackInfo, parameters);
        case OHOS::AccessibilityConfig::CONFIG_ID::CONFIG_AUDIO_BALANCE:
        case OHOS::AccessibilityConfig::CONFIG_ID::CONFIG_BRIGHTNESS_DISCOUNT:
            {
                double doubleTemp = 0;
                ret = ParseDouble(env, doubleTemp, parameters[PARAM0]);
                callbackInfo->floatConfig_ = static_cast<float>(doubleTemp);
            }
            break;
        case OHOS::AccessibilityConfig::CONFIG_ID::CONFIG_DALTONIZATION_COLOR_FILTER:
        case OHOS::AccessibilityConfig::CONFIG_ID::CONFIG_SHORT_KEY_TARGET:
        case OHOS::AccessibilityConfig::CONFIG_ID::CONFIG_CLICK_RESPONSE_TIME:
        case OHOS::AccessibilityConfig::CONFIG_ID::CONFIG_IGNORE_REPEAT_CLICK_TIME:
            {
                std::string target = "";
                ret = ParseString(env, target, parameters[PARAM0]) && target.length() > 0;
                callbackInfo->stringConfig_ = target;
            }
            break;
        case OHOS::AccessibilityConfig::CONFIG_ID::CONFIG_SHORT_KEY_MULTI_TARGET:
            {
                std::vector<std::string> stringArray;
                ConvertStringArrayJSToNAPICommon(env, parameters[PARAM0], stringArray);
                callbackInfo->stringVectorConfig_ = stringArray;
                return true;
            }
        case OHOS::AccessibilityConfig::CONFIG_ID::CONFIG_CAPTION_STYLE:
            return ConvertObjToCaptionProperty(env, parameters[PARAM0], &callbackInfo->captionProperty_);
        default:
            break;
    }
    return ret;
}

napi_value NAccessibilityConfig::SetConfig(napi_env env, napi_callback_info info)
{
    HILOG_DEBUG();
    NAccessibilityConfigClass* obj;
    size_t argc = ARGS_SIZE_TWO;
    napi_value parameters[ARGS_SIZE_TWO] = {0};
    NAccessibilityConfigData* callbackInfo = GetCallbackInfo(env, info, parameters, argc, obj);
    if (callbackInfo == nullptr) {
        return nullptr;
    }

    OHOS::Accessibility::RetError errCode = OHOS::Accessibility::RET_OK;
    if (argc < ARGS_SIZE_TWO - 1) {
        HILOG_ERROR("argc is invalid: %{public}zu", argc);
        errCode = OHOS::Accessibility::RET_ERR_INVALID_PARAM;
    }

    if (errCode == OHOS::Accessibility::RET_OK) {
        if (!SetConfigParseData(env, obj, callbackInfo, parameters, argc)) {
            errCode = OHOS::Accessibility::RET_ERR_INVALID_PARAM;
        }
    }

    if (errCode == OHOS::Accessibility::RET_ERR_INVALID_PARAM) {
        delete callbackInfo;
        callbackInfo = nullptr;
        napi_value err = CreateBusinessError(env, errCode);
        HILOG_ERROR("SetConfig invalid param");
        napi_throw(env, err);
        return nullptr;
    }
    callbackInfo->id_ = obj->GetConfigId();

    // parse function if it needs
    napi_value promise = nullptr;
    if (argc >= ARGS_SIZE_TWO && CheckJsFunction(env, parameters[PARAM1])) {
        napi_create_reference(env, parameters[PARAM1], 1, &callbackInfo->callback_);
        napi_get_undefined(env, &promise);
    } else {
        napi_create_promise(env, &callbackInfo->deferred_, &promise);
    }
    napi_value resource = nullptr;
    napi_create_string_utf8(env, "SetConfig", NAPI_AUTO_LENGTH, &resource);

    auto ret = napi_create_async_work(env, nullptr, resource,
        // Execute async to call c++ function
        NAccessibilityConfig::SetConfigExecute,
        // Execute the complete function
        NAccessibilityConfig::AsyncWorkComplete,
        reinterpret_cast<void*>(callbackInfo),
        &callbackInfo->work_);
    if (ret != napi_ok) {
        delete callbackInfo;
        callbackInfo = nullptr;
        HILOG_ERROR("Failed to create async work for SetConfig");
        return nullptr;
    }
    napi_queue_async_work_with_qos(env, callbackInfo->work_, napi_qos_user_initiated);
    return promise;
}

napi_value NAccessibilityConfig::GetConfig(napi_env env, napi_callback_info info)
{
    HILOG_DEBUG();
    size_t argc = ARGS_SIZE_ONE;
    napi_value parameters[ARGS_SIZE_ONE] = {0};
    napi_value jsthis = nullptr;
    napi_get_cb_info(env, info, &argc, parameters, &jsthis, nullptr);

    NAccessibilityConfigClass* obj;
    napi_status status = napi_unwrap(env, jsthis, reinterpret_cast<void**>(&obj));
    if (status != napi_ok) {
        HILOG_ERROR("Failed to get unwrap obj");
        napi_value err = CreateBusinessError(env, OHOS::Accessibility::RET_ERR_FAILED);
        napi_throw(env, err);
        return nullptr;
    }
    if (!obj) {
        HILOG_ERROR("obj is nullptr");
        napi_value err = CreateBusinessError(env, OHOS::Accessibility::RET_ERR_NULLPTR);
        napi_throw(env, err);
        return nullptr;
    }
    HILOG_DEBUG("ConfigID = %{public}d", obj->GetConfigId());
    
    NAccessibilityConfigData* callbackInfo = new(std::nothrow) NAccessibilityConfigData();
    if (callbackInfo == nullptr) {
        HILOG_ERROR("callbackInfo is nullptr");
        napi_value err = CreateBusinessError(env, OHOS::Accessibility::RET_ERR_NULLPTR);
        napi_throw(env, err);
        return nullptr;
    }
    callbackInfo->id_ = obj->GetConfigId();

    // parse function if it needs
    napi_value promise = nullptr;
    if (argc >= ARGS_SIZE_ONE && CheckJsFunction(env, parameters[PARAM0])) {
        napi_create_reference(env, parameters[PARAM0], 1, &callbackInfo->callback_);
        napi_get_undefined(env, &promise);
    } else {
        napi_create_promise(env, &callbackInfo->deferred_, &promise);
    }
    napi_value resource = nullptr;
    napi_create_string_utf8(env, "GetConfig", NAPI_AUTO_LENGTH, &resource);

    auto ret = napi_create_async_work(env, nullptr, resource,
        // Execute async to call c++ function
        NAccessibilityConfig::GetConfigExecute,
        // Execute the complete function
        NAccessibilityConfig::GetConfigComplete,
        reinterpret_cast<void*>(callbackInfo),
        &callbackInfo->work_);
    if (ret != napi_ok) {
        delete callbackInfo;
        callbackInfo = nullptr;
        HILOG_ERROR("Failed to create async work for GetConfig");
        return nullptr;
    }
    napi_queue_async_work_with_qos(env, callbackInfo->work_, napi_qos_user_initiated);
    return promise;
}

napi_value NAccessibilityConfig::SubscribeConfigObserver(napi_env env, napi_callback_info info)
{
    HILOG_DEBUG();
    if (!IsAvailable(env, info)) {
        return nullptr;
    }
    size_t argc = ARGS_SIZE_ONE;
    napi_value parameters[ARGS_SIZE_ONE] = {0};
    napi_value jsthis = nullptr;
    napi_get_cb_info(env, info, &argc, parameters, &jsthis, nullptr);
    NAccessibilityConfigClass* obj;
    napi_status status = napi_unwrap(env, jsthis, reinterpret_cast<void**>(&obj));
    if (status != napi_ok) {
        HILOG_ERROR("Failed to get unwrap obj");
        napi_value err = CreateBusinessError(env, OHOS::Accessibility::RET_ERR_FAILED);
        napi_throw(env, err);
        return nullptr;
    }
    if (!obj) {
        HILOG_ERROR("obj is nullptr");
        napi_value err = CreateBusinessError(env, OHOS::Accessibility::RET_ERR_NULLPTR);
        napi_throw(env, err);
        return nullptr;
    }

    OHOS::Accessibility::RetError errCode = OHOS::Accessibility::RET_OK;
    if (argc < ARGS_SIZE_ONE) {
        HILOG_ERROR("argc is invalid: %{public}zu", argc);
        errCode = OHOS::Accessibility::RET_ERR_INVALID_PARAM;
    }

    if (errCode == OHOS::Accessibility::RET_OK) {
        napi_valuetype valueType = napi_null;
        napi_typeof(env, parameters[PARAM0], &valueType);
        if (valueType != napi_function) {
            HILOG_ERROR("parameters[PARAM1] format is wrong");
            errCode = OHOS::Accessibility::RET_ERR_INVALID_PARAM;
        }
    }

    if (errCode == OHOS::Accessibility::RET_ERR_INVALID_PARAM) {
        napi_value err = CreateBusinessError(env, errCode);
        HILOG_ERROR("invalid param");
        napi_throw(env, err);
        return nullptr;
    }
#ifdef ACCESSIBILITY_EMULATOR_DEFINED
    Accessibility::ApiReportHelper reporter("AccessibilityConfig.Impl.SubscribeConfigObserver");
#endif // ACCESSIBILITY_EMULATOR_DEFINED
    configObservers_->SubscribeObserver(env, obj->GetConfigId(), parameters[PARAM0]);
    return nullptr;
}

napi_value NAccessibilityConfig::UnSubscribeConfigObserver(napi_env env, napi_callback_info info)
{
    HILOG_DEBUG();
    if (!IsAvailable(env, info)) {
        return nullptr;
    }
    napi_value jsthis = nullptr;
    size_t argc = ARGS_SIZE_ONE;
    napi_value parameters[ARGS_SIZE_ONE] = {0};
    napi_get_cb_info(env, info, &argc, parameters, &jsthis, nullptr);
    NAccessibilityConfigClass* obj;
    napi_status status = napi_unwrap(env, jsthis, reinterpret_cast<void**>(&obj));
    if (status != napi_ok) {
        HILOG_ERROR("Failed to get unwrap obj");
        napi_value err = CreateBusinessError(env, OHOS::Accessibility::RET_ERR_FAILED);
        napi_throw(env, err);
        return nullptr;
    }
    if (!obj) {
        HILOG_ERROR("obj is nullptr");
        napi_value err = CreateBusinessError(env, OHOS::Accessibility::RET_ERR_NULLPTR);
        napi_throw(env, err);
        return nullptr;
    }
#ifdef ACCESSIBILITY_EMULATOR_DEFINED
    Accessibility::ApiReportHelper reporter("AccessibilityConfig.Impl.UnsubscribeConfigObserver");
#endif // ACCESSIBILITY_EMULATOR_DEFINED
    if (argc >= ARGS_SIZE_ONE && CheckJsFunction(env, parameters[PARAM0])) {
        configObservers_->UnsubscribeObserver(env, obj->GetConfigId(), parameters[PARAM0]);
    } else {
        configObservers_->UnsubscribeObservers(obj->GetConfigId());
    }

    return nullptr;
}

void EnableAbilityListsObserver::OnEnableAbilityListsStateChanged()
{
    HILOG_DEBUG();
    std::shared_ptr<AccessibilityCallbackInfo> callbackInfo = std::make_shared<AccessibilityCallbackInfo>();
    if (callbackInfo == nullptr) {
        HILOG_ERROR("Failed to create callbackInfo.");
        return;
    }
    callbackInfo->env_ = env_;
    callbackInfo->ref_ = callback_;
    auto task = [callbackInfo]() {
        if (callbackInfo == nullptr) {
            return;
        }
        napi_env env = callbackInfo->env_;
        auto closeScope = [env](napi_handle_scope scope) {
            napi_close_handle_scope(env, scope);
        };
        std::unique_ptr<napi_handle_scope__, decltype(closeScope)> scope(
            OHOS::Accessibility::TmpOpenScope(callbackInfo->env_), closeScope);
        napi_value handler = nullptr;
        napi_value callResult = nullptr;
        napi_value jsEvent = nullptr;
        napi_value undefined = nullptr;
        napi_get_reference_value(callbackInfo->env_, callbackInfo->ref_, &handler);
        napi_get_undefined(callbackInfo->env_, &undefined);
        napi_call_function(callbackInfo->env_, undefined, handler, 1, &jsEvent, &callResult);
    };
    if (napi_send_event(env_, task, napi_eprio_high, "OnEnableAbilityListsStateChanged") != napi_status::napi_ok) {
        HILOG_ERROR("failed to send event");
    }
}

void EnableAbilityCallbackObserver::OnEnableAbilityRemoteDied(const std::string& name)
{
    HILOG_DEBUG();
    std::shared_ptr<AccessibilityCallbackInfo> callbackInfo =
        std::make_shared<AccessibilityCallbackInfo>();
    if (callbackInfo == nullptr) {
        HILOG_ERROR("callbackInfo is nullptr");
        return;
    }

    callbackInfo->env_ = env_;
    callbackInfo->ref_ = notifyCallback_;

    auto task = [callbackInfo] () {
        napi_env env = callbackInfo->env_;
        auto closeScope = [env](napi_handle_scope scope) {
            napi_close_handle_scope(env, scope);
        };
        std::unique_ptr<napi_handle_scope__, decltype(closeScope)> scopes(
            OHOS::Accessibility::TmpOpenScope(callbackInfo->env_), closeScope);
        napi_value handler = nullptr;
        napi_value callResult = nullptr;
        napi_value undefined = nullptr;
        napi_get_reference_value(callbackInfo->env_, callbackInfo->ref_, &handler);
        napi_get_undefined(callbackInfo->env_, &undefined);
        napi_call_function(callbackInfo->env_, undefined, handler, 0, nullptr, &callResult);
    };
    int ret = napi_send_event(env_, task, napi_eprio_high, "OnEnableAbilityListsRemoteDiedWork");
    if (ret != napi_status::napi_ok) {
        HILOG_ERROR("failed to send event");
    }
}

void EnableAbilityListsObserverImpl::SubscribeToFramework()
{
#ifdef ACCESSIBILITY_EMULATOR_DEFINED
    Accessibility::ApiReportHelper reporter("AccessibilityConfig.Impl.SubscribeEnableAbilityListsObserver");
#endif // ACCESSIBILITY_EMULATOR_DEFINED
    auto &instance = OHOS::AccessibilityConfig::AccessibilityConfig::GetInstance();
    instance.SubscribeEnableAbilityListsObserver(shared_from_this());
}

void EnableAbilityListsObserverImpl::UnsubscribeFromFramework()
{
#ifdef ACCESSIBILITY_EMULATOR_DEFINED
    Accessibility::ApiReportHelper reporter("AccessibilityConfig.Impl.UnsubscribeEnableAbilityListsObserver");
#endif // ACCESSIBILITY_EMULATOR_DEFINED
    HILOG_INFO("UnsubscribeFromFramework");
    auto &instance = OHOS::AccessibilityConfig::AccessibilityConfig::GetInstance();
    instance.UnsubscribeEnableAbilityListsObserver(shared_from_this());
}

void EnableAbilityListsObserverImpl::OnEnableAbilityListsStateChanged()
{
    HILOG_DEBUG();
    std::lock_guard<ffrt::mutex> lock(mutex_);
    for (auto &observer : enableAbilityListsObservers_) {
        observer->OnEnableAbilityListsStateChanged();
    }
}

void EnableAbilityListsObserverImpl::OnInstallAbilityListsStateChanged()
{
    HILOG_DEBUG();
    std::lock_guard<ffrt::mutex> lock(mutex_);
    for (auto &observer : installAbilityListsObservers_) {
        if (observer) {
            observer->OnEnableAbilityListsStateChanged();
        } else {
            HILOG_ERROR("observer is null");
        }
    }
}

void EnableAbilityListsObserverImpl::SubscribeObserver(napi_env env, napi_value observer)
{
    HILOG_DEBUG();
    std::lock_guard<ffrt::mutex> lock(mutex_);
    for (auto iter = enableAbilityListsObservers_.begin(); iter != enableAbilityListsObservers_.end();) {
        if (CheckObserverEqual(env, observer, (*iter)->env_, (*iter)->callback_)) {
            HILOG_DEBUG("Observer exist");
            return;
        } else {
            iter++;
        }
    }

    napi_ref callback = nullptr;
    napi_status status = napi_create_reference(env, observer, 1, &callback);
    if (status != napi_ok || callback == nullptr) {
        HILOG_ERROR("napi_create_reference failed");
        return;
    }
    std::shared_ptr<EnableAbilityListsObserver> observerPtr =
        std::make_shared<EnableAbilityListsObserver>(env, callback);

    enableAbilityListsObservers_.emplace_back(observerPtr);
    HILOG_DEBUG("observer size%{public}zu", enableAbilityListsObservers_.size());
}

void EnableAbilityCallbackObserverImpl::OnEnableAbilityRemoteDied(const std::string& name)
{
    HILOG_DEBUG("name: %{public}s", name.c_str());
    std::lock_guard<ffrt::mutex> lock(mutex_);
    auto iter = enableAbilityCallbackObservers_.find(name);
    if (iter != enableAbilityCallbackObservers_.end()) {
        std::shared_ptr<EnableAbilityCallbackObserver> observerPtr;
        observerPtr = iter->second;
        if (observerPtr == nullptr) {
            HILOG_ERROR("observerPtr is nullptr.");
            return;
        }
        observerPtr->OnEnableAbilityRemoteDied(name);
        DeleteObserverReference(observerPtr->env_, observerPtr);
        enableAbilityCallbackObservers_.erase(iter);
        return;
    }
}

void EnableAbilityCallbackObserverImpl::SubscribeObserver(napi_env env, const std::string& name, napi_value observer)
{
    HILOG_DEBUG("name: %{public}s", name.c_str());
    std::lock_guard<ffrt::mutex> lock(mutex_);
    if (enableAbilityCallbackObservers_.find(name) != enableAbilityCallbackObservers_.end()) {
        HILOG_DEBUG("Observer exist");
        return;
    }
    napi_ref notifyCallback = nullptr;
    napi_status status = napi_create_reference(env, observer, 1, &notifyCallback);
    if (status != napi_ok || notifyCallback == nullptr) {
        HILOG_ERROR("napi_create_reference failed");
        return;
    }
    std::shared_ptr<EnableAbilityCallbackObserver> observerPtr =
        std::make_shared<EnableAbilityCallbackObserver>(env, notifyCallback);
    enableAbilityCallbackObservers_[name] = observerPtr;
    HILOG_DEBUG("observer size%{public}zu", enableAbilityCallbackObservers_.size());
}

void EnableAbilityCallbackObserverImpl::UnsubscribeObserver(napi_env env, const std::string& name)
{
    HILOG_DEBUG();
    std::lock_guard<ffrt::mutex> lock(mutex_);
    auto iter = enableAbilityCallbackObservers_.find(name);
    if (iter != enableAbilityCallbackObservers_.end()) {
        DeleteObserverReference(iter->second->env_, iter->second);
        enableAbilityCallbackObservers_.erase(iter);
        return;
    }
}

void EnableAbilityCallbackObserverImpl::SubscribeToFramework()
{
    auto &instance = OHOS::AccessibilityConfig::AccessibilityConfig::GetInstance();
    instance.SubscribeEnableAbilityCallbackObserver(shared_from_this());
}

void EnableAbilityCallbackObserverImpl::UnsubscribeFromFramework()
{
    HILOG_INFO("UnsubscribeFromFramework");
    auto &instance = OHOS::AccessibilityConfig::AccessibilityConfig::GetInstance();
    instance.UnsubscribeEnableAbilityCallbackObserver(shared_from_this());
}

void EnableAbilityCallbackObserverImpl::DeleteObserverReference(
    napi_env env, std::shared_ptr<EnableAbilityCallbackObserver> observer)
{
    if (observer == nullptr) {
        return;
    }
    SendDeleteReferenceEvent(env, observer->env_, observer->notifyCallback_,
        "EnableAbilityCallback_DeleteObserverReference");
}

void EnableAbilityListsObserverImpl::SubscribeInstallObserver(napi_env env, napi_value observer)
{
    HILOG_DEBUG();
    std::lock_guard<ffrt::mutex> lock(mutex_);
    for (auto iter = installAbilityListsObservers_.begin(); iter != installAbilityListsObservers_.end(); iter++) {
        if (CheckObserverEqual(env, observer, (*iter)->env_, (*iter)->callback_)) {
            HILOG_DEBUG("Observer exist");
            return;
        }
    }

    napi_ref callback = nullptr;
    napi_status status = napi_create_reference(env, observer, 1, &callback);
    if (status != napi_ok || callback == nullptr) {
        HILOG_ERROR("napi_create_reference failed");
        return;
    }
    std::shared_ptr<EnableAbilityListsObserver> observerPtr =
        std::make_shared<EnableAbilityListsObserver>(env, callback);

    installAbilityListsObservers_.emplace_back(observerPtr);
    HILOG_DEBUG("observer size%{public}zu", installAbilityListsObservers_.size());
}

void EnableAbilityListsObserverImpl::UnsubscribeObserver(napi_env env, napi_value observer)
{
    HILOG_DEBUG();
    std::lock_guard<ffrt::mutex> lock(mutex_);
    for (auto iter = enableAbilityListsObservers_.begin(); iter != enableAbilityListsObservers_.end();) {
        if (CheckObserverEqual(env, observer, (*iter)->env_, (*iter)->callback_)) {
            DeleteObserverReference(env, *iter);
            enableAbilityListsObservers_.erase(iter);
            return;
        } else {
            iter++;
        }
    }
}

void EnableAbilityListsObserverImpl::UnsubscribeObservers()
{
    HILOG_INFO("SubEvent op=off_all  kit=AccessibilityKit  event=enabledAccessibilityExtensionListChange");
    std::lock_guard<ffrt::mutex> lock(mutex_);
    for (auto iter = enableAbilityListsObservers_.begin(); iter != enableAbilityListsObservers_.end();) {
        DeleteObserverReference((*iter)->env_, *iter);
        iter = enableAbilityListsObservers_.erase(iter);
    }
}

void EnableAbilityListsObserverImpl::UnsubscribeInstallObserver(napi_env env, napi_value observer)
{
    HILOG_DEBUG();
    std::lock_guard<ffrt::mutex> lock(mutex_);
    for (auto iter = installAbilityListsObservers_.begin(); iter != installAbilityListsObservers_.end(); iter++) {
        if (CheckObserverEqual(env, observer, (*iter)->env_, (*iter)->callback_)) {
            DeleteObserverReference(env, *iter);
            installAbilityListsObservers_.erase(iter);
            return;
        }
    }
}

void EnableAbilityListsObserverImpl::UnsubscribeInstallObservers()
{
    HILOG_INFO("SubEvent op=off_all  kit=AccessibilityKit  event=installedAccessibilityListChange");
    std::lock_guard<ffrt::mutex> lock(mutex_);
    for (auto iter = installAbilityListsObservers_.begin(); iter != installAbilityListsObservers_.end();) {
        DeleteObserverReference((*iter)->env_, *iter);
        iter = installAbilityListsObservers_.erase(iter);
    }
}

void EnableAbilityListsObserverImpl::DeleteObserverReference(
    napi_env env, std::shared_ptr<EnableAbilityListsObserver> observer)
{
    if (observer == nullptr) {
        return;
    }
    SendDeleteReferenceEvent(env, observer->env_, observer->callback_,
        "EnableAbilityLists_DeleteObserverReference");
}

napi_value NAccessibilityConfig::SubscribeSelfSeniorMode(napi_env env, napi_callback_info info)
{
    HILOG_INFO();
#ifdef ACCESSIBILITY_EMULATOR_DEFINED
    Accessibility::ApiReportHelper reporter("AccessibilityConfig.SubscribeSelfSeniorMode");
#endif // ACCESSIBILITY_EMULATOR_DEFINED
    if (!IsAvailable(env, info)) {
        return nullptr;
    }
    size_t argc = ARGS_SIZE_ONE;
    napi_value parameters[ARGS_SIZE_ONE] = {0};
    napi_get_cb_info(env, info, &argc, parameters, nullptr, nullptr);

    if (argc < ARGS_SIZE_ONE) {
        HILOG_ERROR("SubscribeSelfSeniorMode argc is invalid: %{public}zu", argc);
        napi_value err = CreateBusinessError(env, OHOS::Accessibility::RET_ERR_INVALID_PARAM);
        napi_throw(env, err);
        return nullptr;
    }

    napi_valuetype valueType = napi_null;
    napi_typeof(env, parameters[PARAM0], &valueType);
    if (valueType != napi_function) {
        HILOG_ERROR("parameters[PARAM0] format is wrong");
        napi_value err = CreateBusinessError(env, OHOS::Accessibility::RET_ERR_INVALID_PARAM);
        napi_throw(env, err);
        return nullptr;
    }

    seniorModeStateObservers_->SubscribeObserver(env, parameters[PARAM0]);
    return nullptr;
}

napi_value NAccessibilityConfig::UnsubscribeSelfSeniorMode(napi_env env, napi_callback_info info)
{
    HILOG_INFO();
#ifdef ACCESSIBILITY_EMULATOR_DEFINED
    Accessibility::ApiReportHelper reporter("AccessibilityConfig.UnsubscribeSelfSeniorMode");
#endif // ACCESSIBILITY_EMULATOR_DEFINED
    if (!IsAvailable(env, info)) {
        return nullptr;
    }
    size_t argc = ARGS_SIZE_ONE;
    napi_value parameters[ARGS_SIZE_ONE] = {0};
    napi_get_cb_info(env, info, &argc, parameters, nullptr, nullptr);

    if (argc < ARGS_SIZE_ONE) {
        seniorModeStateObservers_->UnsubscribeObservers();
        return nullptr;
    }

    napi_valuetype valueType = napi_null;
    napi_typeof(env, parameters[PARAM0], &valueType);
    if (valueType != napi_function) {
        HILOG_ERROR("parameters[PARAM0] format is wrong");
        napi_value err = CreateBusinessError(env, OHOS::Accessibility::RET_ERR_INVALID_PARAM);
        napi_throw(env, err);
        return nullptr;
    }

    seniorModeStateObservers_->UnsubscribeObserver(env, parameters[PARAM0]);
    return nullptr;
}

bool NAccessibilityConfig::ParseGetSeniorModeParam(napi_env env, napi_callback_info info,
    std::string &bundleName, int32_t &appIndex)
{
    size_t argc = ARGS_SIZE_TWO;
    napi_value parameters[ARGS_SIZE_TWO] = {0};
    napi_get_cb_info(env, info, &argc, parameters, nullptr, nullptr);

    if (argc < ARGS_SIZE_ONE) {
        HILOG_ERROR("GetSeniorModeStateForApp argc is invalid: %{public}zu", argc);
        return false;
    }

    if (!ParseString(env, bundleName, parameters[PARAM0])) {
        HILOG_ERROR("Failed to parse bundleName");
        return false;
    }

    if (argc >= ARGS_SIZE_TWO) {
        return ParseInt32(env, appIndex, parameters[PARAM1]);
    }
    return true;
}

napi_value NAccessibilityConfig::GetSeniorModeStateForApp(napi_env env, napi_callback_info info)
{
    HILOG_INFO();
#ifdef ACCESSIBILITY_EMULATOR_DEFINED
    Accessibility::ApiReportHelper reporter("AccessibilityConfig.GetSeniorModeStateForApp");
#endif // ACCESSIBILITY_EMULATOR_DEFINED
    NAccessibilityConfigData* callbackInfo = new(std::nothrow) NAccessibilityConfigData();
    if (callbackInfo == nullptr) {
        HILOG_ERROR("Failed to create callbackInfo.");
        napi_value err = CreateBusinessError(env, OHOS::Accessibility::RET_ERR_NULLPTR);
        napi_throw(env, err);
        return nullptr;
    }

    if (!ParseGetSeniorModeParam(env, info, callbackInfo->stringConfig_, callbackInfo->int32Config_)) {
        HILOG_ERROR("Failed to parse param");
        delete callbackInfo;
        callbackInfo = nullptr;
        napi_value err = CreateBusinessError(env, OHOS::Accessibility::RET_ERR_INVALID_PARAM);
        napi_throw(env, err);
        return nullptr;
    }

    napi_value promise = nullptr;
    napi_create_promise(env, &callbackInfo->deferred_, &promise);
    napi_value resource = nullptr;
    napi_create_string_utf8(env, "GetSeniorModeStateForApp", NAPI_AUTO_LENGTH, &resource);

    auto ret = napi_create_async_work(env, nullptr, resource,
        [](napi_env env, void* data) {
            NAccessibilityConfigData* callbackInfo = static_cast<NAccessibilityConfigData*>(data);
            auto &instance = OHOS::AccessibilityConfig::AccessibilityConfig::GetInstance();
            if (callbackInfo) {
                callbackInfo->ret_ = instance.GetSeniorModeStateForApp(callbackInfo->stringConfig_,
                    callbackInfo->int32Config_, callbackInfo->boolConfig_);
            }
            HILOG_INFO("GetSeniorModeStateForApp result[%{public}d]", callbackInfo->boolConfig_);
        },
        NAccessibilityConfig::GetSeniorModeStateComplete,
        reinterpret_cast<void*>(callbackInfo), &callbackInfo->work_);
    if (ret != napi_ok) {
        delete callbackInfo;
        callbackInfo = nullptr;
        HILOG_ERROR("failed to create async work.");
        napi_value err = CreateBusinessError(env, OHOS::Accessibility::RET_ERR_FAILED);
        napi_throw(env, err);
        return nullptr;
    }

    napi_queue_async_work_with_qos(env, callbackInfo->work_, napi_qos_user_initiated);
    return promise;
}

void NAccessibilityConfig::GetSeniorModeStateComplete(napi_env env, napi_status status, void* data)
{
    NAccessibilityConfigData* callbackInfo = static_cast<NAccessibilityConfigData*>(data);
    napi_value result[ARGS_SIZE_TWO] = {0};
    napi_value undefined = 0;
    napi_get_undefined(env, &undefined);

    result[PARAM0] = CreateBusinessError(env, callbackInfo->ret_);
    NAPI_CALL_RETURN_VOID(env, napi_get_boolean(env, callbackInfo->boolConfig_, &result[PARAM1]));

    if (callbackInfo->ret_ == OHOS::Accessibility::RET_OK) {
        HILOG_DEBUG("GetSeniorModeStateForApp callbackInfo->ret_ is RET_OK");
        napi_resolve_deferred(env, callbackInfo->deferred_, result[PARAM1]);
    } else {
        HILOG_DEBUG("GetSeniorModeStateForApp callbackInfo->ret_ is not RET_OK");
        napi_reject_deferred(env, callbackInfo->deferred_, result[PARAM0]);
    }

    napi_delete_async_work(env, callbackInfo->work_);
    delete callbackInfo;
    callbackInfo = nullptr;
}


OHOS::Accessibility::RetError NAccessibilityConfig::ParseSeniorModeInfos(napi_env env, napi_callback_info info,
    std::vector<OHOS::AccessibilityConfig::AccessibilityBundleSeniorModeInfo> &seniorModeInfos)
{
    size_t argc = ARGS_SIZE_TWO;
    napi_value parameters[ARGS_SIZE_TWO] = {0};
    napi_get_cb_info(env, info, &argc, parameters, nullptr, nullptr);
    if (argc < ARGS_SIZE_ONE) {
        HILOG_ERROR("SetSeniorModeStateForApp argc is invalid: %{public}zu", argc);
        return OHOS::Accessibility::RET_ERR_INVALID_PARAM;
    }
    bool isArray = false;
    if (napi_is_array(env, parameters[PARAM0], &isArray) != napi_ok || isArray == false) {
        HILOG_ERROR("parameter is not an array.");
        return OHOS::Accessibility::RET_ERR_INVALID_PARAM;
    }
    uint32_t arrayLength = 0;
    if (napi_get_array_length(env, parameters[PARAM0], &arrayLength) != napi_ok) {
        HILOG_ERROR("get array length failed.");
        return OHOS::Accessibility::RET_ERR_INVALID_PARAM;
    }
    for (uint32_t i = 0; i < arrayLength; i++) {
        napi_value element = nullptr;
        if (napi_get_element(env, parameters[PARAM0], i, &element) != napi_ok) {
            HILOG_ERROR("get element failed at index: %{public}u", i);
            return OHOS::Accessibility::RET_ERR_INVALID_PARAM;
        }
        OHOS::AccessibilityConfig::AccessibilityBundleSeniorModeInfo modeInfo;
        if (ParseResourceBundleNameFromNAPI(env, element, modeInfo.bundleName_) != napi_ok) {
            HILOG_ERROR("parse bundleName failed.");
            return OHOS::Accessibility::RET_ERR_INVALID_PARAM;
        }
        if (ParseSeniorModeStateFromNAPI(env, element, modeInfo.seniorModeState_) != napi_ok) {
            HILOG_ERROR("parse senior mode state failed.");
            return OHOS::Accessibility::RET_ERR_INVALID_PARAM;
        }
        if (ParseAppIndexFromNAPI(env, element, modeInfo.appIndex_) != napi_ok) {
            HILOG_ERROR("parse appIndex failed.");
            return OHOS::Accessibility::RET_ERR_INVALID_PARAM;
        }
        if (modeInfo.appIndex_ < 0) {
            HILOG_ERROR("appIndex < 0");
            return OHOS::Accessibility::RET_ERR_INVILID_APPINDEX;
        }
        seniorModeInfos.push_back(modeInfo);
    }
    return OHOS::Accessibility::RET_OK;
}

napi_value NAccessibilityConfig::SetSeniorModeStateForApp(napi_env env, napi_callback_info info)
{
    HILOG_INFO();
    NAccessibilityConfigData* callbackInfo = new(std::nothrow) NAccessibilityConfigData();
    if (callbackInfo == nullptr) {
        HILOG_ERROR("Failed to create callbackInfo.");
        napi_value err = CreateBusinessError(env, OHOS::Accessibility::RET_ERR_NULLPTR);
        napi_throw(env, err);
        return nullptr;
    }
    auto retCode = ParseSeniorModeInfos(env, info, callbackInfo->seniorModeInfos_);
    if (retCode != OHOS::Accessibility::RET_OK) {
        HILOG_ERROR("Failed to parse seniorModeInfo");
        delete callbackInfo;
        callbackInfo = nullptr;
        napi_value err = CreateBusinessError(env, retCode);
        napi_throw(env, err);
        return nullptr;
    }
    napi_value promise = nullptr;
    napi_create_promise(env, &callbackInfo->deferred_, &promise);
    napi_value resource = nullptr;
    napi_create_string_utf8(env, "SetSeniorModeStateForApp", NAPI_AUTO_LENGTH, &resource);

    auto ret = napi_create_async_work(env, nullptr, resource,
        [](napi_env env, void* data) {
            NAccessibilityConfigData* callbackInfo = static_cast<NAccessibilityConfigData*>(data);
            auto &instance = OHOS::AccessibilityConfig::AccessibilityConfig::GetInstance();
            if (callbackInfo) {
                callbackInfo->ret_ = instance.SetSeniorModeStateForApp(callbackInfo->seniorModeInfos_);
            }
        },
        NAccessibilityConfig::SetSeniorModeStateComplete,
        reinterpret_cast<void*>(callbackInfo), &callbackInfo->work_);
    if (ret != napi_ok) {
        delete callbackInfo;
        callbackInfo = nullptr;
        HILOG_ERROR("failed to create async work.");
        napi_value err = CreateBusinessError(env, OHOS::Accessibility::RET_ERR_FAILED);
        napi_throw(env, err);
        return nullptr;
    }
    napi_queue_async_work_with_qos(env, callbackInfo->work_, napi_qos_user_initiated);
    return promise;
}

void NAccessibilityConfig::SetSeniorModeStateComplete(napi_env env, napi_status status, void* data)
{
    NAccessibilityConfigData* callbackInfo = static_cast<NAccessibilityConfigData*>(data);
    napi_value result[ARGS_SIZE_TWO] = {0};
    napi_value undefined = 0;
    napi_get_undefined(env, &undefined);

    result[PARAM0] = CreateBusinessError(env, callbackInfo->ret_);
    result[PARAM1] = undefined;

    if (callbackInfo->ret_ == OHOS::Accessibility::RET_OK) {
        napi_resolve_deferred(env, callbackInfo->deferred_, result[PARAM1]);
    } else {
        napi_reject_deferred(env, callbackInfo->deferred_, result[PARAM0]);
    }

    napi_delete_async_work(env, callbackInfo->work_);
    delete callbackInfo;
    callbackInfo = nullptr;
}

void SeniorModeStateObserver::OnSeniorModeStateChanged(const std::string& bundleName, int32_t appIndex, bool state)
{
    HILOG_INFO("bundleName: %{public}s, appIndex: %{public}d, state: %{public}d",
        bundleName.c_str(), appIndex, state);
    std::shared_ptr<StateCallbackInfo> callbackInfo = std::make_shared<StateCallbackInfo>();
    if (callbackInfo == nullptr) {
        HILOG_ERROR("Failed to create callbackInfo.");
        return;
    }
    callbackInfo->env_ = env_;
    callbackInfo->ref_ = callback_;
    callbackInfo->stringValue_ = bundleName;
    callbackInfo->int32Value_ = appIndex;
    callbackInfo->state_ = state;
    auto task = [callbackInfo]() {
        if (callbackInfo == nullptr) {
            return;
        }
        napi_env env = callbackInfo->env_;
        auto closeScope = [env](napi_handle_scope scope) {
            napi_close_handle_scope(env, scope);
        };
        std::unique_ptr<napi_handle_scope__, decltype(closeScope)> scope(
            OHOS::Accessibility::TmpOpenScope(callbackInfo->env_), closeScope);
        napi_value handler = nullptr;
        napi_value callResult = nullptr;
        napi_value jsEvent = nullptr;
        napi_value undefined = nullptr;
        napi_create_object(callbackInfo->env_, &jsEvent);
        napi_value jsBundleName = nullptr;
        napi_create_string_utf8(callbackInfo->env_, callbackInfo->stringValue_.c_str(),
            NAPI_AUTO_LENGTH, &jsBundleName);
        napi_set_named_property(callbackInfo->env_, jsEvent, "bundleName", jsBundleName);
        if (callbackInfo->int32Value_ >= 0) {
            napi_value jsAppIndex = nullptr;
            napi_create_int32(callbackInfo->env_, callbackInfo->int32Value_, &jsAppIndex);
            napi_set_named_property(callbackInfo->env_, jsEvent, "appIndex", jsAppIndex);
        }
        napi_value jsState = nullptr;
        napi_get_boolean(callbackInfo->env_, callbackInfo->state_, &jsState);
        napi_set_named_property(callbackInfo->env_, jsEvent, "seniorModeState", jsState);
        napi_get_reference_value(callbackInfo->env_, callbackInfo->ref_, &handler);
        napi_get_undefined(callbackInfo->env_, &undefined);
        napi_call_function(callbackInfo->env_, undefined, handler, 1, &jsEvent, &callResult);
    };
    if (napi_send_event(env_, task, napi_eprio_high, "OnSeniorModeStateChanged") != napi_status::napi_ok) {
        HILOG_ERROR("failed to send event");
    }
}

void SeniorModeStateObserverImpl::OnSeniorModeStateChanged(const std::string& bundleName, int32_t appIndex, bool state)
{
    HILOG_INFO("bundleName: %{public}s, appIndex: %{public}d, state: %{public}d",
        bundleName.c_str(), appIndex, state);
    std::lock_guard<ffrt::mutex> lock(mutex_);
    for (auto &observer : observers_) {
        if (observer != nullptr) {
            observer->OnSeniorModeStateChanged(bundleName, appIndex, state);
        }
    }
}

void SeniorModeStateObserverImpl::SubscribeToFramework()
{
    HILOG_INFO();
    auto &instance = OHOS::AccessibilityConfig::AccessibilityConfig::GetInstance();
    instance.SubscribeAppSeniorModeStateObserver(shared_from_this());
}

void SeniorModeStateObserverImpl::UnsubscribeFromFramework()
{
    HILOG_INFO();
    auto &instance = OHOS::AccessibilityConfig::AccessibilityConfig::GetInstance();
    instance.UnsubscribeAppSeniorModeStateObserver(shared_from_this());
}

void SeniorModeStateObserverImpl::SubscribeObserver(napi_env env, napi_value observer)
{
    HILOG_INFO();
    std::lock_guard<ffrt::mutex> lock(mutex_);
    for (auto iter = observers_.begin(); iter != observers_.end();) {
        if (CheckObserverEqual(env, observer, (*iter)->env_, (*iter)->callback_)) {
            HILOG_DEBUG("Observer exist");
            return;
        } else {
            iter++;
        }
    }

    napi_ref callback = nullptr;
    napi_status status = napi_create_reference(env, observer, 1, &callback);
    if (status != napi_ok || callback == nullptr) {
        HILOG_ERROR("napi_create_reference failed");
        return;
    }
    std::shared_ptr<SeniorModeStateObserver> observerPtr =
        std::make_shared<SeniorModeStateObserver>(env, callback);

    observers_.emplace_back(observerPtr);
    HILOG_INFO("observer size%{public}zu", observers_.size());
}

void SeniorModeStateObserverImpl::UnsubscribeObserver(napi_env env, napi_value observer)
{
    HILOG_INFO();
    std::lock_guard<ffrt::mutex> lock(mutex_);
    for (auto iter = observers_.begin(); iter != observers_.end();) {
        if (CheckObserverEqual(env, observer, (*iter)->env_, (*iter)->callback_)) {
            DeleteObserverReference(env, *iter);
            observers_.erase(iter);
            return;
        } else {
            iter++;
        }
    }
}

void SeniorModeStateObserverImpl::UnsubscribeObservers()
{
    HILOG_INFO();
    std::lock_guard<ffrt::mutex> lock(mutex_);
    for (auto iter = observers_.begin(); iter != observers_.end();) {
        DeleteObserverReference((*iter)->env_, *iter);
        iter = observers_.erase(iter);
    }
}

void SeniorModeStateObserverImpl::DeleteObserverReference(
    napi_env env, std::shared_ptr<SeniorModeStateObserver> observer)
{
    if (observer == nullptr) {
        return;
    }
    SendDeleteReferenceEvent(env, observer->env_, observer->callback_,
        "SeniorModeState_DeleteObserverReference");
}

napi_value NAccessibilityConfig::StartBlinking(napi_env env, napi_callback_info info)
{
    HILOG_DEBUG();
    size_t argc = ARGS_SIZE_TWO;
    napi_value parameters[ARGS_SIZE_TWO] = {0};
    napi_get_cb_info(env, info, &argc, parameters, nullptr, nullptr);

    int32_t mode = 0;
    int32_t scenario = 0;
    if (argc < ARGS_SIZE_TWO) {
        HILOG_ERROR("argc is invalid: %{public}zu", argc);
        napi_value err = CreateBusinessError(env, OHOS::Accessibility::RET_ERR_INVALID_PARAM);
        napi_throw(env, err);
        return nullptr;
    }

    if (!ParseInt32(env, mode, parameters[PARAM0])) {
        HILOG_ERROR("blinkingMode parse failed");
        napi_value err = CreateBusinessError(env, OHOS::Accessibility::RET_ERR_INVALID_PARAM);
        napi_throw(env, err);
        return nullptr;
    }

    if (!ParseInt32(env, scenario, parameters[PARAM1])) {
        HILOG_ERROR("scenario parse failed");
        napi_value err = CreateBusinessError(env, OHOS::Accessibility::RET_ERR_INVALID_PARAM);
        napi_throw(env, err);
        return nullptr;
    }

    auto &instance = OHOS::AccessibilityConfig::AccessibilityConfig::GetInstance();
    OHOS::Accessibility::BlinkResultCode blinkResult = OHOS::Accessibility::BlinkResultCode::BLINK_SUCCESS;
    OHOS::Accessibility::RetError ret = instance.StartBlinking(mode, scenario, blinkResult);
    if (ret != OHOS::Accessibility::RET_OK) {
        napi_value err = CreateBusinessError(env, ret);
        napi_throw(env, err);
        return nullptr;
    }
    napi_value result = nullptr;
    napi_create_int32(env, static_cast<int32_t>(blinkResult), &result);
    return result;
}

napi_value NAccessibilityConfig::StopBlinking(napi_env env, napi_callback_info info)
{
    HILOG_DEBUG();
    size_t argc = ARGS_SIZE_TWO;
    napi_value parameters[ARGS_SIZE_TWO] = {0};
    napi_get_cb_info(env, info, &argc, parameters, nullptr, nullptr);

    int32_t mode = 0;
    int32_t scenario = 0;
    if (argc < ARGS_SIZE_TWO) {
        HILOG_ERROR("argc is invalid: %{public}zu", argc);
        napi_value err = CreateBusinessError(env, OHOS::Accessibility::RET_ERR_INVALID_PARAM);
        napi_throw(env, err);
        return nullptr;
    }

    if (!ParseInt32(env, mode, parameters[PARAM0])) {
        HILOG_ERROR("blinkingMode parse failed");
        napi_value err = CreateBusinessError(env, OHOS::Accessibility::RET_ERR_INVALID_PARAM);
        napi_throw(env, err);
        return nullptr;
    }

    if (!ParseInt32(env, scenario, parameters[PARAM1])) {
        HILOG_ERROR("scenario parse failed");
        napi_value err = CreateBusinessError(env, OHOS::Accessibility::RET_ERR_INVALID_PARAM);
        napi_throw(env, err);
        return nullptr;
    }

    auto &instance = OHOS::AccessibilityConfig::AccessibilityConfig::GetInstance();
    OHOS::Accessibility::BlinkResultCode blinkResult = OHOS::Accessibility::BlinkResultCode::BLINK_SUCCESS;
    OHOS::Accessibility::RetError ret = instance.StopBlinking(mode, scenario, blinkResult);
    if (ret != OHOS::Accessibility::RET_OK) {
        napi_value err = CreateBusinessError(env, ret);
        napi_throw(env, err);
        return nullptr;
    }
    napi_value result = nullptr;
    napi_create_int32(env, static_cast<int32_t>(blinkResult), &result);
    return result;
}
