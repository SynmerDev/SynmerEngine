#ifndef COMMON_H
#define COMMON_H

#include <logger.hpp>
#include <filesystem>
#include <paths.hpp>
#include <result.hpp>
#include <string>

#define SYNMER_EXIT(code) std::exit(code);

#define SYNMER_FATAL(...)                           \
    {                                               \
        synmer::common::Logger::Error(__VA_ARGS__); \
        SYNMER_EXIT(EXIT_FAILURE)                   \
    }

#define SYNMER_FATAL_IF(cond, ...)    \
    {                                 \
        if (cond)                     \
            SYNMER_FATAL(__VA_ARGS__) \
    }

#define GLM_FORCE_RADIANS
#define GLM_FORCE_DEPTH_ZERO_TO_ONE

#include <cstdint>

namespace synmer::common
{
    using AssetHandle = uint64_t;


}

#endif
