/*
* Copyright (C) 2025 Huawei Device Co., Ltd.
* Licensed under the Apache License, Version 2.0 (the "License");
* you may not use this file except in compliance with the License.
* You may obtain a copy of the License at
*
* http://www.apache.org/licenses/LICENSE-2.0
*
* Unless required by applicable law or agreed to in writing, software
* distributed under the License is distributed On an "AS IS" BASIS,
* WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
* See the License for the specific language governing permissions and
* limitations under the License.
*/
// LCOV_EXCL_START
#include "accessibility_notification_helper.h"
#include "timer_info.h"
#include "time_service_client.h"

#include "notification_helper.h"
#include "notification_bundle_option.h"
#include "want_agent_helper.h"
#include "want_agent_info.h"
#include "os_account_manager.h"

#include "hilog_wrapper.h"
#include "locale_config.h"
#include "locale_info.h"

#include <ctime>
#include <mutex>

#include "pixel_map.h"
#include "image_source.h"

namespace OHOS {
namespace Accessibility {

namespace {
constexpr uint64_t TWELVE_CLOCK = 12 * 60 * 60 * 1000;
constexpr uint64_t NOTIFICATION_DATA_2 = 2 * 24 * 60 * 60 * 1000;
constexpr uint64_t NOTIFICATION_DATA_5 = 5 * 24 * 60 * 60 * 1000;
constexpr uint64_t NOTIFICATION_DATA_8 = 8 * 24 * 60 * 60 * 1000;
constexpr uint64_t NOTIFICATION_DATA_15 = 15 * 24 * 60 * 60 * 1000;
constexpr uint64_t NOTIFICATION_DATA_22 = 22 * 24 * 60 * 60 * 1000;
constexpr uint64_t NOTIFICATION_DATA_30 = static_cast<uint64_t>(29) * static_cast<uint64_t>(24) *
                                        static_cast<uint64_t>(60) * static_cast<uint64_t>(60) *
                                        static_cast<uint64_t>(1000);
std::vector<uint64_t> NOTIFICATION_DATE{NOTIFICATION_DATA_2,
    NOTIFICATION_DATA_5,
    NOTIFICATION_DATA_8,
    NOTIFICATION_DATA_15,
    NOTIFICATION_DATA_22,
    NOTIFICATION_DATA_30};

const std::string SETTING_BUNDLE_NAME = "com.ohos.settings";
const std::string SETTING_ABILITY_NAME = "com.ohos.settings.MainAbility";
const std::string SERVICE_EXTENSION_ABILITY_NAME = "IgnoreRepeatClickExtService";
const std::string ACCESSIBILITY_SCREEN_TOUCH_URI = "accessibility_touchscreen_entry";
const std::string ACCESSIBILITY_TRANSITION_ANIMATIONS_URI = "accessibility_transition_animations_entry";
const std::string ACCESSIBILITY_ZOOM_GESTURE_URI = "accessibility_zoom_gesture_entry";
const std::string HAP_PATH = "/system/app/com.ohos.settings/Settings.hap";
const std::string ICON_NAME = "ic_accessibility_notify";
const std::string IGNORE_REPEAT_CLICK_NOTIFICATION = "ignore_repeat_click_notification";
constexpr int32_t REQUEST_CODE = 8;
const std::string IGNORE_REPEAT_CLICK_NOTIFICATION_TITLE = "ignore_repeat_click_notification_title";
const std::string IGNORE_REPEAT_CLICK_NOTIFICATION_CONTENT = "ignore_repeat_click_notification_content";
const std::string IGNORE_REPEAT_CLICK_NOTIFICATION_CONTENT_BUTTON_CANCEL =
    "ignore_repeat_click_notification_button_cancel";
const std::string IGNORE_REPEAT_CLICK_NOTIFICATION_CONTENT_BUTTON_DISABLE =
    "ignore_repeat_click_notification_button_disable";
const std::string INGORE_REPEAT_CLICK_KEY = "ignore_repeat_click_switch";
const std::string TRANSITION_ANIMATIONS_NOTIFICATION_TITLE = "off_transition_animations_notification_title";
const std::string TRANSITION_ANIMATIONS_NOTIFICATION_CONTENT = "off_transition_animations_notification_summary";
const std::string TRANSITION_ANIMATIONS_ENABLE = "off_transition_animations_notification_confirm";
const std::string ZOOM_GESTURE_NOTIFICATION_TITLE = "zoom_gesture_notification_title";
const std::string ZOOM_GESTURE_NOTIFICATION_CONTENT = "zoom_gesture_notification_content";
const std::string SOUND_RECOGNITION_NOTIFICATION_GROUP = "voiceRecognition";
constexpr int ACCESSIBILITY_SA_UID = 1103;
constexpr int ACCESSIBILITY_NOTIFICATION_UID = 1103801;
constexpr int ACCESSIBILITY_TRANSITION_ANIMATIONS_NOTIFICATION_UID = 110380101;
constexpr int ACCESSIBILITY_ZOOM_GESTURE_NOTIFICATION_UID = 110380102;
constexpr uint32_t NOTIFICATION_FLAG = 1 << 9;
constexpr float ICON_SIZE = 0.3;

std::map<std::string, std::string> notificationMap_ = {{IGNORE_REPEAT_CLICK_NOTIFICATION_TITLE, ""},
    {IGNORE_REPEAT_CLICK_NOTIFICATION_CONTENT, ""},
    {IGNORE_REPEAT_CLICK_NOTIFICATION_CONTENT_BUTTON_CANCEL, ""},
    {IGNORE_REPEAT_CLICK_NOTIFICATION_CONTENT_BUTTON_DISABLE, ""}};

std::map<std::string, std::string> transitionAnimationsNotificationMap_ = {
    {TRANSITION_ANIMATIONS_NOTIFICATION_TITLE, ""},
    {TRANSITION_ANIMATIONS_NOTIFICATION_CONTENT, ""},
    {IGNORE_REPEAT_CLICK_NOTIFICATION_CONTENT_BUTTON_CANCEL, ""},
    {TRANSITION_ANIMATIONS_ENABLE, ""}};

std::map<std::string, std::string> zoomGestureNotificationMap_ = {
    {ZOOM_GESTURE_NOTIFICATION_TITLE, ""},
    {ZOOM_GESTURE_NOTIFICATION_CONTENT, ""},
    {IGNORE_REPEAT_CLICK_NOTIFICATION_CONTENT_BUTTON_CANCEL, ""},
    {IGNORE_REPEAT_CLICK_NOTIFICATION_CONTENT_BUTTON_DISABLE, ""}};

std::vector<uint64_t> timersVec;
std::vector<uint64_t> transitionAnimationsTimersVec;
std::vector<uint64_t> zoomGestureTimersVec;

// g_notificationMutex guards the three resource maps; g_timersMutex guards the three
// timer id vectors. GetReource()/Publish* run on the time-service callback thread
// and on config/handler threads concurrently.
std::mutex g_notificationMutex;
std::mutex g_timersMutex;
}  // namespace

static std::shared_ptr<OHOS::AbilityRuntime::WantAgent::WantAgent> GetWantAgent()
{
    std::shared_ptr<OHOS::AAFwk::Want> want = std::make_shared<OHOS::AAFwk::Want>();
    want->SetElementName(SETTING_BUNDLE_NAME, SERVICE_EXTENSION_ABILITY_NAME);
    want->SetAction("disableIgnoreRepeatClick");
    std::vector<std::shared_ptr<OHOS::AAFwk::Want>> wants;
    wants.push_back(want);
    std::vector<OHOS::AbilityRuntime::WantAgent::WantAgentConstant::Flags> flags;
    flags.push_back(OHOS::AbilityRuntime::WantAgent::WantAgentConstant::Flags::UPDATE_PRESENT_FLAG);
    OHOS::AbilityRuntime::WantAgent::WantAgentInfo wantAgentInfo(REQUEST_CODE,
        AbilityRuntime::WantAgent::WantAgentConstant::OperationType::START_SERVICE,
        flags,
        wants,
        nullptr);
    return OHOS::AbilityRuntime::WantAgent::WantAgentHelper::GetWantAgent(wantAgentInfo);
}

static std::shared_ptr<OHOS::AbilityRuntime::WantAgent::WantAgent> GetCanceluttonWantAgent()
{
    std::shared_ptr<OHOS::AAFwk::Want> want = std::make_shared<OHOS::AAFwk::Want>();
    want->SetAction("disableNotification");
    want->SetElementName(SETTING_BUNDLE_NAME, SERVICE_EXTENSION_ABILITY_NAME);

    std::vector<std::shared_ptr<OHOS::AAFwk::Want>> wants;
    wants.push_back(want);
    std::vector<OHOS::AbilityRuntime::WantAgent::WantAgentConstant::Flags> flags;
    flags.push_back(OHOS::AbilityRuntime::WantAgent::WantAgentConstant::Flags::UPDATE_PRESENT_FLAG);
    OHOS::AbilityRuntime::WantAgent::WantAgentInfo wantAgentInfo(REQUEST_CODE,
        AbilityRuntime::WantAgent::WantAgentConstant::OperationType::START_SERVICE,
        flags,
        wants,
        nullptr);
    return OHOS::AbilityRuntime::WantAgent::WantAgentHelper::GetWantAgent(wantAgentInfo);
}

static std::shared_ptr<OHOS::AbilityRuntime::WantAgent::WantAgent> GetSettingsWantAgent()
{
    std::shared_ptr<OHOS::AAFwk::Want> want = std::make_shared<OHOS::AAFwk::Want>();
    want->SetElementName(SETTING_BUNDLE_NAME, SETTING_ABILITY_NAME);
    want->SetUri(ACCESSIBILITY_SCREEN_TOUCH_URI);
    std::vector<std::shared_ptr<OHOS::AAFwk::Want>> wants;
    wants.push_back(want);
    std::vector<OHOS::AbilityRuntime::WantAgent::WantAgentConstant::Flags> flags;
    flags.push_back(OHOS::AbilityRuntime::WantAgent::WantAgentConstant::Flags::UPDATE_PRESENT_FLAG);
    OHOS::AbilityRuntime::WantAgent::WantAgentInfo wantAgentInfo(REQUEST_CODE,
        AbilityRuntime::WantAgent::WantAgentConstant::OperationType::START_SERVICE,
        flags,
        wants,
        nullptr);
    return OHOS::AbilityRuntime::WantAgent::WantAgentHelper::GetWantAgent(wantAgentInfo);
}


static std::shared_ptr<OHOS::Media::PixelMap> GetIcon()
{
    std::shared_ptr<Global::Resource::ResourceManager> resourceManager(Global::Resource::CreateResourceManager());
    if (resourceManager == nullptr) {
        HILOG_ERROR("resourceManager is null");
        return nullptr;
    }
    if (!resourceManager->AddResource(HAP_PATH.c_str())) {
        HILOG_ERROR("AddResource failed");
        return nullptr;
    }
    size_t len = 0;
    std::unique_ptr<uint8_t[]> data;
    resourceManager->GetMediaDataByName(ICON_NAME.c_str(), len, data);
    Media::SourceOptions opts;
    uint32_t errorCode = 0;
    std::unique_ptr<Media::ImageSource> imageSource =
        Media::ImageSource::CreateImageSource(data.get(), len, opts, errorCode);
    Media::DecodeOptions decodeOpts;
    std::shared_ptr<OHOS::Media::PixelMap> icon;
    if (imageSource) {
        auto pixelMapPtr = imageSource->CreatePixelMap(decodeOpts, errorCode);
        icon = std::shared_ptr<Media::PixelMap>(pixelMapPtr.release());
    }
    if (errorCode != 0) {
        HILOG_ERROR("Failed to get icon");
        return nullptr;
    }
    if (icon == nullptr) {
        HILOG_ERROR("icon is null");
        return nullptr;
    }
    icon->scale(ICON_SIZE, ICON_SIZE);
    return icon;
}

static void GetReource()
{
    std::shared_ptr<Global::Resource::ResourceManager> resourceManager(Global::Resource::CreateResourceManager());
    if (resourceManager == nullptr) {
        HILOG_ERROR("resourceManager is null");
        return;
    }
    std::unique_ptr<Global::Resource::ResConfig> resConfig(Global::Resource::CreateResConfig());
    if (resConfig == nullptr) {
        HILOG_ERROR("resConfig is null");
        return;
    }
    std::map<std::string, std::string> configs;
    OHOS::Global::I18n::LocaleInfo locale(Global::I18n::LocaleConfig::GetSystemLocale(), configs);
    std::string language = locale.GetLanguage();
    std::string script = locale.GetScript();
    std::string region = locale.GetRegion();

    resConfig->SetLocaleInfo(language.c_str(), script.c_str(), region.c_str());
    resourceManager->UpdateResConfig(*resConfig);
    if (!resourceManager->AddResource(HAP_PATH.c_str())) {
        HILOG_ERROR("AddResource failed");
        return;
    }
    {
        std::lock_guard<std::mutex> lock(g_notificationMutex);
        for (auto &iter : notificationMap_) {
            std::string outValue;
            resourceManager->GetStringByName(iter.first.c_str(), outValue);
            HILOG_ERROR("outValue = %{public}s", outValue.c_str());
            notificationMap_[iter.first] = outValue;
        }

        for (auto &iter : transitionAnimationsNotificationMap_) {
            std::string outValue;
            resourceManager->GetStringByName(iter.first.c_str(), outValue);
            HILOG_ERROR("transitionAnimations outValue = %{public}s", outValue.c_str());
            transitionAnimationsNotificationMap_[iter.first] = outValue;
        }

        for (auto &iter : zoomGestureNotificationMap_) {
            std::string outValue;
            resourceManager->GetStringByName(iter.first.c_str(), outValue);
            HILOG_ERROR("zoomGesture outValue = %{public}s", outValue.c_str());
            zoomGestureNotificationMap_[iter.first] = outValue;
        }
    }
}

static bool CheckResource(const std::map<std::string, std::string> &resourceMap)
{
    for (const auto &[key, value] : resourceMap) {
        if (value == "") {
            return false;
        }
    }
    return true;
}

void IgnoreRepeatClickNotification::CancelNotification()
{
    Notification::NotificationHelper::CancelNotification(ACCESSIBILITY_NOTIFICATION_UID);
}

int32_t IgnoreRepeatClickNotification::PublishIgnoreRepeatClickReminder()
{
    GetReource();
    std::map<std::string, std::string> resources;
    {
        std::lock_guard<std::mutex> lock(g_notificationMutex);
        resources = notificationMap_;
    }
    if (!CheckResource(resources)) {
        return -1;
    }
    Notification::NotificationRequest request;
    std::shared_ptr<Notification::NotificationActionButton> cancelButtion =
        Notification::NotificationActionButton::Create(nullptr,
            resources[IGNORE_REPEAT_CLICK_NOTIFICATION_CONTENT_BUTTON_CANCEL],
            GetCanceluttonWantAgent());
    request.AddActionButton(cancelButtion);
    std::shared_ptr<Notification::NotificationActionButton> closeButton =
        Notification::NotificationActionButton::Create(
            nullptr, resources[IGNORE_REPEAT_CLICK_NOTIFICATION_CONTENT_BUTTON_DISABLE], GetWantAgent());
    request.AddActionButton(closeButton);

    std::shared_ptr<Notification::NotificationLongTextContent> content =
        std::make_shared<Notification::NotificationLongTextContent>();
    content->SetTitle(resources[IGNORE_REPEAT_CLICK_NOTIFICATION_TITLE]);
    content->SetExpandedTitle(resources[IGNORE_REPEAT_CLICK_NOTIFICATION_TITLE]);
    content->SetLongText(resources[IGNORE_REPEAT_CLICK_NOTIFICATION_CONTENT]);
    std::shared_ptr<Notification::NotificationContent> notificationContent =
        std::make_shared<Notification::NotificationContent>(content);
    request.SetContent(notificationContent);
    request.SetCreatorUid(ACCESSIBILITY_SA_UID);
    request.SetCreatorPid(getpid());
    int32_t userId = 100;
    AccountSA::OsAccountManager::GetOsAccountLocalIdFromUid(ACCESSIBILITY_SA_UID, userId);

    request.SetCreatorUserId(userId);
    request.SetCreatorBundleName("");
    request.SetSlotType(OHOS::Notification::NotificationConstant::SlotType::SERVICE_REMINDER);
    request.SetInProgress(true);
    request.SetDistributed(true);
    request.SetNotificationControlFlags(NOTIFICATION_FLAG);
    request.SetNotificationId(ACCESSIBILITY_NOTIFICATION_UID);

    auto icon = GetIcon();
    if (icon) {
        request.SetLittleIcon(icon);
    }

    request.SetWantAgent(GetSettingsWantAgent());

    ErrCode ret = Notification::NotificationHelper::PublishNotification(request);
    HILOG_ERROR("PublishReminder ret = %{public}d", ret);
    return 0;
}

int32_t IgnoreRepeatClickNotification::RegisterTimers(uint64_t beginTime)
{
    uint64_t millisecondsToMidnight = CalculateTimeToMidnight(beginTime);
    std::vector<uint64_t> createdTimerIds;
    for (const auto &interval : NOTIFICATION_DATE) {
        uint64_t intervalMs = millisecondsToMidnight + TWELVE_CLOCK + interval + beginTime;
        std::shared_ptr<TimerInfo> timer = std::make_shared<TimerInfo>();
        timer->SetCallbackInfo(TimerCallback);
        timer->SetDisposable(true);
        timer->SetType(
            static_cast<uint32_t>(timer->TIMER_TYPE_EXACT) | static_cast<uint32_t>(timer->TIMER_TYPE_WAKEUP));
        uint64_t timerId = MiscServices::TimeServiceClient::GetInstance()->CreateTimer(timer);
        if (!timerId) {
            HILOG_ERROR("createTimerFailed");
            continue;
        }
        HILOG_INFO("timeId = %{public}" PRId64 "", timerId);
        MiscServices::TimeServiceClient::GetInstance()->StartTimer(timerId, intervalMs);
        createdTimerIds.emplace_back(timerId);
    }
    {
        std::lock_guard<std::mutex> lock(g_timersMutex);
        timersVec.insert(timersVec.end(), createdTimerIds.begin(), createdTimerIds.end());
    }
    return 0;
}

uint64_t IgnoreRepeatClickNotification::CalculateTimeToMidnight(uint64_t nowTime)
{
    time_t nowSec = static_cast<int64_t>(nowTime / 1000);
    struct tm *utcTime = gmtime((const time_t *)&nowSec);
    if (!utcTime) {
        return 0;
    }

    utcTime->tm_hour = 0;
    utcTime->tm_min = 0;
    utcTime->tm_sec = 0;
    utcTime->tm_mday += 1;
    time_t midnight_seconds = mktime(utcTime);
    if (midnight_seconds < 0) {
        return 0;
    }
    uint64_t midnight_millis = (uint64_t)midnight_seconds * 1000;
    if (midnight_millis > nowTime) {
        uint64_t millisecondsToMidnight = midnight_millis - nowTime;
        return millisecondsToMidnight;
    } else {
        return 0;
    }
}

void IgnoreRepeatClickNotification::TimerCallback()
{
    IgnoreRepeatClickNotification::PublishIgnoreRepeatClickReminder();
    HILOG_ERROR("IgnoreRepeatClickNotification::TimerCallback");
}

void IgnoreRepeatClickNotification::DestroyTimers()
{
    std::vector<uint64_t> timersToDestroy;
    {
        std::lock_guard<std::mutex> lock(g_timersMutex);
        timersToDestroy.swap(timersVec);
    }
    for (const auto &timerId : timersToDestroy) {
        MiscServices::TimeServiceClient::GetInstance()->DestroyTimer(timerId);
    }
}

static std::shared_ptr<OHOS::AbilityRuntime::WantAgent::WantAgent> GetReopenTransitionAnimationsWantAgent()
{
    std::shared_ptr<OHOS::AAFwk::Want> want = std::make_shared<OHOS::AAFwk::Want>();
    want->SetElementName(SETTING_BUNDLE_NAME, SERVICE_EXTENSION_ABILITY_NAME);
    want->SetAction("reOpenTransitionAnimations");
    std::vector<std::shared_ptr<OHOS::AAFwk::Want>> wants;
    wants.push_back(want);
    std::vector<OHOS::AbilityRuntime::WantAgent::WantAgentConstant::Flags> flags;
    flags.push_back(OHOS::AbilityRuntime::WantAgent::WantAgentConstant::Flags::UPDATE_PRESENT_FLAG);
    OHOS::AbilityRuntime::WantAgent::WantAgentInfo wantAgentInfo(REQUEST_CODE,
        AbilityRuntime::WantAgent::WantAgentConstant::OperationType::START_SERVICE,
        flags,
        wants,
        nullptr);
    return OHOS::AbilityRuntime::WantAgent::WantAgentHelper::GetWantAgent(wantAgentInfo);
}
 
static std::shared_ptr<OHOS::AbilityRuntime::WantAgent::WantAgent> GetTANotificationButtonWantAgent()
{
    std::shared_ptr<OHOS::AAFwk::Want> want = std::make_shared<OHOS::AAFwk::Want>();
    want->SetAction("disableTransitionAnimationsNotification");
    want->SetElementName(SETTING_BUNDLE_NAME, SERVICE_EXTENSION_ABILITY_NAME);
 
    std::vector<std::shared_ptr<OHOS::AAFwk::Want>> wants;
    wants.push_back(want);
    std::vector<OHOS::AbilityRuntime::WantAgent::WantAgentConstant::Flags> flags;
    flags.push_back(OHOS::AbilityRuntime::WantAgent::WantAgentConstant::Flags::UPDATE_PRESENT_FLAG);
    OHOS::AbilityRuntime::WantAgent::WantAgentInfo wantAgentInfo(REQUEST_CODE,
        AbilityRuntime::WantAgent::WantAgentConstant::OperationType::START_SERVICE,
        flags,
        wants,
        nullptr);
    return OHOS::AbilityRuntime::WantAgent::WantAgentHelper::GetWantAgent(wantAgentInfo);
}
 
static std::shared_ptr<OHOS::AbilityRuntime::WantAgent::WantAgent> GetSettingsTransitionAnimationsWantAgent()
{
    std::shared_ptr<OHOS::AAFwk::Want> want = std::make_shared<OHOS::AAFwk::Want>();
    want->SetElementName(SETTING_BUNDLE_NAME, SETTING_ABILITY_NAME);
    want->SetUri(ACCESSIBILITY_TRANSITION_ANIMATIONS_URI);
    std::vector<std::shared_ptr<OHOS::AAFwk::Want>> wants;
    wants.push_back(want);
    std::vector<OHOS::AbilityRuntime::WantAgent::WantAgentConstant::Flags> flags;
    flags.push_back(OHOS::AbilityRuntime::WantAgent::WantAgentConstant::Flags::UPDATE_PRESENT_FLAG);
    OHOS::AbilityRuntime::WantAgent::WantAgentInfo wantAgentInfo(REQUEST_CODE,
        AbilityRuntime::WantAgent::WantAgentConstant::OperationType::START_SERVICE,
        flags,
        wants,
        nullptr);
    return OHOS::AbilityRuntime::WantAgent::WantAgentHelper::GetWantAgent(wantAgentInfo);
}
 
int32_t TransitionAnimationsNotification::PublishTransitionAnimationsReminder()
{
    GetReource();
    std::map<std::string, std::string> resources;
    {
        std::lock_guard<std::mutex> lock(g_notificationMutex);
        resources = transitionAnimationsNotificationMap_;
    }
    if (!CheckResource(resources)) {
        return -1;
    }
    Notification::NotificationRequest request;
 
    std::shared_ptr<Notification::NotificationActionButton> cancelButtion =
        Notification::NotificationActionButton::Create(nullptr,
            resources[IGNORE_REPEAT_CLICK_NOTIFICATION_CONTENT_BUTTON_CANCEL],
            GetTANotificationButtonWantAgent());
    request.AddActionButton(cancelButtion);
 
    std::shared_ptr<Notification::NotificationActionButton> reOpenButton =
        Notification::NotificationActionButton::Create(
            nullptr, resources[TRANSITION_ANIMATIONS_ENABLE],
            GetReopenTransitionAnimationsWantAgent());
    request.AddActionButton(reOpenButton);
 
    std::shared_ptr<Notification::NotificationLongTextContent> content =
        std::make_shared<Notification::NotificationLongTextContent>();
    content->SetTitle(resources[TRANSITION_ANIMATIONS_NOTIFICATION_TITLE]);
    content->SetExpandedTitle(resources[TRANSITION_ANIMATIONS_NOTIFICATION_TITLE]);
    content->SetLongText(resources[TRANSITION_ANIMATIONS_NOTIFICATION_CONTENT]);
    std::shared_ptr<Notification::NotificationContent> notificationContent =
        std::make_shared<Notification::NotificationContent>(content);
    request.SetContent(notificationContent);
    request.SetCreatorUid(ACCESSIBILITY_SA_UID);
    request.SetCreatorPid(getpid());
    int32_t userId = 100;
    AccountSA::OsAccountManager::GetOsAccountLocalIdFromUid(ACCESSIBILITY_SA_UID, userId);
 
    request.SetCreatorUserId(userId);
    request.SetCreatorBundleName("");
    request.SetSlotType(OHOS::Notification::NotificationConstant::SlotType::SERVICE_REMINDER);
    request.SetInProgress(true);
    request.SetDistributed(true);
    request.SetNotificationControlFlags(NOTIFICATION_FLAG);
    request.SetNotificationId(ACCESSIBILITY_TRANSITION_ANIMATIONS_NOTIFICATION_UID);
 
    auto icon = GetIcon();
    if (icon) {
        request.SetLittleIcon(icon);
    }
 
    request.SetWantAgent(GetSettingsTransitionAnimationsWantAgent());
 
    ErrCode ret = Notification::NotificationHelper::PublishNotification(request);
    HILOG_ERROR("PublishReminder ret = %{public}d", ret);
    return 0;
}
 
void TransitionAnimationsNotification::CancelNotification()
{
    Notification::NotificationHelper::CancelNotification(ACCESSIBILITY_TRANSITION_ANIMATIONS_NOTIFICATION_UID);
}
 
int32_t TransitionAnimationsNotification::RegisterTimers(uint64_t beginTime)
{
    uint64_t millisecondsToMidnight = CalculateTimeToMidnight(beginTime);
    std::vector<uint64_t> createdTimerIds;
    for (const auto &interval : NOTIFICATION_DATE) {
        uint64_t intervalMs = millisecondsToMidnight + TWELVE_CLOCK + interval + beginTime;
        std::shared_ptr<TimerInfo> timer = std::make_shared<TimerInfo>();
        timer->SetCallbackInfo(TimerCallback);
        timer->SetDisposable(true);
        timer->SetType(
            static_cast<uint32_t>(timer->TIMER_TYPE_EXACT) | static_cast<uint32_t>(timer->TIMER_TYPE_WAKEUP));
        uint64_t timerId = MiscServices::TimeServiceClient::GetInstance()->CreateTimer(timer);
        if (!timerId) {
            HILOG_ERROR("createTimerFailed");
            continue;
        }
        HILOG_INFO("timeId = %{public}" PRId64 "", timerId);
        MiscServices::TimeServiceClient::GetInstance()->StartTimer(timerId, intervalMs);
        createdTimerIds.emplace_back(timerId);
    }
    {
        std::lock_guard<std::mutex> lock(g_timersMutex);
        transitionAnimationsTimersVec.insert(transitionAnimationsTimersVec.end(), createdTimerIds.begin(),
            createdTimerIds.end());
    }
    return 0;
}
 
void TransitionAnimationsNotification::DestroyTimers()
{
    std::vector<uint64_t> timersToDestroy;
    {
        std::lock_guard<std::mutex> lock(g_timersMutex);
        timersToDestroy.swap(transitionAnimationsTimersVec);
    }
    for (const auto &timerId : timersToDestroy) {
        MiscServices::TimeServiceClient::GetInstance()->DestroyTimer(timerId);
    }
}
 
void TransitionAnimationsNotification::TimerCallback()
{
    TransitionAnimationsNotification::PublishTransitionAnimationsReminder();
    HILOG_ERROR("TransitionAnimationsNotification::TimerCallback");
}
 
uint64_t TransitionAnimationsNotification::CalculateTimeToMidnight(uint64_t nowTime)
{
    time_t nowSec = static_cast<int64_t>(nowTime / 1000);
    struct tm *utcTime = gmtime((const time_t *)&nowSec);
    if (!utcTime) {
        return 0;
    }
 
    utcTime->tm_hour = 0;
    utcTime->tm_min = 0;
    utcTime->tm_sec = 0;
    utcTime->tm_mday += 1;
    time_t midnight_seconds = mktime(utcTime);
    if (midnight_seconds < 0) {
        return 0;
    }
    uint64_t midnight_millis = (uint64_t)midnight_seconds * 1000;
    if (midnight_millis > nowTime) {
        uint64_t millisecondsToMidnight = midnight_millis - nowTime;
        return millisecondsToMidnight;
    } else {
        return 0;
    }
}

static std::shared_ptr<OHOS::AbilityRuntime::WantAgent::WantAgent> GetDisableZoomGestureSwitchWantAgent()
{
    std::shared_ptr<OHOS::AAFwk::Want> want = std::make_shared<OHOS::AAFwk::Want>();
    want->SetElementName(SETTING_BUNDLE_NAME, SERVICE_EXTENSION_ABILITY_NAME);
    want->SetAction("disableZoomGestureSwitch");
    std::vector<std::shared_ptr<OHOS::AAFwk::Want>> wants;
    wants.push_back(want);
    std::vector<OHOS::AbilityRuntime::WantAgent::WantAgentConstant::Flags> flags;
    flags.push_back(OHOS::AbilityRuntime::WantAgent::WantAgentConstant::Flags::UPDATE_PRESENT_FLAG);
    OHOS::AbilityRuntime::WantAgent::WantAgentInfo wantAgentInfo(REQUEST_CODE,
        AbilityRuntime::WantAgent::WantAgentConstant::OperationType::START_SERVICE,
        flags,
        wants,
        nullptr);
    return OHOS::AbilityRuntime::WantAgent::WantAgentHelper::GetWantAgent(wantAgentInfo);
}

static std::shared_ptr<OHOS::AbilityRuntime::WantAgent::WantAgent> GetZoomGestureNotificationButtonWantAgent()
{
    std::shared_ptr<OHOS::AAFwk::Want> want = std::make_shared<OHOS::AAFwk::Want>();
    want->SetAction("disableZoomGestureNotification");
    want->SetElementName(SETTING_BUNDLE_NAME, SERVICE_EXTENSION_ABILITY_NAME);

    std::vector<std::shared_ptr<OHOS::AAFwk::Want>> wants;
    wants.push_back(want);
    std::vector<OHOS::AbilityRuntime::WantAgent::WantAgentConstant::Flags> flags;
    flags.push_back(OHOS::AbilityRuntime::WantAgent::WantAgentConstant::Flags::UPDATE_PRESENT_FLAG);
    OHOS::AbilityRuntime::WantAgent::WantAgentInfo wantAgentInfo(REQUEST_CODE,
        AbilityRuntime::WantAgent::WantAgentConstant::OperationType::START_SERVICE,
        flags,
        wants,
        nullptr);
    return OHOS::AbilityRuntime::WantAgent::WantAgentHelper::GetWantAgent(wantAgentInfo);
}

static std::shared_ptr<OHOS::AbilityRuntime::WantAgent::WantAgent> GetSettingsZoomGestureWantAgent()
{
    std::shared_ptr<OHOS::AAFwk::Want> want = std::make_shared<OHOS::AAFwk::Want>();
    want->SetElementName(SETTING_BUNDLE_NAME, SETTING_ABILITY_NAME);
    want->SetUri(ACCESSIBILITY_ZOOM_GESTURE_URI);
    std::vector<std::shared_ptr<OHOS::AAFwk::Want>> wants;
    wants.push_back(want);
    std::vector<OHOS::AbilityRuntime::WantAgent::WantAgentConstant::Flags> flags;
    flags.push_back(OHOS::AbilityRuntime::WantAgent::WantAgentConstant::Flags::UPDATE_PRESENT_FLAG);
    OHOS::AbilityRuntime::WantAgent::WantAgentInfo wantAgentInfo(REQUEST_CODE,
        AbilityRuntime::WantAgent::WantAgentConstant::OperationType::START_SERVICE,
        flags,
        wants,
        nullptr);
    return OHOS::AbilityRuntime::WantAgent::WantAgentHelper::GetWantAgent(wantAgentInfo);
}

int32_t ZoomGestureNotification::PublishZoomGestureReminder()
{
    GetReource();
    std::map<std::string, std::string> resources;
    {
        std::lock_guard<std::mutex> lock(g_notificationMutex);
        resources = zoomGestureNotificationMap_;
    }
    if (!CheckResource(resources)) {
        return -1;
    }
    Notification::NotificationRequest request;

    std::shared_ptr<Notification::NotificationActionButton> cancelButton =
        Notification::NotificationActionButton::Create(nullptr,
            resources[IGNORE_REPEAT_CLICK_NOTIFICATION_CONTENT_BUTTON_CANCEL],
            GetZoomGestureNotificationButtonWantAgent());
    request.AddActionButton(cancelButton);

    std::shared_ptr<Notification::NotificationActionButton> disableButton =
        Notification::NotificationActionButton::Create(
            nullptr, resources[IGNORE_REPEAT_CLICK_NOTIFICATION_CONTENT_BUTTON_DISABLE],
            GetDisableZoomGestureSwitchWantAgent());
    request.AddActionButton(disableButton);

    std::shared_ptr<Notification::NotificationLongTextContent> content =
        std::make_shared<Notification::NotificationLongTextContent>();
    content->SetTitle(resources[ZOOM_GESTURE_NOTIFICATION_TITLE]);
    content->SetExpandedTitle(resources[ZOOM_GESTURE_NOTIFICATION_TITLE]);
    content->SetLongText(resources[ZOOM_GESTURE_NOTIFICATION_CONTENT]);
    std::shared_ptr<Notification::NotificationContent> notificationContent =
        std::make_shared<Notification::NotificationContent>(content);
    request.SetContent(notificationContent);
    request.SetCreatorUid(ACCESSIBILITY_SA_UID);
    request.SetCreatorPid(getpid());
    int32_t userId = 100;
    AccountSA::OsAccountManager::GetOsAccountLocalIdFromUid(ACCESSIBILITY_SA_UID, userId);

    request.SetCreatorUserId(userId);
    request.SetCreatorBundleName("");
    request.SetSlotType(OHOS::Notification::NotificationConstant::SlotType::SERVICE_REMINDER);
    request.SetInProgress(true);
    request.SetDistributed(true);
    request.SetNotificationControlFlags(NOTIFICATION_FLAG);
    request.SetNotificationId(ACCESSIBILITY_ZOOM_GESTURE_NOTIFICATION_UID);

    auto icon = GetIcon();
    if (icon) {
        request.SetLittleIcon(icon);
    }

    request.SetWantAgent(GetSettingsZoomGestureWantAgent());

    ErrCode ret = Notification::NotificationHelper::PublishNotification(request);
    HILOG_ERROR("PublishZoomGestureReminder ret = %{public}d", ret);
    return 0;
}

void ZoomGestureNotification::CancelNotification()
{
    Notification::NotificationHelper::CancelNotification(ACCESSIBILITY_ZOOM_GESTURE_NOTIFICATION_UID);
}

int32_t ZoomGestureNotification::RegisterTimers(uint64_t beginTime)
{
    int64_t currentTime = MiscServices::TimeServiceClient::GetInstance()->GetWallTimeMs();
    uint64_t millisecondsToMidnight = CalculateTimeToMidnight(beginTime);
    std::vector<uint64_t> createdTimerIds;
    for (const auto &interval : NOTIFICATION_DATE) {
        uint64_t intervalMs = millisecondsToMidnight + TWELVE_CLOCK + interval + beginTime;
        if (currentTime > 0 && intervalMs <= static_cast<uint64_t>(currentTime)) {
            HILOG_INFO("trigger time already passed, skip timer");
            continue;
        }
        std::shared_ptr<TimerInfo> timer = std::make_shared<TimerInfo>();
        timer->SetCallbackInfo(TimerCallback);
        timer->SetDisposable(true);
        timer->SetType(
            static_cast<uint32_t>(timer->TIMER_TYPE_EXACT) | static_cast<uint32_t>(timer->TIMER_TYPE_WAKEUP));
        uint64_t timerId = MiscServices::TimeServiceClient::GetInstance()->CreateTimer(timer);
        if (!timerId) {
            HILOG_ERROR("createTimerFailed");
            continue;
        }
        HILOG_INFO("timeId = %{public}" PRId64 "", timerId);
        MiscServices::TimeServiceClient::GetInstance()->StartTimer(timerId, intervalMs);
        createdTimerIds.emplace_back(timerId);
    }
    {
        std::lock_guard<std::mutex> lock(g_timersMutex);
        zoomGestureTimersVec.insert(zoomGestureTimersVec.end(), createdTimerIds.begin(), createdTimerIds.end());
    }
    return 0;
}

void ZoomGestureNotification::DestroyTimers()
{
    std::vector<uint64_t> timersToDestroy;
    {
        std::lock_guard<std::mutex> lock(g_timersMutex);
        timersToDestroy.swap(zoomGestureTimersVec);
    }
    for (const auto &timerId : timersToDestroy) {
        MiscServices::TimeServiceClient::GetInstance()->DestroyTimer(timerId);
    }
}

void ZoomGestureNotification::TimerCallback()
{
    ZoomGestureNotification::PublishZoomGestureReminder();
    HILOG_ERROR("ZoomGestureNotification::TimerCallback");
}

uint64_t ZoomGestureNotification::CalculateTimeToMidnight(uint64_t nowTime)
{
    time_t nowSec = static_cast<int64_t>(nowTime / 1000);
    struct tm *utcTime = gmtime((const time_t *)&nowSec);
    if (!utcTime) {
        return 0;
    }

    utcTime->tm_hour = 0;
    utcTime->tm_min = 0;
    utcTime->tm_sec = 0;
    utcTime->tm_mday += 1;
    time_t midnight_seconds = mktime(utcTime);
    if (midnight_seconds < 0) {
        return 0;
    }
    uint64_t midnight_millis = (uint64_t)midnight_seconds * 1000;
    if (midnight_millis > nowTime) {
        uint64_t millisecondsToMidnight = midnight_millis - nowTime;
        return millisecondsToMidnight;
    } else {
        return 0;
    }
}

void SoundRecognitionNotification::RemoveNotification()
{
    Notification::NotificationBundleOption bundleOption(SETTING_BUNDLE_NAME, 0);
    ErrCode ret = Notification::NotificationHelper::RemoveGroupByBundle(bundleOption,
        SOUND_RECOGNITION_NOTIFICATION_GROUP);
    HILOG_INFO("RemoveGroupByBundle ret = %{public}d", ret);
}
}  // namespace Accessibility
}  // namespace OHOS
// LCOV_EXCL_STOP