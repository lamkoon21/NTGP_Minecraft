#pragma once
#include <cstdint>
#include <cmath>

#include "../protocol/protocol.h"

class RemotePlayer
{
public:
    // 최신 스냅샷 상태를 목표값으로 등록
    void Push(uint32_t tick, const PlayerState& state);

    // 60Hz 고정 스텝마다 목표 상태를 향해 한 단계 보간 후 결과 반환
    bool Step(PlayerState& outState);

private:
    static constexpr int LERP_STEPS = 9;
    static constexpr float TELEPORT_DIST_SQ = 100.0f;

    bool hasState = false;
    uint32_t lastTick = 0;
    PlayerState current{};
    PlayerState target{};
    int lerpSteps = 0;
};

inline void RemotePlayer::Push(
    uint32_t tick, const PlayerState& state)
{
    if (hasState && tick < lastTick)
        return;

    lastTick = tick;

    // 최초 수신은 보간 없이 바로 표시 위치로 설정
    if (!hasState)
    {
        current = state;
        target = state;
        lerpSteps = 0;
        hasState = true;
        return;
    }

    // 이전 목표 위치와 10칸 넘게 차이나면 순간이동으로 판단해 즉시 적용
    const float dx = state.x - target.x;
    const float dy = state.y - target.y;
    const float dz = state.z - target.z;
    if (dx * dx + dy * dy + dz * dz > TELEPORT_DIST_SQ)
    {
        current = state;
        target = state;
        lerpSteps = 0;
        return;
    }

    // 위치나 시선이 바뀐 경우에만 보간 스텝을 갱신해 중복 틱의 멈춤 방지
    const bool moved =
        state.x != target.x || state.y != target.y || state.z != target.z ||
        state.yaw != target.yaw || state.pitch != target.pitch;
    if (moved)
        lerpSteps = LERP_STEPS;

    target = state;
}

inline bool RemotePlayer::Step(PlayerState& outState)
{
    if (!hasState)
        return false;

    if (lerpSteps > 0)
    {
        const float alpha = 1.0f / static_cast<float>(lerpSteps);
        current.x += (target.x - current.x) * alpha;
        current.y += (target.y - current.y) * alpha;
        current.z += (target.z - current.z) * alpha;
        current.pitch += (target.pitch - current.pitch) * alpha;

        // yaw는 최단 회전 방향으로 보간 후 -180~180 범위 유지
        const float yawDelta = std::remainder(target.yaw - current.yaw, 360.0f);
        current.yaw = std::remainder(current.yaw + yawDelta * alpha, 360.0f);

        --lerpSteps;
    }

    // 슬롯, 이동 모드, 팔 휘두르기 번호는 지연 없이 즉시 반영
    current.block_kind = target.block_kind;
    current.flags = target.flags;
    current.swing_seq = target.swing_seq;

    outState = current;
    return true;
}
