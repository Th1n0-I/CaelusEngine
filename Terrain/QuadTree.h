//
// Created by thino.ivarsson on 2026-12-07.
//

#ifndef CAELUSENGINE_QUADTREE_H
#define CAELUSENGINE_QUADTREE_H
#include "Renderer/Renderer.h"
#include "Simulation/Body.h"

namespace Caelus
{
    class QuadTree
    {
    public:
        QuadTree() = delete;

        explicit QuadTree(Renderer& renderer, Body& body);
        void update();
        void record();
        void destroy();
    private:
        Body& m_body;
    };
} // Caelus

#endif //CAELUSENGINE_QUADTREE_H
