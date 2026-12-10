//
// Created by thino.ivarsson on 2026-12-07.
//

#ifndef CAELUSENGINE_QUADTREE_H
#define CAELUSENGINE_QUADTREE_H
#include "Renderer/Renderer.h"
#include "Simulation/Body.h"

namespace Caelus
{
    struct Node
    {
        std::vector<Node> children;
        Math::Vector2 corner;
        float size;
        int face;
        int depth;
    };

    class QuadTree
    {
    public:

        QuadTree(Body& body);
        std::vector<Node> getLeaves(Math::WorldPos cameraPos);
    private:
        std::vector<Node> searchNode(Node& node, Math::Vector3 cameraPos);
        float getDistanceFromNode(Math::Vector3 bodyRelativeWorldPos, Node& node);

        Node m_roots[6];
        Body& m_body;
    };
} // Caelus

#endif //CAELUSENGINE_QUADTREE_H
