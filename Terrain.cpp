#include "Terrain.hpp"
#include <vector>

namespace gps {

    float random(glm::vec2 st) {
        return glm::fract(sin(glm::dot(st, glm::vec2(12.9898f, 78.233f))) * 43758.5453123f);
    }

    float noise(glm::vec2 st) {
        glm::vec2 i = glm::floor(st);
        glm::vec2 f = glm::fract(st);

        f = f * f * (3.0f - 2.0f * f);

        float a = random(i);
        float b = random(i + glm::vec2(1.0f, 0.0f));
        float c = random(i + glm::vec2(0.0f, 1.0f));
        float d = random(i + glm::vec2(1.0f, 1.0f));

        return glm::mix(glm::mix(a, b, f.x), glm::mix(c, d, f.x), f.y);
    }

    float getLayerNoise(float x, float z, NoiseLayer layer, glm::vec2 offset) {
        float total = 0.0f;
        float frequency = layer.frequency;
        float amplitude = 1.0f;
        float maxValue = 0.0f;

        for (int i = 0; i < layer.octaves; i++) {
            float n = noise(glm::vec2((x + offset.x) * frequency, (z + offset.y) * frequency));

            if (i > 0) n = n * n;

            total += n * amplitude;
            maxValue += amplitude;

            amplitude *= layer.persistence;
            frequency *= layer.lacunarity;
        }

        float normalized = total / maxValue;

        return pow(normalized, layer.exponent);
    }

    float terraceHeight(float rawHeight, float stepSize) {
        return std::floor(rawHeight / stepSize) * stepSize;
    }

    float getHeight(float x, float z, TerrainConfig config) {
        float finalHeight = 0.0f;
        float maskValue = 1.0f;

        for (const auto& layer : config.layers) {
            float layerValue = getLayerNoise(x, z, layer, config.offset);

            float calculatedHeight = layerValue * layer.amplitude;

            if (layer.maskByPrevious) {
                float currentMask = glm::clamp(finalHeight / 10.0f, 0.0f, 1.0f);
                calculatedHeight *= currentMask;
            }

            finalHeight += calculatedHeight;
        }

        if (finalHeight < config.oceanFloor) {
            finalHeight = config.oceanFloor;
        }

        float processedHeight = finalHeight;
        float plainLimit = 8.0f;
        float hillLimit = 25.0f;

        if (finalHeight < plainLimit) {
            float flattened = finalHeight * 0.6f;
            processedHeight = std::floor(flattened / 0.5f) * 0.5f;
        }
        else if (finalHeight < hillLimit) {
            float hilly = finalHeight * 0.7f;
            processedHeight = std::floor(hilly / 1.5f) * 1.5f;
        }
        else {
            float mountain = finalHeight * 1.0f;
            processedHeight = std::floor(mountain / 2.5f) * 2.5f;
        }

        float blockiness = 0.7f;

        return glm::mix(finalHeight, processedHeight, blockiness);
    }

    Mesh generateTerrain(int width, int depth, float spacing, TerrainConfig config) {
        std::vector<Vertex> vertices;
        std::vector<GLuint> indices;
        std::vector<Texture> textures;

        vertices.resize(width * depth);

        for (int z = 0; z < depth; ++z) {
            for (int x = 0; x < width; ++x) {
                int index = (z * width) + x;

                float xPos = (x * spacing) - (width * spacing / 2.0f);
                float zPos = (z * spacing) - (depth * spacing / 2.0f);

                float yPos = getHeight(xPos, zPos, config);

                vertices[index].Position = glm::vec3(xPos, yPos, zPos);
                vertices[index].TexCoords = glm::vec2(x / 5.0f, z / 5.0f);
                vertices[index].Normal = glm::vec3(0.0f, 1.0f, 0.0f);
            }
        }

        for (int z = 1; z < depth - 1; ++z) {
            for (int x = 1; x < width - 1; ++x) {
                int index = (z * width) + x;

                float hL = vertices[index - 1].Position.y;
                float hR = vertices[index + 1].Position.y;
                float hD = vertices[index - width].Position.y; 
                float hU = vertices[index + width].Position.y; 

                glm::vec3 normal;
                normal.x = hL - hR;
                normal.y = 2.0f * spacing;
                normal.z = hD - hU;

                vertices[index].Normal = glm::normalize(normal);
            }
        }

        for (int z = 0; z < depth - 1; ++z) {
            for (int x = 0; x < width - 1; ++x) {
                int topLeft = (z * width) + x;
                int topRight = topLeft + 1;
                int bottomLeft = ((z + 1) * width) + x;
                int bottomRight = bottomLeft + 1;

                indices.push_back(topLeft);
                indices.push_back(bottomLeft);
                indices.push_back(topRight);

                indices.push_back(topRight);
                indices.push_back(bottomLeft);
                indices.push_back(bottomRight);
            }
        }

        return Mesh(vertices, indices, textures);
    }
}