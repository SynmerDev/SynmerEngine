#ifndef SKELETON_ANIMATOR_H
#define SKELETON_ANIMATOR_H

#include <component.hpp>
#include <ds/id_allocator.hpp>
#include <json_validation.hpp>
#include <utility>
#include <span>
#include <map>
#include <optional>
#include <component/transform.hpp>
#include <animation/animation.hpp>
#include <asset/asset_manager.hpp>
#include <asset/asset_ref.hpp>
#include <render/render.hpp>
#include <ozz/animation/runtime/sampling_job.h>
#include <ozz/base/maths/soa_transform.h>
#include <ozz/base/maths/simd_math.h>
#include <ozz/base/containers/vector.h>

namespace synmer::component
{

    const uint32_t MAX_BONE_PER_SKELETON = 256;

    struct SkeletonJointMaskData
    {
        float defaultWeight = 1.0f;
        std::map<std::string, float> joints;
    };

    struct SkeletonAnimationData
    {
        synmer::common::AssetRef<synmer::anim::Animation> animation;
        float weight = 0.0f;
        float playbackSpeed = 1.0f;
        float timeRatio = 0.0f;
        bool playing = true;
        bool loop = true;
        bool eventsEnabled = true;
        std::optional<synmer::anim::AnimationEventTrack> events;
        std::optional<SkeletonJointMaskData> jointMask;
        std::vector<float> jointWeights;

        static synmer::common::Result<void> ValidateJSON(const nlohmann::json &json);

        SkeletonAnimationData() = default;
        SkeletonAnimationData(const nlohmann::json &json)
            : animation(json["animation"].get<synmer::common::AssetHandle>()),
              weight(json.value("weight", 0.0f)), playbackSpeed(json.value("speed", 1.0f)),
              timeRatio(json.value("timeRatio", 0.0f)), playing(json.value("playing", true)),
              loop(json.value("loop", true)), eventsEnabled(json.value("eventsEnabled", true))
        {
            if (json.contains("events"))
                events.emplace(json["events"]);
            if (json.contains("jointMask"))
            {
                const auto &mask = json["jointMask"];
                if (mask.is_array())
                    jointWeights = mask.get<std::vector<float>>();
                else
                    jointMask = SkeletonJointMaskData{mask.value("defaultWeight", 1.0f),
                                                      mask.value("joints", std::map<std::string, float>{})};
            }
        }

        synmer::common::Result<void> Validate() const;
        // Requires validated weights and a resolved skeleton.
        synmer::common::Result<void> ResolveJointWeights(const synmer::anim::Skeleton &skeleton);
        void ConstructAssetLoadBatch(synmer::common::LoadBatch &batch) const
        {
            if (!animation.Get())
                batch[synmer::common::ASSET_ANIMATION].insert(animation.Handle());
        }

        synmer::common::Result<void> ValidateAssets() const
        {
            using synmer::common::AssetManager;
            if (!animation.Get())
                if (auto result = AssetManager::ValidateAnimation(animation.Handle()); !result)
                    return std::unexpected("animation: " + result.error());
            return {};
        }

        // Requires successful ValidateAssets() before loading.
        synmer::common::Result<void> LoadAssets()
        {
            using synmer::common::AssetManager;
            if (!animation.Get())
            {
                auto loaded = AssetManager::LoadAnimation(animation.Handle());
                if (!loaded)
                    return std::unexpected(loaded.error());
                animation.Resolve(std::move(*loaded));
            }
            return {};
        }

        void ResolveAssets(const synmer::common::BatchResult &loaded)
        {
            if (!animation.Get())
                animation.Resolve(*loaded.animations.at(animation.Handle()));
        }

        nlohmann::json ToJSON() const
        {
            nlohmann::json json = {{"animation", animation.Handle()}, {"weight", weight}, {"speed", playbackSpeed}, {"timeRatio", timeRatio}, {"loop", loop}, {"playing", playing}};
            json["eventsEnabled"] = eventsEnabled;
            if (events)
                json["events"] = events->ToJSON();
            if (jointMask)
                json["jointMask"] = {{"defaultWeight", jointMask->defaultWeight}, {"joints", jointMask->joints}};
            else if (!jointWeights.empty())
                json["jointMask"] = jointWeights;
            return json;
        }
    };

    struct SkeletonAnimatorData
    {
        synmer::common::AssetRef<synmer::render::Material> material;
        synmer::common::AssetRef<const synmer::render::Mesh> mesh;
        synmer::common::AssetRef<synmer::anim::Skeleton> skeleton;
        std::vector<SkeletonAnimationData> animations;
        bool castsShadow = true;

