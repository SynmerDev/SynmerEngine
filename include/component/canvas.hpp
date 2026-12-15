#pragma once

#include <component.hpp>
#include <ui/text.hpp>
#include <ui/button.hpp>
#include <render/math_json.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <algorithm>
#include <climits>
#include <unordered_map>

namespace synmer::component
{
    struct CanvasData
    {
        glm::vec2 referenceResolution{1920.0f, 1080.0f};
        int32_t sortOrder = 0;
        std::vector<std::unique_ptr<synmer::ui::UINodeData>> children;

        CanvasData() = default;
        CanvasData(const CanvasData &other)
            : referenceResolution(other.referenceResolution), sortOrder(other.sortOrder)
        {
            children.reserve(other.children.size());
            for (const auto &child : other.children)
                children.push_back(child ? child->Clone() : nullptr);
        }
        CanvasData &operator=(const CanvasData &other)
        {
            if (this != &other)
            {
                CanvasData copy(other);
                *this = std::move(copy);
            }
            return *this;
        }
        CanvasData(CanvasData &&) noexcept = default;
        CanvasData &operator=(CanvasData &&) noexcept = default;

        explicit CanvasData(const nlohmann::json &json)
            : sortOrder(json.value("sortOrder", int32_t{0}))
        {
            referenceResolution = json.value("referenceResolution", referenceResolution);
            if (json.contains("children"))
                for (const auto &child : json["children"])
                    children.push_back(synmer::ui::UINodeData::FromJSON(child));
        }

        static synmer::common::Result<void> ValidateResolution(const glm::vec2 &value)
        {
            if (!std::isfinite(value.x) || !std::isfinite(value.y) || value.x <= 0 || value.y <= 0)
                return std::unexpected("reference resolution must be positive");
            return {};
        }

        static synmer::common::Result<void> ValidateJSON(const nlohmann::json &json)
        {
            if (auto valid = synmer::common::json_validation::Object(json).Vectors({"referenceResolution"}, 2).Strings({"mode"}).Result(); !valid)
                return valid;
            if (json.contains("mode") && json["mode"] != "screenSpace")
                return std::unexpected("only screenSpace Canvas is supported");
            if (json.contains("sortOrder") && (!json["sortOrder"].is_number_integer() ||
                                               json["sortOrder"].get<double>() < INT32_MIN || json["sortOrder"].get<double>() > INT32_MAX))
                return std::unexpected("sortOrder must be a 32-bit integer");
            return synmer::ui::UINodeData::ValidateChildrenJSON(json);
        }

        synmer::common::Result<void> Validate() const
        {
            if (auto valid = ValidateResolution(referenceResolution); !valid)
                return valid;
            for (const auto &child : children)
            {
                if (!child)
                    return std::unexpected("UI child must not be null");
                if (auto valid = child->Validate(); !valid)
                    return valid;
            }
            return {};
        }

        void ConstructAssetLoadBatch(synmer::common::LoadBatch &batch) const
        {
            for (const auto &child : children)
                child->ConstructAssetLoadBatch(batch);
        }

        synmer::common::Result<void> ValidateAssets() const
        {
            for (const auto &child : children)
                if (auto valid = child->ValidateAssets(); !valid)
                    return valid;
            return {};
        }

        synmer::common::Result<void> LoadAssets()
        {
            for (auto &child : children)
                if (auto loaded = child->LoadAssets(); !loaded)
                    return loaded;
            return {};
        }

        synmer::common::Result<void> ResolveAssets(const synmer::common::BatchResult &loaded)
        {
            for (auto &child : children)
                if (auto result = child->ResolveAssets(loaded); !result)
                    return result;
            return {};
        }

        nlohmann::json ToJSON() const
        {
            nlohmann::json json{{"type", synmer::common::component_info::Canvas.jsonName}, {"mode", "screenSpace"}, {"sortOrder", sortOrder}, {"referenceResolution", referenceResolution}, {"children", nlohmann::json::array()}};
            for (const auto &child : children)
                json["children"].push_back(child->ToJSON());
            return json;
        }
    };

    class Canvas
    {
        explicit Canvas(const CanvasData &data)
            : referenceResolution(data.referenceResolution), sortOrder(data.sortOrder) {}

    public:
        static synmer::common::Result<Canvas> Create(const CanvasData &data)
        {
            Canvas canvas(data);
            for (const auto &child : data.children)
                canvas.addPrepared(*child, nullptr);
            return canvas;
        }

