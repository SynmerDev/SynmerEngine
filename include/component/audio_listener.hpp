#ifndef AUDIO_LISTENER_H
#define AUDIO_LISTENER_H

#include <component.hpp>
#include <json_validation.hpp>
#include <cstdint>
#include <nlohmann/json.hpp>

namespace synmer::component
{
    struct AudioListenerData
    {
        bool enabled = true;

        static synmer::common::Result<void> ValidateJSON(const nlohmann::json &json)
        {
            using namespace synmer::common::json_validation;
            return Object(json).Booleans({"enabled"}).Result();
        }

        AudioListenerData() = default;
        AudioListenerData(const nlohmann::json &json) : enabled(json.value("enabled", true)) {}

        nlohmann::json ToJSON() const
        {
            return {{"type", synmer::common::component_info::AudioListener.jsonName}, {"enabled", enabled}};
        }
    };

    class AudioListener
    {
        explicit AudioListener(const AudioListenerData &componentData) : enabled(componentData.enabled), listenerLoaded(true) {}

    public:
        int32_t listenerIndex = 0;
        bool enabled = true;

        bool listenerLoaded = false;

        AudioListener(const AudioListener &) = delete;
        AudioListener &operator=(const AudioListener &) = delete;
        AudioListener(AudioListener &&) noexcept = default;
        AudioListener &operator=(AudioListener &&) noexcept = default;

        static synmer::common::Result<AudioListener> Create(const AudioListenerData &data)
        {
            return AudioListener(data);
        }

        void FillData(AudioListenerData &data) const
        {
            data.enabled = enabled;
        }

        void Unload()
        {
            listenerLoaded = false;
        }
    };
}

#endif
