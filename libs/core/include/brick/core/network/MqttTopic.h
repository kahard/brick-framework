#pragma once

namespace brick::core::network
{

/// Topic names and topic filters of MQTT 3.1.1: levels separated by '/',
/// "+" for one whole level and "#" for the rest in a filter.
class MqttTopic final
{
public:
    /// Whether topic (a name) matches filter. "#" also matches the level
    /// above it ("home/#" matches "home"); a filter that starts with a
    /// wildcard does not match names that start with '$' ("$SYS/...").
    static bool matches(const char* filter, const char* topic);
    /// A name to publish to: not empty, without '+' or '#'.
    static bool valid_name(const char* topic);
    /// A filter to subscribe to: not empty, '+' alone in its level, '#'
    /// alone in the last level.
    static bool valid_filter(const char* filter);
};

}  // namespace brick::core::network