        static synmer::common::Result<void> ValidateJSON(const nlohmann::json &json)
        {
            using namespace synmer::common::json_validation;
            auto result = Object(json).Require({"material", "mesh", "skeleton"}).Unsigneds({"material", "mesh", "skeleton", "animation"}).Booleans({"castsShadow"}).Result();
            if (!result)
                return result;
            if (json.contains("animations"))
            {
                if (!json["animations"].is_array())
                    return std::unexpected("invalid animations");
                size_t index = 0;
                for (const auto &state : json["animations"])
                {
                    if (auto valid = SkeletonAnimationData::ValidateJSON(state); !valid)
                        return std::unexpected("animations[" + std::to_string(index) + "]: " + valid.error());
                    ++index;
                }
            }
            return {};
        }

        SkeletonAnimatorData() = default;
        SkeletonAnimatorData(const nlohmann::json &json)
            : material(json["material"].get<synmer::common::AssetHandle>()),
              mesh(json["mesh"].get<synmer::common::AssetHandle>()),
              skeleton(json["skeleton"].get<synmer::common::AssetHandle>()),
              castsShadow(json.value("castsShadow", true))
        {
            if (json.contains("animations"))
            {
                for (const auto &state : json["animations"])
                {
                    animations.emplace_back(state);
                    if (animations.size() == 1 && !state.contains("weight"))
                        animations.back().weight = 1.0f;
                }
            }
            else if (json.value("animation", synmer::common::AssetHandle{0}) != 0)
            {
                SkeletonAnimationData state;
                state.animation.SetHandle(json["animation"].get<synmer::common::AssetHandle>());
                state.weight = 1.0f;
                animations.push_back(std::move(state));
            }
        }
        synmer::common::Result<void> Validate() const
        {
            for (size_t i = 0; i < animations.size(); ++i)
                if (auto valid = animations[i].Validate(); !valid)
                    return std::unexpected("animations[" + std::to_string(i) + "]: " + valid.error());
            return {};
        }
        void ConstructAssetLoadBatch(synmer::common::LoadBatch &batch) const
        {
            if (!material.Get())
                batch[synmer::common::ASSET_MATERIAL].insert(material.Handle());
            if (!mesh.Get())
                batch[synmer::common::ASSET_MESH].insert(mesh.Handle());
            if (!skeleton.Get())
                batch[synmer::common::ASSET_SKELETON].insert(skeleton.Handle());
            for (const auto &state : animations)
                state.ConstructAssetLoadBatch(batch);
        }

        synmer::common::Result<void> ValidateAssets() const
        {
            using synmer::common::AssetManager;
            if (!material.Get())
                if (auto result = AssetManager::ValidateMaterial(material.Handle()); !result)
                    return std::unexpected("material: " + result.error());
            if (!mesh.Get())
                if (auto result = AssetManager::ValidateMesh(mesh.Handle()); !result)
                    return std::unexpected("mesh: " + result.error());
            if (!skeleton.Get())
                if (auto result = AssetManager::ValidateSkeleton(skeleton.Handle()); !result)
                    return std::unexpected("skeleton: " + result.error());
            for (const auto &state : animations)
                if (auto result = state.ValidateAssets(); !result)
                    return result;
            return {};
        }

        // Requires successful ValidateAssets() before loading.
        synmer::common::Result<void> LoadAssets()
        {
            using synmer::common::AssetManager;
            if (!material.Get())
            {
                auto loaded = AssetManager::LoadMaterial(material.Handle());
                if (!loaded)
                    return std::unexpected(loaded.error());
                material.Resolve(std::move(*loaded));
            }
            if (!mesh.Get())
            {
                auto loaded = AssetManager::LoadMesh(mesh.Handle());
                if (!loaded)
                    return std::unexpected(loaded.error());
                mesh.Resolve(std::move(*loaded));
            }
            if (!skeleton.Get())
            {
                auto loaded = AssetManager::LoadSkeleton(skeleton.Handle());
                if (!loaded)
                    return std::unexpected(loaded.error());
                skeleton.Resolve(std::move(*loaded));
            }
            for (size_t i = 0; i < animations.size(); ++i)
                if (auto result = animations[i].LoadAssets(); !result)
                    return std::unexpected("animations[" + std::to_string(i) + "]: " + result.error());
            return validateResolvedAssets();
        }

        synmer::common::Result<void> ResolveAssets(const synmer::common::BatchResult &loaded)
        {
            if (!material.Get())
                material.Resolve(*loaded.materials.at(material.Handle()));
            if (!mesh.Get())
                mesh.Resolve(*loaded.meshes.at(mesh.Handle()));
            if (!skeleton.Get())
                skeleton.Resolve(*loaded.skeletons.at(skeleton.Handle()));
            for (auto &state : animations)
                state.ResolveAssets(loaded);
            return validateResolvedAssets();
        }

