//
// Created by thino.ivarsson on 2026-12-07.
//

#include "QuadTree.h"

#include <algorithm>

namespace Caelus
{
    const Math::Vector3 N[6] = {{0, 1, 0}, {0, -1, 0}, {1, 0, 0}, {-1, 0, 0}, {0, 0, 1}, {0, 0, -1}};
    const Math::Vector3 U[6] = {{1, 0, 0}, {1, 0, 0}, {0, 0, 1}, {0, 0, 1}, {0, -1, 0}, {0, 1, 0}};
    const Math::Vector3 V[6] = {{0, 0, -1}, {0, 0, 1}, {0, -1, 0}, {0, 1, 0}, {1, 0, 0}, {1, 0, 0}};

    QuadTree::QuadTree(Body& body) : m_body(body)
    {
        for (int i = 0; i < 6; i++)
        {
            m_roots[i] ={
                .children = {},
                .corner = {-1, -1},
                .size = 2,
                .face = i,
            };
        }
    }
    
    Math::Vector3 QuadTree::getNodeBodyRelativeWorldPos(Node& node, Math::Vector2 uv) {
        Math::Vector2 faceUV = node.corner + uv * node.size;
        Math::Vector3 cubePos = N[node.face] + U[node.face] * faceUV.x + V[node.face] * faceUV.y;
        Math::Vector3 spherePos = Math::normalize(cubePos);
        return spherePos * m_body.radius;
    }

    float QuadTree::getDistanceFromNode(Math::Vector3 bodyRelativeWorldPos, Node& node)
    {
        float dx = std::fmax(std::fmax(node.BoundingBoxMin.x - bodyRelativeWorldPos.x, bodyRelativeWorldPos.x - node.BoundingBoxMax.x), 0.0f);
        float dy = std::fmax(std::fmax(node.BoundingBoxMin.y - bodyRelativeWorldPos.y, bodyRelativeWorldPos.y - node.BoundingBoxMax.y), 0.0f);
        float dz = std::fmax(std::fmax(node.BoundingBoxMin.z - bodyRelativeWorldPos.z, bodyRelativeWorldPos.z - node.BoundingBoxMax.z), 0.0f);
        
        return Math::Vector3{dx, dy, dz}.length();
    }

    Node QuadTree::makeNode(Math::Vector2 corner, float size, int face, int depth) {
        Node node;
        node.children = {};
        node.corner = corner;
        node.depth = depth;
        node.face = face;
        node.size = size;

        constexpr float BIG = std::numeric_limits<float>::max();
        
        Math::Vector3 boundingBoxMin = Math::Vector3{BIG, BIG, BIG};
        Math::Vector3 boundingBoxMax = Math::Vector3{-BIG, -BIG, -BIG};
        
        for (int x = -1; x <= 1; x++) {
            for (int y = -1; y <= 1; y++) {
                auto p = getNodeBodyRelativeWorldPos(node, Math::Vector2{x / 2.0f + 0.5f, y / 2.0f + 0.5f});
                if (p.x < boundingBoxMin.x) boundingBoxMin.x = p.x;
                if (p.x > boundingBoxMax.x) boundingBoxMax.x = p.x;
                if (p.y < boundingBoxMin.y) boundingBoxMin.y = p.y;
                if (p.y > boundingBoxMax.y) boundingBoxMax.y = p.y;
                if (p.z < boundingBoxMin.z) boundingBoxMin.z = p.z;
                if (p.z > boundingBoxMax.z) boundingBoxMax.z = p.z;
            }
        }
        
        node.BoundingBoxMin = boundingBoxMin;
        node.BoundingBoxMax = boundingBoxMax;
        
        return node;
    }

    std::vector<Node> QuadTree::searchNode(Node& node, Math::Vector3 cameraPos)
    {
        std::vector<Node> leaves;

        float dist = getDistanceFromNode(cameraPos, node);

        if (node.children.empty() && dist < m_body.radius * node.size && node.depth < 15)
        {
            node.children = {
                makeNode(node.corner, node.size / 2, node.face, node.depth + 1),
                makeNode({node.corner.x, node.corner.y + node.size / 2.0f}, node.size / 2, node.face, node.depth + 1),
                makeNode({node.corner.x + node.size / 2.0f, node.corner.y}, node.size / 2, node.face, node.depth + 1),
                makeNode({node.corner + node.size / 2.0f}, node.size / 2, node.face, node.depth + 1),
            };
        }

        if (!node.children.empty() && dist > m_body.radius * node.size * 1.5) node.children = {};

        if (node.children.empty())
        {
            leaves.push_back(node);
        }else
        {
            for (auto& child : node.children)
            {
                auto recieved = searchNode(child, cameraPos);
                leaves.insert(leaves.end(), recieved.begin(), recieved.end());
            }
        }
        return leaves;
    }

    std::vector<Node> QuadTree::getLeaves(Math::WorldPos cameraPos)
    {
        Math::Vector3 bodyRelativeWorldPos = Math::toRenderSpace(cameraPos, m_body.worldPosition);
        std::vector<Node> leaves;
        for (int i = 0; i < 6; i++)
        {
            auto recieved = searchNode(m_roots[i], bodyRelativeWorldPos);
            leaves.insert(leaves.end(), recieved.begin(), recieved.end());
        }
        return leaves;
    }
} // Caelus