        Canvas(const Canvas &) = delete;
        Canvas &operator=(const Canvas &) = delete;
        Canvas(Canvas &&) noexcept = default;
        Canvas &operator=(Canvas &&other) noexcept
        {
            if (this != &other)
            {
                Unload();
                referenceResolution = other.referenceResolution;
                layoutViewportSize = other.layoutViewportSize;
                resolvedSize = other.resolvedSize;
                layoutDirty = other.layoutDirty;
                sortOrder = other.sortOrder;
                children = std::move(other.children);
                nodes = std::move(other.nodes);
            }

            return *this;
        }

        synmer::ui::UIComponent *Get(synmer::ui::UIHandle handle) const
        {
            auto it = nodes.find(handle);
            return it == nodes.end() ? nullptr : it->second;
        }

        synmer::ui::UIComponent *Find(std::string_view name, synmer::ui::UIHandle parent = 0) const
        {
            auto *node = Get(parent);
            if (parent && !node)
                return nullptr;
            for (const auto &child : node ? node->children : children)
                if (child->name == name)
                    return child.get();
            return nullptr;
        }

        const auto &GetChildren() const { return children; }
        synmer::common::Result<synmer::ui::UIComponent *> Add(const synmer::ui::UINodeData &data, synmer::ui::UIHandle parent = 0)
        {
            auto *parentNode = Get(parent);
            if (parent && !parentNode)
                return std::unexpected("invalid UI parent");
            if (auto valid = data.Validate(); !valid)
                return std::unexpected(valid.error());
            if (auto valid = data.ValidateAssets(); !valid)
                return std::unexpected(valid.error());
            auto prepared = data.Clone();
            if (auto loaded = prepared->LoadAssets(); !loaded)
                return std::unexpected(loaded.error());
            return addPrepared(*prepared, parentNode);
        }

        synmer::common::Result<void> Remove(synmer::ui::UIHandle handle)
        {
            auto *node = Get(handle);
            if (!node)
                return std::unexpected("invalid UI handle");
            auto &list = siblings(*node);
            unloadSubtree(*node);
            std::erase_if(list, [node](const auto &child)
                          { return child.get() == node; });
            layoutDirty = true;
            return {};
        }

        synmer::common::Result<void> SetParent(synmer::ui::UIHandle handle, synmer::ui::UIHandle parent)
        {
            auto *node = Get(handle);
            auto *parentNode = Get(parent);
            if (!node || (parent && !parentNode))
                return std::unexpected("invalid UI handle or parent");
            for (auto *ancestor = parentNode; ancestor; ancestor = ancestor->parent)
                if (ancestor == node)
                    return std::unexpected("UI hierarchy cannot contain a cycle");
            if (node->parent == parentNode)
                return {};
            auto &source = siblings(*node);
            auto it = std::find_if(source.begin(), source.end(), [node](const auto &child)
                                   { return child.get() == node; });
            auto owned = std::move(*it);
            source.erase(it);
            node->parent = parentNode;
            (parentNode ? parentNode->children : children).push_back(std::move(owned));
            node->layoutDirty = true;
            return {};
        }

        synmer::common::Result<void> SetSiblingIndex(synmer::ui::UIHandle handle, size_t index)
        {
            auto *node = Get(handle);
            if (!node)
                return std::unexpected("invalid UI handle");
            auto &list = siblings(*node);
            if (index >= list.size())
                return std::unexpected("sibling index out of range");
            auto it = std::find_if(list.begin(), list.end(), [node](const auto &child)
                                   { return child.get() == node; });
            auto owned = std::move(*it);
            list.erase(it);
            list.insert(list.begin() + index, std::move(owned));
            layoutDirty = true;
            return {};
        }

        synmer::common::Result<void> SetReferenceResolution(const glm::vec2 &value)
        {
            if (auto valid = CanvasData::ValidateResolution(value); !valid)
                return valid;
            referenceResolution = value;
            layoutDirty = true;
            return {};
        }

        const glm::vec2 &GetReferenceResolution() const { return referenceResolution; }
        const glm::vec2 &GetResolvedSize() const { return resolvedSize; }
        int32_t sortOrder = 0;

