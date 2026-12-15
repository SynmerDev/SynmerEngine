#pragma once

#include <component.hpp>
#include <json_validation.hpp>
#include <component/skeleton_animator.hpp>
#include <entt/entity/registry.hpp>
#include <memory>
#include <string>

namespace synmer::anim
{
    class Skeleton;
}

namespace synmer::common
{
    class SceneManager;
}

namespace synmer::component
{
    struct SocketAttachmentData
    {
        std::string socketName;

        SocketAttachmentData() = default;
        SocketAttachmentData(const nlohmann::json &json)
            : socketName(json.value("socketName", std::string{})) {}

        static synmer::common::Result<void> ValidateJSON(const nlohmann::json &json)
        {
            return synmer::common::json_validation::Object(json).Strings({"socketName"}).Result();
        }

        synmer::common::Result<void> Validate(const entt::registry &registry, entt::entity parent) const
        {
            if (socketName.empty())
                return {};
            const auto *animator = registry.try_get<SkeletonAnimatorData>(parent);
            if (!animator)
                return std::unexpected("socket attachment parent requires SkeletonAnimator");
            if (animator->skeleton.Get()->FindSocket(socketName) < 0)
                return std::unexpected("unknown attachment socket: " + socketName);
            return {};
        }

        nlohmann::json ToJSON() const
        {
            return {{"type", synmer::common::component_info::SocketAttachment.jsonName},
                    {"socketName", socketName}};
        }
    };

    class SocketAttachment
    {
        friend class synmer::common::SceneManager;

    public:
        using Data = SocketAttachmentData;
        SocketAttachment(const SocketAttachment &) = delete;
        SocketAttachment &operator=(const SocketAttachment &) = delete;
        SocketAttachment(SocketAttachment &&) noexcept = default;
        SocketAttachment &operator=(SocketAttachment &&) noexcept = default;
        void FillData(Data &value) const { value = data; }
        const Data &GetData() const { return data; }
        void Unload() {}

        static synmer::common::Result<SocketAttachment> Create(const entt::registry &registry, entt::entity entity, const Data &data)
        {
            SocketAttachment attachment;
            if (auto result = attachment.BindSocket(registry, entity, data); !result)
                return std::unexpected(result.error());
            return attachment;
        }

        // The entity must have a Transform. Failure preserves the binding.
        synmer::common::Result<void> BindSocket(const entt::registry &registry, entt::entity entity, const Data &value)
        {
            int index = -1;
            std::shared_ptr<synmer::anim::Skeleton> skeleton;
            if (!value.socketName.empty())
            {
                const auto parent = registry.get<synmer::common::Transform>(entity).parent;
                const auto *animator = registry.try_get<SkeletonAnimator>(parent);
                if (!animator)
                    return std::unexpected("attachment parent requires SkeletonAnimator");
                skeleton = animator->skeleton;
                index = skeleton->FindSocket(value.socketName);
                if (index < 0)
                    return std::unexpected("unknown socket: " + value.socketName);
            }
            data = value;
            socketIndex = index;
            boundSkeleton = skeleton;
            return {};
        }

    private:
        SocketAttachment() = default;

        SocketAttachmentData data;
        std::weak_ptr<synmer::anim::Skeleton> boundSkeleton;
        int socketIndex = -1;

        void clearBinding()
        {
            data.socketName.clear();
            boundSkeleton.reset();
            socketIndex = -1;
        }
    };

}
