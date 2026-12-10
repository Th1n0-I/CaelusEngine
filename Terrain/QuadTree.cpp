//
// Created by thino.ivarsson on 2026-12-07.
//

#include "QuadTree.h"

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

    float QuadTree::getDistanceFromNode(Math::Vector3 bodyRelativeWorldPos, Node& node)
    {
        Math::Vector2 faceUV = node.corner + Math::Vector2{0.5, 0.5} * node.size;
        Math::Vector3 cubePos = N[node.face] + U[node.face] * faceUV.x + V[node.face] * faceUV.y;
        Math::Vector3 spherePos = Math::normalize(cubePos);
        Math::Vector3 worldPos = spherePos * m_body.radius;

        return distance(bodyRelativeWorldPos, worldPos);
    }

    std::vector<Node> QuadTree::searchNode(Node& node, Math::Vector3 cameraPos)
    {
        std::vector<Node> leaves;

        float dist = getDistanceFromNode(cameraPos, node);

        if (node.children.empty() && dist < m_body.radius * node.size && node.depth < 10)
        {
            node.children = {
                {{}, node.corner, node.size / 2, node.face, node.depth + 1},
                {{}, {node.corner.x, node.corner.y + node.size / 2.0f}, node.size / 2, node.face, node.depth + 1},
                {{}, {node.corner.x + node.size / 2.0f, node.corner.y}, node.size / 2, node.face, node.depth + 1},
                {{}, {node.corner + node.size / 2.0f}, node.size / 2, node.face, node.depth + 1},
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
            searchNode(m_roots[i], bodyRelativeWorldPos);
            auto recieved = searchNode(m_roots[i], bodyRelativeWorldPos);
            leaves.insert(leaves.end(), recieved.begin(), recieved.end());
        }
        return leaves;
    }
} // Caelus