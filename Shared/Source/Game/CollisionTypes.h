#pragma once

#include <array>

// 서버 충돌 판정과 클라이언트 디버그 표시에 사용하는 회전된 상자(OBB).
struct OrientedBox
{
    // 월드 좌표계에서의 박스 중심.
    std::array<float, 3> center{};

    // 박스의 로컬 X, Y, Z축을 월드 좌표계로 표현한 방향.
    // 각 축은 길이가 1이고 서로 수직이어야 한다. 기본값은 회전하지 않은 상태.
    std::array<std::array<float, 3>, 3> axes
    {{
        { 1.0f, 0.0f, 0.0f },
        { 0.0f, 1.0f, 0.0f },
        { 0.0f, 0.0f, 1.0f }
    }};

    // 각 축 방향의 반크기(폭/2, 높이/2, 두께/2). 각 값은 0 이상이어야 한다.
    std::array<float, 3> halfExtents{};
};
