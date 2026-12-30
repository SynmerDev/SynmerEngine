#ifndef PUSH_CONSTANT_H
#define PUSH_CONSTANT_H

#include <cstdint>

namespace synmer::render
{
    constexpr uint32_t GBUFFER_PREVIOUS_MODEL_INDEX_OFFSET = 64;
    constexpr uint32_t TRANSPARENT_FORWARD_INFO_OFFSET = 64;
    constexpr uint32_t MESH_MATERIAL_CONSTANT_OFFSET = 80;

    struct PushConstantInfo
    {
        uint32_t size;
        uint32_t offset;
        bool isFloat;
        const void *pValues;

        PushConstantInfo() : size(0), offset(0), isFloat(false), pValues(nullptr) {}
        PushConstantInfo(const uint32_t size, const void *pValues, const bool isFloat = true, const uint32_t offset = 0)
            : size(size), offset(offset), isFloat(isFloat), pValues(pValues) {}
    };
}

#endif
