//
// Created by thino.ivarsson on 2026-12-04.
//

#ifndef CAELUSENGINE_FRAMEDATA_H
#define CAELUSENGINE_FRAMEDATA_H

#include "Math/Math.h"

namespace Caelus
{
    struct FrameData
    {
        Math::Matrix4x4 viewProj;
        Math::WorldPos camPos;
        Math::Vector3 sunRenderPos;
        int res[2];
        float fov;
        float exposure;
    };
}

#endif //CAELUSENGINE_FRAMEDATA_H
