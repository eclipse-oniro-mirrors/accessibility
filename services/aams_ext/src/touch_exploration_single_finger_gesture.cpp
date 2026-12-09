/*
 * Copyright (C) 2025-2026 Huawei Device Co., Ltd.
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

#include "accessibility_touch_exploration.h"
#include "accessibility_window_manager.h"
#include "accessibility_event_info.h"
#include "hilog_wrapper.h"
#include "securec.h"
#include "ext_utils.h"
#include "parcel/accessibility_event_info_parcel.h"
#include "accessibility_input_interceptor.h"
#include "extend_service_manager.h"
#ifdef OHOS_BUILD_ENABLE_POWER_MANAGER
#include "accessibility_extend_power_manager.h"
#endif
#ifdef OHOS_BUILD_ENABLE_DISPLAY_MANAGER
#include "accessibility_display_manager.h"
#endif

namespace OHOS {
namespace Accessibility {
namespace {
    const char* AAMS_GESTURE_RUNNER_NAME = "AamsGestureRunner";
}

void TouchExploration::InitOneFingerGestureFuncMap()
{
    handleEventFuncMap_ = {
        {TouchExplorationState::TOUCH_INIT, {
            {MMI::PointerEvent::POINTER_ACTION_DOWN, BIND(HandleInitStateDown)},
            {MMI::PointerEvent::POINTER_ACTION_UP, BIND(HandleInitStateUp)},
            {MMI::PointerEvent::POINTER_ACTION_MOVE, BIND(HandleInitStateMove)},
            {MMI::PointerEvent::POINTER_ACTION_CANCEL, BIND(HandleCancelEvent)},
            {MMI::PointerEvent::POINTER_ACTION_PULL_MOVE, BIND(HandleInitStateMove)},
            {MMI::PointerEvent::POINTER_ACTION_PULL_UP, BIND(HandleInitStateUp)}}
        },
        {TouchExplorationState::ONE_FINGER_DOWN, {
            {MMI::PointerEvent::POINTER_ACTION_DOWN, BIND(HandleOneFingerDownStateDown)},
            {MMI::PointerEvent::POINTER_ACTION_UP, BIND(HandleOneFingerDownStateUp)},
            {MMI::PointerEvent::POINTER_ACTION_MOVE, BIND(HandleOneFingerDownStateMove)},
            {MMI::PointerEvent::POINTER_ACTION_CANCEL, BIND(HandleCancelEvent)}}
        },
        {TouchExplorationState::ONE_FINGER_LONG_PRESS, {
            {MMI::PointerEvent::POINTER_ACTION_DOWN, BIND(HandleOneFingerLongPressStateDown)},
            {MMI::PointerEvent::POINTER_ACTION_UP, BIND(HandleOneFingerLongPressStateUp)},
            {MMI::PointerEvent::POINTER_ACTION_MOVE, BIND(HandleOneFingerLongPressStateMove)},
            {MMI::PointerEvent::POINTER_ACTION_CANCEL, BIND(HandleCancelEvent)}}
        },
        {TouchExplorationState::ONE_FINGER_SWIPE, {
            {MMI::PointerEvent::POINTER_ACTION_DOWN, BIND(HandleOneFingerSwipeStateDown)},
            {MMI::PointerEvent::POINTER_ACTION_UP, BIND(HandleOneFingerSwipeStateUp)},
            {MMI::PointerEvent::POINTER_ACTION_MOVE, BIND(HandleOneFingerSwipeStateMove)},
            {MMI::PointerEvent::POINTER_ACTION_CANCEL, BIND(HandleCancelEvent)}}
        },
        {TouchExplorationState::ONE_FINGER_SINGLE_TAP, {
            {MMI::PointerEvent::POINTER_ACTION_DOWN, BIND(HandleOneFingerSingleTapStateDown)},
            {MMI::PointerEvent::POINTER_ACTION_CANCEL, BIND(HandleCancelEvent)}}
        },
        {TouchExplorationState::ONE_FINGER_SINGLE_TAP_THEN_DOWN, {
            {MMI::PointerEvent::POINTER_ACTION_DOWN, BIND(HandleOneFingerSingleTapThenDownStateDown)},
            {MMI::PointerEvent::POINTER_ACTION_UP, BIND(HandleOneFingerSingleTapThenDownStateUp)},
            {MMI::PointerEvent::POINTER_ACTION_MOVE, BIND(HandleOneFingerSingleTapThenDownStateMove)},
            {MMI::PointerEvent::POINTER_ACTION_CANCEL, BIND(HandleCancelEvent)}}
        }
    };
}

TouchExplorationEventHandler::TouchExplorationEventHandler(
    const std::shared_ptr<AppExecFwk::EventRunner> &runner, TouchExploration &server): AppExecFwk::EventHandler(runner),
    server_(server)
{
}

// LCOV_EXCL_START
void TouchExplorationEventHandler::ProcessEvent(const AppExecFwk::InnerEvent::Pointer &event)
{
    HILOG_INFO("TEhandler process event id = %{public}d, currentState is %{public}d", event->GetInnerEventId(),
        server_.GetCurrentState());

    TouchExplorationMsg msg = static_cast<TouchExplorationMsg>(event->GetInnerEventId());
    switch (msg) {
        case TouchExplorationMsg::SEND_HOVER_MSG:
            server_.HoverEventRunner();
            server_.Clear();
            server_.SetCurrentState(TouchExplorationState::TOUCH_INIT);
            break;
        case TouchExplorationMsg::LONG_PRESS_MSG:
            server_.CancelPostEvent(TouchExplorationMsg::SEND_HOVER_MSG);
            server_.HoverEventRunner();
            server_.SetCurrentState(TouchExplorationState::ONE_FINGER_LONG_PRESS);
            break;
        case TouchExplorationMsg::DOUBLE_TAP_AND_LONG_PRESS_MSG:
            if (!(server_.SendDoubleTapAndLongPressDownEvent())) {
                server_.SetCurrentState(TouchExplorationState::INVALID);
                return;
            }
            server_.SetCurrentState(TouchExplorationState::ONE_FINGER_DOUBLE_TAP_AND_LONG_PRESS);
            break;
        case TouchExplorationMsg::SWIPE_COMPLETE_TIMEOUT_MSG:
            server_.HoverEventRunner();
            server_.SetCurrentState(TouchExplorationState::ONE_FINGER_LONG_PRESS);
            break;
        case TouchExplorationMsg::WAIT_ANOTHER_FINGER_DOWN_MSG:
            if (server_.GetCurrentState() == TouchExplorationState::TWO_FINGERS_TAP ||
                server_.GetCurrentState() == TouchExplorationState::THREE_FINGERS_TAP ||
                server_.GetCurrentState() == TouchExplorationState::FOUR_FINGERS_TAP) {
                server_.Clear();
                server_.SetCurrentState(TouchExplorationState::INVALID);
            }
            break;
        default:
            server_.ProcessMultiFingerGesture(msg, server_.GetCurrentDisplayId());
            break;
    }
}
// LCOV_EXCL_STOP

TouchExploration::TouchExploration()
{
    InitOneFingerGestureFuncMap();
    InitTwoFingerGestureFuncMap();
    InitThreeFingerGestureFuncMap();
    InitFourFingerGestureFuncMap();

#ifdef OHOS_BUILD_ENABLE_DISPLAY_MANAGER
    AccessibilityDisplayManager &displayMgr = Singleton<AccessibilityDisplayManager>::GetInstance();
    auto display = displayMgr.GetDefaultDisplay();
    if (display == nullptr) {
        HILOG_ERROR("get display is nullptr");
        return;
    }
    moveThreshold_ = CalculateMoveThreshold(display->GetDpi());
    float pixelsPerCm = display->GetDpi() / INCH_TO_CM;
    xMinPixels_ = pixelsPerCm * MIN_CM_BETWEEN_SAMPLES;
    yMinPixels_ = pixelsPerCm * MIN_CM_BETWEEN_SAMPLES;
    float density = display->GetVirtualPixelRatio();
    multiTapOffsetThresh_ = static_cast<int32_t>(density * MULTI_TAP_SLOP + MULTI_TAP_SLOP_DELTA);
    mMinPixelsBetweenSamplesX_ = display->GetWidth() * PIXEL_MULTIPLIER;
    mMinPixelsBetweenSamplesY_ = display->GetHeight() * PIXEL_MULTIPLIER;
#else
    HILOG_WARN("not support display manager");
    moveThreshold_ = 1;
    xMinPixels_ = 1;
    yMinPixels_ = 1;
    multiTapOffsetThresh_ = static_cast<int32_t>(1 * MULTI_TAP_SLOP + MULTI_TAP_SLOP_DELTA);
    mMinPixelsBetweenSamplesX_ = 1;
    mMinPixelsBetweenSamplesY_ = 1;
#endif
}

void TouchExploration::StartUp()
{
    runner_ = AccessibilityInputInterceptor::GetInstance()->GetInputManagerRunner();
    if (!runner_) {
        HILOG_ERROR("get runner failed");
        return;
    }

    handler_ = std::make_shared<TouchExplorationEventHandler>(runner_, *this);
    if (!handler_) {
        HILOG_ERROR("create event handler failed");
        return;
    }

    if (!gestureRunner_) {
        gestureRunner_ = AppExecFwk::EventRunner::Create(AAMS_GESTURE_RUNNER_NAME, AppExecFwk::ThreadMode::FFRT);
        if (!gestureRunner_) {
            HILOG_ERROR("TouchExploration::StartUp failed:create AAMS gesture runner failed");
            return;
        }
    }

    gestureHandler_ = std::make_shared<AppExecFwk::EventHandler>(
        Singleton<ExtendServiceManager>::GetInstance().GetGestureRunner()); // runner没释放 gestureRunner_.reset();
}

bool TouchExploration::OnPointerEvent(MMI::PointerEvent &event)
{
    HILOG_DEBUG("PointerAction:%{public}d, PointerId:%{public}d, currentState:%{public}d.", event.GetPointerAction(),
        event.GetPointerId(), static_cast<int32_t>(GetCurrentState()));
    if (event.GetSourceType() != MMI::PointerEvent::SOURCE_TYPE_TOUCHSCREEN) {
        EventTransmission::OnPointerEvent(event);
        return false;
    }

    MMI::PointerEvent::PointerItem pointerItem;
    std::vector<int32_t> pIds = event.GetPointerIds();
    for (auto& pId : pIds) {
        if (!event.GetPointerItem(pId, pointerItem)) {
            HILOG_ERROR("get pointerItem(%{public}d) failed", pId);
            return false;
        }
        if (pointerItem.GetToolType() == MMI::PointerEvent::TOOL_TYPE_PEN) {
            EventTransmission::OnPointerEvent(event);
            return false;
        }
    }

    // Send touch event to AA to control volume adjustment.
    SendTouchEventToAA(event);

    HandlePointerEvent(event);
    return true;
}

void TouchExploration::HandlePointerEvent(MMI::PointerEvent &event)
{
    HILOG_DEBUG();
    if (GetCurrentState() == TouchExplorationState::PASSING_THROUGH) {
        HandlePassingThroughState(event);
        return;
    }
    if (GetCurrentState() == TouchExplorationState::INVALID) {
        HandleInvalidState(event);
        return;
    }
    if (GetCurrentState() == TouchExplorationState::ONE_FINGER_DOUBLE_TAP_AND_LONG_PRESS) {
        HandleOneFingerDoubleTapAndLongPressState(event);
        return;
    }

    auto iter = handleEventFuncMap_.find(GetCurrentState());
    if (iter != handleEventFuncMap_.end()) {
        auto funcMap = iter->second.find(event.GetPointerAction());
        if (funcMap != iter->second.end()) {
            funcMap->second(event);
            return;
        }
    }

    MMI::PointerEvent::PointerItem pointerItem;
    event.GetPointerItem(event.GetPointerId(), pointerItem);
    // If the event is not processed, GetCurrentState() is set to TOUCH_INIT when the last finger is lifted.
    if (event.GetPointerIds().size() == static_cast<uint32_t>(PointerCount::POINTER_COUNT_1) ||
        !pointerItem.IsPressed()) {
        Clear();
        SetCurrentState(TouchExplorationState::TOUCH_INIT);
    }
}

void TouchExploration::SendAccessibilityEventToAA(EventType eventType, uint64_t displayId)
{
    HILOG_INFO("eventType is 0x%{public}x.", eventType);
 
    Singleton<ExtendServiceManager>::GetInstance().sendAccessibilityEventToAACallback(
        eventType, GestureType::GESTURE_INVALID, displayId);
}

void TouchExploration::SendTouchEventToAA(MMI::PointerEvent &event)
{
    if (event.GetPointerIds().size() != static_cast<uint32_t>(PointerCount::POINTER_COUNT_1) ||
        event.GetPointerId() >= SIMULATE_POINTER_ID) {
        return;
    }

    MMI::PointerEvent::PointerItem pointerItem {};
    uint64_t displayId = static_cast<uint64_t>(event.GetTargetDisplayId());
    event.GetPointerItem(event.GetPointerId(), pointerItem);
    if (event.GetPointerAction() == MMI::PointerEvent::POINTER_ACTION_DOWN) {
        SendAccessibilityEventToAA(EventType::TYPE_TOUCH_BEGIN, displayId);
    } else if (!pointerItem.IsPressed()) {
        SendAccessibilityEventToAA(EventType::TYPE_TOUCH_END, displayId);
    }
}

void TouchExploration::SendGestureEventToAA(GestureType gestureId, uint64_t displayId)
{
    HILOG_INFO("gestureId is %{public}d.", static_cast<int32_t>(gestureId));
    if (gestureId == GestureType::GESTURE_THREE_FINGER_DOUBLE_TAP ||
        gestureId == GestureType::GESTURE_THREE_FINGER_DOUBLE_TAP_AND_HOLD) {
        if (AccessibilityInputInterceptor::GetInstance()->IsZoomGestureEnabled() &&
            Singleton<ExtendServiceManager>::GetInstance().getMagnificationTriggerMethodCallback() ==
            THREE_FINGER_DOUBLE_TAP_MODE) {
            return;
        }
    }

    Singleton<ExtendServiceManager>::GetInstance().sendAccessibilityEventToAACallback(
        EventType::TYPE_GESTURE_EVENT, gestureId, displayId);
}

void TouchExploration::SendEventToMultimodal(MMI::PointerEvent event, ChangeAction action)
{
    HILOG_DEBUG("action:%{public}d, SourceType:%{public}d.", action, event.GetSourceType());

    switch (action) {
        case ChangeAction::HOVER_MOVE:
            event.SetPointerAction(MMI::PointerEvent::POINTER_ACTION_HOVER_MOVE);
            break;
        case ChangeAction::POINTER_DOWN:
            event.SetPointerAction(MMI::PointerEvent::POINTER_ACTION_DOWN);
            break;
        case ChangeAction::POINTER_UP:
            event.SetPointerAction(MMI::PointerEvent::POINTER_ACTION_UP);
            break;
        case ChangeAction::HOVER_ENTER:
            event.SetPointerAction(MMI::PointerEvent::POINTER_ACTION_HOVER_ENTER);
            break;
        case ChangeAction::HOVER_EXIT:
            event.SetPointerAction(MMI::PointerEvent::POINTER_ACTION_HOVER_EXIT);
            break;
        case ChangeAction::HOVER_CANCEL:
            event.SetPointerAction(MMI::PointerEvent::POINTER_ACTION_HOVER_CANCEL);
            break;
        default:
            break;
    }
    EventTransmission::OnPointerEvent(event);
}

void TouchExploration::SendScreenWakeUpEvent()
{
    HILOG_DEBUG();
#ifdef OHOS_BUILD_ENABLE_POWER_MANAGER
    Singleton<AccessibilityExtendPowerManager>::GetInstance().RefreshActivity();
#endif
}

void TouchExploration::HoverEventRunner()
{
    for (auto& event : receivedPointerEvents_) {
        if (event.GetPointerAction() == MMI::PointerEvent::POINTER_ACTION_DOWN) {
            SendEventToMultimodal(event, ChangeAction::HOVER_ENTER);
        } else if (event.GetPointerAction() == MMI::PointerEvent::POINTER_ACTION_MOVE) {
            SendEventToMultimodal(event, ChangeAction::HOVER_MOVE);
        } else if (event.GetPointerAction() == MMI::PointerEvent::POINTER_ACTION_UP) {
            SendEventToMultimodal(event, ChangeAction::HOVER_EXIT);
        }
    }
}

void TouchExploration::HandleInitStateDown(MMI::PointerEvent &event)
{
    if (event.GetPointerIds().size() == static_cast<uint32_t>(PointerCount::POINTER_COUNT_1)) {
        receivedPointerEvents_.push_back(event);
        SetCurrentState(TouchExplorationState::ONE_FINGER_DOWN);
        handler_->SendEvent(static_cast<uint32_t>(TouchExplorationMsg::SEND_HOVER_MSG), 0,
            static_cast<int32_t>(TimeoutDuration::DOUBLE_TAP_TIMEOUT));
        handler_->SendEvent(static_cast<uint32_t>(TouchExplorationMsg::LONG_PRESS_MSG), 0,
            static_cast<int32_t>(TimeoutDuration::LONG_PRESS_TIMEOUT));
        handler_->SendEvent(static_cast<uint32_t>(TouchExplorationMsg::WAIT_ANOTHER_FINGER_DOWN_MSG), 0,
            static_cast<int32_t>(TimeoutDuration::MULTI_FINGER_TAP_INTERVAL_TIMEOUT));
        currentDisplayId_.store(event.GetTargetDisplayId());
        return;
    }

    SendEventToMultimodal(event, ChangeAction::NO_CHANGE);
    SetCurrentState(TouchExplorationState::PASSING_THROUGH);
}

void TouchExploration::HandleInitStateUp(MMI::PointerEvent &event)
{
    SendEventToMultimodal(event, ChangeAction::NO_CHANGE);

    if (event.GetPointerIds().size() != static_cast<uint32_t>(PointerCount::POINTER_COUNT_1)) {
        SetCurrentState(TouchExplorationState::PASSING_THROUGH);
    }
}

void TouchExploration::HandleInitStateMove(MMI::PointerEvent &event)
{
    SendEventToMultimodal(event, ChangeAction::NO_CHANGE);
    SetCurrentState(TouchExplorationState::PASSING_THROUGH);
}

void TouchExploration::HandlePassingThroughState(MMI::PointerEvent &event)
{
    SendEventToMultimodal(event, ChangeAction::NO_CHANGE);

    MMI::PointerEvent::PointerItem pointerItem {};
    event.GetPointerItem(event.GetPointerId(), pointerItem);

    // the last finger is lifted
    if ((event.GetPointerIds().size() == static_cast<uint32_t>(PointerCount::POINTER_COUNT_1)) &&
        (!pointerItem.IsPressed())) {
        SetCurrentState(TouchExplorationState::TOUCH_INIT);
    }
}

void TouchExploration::HandleInvalidState(MMI::PointerEvent &event)
{
    MMI::PointerEvent::PointerItem pointerItem {};
    event.GetPointerItem(event.GetPointerId(), pointerItem);

    if (event.GetPointerAction() == MMI::PointerEvent::POINTER_ACTION_MOVE) {
        SendScreenWakeUpEvent();
    }

    // the last finger is lifted
    if ((event.GetPointerIds().size() == static_cast<uint32_t>(PointerCount::POINTER_COUNT_1)) &&
        (!pointerItem.IsPressed())) {
        SetCurrentState(TouchExplorationState::TOUCH_INIT);
    }
}

void TouchExploration::HandleCancelEvent(MMI::PointerEvent &event)
{
    if (GetCurrentState() == TouchExplorationState::TWO_FINGERS_DRAG && event.GetPointerId() == draggingPid_) {
        SendEventToMultimodal(event, ChangeAction::NO_CHANGE);
    }
    SendEventToMultimodal(event, ChangeAction::HOVER_CANCEL);

    MMI::PointerEvent::PointerItem pointerItem {};
    event.GetPointerItem(event.GetPointerId(), pointerItem);

    // the last finger is lifted
    if ((event.GetPointerIds().size() == static_cast<uint32_t>(PointerCount::POINTER_COUNT_1)) &&
        (!pointerItem.IsPressed())) {
        Clear();
        SetCurrentState(TouchExplorationState::TOUCH_INIT);
    }
}

void TouchExploration::HandleOneFingerDownStateDown(MMI::PointerEvent &event)
{
    receivedPointerEvents_.push_back(event);
    CancelPostEvent(TouchExplorationMsg::SEND_HOVER_MSG);
    CancelPostEvent(TouchExplorationMsg::LONG_PRESS_MSG);
    draggingPid_ = event.GetPointerId();
    if (!handler_->HasInnerEvent(static_cast<uint32_t>(TouchExplorationMsg::WAIT_ANOTHER_FINGER_DOWN_MSG))) {
        SetCurrentState(TouchExplorationState::TWO_FINGERS_UNKNOWN);
        return;
    }

    CancelPostEvent(TouchExplorationMsg::WAIT_ANOTHER_FINGER_DOWN_MSG);
    handler_->SendEvent(static_cast<uint32_t>(TouchExplorationMsg::WAIT_ANOTHER_FINGER_DOWN_MSG), 0,
        static_cast<int32_t>(TimeoutDuration::MULTI_FINGER_TAP_INTERVAL_TIMEOUT));
    handler_->SendEvent(static_cast<uint32_t>(TouchExplorationMsg::TWO_FINGER_SINGLE_TAP_MSG), 0,
        static_cast<int32_t>(TimeoutDuration::DOUBLE_TAP_TIMEOUT));
    handler_->SendEvent(static_cast<uint32_t>(TouchExplorationMsg::TWO_FINGER_LONG_PRESS_MSG), 0,
        static_cast<int32_t>(TimeoutDuration::DOUBLE_TAP_TIMEOUT));
    SetCurrentState(TouchExplorationState::TWO_FINGERS_DOWN);
}

void TouchExploration::HandleOneFingerDownStateUp(MMI::PointerEvent &event)
{
    CancelPostEvent(TouchExplorationMsg::LONG_PRESS_MSG);
    CancelPostEvent(TouchExplorationMsg::WAIT_ANOTHER_FINGER_DOWN_MSG);
    receivedPointerEvents_.push_back(event);
    SetCurrentState(TouchExplorationState::ONE_FINGER_SINGLE_TAP);
}

void TouchExploration::HandleOneFingerDownStateMove(MMI::PointerEvent &event)
{
    receivedPointerEvents_.push_back(event);

    MMI::PointerEvent::PointerItem pointerItem;
    event.GetPointerItem(event.GetPointerId(), pointerItem);

    MMI::PointerEvent startPointerEvent = receivedPointerEvents_.front();
    MMI::PointerEvent::PointerItem startPointerItem;
    startPointerEvent.GetPointerItem(startPointerEvent.GetPointerId(), startPointerItem);

    float offsetX = startPointerItem.GetRawDisplayX() - pointerItem.GetRawDisplayX();
    float offsetY = startPointerItem.GetRawDisplayY() - pointerItem.GetRawDisplayY();
    double duration = hypot(offsetX, offsetY);
    if (duration > moveThreshold_) {
        CancelPostEvent(TouchExplorationMsg::SEND_HOVER_MSG);
        CancelPostEvent(TouchExplorationMsg::WAIT_ANOTHER_FINGER_DOWN_MSG);
        CancelPostEvent(TouchExplorationMsg::LONG_PRESS_MSG);
        receivedPointerEvents_.clear();
        receivedPointerEvents_.push_back(event);
        oneFingerSwipePrePointer_ = startPointerItem;
        Pointer mp;
        mp.px_ = static_cast<float>(startPointerItem.GetRawDisplayX());
        mp.py_ = static_cast<float>(startPointerItem.GetRawDisplayY());
        oneFingerSwipeRoute_.clear();
        oneFingerSwipeRoute_.push_back(mp);
        handler_->SendEvent(static_cast<uint32_t>(TouchExplorationMsg::SWIPE_COMPLETE_TIMEOUT_MSG), 0,
            static_cast<int32_t>(TimeoutDuration::SWIPE_COMPLETE_TIMEOUT));
        SetCurrentState(TouchExplorationState::ONE_FINGER_SWIPE);
        SendScreenWakeUpEvent();
    }
}

void TouchExploration::HandleOneFingerLongPressStateDown(MMI::PointerEvent &event)
{
    receivedPointerEvents_.push_back(event);
    draggingPid_ = event.GetPointerId();
    SetCurrentState(TouchExplorationState::TWO_FINGERS_UNKNOWN);
}

void TouchExploration::HandleOneFingerLongPressStateUp(MMI::PointerEvent &event)
{
    Clear();
    SendEventToMultimodal(event, ChangeAction::HOVER_EXIT);
    SetCurrentState(TouchExplorationState::TOUCH_INIT);
}

void TouchExploration::HandleOneFingerLongPressStateMove(MMI::PointerEvent &event)
{
    SendEventToMultimodal(event, ChangeAction::HOVER_MOVE);
}

void TouchExploration::HandleOneFingerSwipeStateDown(MMI::PointerEvent &event)
{
    Clear();
    CancelPostEvent(TouchExplorationMsg::SWIPE_COMPLETE_TIMEOUT_MSG);
    SetCurrentState(TouchExplorationState::INVALID);
}

void TouchExploration::AddOneFingerSwipeEvent(MMI::PointerEvent &event)
{
    HILOG_DEBUG();
    MMI::PointerEvent::PointerItem pointerItem {};
    event.GetPointerItem(event.GetPointerId(), pointerItem);

    if (receivedPointerEvents_.empty()) {
        HILOG_ERROR("received pointer event is null!");
        return;
    }

    MMI::PointerEvent preMoveEvent = receivedPointerEvents_.back();
    MMI::PointerEvent::PointerItem preMovePointerItem {};
    preMoveEvent.GetPointerItem(preMoveEvent.GetPointerId(), preMovePointerItem);
    float offsetX = preMovePointerItem.GetRawDisplayX() - pointerItem.GetRawDisplayX();
    float offsetY = preMovePointerItem.GetRawDisplayY() - pointerItem.GetRawDisplayY();
    double duration = hypot(offsetX, offsetY);
    if (duration > moveThreshold_) {
        receivedPointerEvents_.push_back(event);
        CancelPostEvent(TouchExplorationMsg::SWIPE_COMPLETE_TIMEOUT_MSG);
        handler_->SendEvent(static_cast<uint32_t>(TouchExplorationMsg::SWIPE_COMPLETE_TIMEOUT_MSG), 0,
            static_cast<int32_t>(TimeoutDuration::SWIPE_COMPLETE_TIMEOUT));
    }

    if ((abs(pointerItem.GetRawDisplayX() - oneFingerSwipePrePointer_.GetRawDisplayX())) >= xMinPixels_ ||
        (abs(pointerItem.GetRawDisplayY() - oneFingerSwipePrePointer_.GetRawDisplayY())) >= yMinPixels_) {
        Pointer mp;
        oneFingerSwipePrePointer_ = pointerItem;
        mp.px_ = pointerItem.GetRawDisplayX();
        mp.py_ = pointerItem.GetRawDisplayY();
        oneFingerSwipeRoute_.push_back(mp);
    }
}

std::vector<Pointer> TouchExploration::GetOneFingerSwipePath()
{
    HILOG_DEBUG();
    std::vector<Pointer> pointerPath;
    Pointer firstSeparation = oneFingerSwipeRoute_[0];
    Pointer nextPoint;
    Pointer newSeparation;
    float xUnitVector = 0;
    float yUnitVector = 0;
    float xVector = 0;
    float yVector = 0;
    float vectorLength = 0;
    int32_t numSinceFirstSep = 0;

    pointerPath.push_back(firstSeparation);
    for (size_t i = 1; i < oneFingerSwipeRoute_.size(); i++) {
        nextPoint = oneFingerSwipeRoute_[i];
        if (numSinceFirstSep > 0) {
            xVector = xUnitVector / numSinceFirstSep;
            yVector = yUnitVector / numSinceFirstSep;
            newSeparation.px_ = vectorLength * xVector + firstSeparation.px_;
            newSeparation.py_ = vectorLength * yVector + firstSeparation.py_;

            float xNextUnitVector = nextPoint.px_ - newSeparation.px_;
            float yNextUnitVector = nextPoint.py_ - newSeparation.py_;
            float nextVectorLength = hypot(xNextUnitVector, yNextUnitVector);
            if (nextVectorLength > EPSINON) {
                xNextUnitVector /= nextVectorLength;
                yNextUnitVector /= nextVectorLength;
            }

            if ((xVector * xNextUnitVector + yVector * yNextUnitVector) < DEGREES_THRESHOLD) {
                pointerPath.push_back(newSeparation);
                firstSeparation = newSeparation;
                xUnitVector = 0;
                yUnitVector = 0;
                numSinceFirstSep = 0;
            }
        }
        xVector = nextPoint.px_ - firstSeparation.px_;
        yVector = nextPoint.py_ - firstSeparation.py_;
        vectorLength = hypot(xVector, yVector);
        numSinceFirstSep += 1;
        if (vectorLength > EPSINON) {
            xUnitVector += xVector / vectorLength;
            yUnitVector += yVector / vectorLength;
        }
    }
    pointerPath.push_back(nextPoint);
    return pointerPath;
}

int32_t TouchExploration::GetSwipeDirection(const int32_t dx, const int32_t dy)
{
    if (abs(dx) > abs(dy)) {
        return dx > EPSINON ? SWIPE_RIGHT : SWIPE_LEFT;
    } else {
        return dy < EPSINON ? SWIPE_UP : SWIPE_DOWN;
    }
}

void TouchExploration::HandleOneFingerSwipeStateUp(MMI::PointerEvent &event)
{
    AddOneFingerSwipeEvent(event);
    CancelPostEvent(TouchExplorationMsg::SWIPE_COMPLETE_TIMEOUT_MSG);

    if (oneFingerSwipeRoute_.size() < LIMIT_SIZE_TWO) {
        Clear();
        SetCurrentState(TouchExplorationState::TOUCH_INIT);
        return;
    }

    std::vector<Pointer> pointerPath = GetOneFingerSwipePath();
    if (pointerPath.size() == LIMIT_SIZE_TWO) {
        int32_t swipeDirection = GetSwipeDirection(pointerPath[1].px_ - pointerPath[0].px_,
            pointerPath[1].py_ - pointerPath[0].py_);
        SendGestureEventToAA(GESTURE_DIRECTION[swipeDirection], event.GetTargetDisplayId());
    } else if (pointerPath.size() == LIMIT_SIZE_THREE) {
        int32_t swipeDirectionH = GetSwipeDirection(pointerPath[1].px_ - pointerPath[0].px_,
            pointerPath[1].py_ - pointerPath[0].py_);
        int32_t swipeDirectionHV = GetSwipeDirection(pointerPath[2].px_ - pointerPath[1].px_,
            pointerPath[2].py_ - pointerPath[1].py_);
        SendGestureEventToAA(GESTURE_DIRECTION_TO_ID[swipeDirectionH][swipeDirectionHV], event.GetTargetDisplayId());
    }

    Clear();
    SetCurrentState(TouchExplorationState::TOUCH_INIT);
}

void TouchExploration::HandleOneFingerSwipeStateMove(MMI::PointerEvent &event)
{
    AddOneFingerSwipeEvent(event);
    SendScreenWakeUpEvent();
}

// LCOV_EXCL_START
bool TouchExploration::RecordFocusedLocation(MMI::PointerEvent &event)
{
    HILOG_DEBUG();
    AccessibilityElementInfo focusedElementInfo {};
    bool ret = Singleton<ExtendServiceManager>::GetInstance().findFocusedElementCallback(focusedElementInfo,
        FIND_FOCUS_TIMEOUT, event.GetTargetDisplayId());
    if (!ret) {
        HILOG_ERROR("find focused element failed.");
        return false;
    }

    MMI::PointerEvent::PointerItem pointer {};
    event.GetPointerItem(event.GetPointerId(), pointer);

    focusedWindowId_ = focusedElementInfo.GetWindowId();
    int32_t leftX = focusedElementInfo.GetRectInScreen().GetLeftTopXScreenPostion();
    int32_t rightX = focusedElementInfo.GetRectInScreen().GetRightBottomXScreenPostion();
    int32_t topY = focusedElementInfo.GetRectInScreen().GetLeftTopYScreenPostion();
    int32_t bottomY = focusedElementInfo.GetRectInScreen().GetRightBottomYScreenPostion();

#ifdef OHOS_BUILD_ENABLE_DISPLAY_MANAGER
    AccessibilityDisplayManager &displayMgr = Singleton<AccessibilityDisplayManager>::GetInstance();
    int32_t displayWidth = displayMgr.GetWidth();
    int32_t displayHeight = displayMgr.GetHeight();
    if (leftX >= displayWidth || rightX <= 0 || topY >= displayHeight || bottomY <= 0) {
        HILOG_ERROR("the focused element is not visible!");
        return false;
    }
    leftX = leftX < 0 ? 0 : leftX;
    rightX = rightX > displayWidth ? displayWidth : rightX;
    topY = topY < 0 ? 0 : topY;
    bottomY = bottomY > displayHeight ? displayHeight : bottomY;
#endif

    offsetX_ = static_cast<int32_t>((static_cast<int64_t>(leftX) + static_cast<int64_t>(rightX)) / DIVIDE_NUM) -
        pointer.GetDisplayX();
    offsetY_ = static_cast<int32_t>((static_cast<int64_t>(topY) + static_cast<int64_t>(bottomY)) / DIVIDE_NUM) -
        pointer.GetDisplayY();
    return true;
}
// LCOV_EXCL_STOP

void TouchExploration::HandleOneFingerSingleTapStateDown(MMI::PointerEvent &event)
{
    CancelPostEvent(TouchExplorationMsg::SEND_HOVER_MSG);
    if (receivedPointerEvents_.empty()) {
        Clear();
        SetCurrentState(TouchExplorationState::INVALID);
        return;
    }

    MMI::PointerEvent::PointerItem curPointerItem;
    event.GetPointerItem(event.GetPointerId(), curPointerItem);
    MMI::PointerEvent preDownEvent = receivedPointerEvents_.front();
    MMI::PointerEvent::PointerItem preDownPointerItem;
    preDownEvent.GetPointerItem(preDownEvent.GetPointerId(), preDownPointerItem);
    int32_t durationX = preDownPointerItem.GetDisplayX() - curPointerItem.GetDisplayX();
    int32_t durationY = preDownPointerItem.GetDisplayY() - curPointerItem.GetDisplayY();
    if (durationX * durationX + durationY * durationY > multiTapOffsetThresh_ * multiTapOffsetThresh_) {
        HoverEventRunner();
        Clear();
        receivedPointerEvents_.push_back(event);
        SetCurrentState(TouchExplorationState::ONE_FINGER_DOWN);
        handler_->SendEvent(static_cast<uint32_t>(TouchExplorationMsg::SEND_HOVER_MSG), 0,
            static_cast<int32_t>(TimeoutDuration::DOUBLE_TAP_TIMEOUT));
        handler_->SendEvent(static_cast<uint32_t>(TouchExplorationMsg::LONG_PRESS_MSG), 0,
            static_cast<int32_t>(TimeoutDuration::LONG_PRESS_TIMEOUT));
        handler_->SendEvent(static_cast<uint32_t>(TouchExplorationMsg::WAIT_ANOTHER_FINGER_DOWN_MSG), 0,
            static_cast<int32_t>(TimeoutDuration::MULTI_FINGER_TAP_INTERVAL_TIMEOUT));
        return;
    }

    Clear();
    receivedPointerEvents_.push_back(event);
    handler_->SendEvent(static_cast<uint32_t>(TouchExplorationMsg::DOUBLE_TAP_AND_LONG_PRESS_MSG), 0,
        static_cast<int32_t>(TimeoutDuration::LONG_PRESS_TIMEOUT));
    SetCurrentState(TouchExplorationState::ONE_FINGER_SINGLE_TAP_THEN_DOWN);
}

void TouchExploration::HandleOneFingerSingleTapThenDownStateDown(MMI::PointerEvent &event)
{
    Clear();
    CancelPostEvent(TouchExplorationMsg::DOUBLE_TAP_AND_LONG_PRESS_MSG);
    SetCurrentState(TouchExplorationState::INVALID);
}

void TouchExploration::HandleOneFingerSingleTapThenDownStateUp(MMI::PointerEvent &event)
{
    CancelPostEvent(TouchExplorationMsg::DOUBLE_TAP_AND_LONG_PRESS_MSG);
    Clear();
    SetCurrentState(TouchExplorationState::TOUCH_INIT);

    if (!gestureHandler_) {
        HILOG_ERROR("gestureHandler is nullptr!");
        return;
    }

    std::shared_ptr<MMI::PointerEvent> pointerEvent = nullptr;
    int32_t focusedWindowId = INVALID_WINDOW_ID;
    Singleton<ExtendServiceManager>::GetInstance().getFocusedWindowIdCallback(
        focusedWindowId, event.GetTargetDisplayId());
    int32_t activeWindowId = INVALID_WINDOW_ID;
    Singleton<ExtendServiceManager>::GetInstance().getAccessibilityFocusedWindowIdCallback(
        activeWindowId, event.GetTargetDisplayId());
    if (focusedWindowId != INVALID_WINDOW_ID && focusedWindowId != activeWindowId) {
        pointerEvent = std::make_shared<MMI::PointerEvent>(event);
    }
    if (activeWindowId != INVALID_WINDOW_ID && pointerEvent) {
        pointerEvent->SetAgentWindowId(activeWindowId);
    }

    int32_t displayId = event.GetTargetDisplayId();
    bool hasCustomActions = false;
    AccessibilityElementInfo focusedElementInfo {};
    bool ret = Singleton<ExtendServiceManager>::GetInstance().findFocusedElementCallback(focusedElementInfo,
        FIND_FOCUS_TIMEOUT, displayId);
    if (ret) {
        std::vector<std::string> customActions;
        focusedElementInfo.GetCustomActionList(customActions);
        hasCustomActions = !customActions.empty();
    }

    // The task is queued to the gesture runner while this TouchExploration is created
    // and destroyed on the input interceptor thread. Capture a weak reference and
    // abandon the task if the object is already destroyed when it gets scheduled.
    wptr<TouchExploration> weakThis(this);
    gestureHandler_->PostTask([weakThis, pointerEvent, displayId, hasCustomActions]() {
        sptr<TouchExploration> strongThis = weakThis.promote();
        if (!strongThis) {
            HILOG_INFO("TouchExploration is destroyed, skip TASK_CLICK_ON_FOCUS");
            return;
        }
        if (pointerEvent) {
            pointerEvent->SetPointerAction(MMI::PointerEvent::POINTER_ACTION_HOVER_ENTER);
            Singleton<ExtendServiceManager>::GetInstance().sendPointerEventForHoverCallback(pointerEvent, displayId);
        }

        if (hasCustomActions) {
            strongThis->SendGestureEventToAA(GestureType::GESTURE_DOUBLETAP, displayId);
            return;
        }

        Singleton<ExtendServiceManager>::GetInstance().executeActionOnAccessibilityFocusedCallback(
            ActionType::ACCESSIBILITY_ACTION_CLICK, displayId);
        Singleton<ExtendServiceManager>::GetInstance().sendTouchGuideGestureToAACallback(
            displayId, strongThis->ONE_FINGER_DOUBLE_TAP_BEGIN);
        }, "TASK_CLICK_ON_FOCUS");
}

void TouchExploration::HandleOneFingerSingleTapThenDownStateMove(MMI::PointerEvent &event)
{
    MMI::PointerEvent::PointerItem pointerItem;
    event.GetPointerItem(event.GetPointerId(), pointerItem);

    MMI::PointerEvent startPointerEvent = receivedPointerEvents_.front();
    MMI::PointerEvent::PointerItem startPointerItem;
    startPointerEvent.GetPointerItem(startPointerEvent.GetPointerId(), startPointerItem);

    float offsetX = startPointerItem.GetDisplayX() - pointerItem.GetDisplayX();
    float offsetY = startPointerItem.GetDisplayY() - pointerItem.GetDisplayY();
    double duration = hypot(offsetX, offsetY);
    if (duration > moveThreshold_) {
        CancelPostEvent(TouchExplorationMsg::DOUBLE_TAP_AND_LONG_PRESS_MSG);
        Clear();
        SetCurrentState(TouchExplorationState::INVALID);
    }
}

// LCOV_EXCL_START
void TouchExploration::OffsetEvent(MMI::PointerEvent &event, bool setZOrderFlag)
{
    HILOG_DEBUG();
    if (receivedPointerEvents_.empty()) {
        HILOG_ERROR("received pointer event is null!");
        return;
    }

    MMI::PointerEvent startPointerEvent = receivedPointerEvents_.front();
    if (event.GetPointerId() != startPointerEvent.GetPointerId()) {
        return;
    }

    if (setZOrderFlag) {
        AccessibilityWindowInfo windowInfo = {};
        if (Singleton<ExtendServiceManager>::GetInstance().getAccessibilityWindowCallback(
            focusedWindowId_, windowInfo, event.GetTargetDisplayId())) {
            event.SetZOrder(static_cast<float>(windowInfo.GetWindowLayer() + 1));
        } else {
            HILOG_ERROR("get windowInfo failed");
        }
    }

    MMI::PointerEvent::PointerItem pointer {};
    event.GetPointerItem(event.GetPointerId(), pointer);
    pointer.SetTargetWindowId(focusedWindowId_);
    int32_t x = offsetX_ + pointer.GetDisplayX();
    int32_t y = offsetY_ + pointer.GetDisplayY();
#ifdef OHOS_BUILD_ENABLE_DISPLAY_MANAGER
    AccessibilityDisplayManager &displayMgr = Singleton<AccessibilityDisplayManager>::GetInstance();
    int32_t displayWidth = displayMgr.GetWidth();
    int32_t displayHeight = displayMgr.GetHeight();
    x = x < 0 ? 0 : (x >= displayWidth ? displayWidth - 1 : x);
    y = y < 0 ? 0 : (y >= displayHeight ? displayHeight - 1 : y);
#endif
    pointer.SetDisplayX(x);
    pointer.SetDisplayY(y);
    event.RemovePointerItem(event.GetPointerId());
    event.AddPointerItem(pointer);
}

bool TouchExploration::SendDoubleTapAndLongPressDownEvent()
{
    if (receivedPointerEvents_.empty()) {
        HILOG_ERROR("receivedPointerEvents_ is empty!");
        return false;
    }
    if (!RecordFocusedLocation(receivedPointerEvents_.front())) {
        return false;
    }
    OffsetEvent(receivedPointerEvents_.front(), true);
    SendEventToMultimodal(receivedPointerEvents_.front(), ChangeAction::NO_CHANGE);
    uint64_t displayId = static_cast<uint64_t>(receivedPointerEvents_.front().GetTargetDisplayId());
    Singleton<ExtendServiceManager>::GetInstance().sendTouchGuideGestureToAACallback(
        displayId, ONE_FINGER_DOUBLE_TAP_HOLD_BEGIN);
    return true;
}

void TouchExploration::HandleOneFingerDoubleTapAndLongPressState(MMI::PointerEvent &event)
{
    OffsetEvent(event, false);
    SendEventToMultimodal(event, ChangeAction::NO_CHANGE);

    MMI::PointerEvent::PointerItem pointer {};
    event.GetPointerItem(event.GetPointerId(), pointer);
    if ((event.GetPointerIds().size() == static_cast<uint32_t>(PointerCount::POINTER_COUNT_1)) &&
        (!pointer.IsPressed())) {
        Clear();
        SetCurrentState(TouchExplorationState::TOUCH_INIT);
        uint64_t displayId = static_cast<uint64_t>(event.GetTargetDisplayId());
        Singleton<ExtendServiceManager>::GetInstance().sendTouchGuideGestureToAACallback(
            displayId, ONE_FINGER_DOUBLE_TAP_HOLD_END);
    }
}
// LCOV_EXCL_STOP

void TouchExploration::Clear()
{
    receivedPointerEvents_.clear();
    draggingDownEvent_ = nullptr;
    offsetX_ = 0;
    offsetY_ = 0;
    oneFingerSwipeRoute_.clear();
    oneFingerSwipePrePointer_ = {};
    draggingPid_ = -1;
    multiTapNum_ = 0;
    multiFingerSwipeDirection_ = -1;
    multiFingerSwipeRoute_.clear();
    multiFingerSwipePrePoint_.clear();
}

void TouchExploration::DestroyEvents()
{
    HILOG_INFO();
    Clear();
    handler_->RemoveAllEvents();
    SetCurrentState(TouchExplorationState::TOUCH_INIT);
    EventTransmission::DestroyEvents();
}

uint64_t TouchExploration::GetCurrentDisplayId()
{
    return currentDisplayId_.load();
}
} // namespace Accessibility
} // namespace OHOS