        nlohmann::json ToJSON() const
        {
            nlohmann::json animationArray = nlohmann::json::array();
            for (const SkeletonAnimationData &state : animations)
                if (state.animation.Handle() != 0)
                    animationArray.push_back(state.ToJSON());
            return {{"type", synmer::common::component_info::SkeletonAnimator.jsonName},
                    {"material", material.Handle()},
                    {"mesh", mesh.Handle()},
                    {"skeleton", skeleton.Handle()},
                    {"animations", animationArray},
                    {"castsShadow", castsShadow}};
        }

    private:
        synmer::common::Result<void> validateResolvedAssets()
        {
            const auto &pipeline = material.Get()->pipeline;
            if (pipeline->pass != synmer::render::GBUFFER_PASS || !pipeline->skinned)
                return std::unexpected("material: SkeletonAnimator requires a skinned GBuffer pipeline");
            const int jointCount = skeleton.Get()->skeleton.num_joints();
            if (jointCount == 0)
                return std::unexpected("skeleton: no joints");
            if (mesh.Get()->joints.empty() || mesh.Get()->joints.size() > MAX_BONE_PER_SKELETON)
                return std::unexpected("mesh: skin joint count must be between 1 and " + std::to_string(MAX_BONE_PER_SKELETON));
            for (int joint : mesh.Get()->joints)
                if (joint < 0 || joint >= jointCount)
                    return std::unexpected("mesh: skin joint index is outside the skeleton");
            if (!mesh.Get()->invBindMatrices.empty() && mesh.Get()->invBindMatrices.size() != mesh.Get()->joints.size())
                return std::unexpected("mesh: inverse bind matrix count must match skin joint count");
            for (size_t i = 0; i < animations.size(); ++i)
            {
                auto &state = animations[i];
                if (auto result = state.animation.Get()->ValidateSkeleton(skeleton.Get()->skeleton); !result)
                    return std::unexpected("animations[" + std::to_string(i) + "]: " + result.error());
                if (auto result = state.ResolveJointWeights(*skeleton.Get()); !result)
                    return std::unexpected("animations[" + std::to_string(i) + "].jointMask: " + result.error());
            }
            return {};
        }
    };

    class SkeletonAnimator
    {
    public:
        struct AnimationState
        {
            std::shared_ptr<synmer::anim::Animation> animation;
            float weight = 0.0f;
            float playbackSpeed = 1.0f;
            float timeRatio = 0.0f;
            bool playing = true;
            bool loop = true;
            bool eventsEnabled = true;
            synmer::anim::AnimationEventTrack events;
            std::unique_ptr<ozz::animation::SamplingJob::Context> context;
            ozz::vector<ozz::math::SoaTransform> locals;
            ozz::vector<ozz::math::SimdFloat4> jointWeights;

            AnimationState();
        };

        struct Notification
        {
            uint32_t animationIndex;
            synmer::common::AssetHandle animation;
            uint64_t eventID;
            float timeRatio;
            float weight;
            int32_t direction;
            bool completed;
            double stepRatio;
            std::string name;
        };

        std::span<const Notification> GetNotifications() const { return notifications; }
        void ClearNotifications() { notifications.clear(); }

        std::shared_ptr<synmer::render::Material> material;
        std::shared_ptr<synmer::anim::Skeleton> skeleton;
        std::vector<AnimationState> animations;
        std::shared_ptr<const synmer::render::Mesh> mesh;
        glm::mat4 modelMatrix{1.0f};
        bool castsShadow;

        glm::vec3 rootMotionDeltaPosition{0.0f};
        glm::quat rootMotionDeltaRotation{1.0f, 0.0f, 0.0f, 0.0f};
        SkeletonAnimator(const SkeletonAnimator &) = delete;
        SkeletonAnimator &operator=(const SkeletonAnimator &) = delete;

        SkeletonAnimator(SkeletonAnimator &&other) noexcept;

        SkeletonAnimator &operator=(SkeletonAnimator &&other) noexcept;

        static synmer::common::Result<SkeletonAnimator> Create(const synmer::common::Transform &transform,
                                                               const SkeletonAnimatorData &data);

        ~SkeletonAnimator();

        void OnTransformed(const synmer::common::Transform &transform);

        void FillData(SkeletonAnimatorData &data) const;

        void Upload(uint32_t currentFrame, bool usePreviousPose);
        VkDescriptorSet GetDescriptorSet(uint32_t currentFrame) const { return descriptorSets[currentFrame]; }

        void Start();

        void FixedUpdate(float deltaTime);

