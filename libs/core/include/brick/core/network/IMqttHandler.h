#pragma once

#include <cstddef>
#include <cstdint>

namespace brick::core::network
{

/// What an MqttClient tells its application, from inside
/// MqttClient::update(). It may publish, subscribe and stop from here.
class IMqttHandler
{
public:
    virtual ~IMqttHandler() = default;

    /// A message of one of the subscriptions: topic NUL-terminated, payload
    /// as sent (not terminated); both valid during the call only. retained:
    /// the broker kept it from before the subscription (the last state).
    virtual void on_message(const char* topic, const std::uint8_t* payload, std::size_t size, bool retained) = 0;
    /// The broker accepted the connection (the subscriptions are being sent
    /// again), or the connection ended.
    virtual void on_connection(bool connected) = 0;
};

}  // namespace brick::core::network
