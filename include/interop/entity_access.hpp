#ifndef SYNMER_INTEROP_ENTITY_ACCESS_HPP
#define SYNMER_INTEROP_ENTITY_ACCESS_HPP

#include <scene.hpp>

namespace synmer::interop
{
    inline bool IsEntityValid(uint32_t entity)
    {
        return synmer::common::SceneManager::GetInstance()->registry.valid(static_cast<entt::entity>(entity));
    }
}

#endif
