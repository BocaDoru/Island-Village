#ifndef TERRAIN_HPP
#define TERRAIN_HPP

#include <vector>
#include <glm/glm.hpp>
#include "Mesh.hpp"

namespace gps {
    struct NoiseLayer{
        float frequency;
        float amplitude;
        float exponent;

        bool maskByPrevious;

        int octaves;
        float persistence;
        float lacunarity;
    };

    struct TerrainConfig {
        std::vector<NoiseLayer> layers;
        float oceanFloor;
        glm::vec2 offset;
    };

    Mesh generateTerrain(int width, int depth, float spacing, TerrainConfig config);
    float getHeight(float x, float z, TerrainConfig config);
}

#endif