        void Update(const glm::vec2 &viewportSize, uint32_t &drawOrder)
        {
            if (viewportSize.x <= 0 || viewportSize.y <= 0)
                return;
            const bool changed = layoutDirty || viewportSize != layoutViewportSize ||
                                 std::any_of(children.begin(), children.end(), [](const auto &child)
                                             { return needsLayout(*child); });
            layoutViewportSize = viewportSize;
            const auto ratio = viewportSize / referenceResolution;
            const float scale = glm::min(ratio.x, ratio.y);
            resolvedSize = viewportSize / scale;
            const auto matrix = glm::scale(glm::mat4(1.0f), glm::vec3(scale, scale, 1.0f));
            if (changed)
            {
                for (auto &child : children)
                {
                    measureAxis(*child, 0);
                    resolveWidths(*child, resolvedSize.x, nullptr);
                    measureAxis(*child, 1);
                    const auto &rect = child->rectTransform;
                    auto size = child->measuredSize;
                    if (child->selfLayout.height == synmer::ui::SizeMode::Rect)
                        size.y = glm::max((rect.anchorMax.y - rect.anchorMin.y) * resolvedSize.y +
                                              rect.offsetMax.y - rect.offsetMin.y,
                                          0.0f);
                    arrangeSubtree(*child, rect.anchorMin * resolvedSize + rect.offsetMin,
                                   size, resolvedSize, glm::vec2(0), matrix);
                }
            }
            for (auto &child : children)
                updateRenderSubtree(*child, drawOrder);
            layoutDirty = false;
        }

        void FillData(CanvasData &data) const
        {
            data = {};
            data.referenceResolution = referenceResolution;
            data.sortOrder = sortOrder;
            for (const auto &child : children)
                data.children.push_back(child->ToData());
        }

        void Unload()
        {
            for (auto &child : children)
                unloadSubtree(*child);
            children.clear();
        }

    private:
        inline static synmer::ui::UIHandle nextHandle = 1;
        glm::vec2 referenceResolution;
        glm::vec2 layoutViewportSize{0.0f};
        glm::vec2 resolvedSize{0.0f};
        bool layoutDirty = true;
        std::vector<std::unique_ptr<synmer::ui::UIComponent>> children;
        std::unordered_map<synmer::ui::UIHandle, synmer::ui::UIComponent *> nodes;

        synmer::ui::UIComponent *addPrepared(const synmer::ui::UINodeData &data, synmer::ui::UIComponent *parent)
        {
            std::unique_ptr<synmer::ui::UIComponent> owned;
            switch (data.GetType())
            {
            case synmer::ui::UIType::Text:
                owned = std::make_unique<synmer::ui::UIText>(static_cast<const synmer::ui::UITextData &>(data));
                break;
            case synmer::ui::UIType::Button:
                owned = std::make_unique<synmer::ui::UIButton>(static_cast<const synmer::ui::UIButtonData &>(data));
                break;
            case synmer::ui::UIType::Image:
                owned = std::make_unique<synmer::ui::UIImage>(static_cast<const synmer::ui::UIImageData &>(data));
                break;
            case synmer::ui::UIType::Container:
                owned = std::make_unique<synmer::ui::UIContainer>(static_cast<const synmer::ui::UIContainerData &>(data));
                break;
            }
            auto *node = owned.get();
            node->handle = nextHandle++;
            node->parent = parent;
            nodes.emplace(node->handle, node);
            (parent ? parent->children : children).push_back(std::move(owned));
            for (const auto &child : data.children)
                addPrepared(*child, node);
            return node;
        }

        void unloadSubtree(synmer::ui::UIComponent &node);

        static bool needsLayout(const synmer::ui::UIComponent &node);
        static void measureAxis(synmer::ui::UIComponent &node, int axis);
        static void resolveWidths(synmer::ui::UIComponent &node, float parentWidth, const synmer::ui::UIGroupLayoutOptions *group);
        static void arrangeSubtree(synmer::ui::UIComponent &node, const glm::vec2 &minimum, const glm::vec2 &size,
                                   const glm::vec2 &parentSize, const glm::vec2 &parentPivot, const glm::mat4 &parentMatrix);
        static void updateRenderSubtree(synmer::ui::UIComponent &node, uint32_t &drawOrder);

        std::vector<std::unique_ptr<synmer::ui::UIComponent>> &siblings(synmer::ui::UIComponent &node) { return node.parent ? node.parent->children : children; }
    };
}
