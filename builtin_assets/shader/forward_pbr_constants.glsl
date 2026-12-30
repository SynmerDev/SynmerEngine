#ifndef FORWARD_PBR_CONSTANTS_H
#define FORWARD_PBR_CONSTANTS_H

layout(push_constant) uniform PushConstants {
    layout(offset = 0) mat4 model;
    layout(offset = 64) uvec4 forwardInfo;
    layout(offset = 80) vec4 baseColorFactor;
    layout(offset = 96) vec4 materialFactors;
    layout(offset = 112) vec4 emissiveAlpha;
} constants;

#endif
