#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <utility>
#include <vector>

namespace synmer::render
{
    template <typename Item>
    class DrawBatch
    {
    public:
        void Clear() { items.clear(); }
        void Add(Item item) { items.push_back(std::move(item)); }
        size_t Size() const { return items.size(); }
        const Item &operator[](size_t index) const { return items[index]; }

        template <typename Compare = std::less<>>
        void Sort(Compare compare = {})
        {
            std::sort(items.begin(), items.end(), compare);
        }

    private:
        std::vector<Item> items;
    };

    // Rebuild the view after clearing or reordering its source batch.
    template <typename Item>
    class DrawView
    {
    public:
        explicit DrawView(const DrawBatch<Item> &batch) : batch(batch) {}

        template <typename Predicate>
        void Filter(Predicate include)
        {
            indices.clear();
            for (uint32_t i = 0; i < batch.Size(); ++i)
                if (include(batch[i]))
                    indices.push_back(i);
        }

        size_t Size() const { return indices.size(); }
        const Item &operator[](size_t index) const { return batch[indices[index]]; }

        template <typename Compare = std::less<>>
        void Sort(Compare compare = {})
        {
            std::sort(indices.begin(), indices.end(), [&](uint32_t a, uint32_t b)
                      { return compare(batch[a], batch[b]); });
        }

    private:
        const DrawBatch<Item> &batch;
        std::vector<uint32_t> indices;
    };
}