        // SceneManager prepares the base pose before script LateUpdate and solves after it.
        void PrepareIK();
        void SolveIK();

        synmer::common::Result<synmer::ds::id32_t> AddIK(std::string_view name);
        synmer::common::Result<void> RemoveIK(synmer::ds::id32_t id);
        void ClearIK() { ikStates.clear(); }
        synmer::common::Result<void> SetTwoBoneIK(synmer::ds::id32_t id, glm::vec3 target, glm::vec3 poleDirection,
                                                  float weight, float soften = 1.0f, float twist = 0.0f);
        synmer::common::Result<void> SetAimIK(synmer::ds::id32_t id, glm::vec3 target, glm::vec3 poleDirection,
                                              float weight, float twist = 0.0f);
        synmer::common::Result<glm::mat4> GetJointModelTransform(size_t joint) const;
        struct IKState
        {
            synmer::anim::SkeletonIKSettings settings;
            size_t binding;
            bool reached = false;
        };

        const IKState *GetIK(synmer::ds::id32_t id) const;
        const std::map<synmer::ds::id32_t, IKState> &GetIKStates() const { return ikStates; }

        std::span<const ozz::math::Float4x4> GetSkinningMatrices() const;

        glm::mat4 GetSocketTransform(size_t index) const;

        synmer::common::Result<void> AddAnimation(
            std::shared_ptr<synmer::anim::Animation> anim,
            float weight = 0.0f,
            float speed = 1.0f,
            float ratio = 0.0f,
            bool loop = true,
            bool playing = true);

        uint32_t GetAnimationCount() const;

        synmer::common::Result<void> SetAnimationSpeed(size_t index, float speed);

        synmer::common::Result<float> GetAnimationSpeed(size_t index) const;

        synmer::common::Result<void> SetAnimationTimeRatio(size_t index, float ratio);

        synmer::common::Result<float> GetAnimationTimeRatio(size_t index) const;

        synmer::common::Result<void> SetAnimationLoop(size_t index, bool loop);

        synmer::common::Result<bool> GetAnimationLoop(size_t index) const;

        synmer::common::Result<void> SetAnimationPlaying(size_t index, bool playing);

        synmer::common::Result<bool> GetAnimationPlaying(size_t index) const;

        synmer::common::Result<void> SetBlendWeights(const float *weights, size_t count);

        synmer::common::Result<void> SetAnimationWeight(size_t index, float weight);

        synmer::common::Result<float> GetAnimationWeight(size_t index) const;

        uint32_t GetJointCount() const;
        int FindJoint(std::string_view name) const;
        synmer::common::Result<void> SetJointWeight(size_t index, size_t joint, float weight);
        synmer::common::Result<void> SetSubtreeWeight(size_t index, size_t rootJoint, float weight);
        synmer::common::Result<void> SetJointWeights(size_t index, std::span<const float> weights);
        synmer::common::Result<void> ResetJointWeights(size_t index);
        synmer::common::Result<float> GetJointWeight(size_t index, size_t joint) const;

    private:
        explicit SkeletonAnimator(const SkeletonAnimatorData &data);

        void addAnimation(std::shared_ptr<synmer::anim::Animation> anim, float weight, float speed,
                          float ratio, bool loop, bool playing, std::span<const float> jointWeights);

        void releaseDescriptorSets();

        std::vector<Notification> notifications;

        static glm::vec3 sampleRootMotionPosition(const synmer::anim::Animation &animation, float ratio);

        static glm::quat sampleRootMotionRotation(const synmer::anim::Animation &animation, float ratio);

        struct RootMotionDelta
        {
            glm::vec3 position;
            glm::quat rotation;
        };

        static RootMotionDelta calculateRootMotionDelta(const synmer::anim::Animation &animation, float previousRatio,
                                                        float currentRatio, double loops);

        void updatePose(float deltaTime);

        void updateSkinningMatrices();
        void updateIKModels(int from = -1);
        synmer::common::Result<void> setIK(synmer::ds::id32_t id, synmer::anim::SkeletonIKType type,
                                           glm::vec3 target, glm::vec3 poleDirection, float weight, float soften, float twist);
        synmer::ds::NaiveIDAllocator<synmer::ds::id32_t> ikIDAllocator{1};
        std::map<synmer::ds::id32_t, IKState> ikStates;
        ozz::vector<ozz::math::SoaTransform> solvedLocals;

        ozz::vector<ozz::math::SoaTransform> blendedLocals;
        ozz::vector<ozz::math::Float4x4> models;
        ozz::vector<ozz::math::Float4x4> skinningMatrices;
        std::vector<VkDescriptorSet> descriptorSets;
        std::vector<synmer::render::HostCoherentBuffer> skeletonBuffers;
    };
}

#endif
