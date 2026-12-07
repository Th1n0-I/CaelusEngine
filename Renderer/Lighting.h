//
// Created by thino.ivarsson on 2026-12-07.
//

#ifndef CAELUSENGINE_LIGHTING_H
#define CAELUSENGINE_LIGHTING_H
#include <vector>

#include "FrameData.h"
#include "Math/Math.h"
#include "Simulation/Body.h"

namespace Caelus
{
    struct OccluderConstants {
        int32_t info[4];
        Math::Vector4 sunPosInfo;
        Math::Vector4 Occluders[28];
    };

    float GetBrightnessFromWorldPos(const Math::WorldPos& worldPos, float exposure);
    void getEclipseOccluderList(const std::vector<Body>& bodies, const FrameData& frameData, OccluderConstants& occluderConstants);
} // Caelus

#endif //CAELUSENGINE_LIGHTING_H
