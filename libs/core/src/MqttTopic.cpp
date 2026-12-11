#include "brick/core/network/MqttTopic.h"

namespace brick::core::network
{

namespace
{
    bool level_end(char character)
    {
        return character == '\0' || character == '/';
    }
}  // namespace

bool MqttTopic::matches(const char* filter, const char* topic)
{
    if (filter == nullptr || topic == nullptr || filter[0] == '\0' || topic[0] == '\0')
        return false;
    if ((filter[0] == '+' || filter[0] == '#') && topic[0] == '$')
        return false;
    // One level of both per round; each round moves both past a '/'.
    while (true)
    {
        if (*filter == '#')
            return true;
        if (*filter == '+')
        {
            while (!level_end(*topic))
                ++topic;
            ++filter;
        }
        else
        {
            while (!level_end(*filter) && *filter == *topic)
            {
                ++filter;
                ++topic;
            }
            if (!level_end(*filter) || !level_end(*topic))
                return false;
        }
        if (*filter == '\0')
            return *topic == '\0';
        if (*topic == '\0')
            return filter[1] == '#' && filter[2] == '\0';  // "a/#" matches "a"
        ++filter;
        ++topic;
    }
}

bool MqttTopic::valid_name(const char* topic)
{
    if (topic == nullptr || topic[0] == '\0')
        return false;
    for (const char* character = topic; *character != '\0'; ++character)
        if (*character == '+' || *character == '#')
            return false;
    return true;
}

bool MqttTopic::valid_filter(const char* filter)
{
    if (filter == nullptr || filter[0] == '\0')
        return false;
    for (const char* character = filter; *character != '\0'; ++character)
    {
        if (*character != '+' && *character != '#')
            continue;
        const bool alone = (character == filter || character[-1] == '/') && level_end(character[1]);
        if (!alone || (*character == '#' && character[1] != '\0'))
            return false;
    }
    return true;
}

}  // namespace brick::core::network
