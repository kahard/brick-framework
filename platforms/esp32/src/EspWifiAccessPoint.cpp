#include <cstring>

#include "brick/core/network/WifiConfigCheck.h"
#include "brick/platform/esp32/EspStatus.h"
#include "brick/platform/esp32/network/EspNetworkStack.h"
#include "brick/platform/esp32/network/EspWifi.h"
#include "esp_log.h"
#include "esp_wifi.h"

namespace brick::platform::esp32
{

using interfaces::network::LinkState;

namespace
{
    constexpr char kTag[] = "brick_wifi";
}  // namespace

Status EspWifiAccessPoint::ip_info(interfaces::network::IpInfo& info) const
{
    return state_.load() == LinkState::up ? read_ip_info(netif_, info) : Status::not_ready;
}

Status EspWifiAccessPoint::mac_address(interfaces::network::MacAddress& mac) const
{
    return radio_.started() ? to_status(esp_wifi_get_mac(WIFI_IF_AP, mac.octets.data())) : Status::not_ready;
}

Status EspWifiAccessPoint::set_default_route()
{
    return state_.load() == LinkState::up ? make_default_route(netif_) : Status::not_ready;
}

Status EspWifiAccessPoint::start(const interfaces::network::WifiAccessPointConfig& config)
{
    if (!radio_.started())
        return Status::not_ready;
    if (const Status status = core::network::check_access_point(config); !is_ok(status))
        return status;
    if (settings_ignored_)
        return Status::not_supported;
    wifi_config_t     settings{};
    const std::size_t ssid_length = core::network::bounded_length(config.ssid, sizeof(settings.ap.ssid));
    const std::size_t password_length =
        core::network::bounded_length(config.password, sizeof(settings.ap.password) - 1);
    std::memcpy(settings.ap.ssid, config.ssid, ssid_length);
    if (password_length > 0)
        std::memcpy(settings.ap.password, config.password, password_length);
    settings.ap.ssid_len       = static_cast<std::uint8_t>(ssid_length);
    settings.ap.channel        = config.channel;
    settings.ap.max_connection = config.max_clients;
    settings.ap.ssid_hidden    = config.hidden ? 1 : 0;
    settings.ap.authmode       = password_length == 0 ? WIFI_AUTH_OPEN : WIFI_AUTH_WPA2_PSK;
    // Before the mode change: WIFI_EVENT_AP_START may arrive during it.
    const bool      was_wanted = wanted_.exchange(true);
    const LinkState previous   = state_.load();
    if (previous == LinkState::down)
        state_.store(LinkState::connecting);
    if (const Status status = radio_.enable_access_point(true); !is_ok(status))
    {
        wanted_.store(was_wanted);
        state_.store(previous);
        return status;
    }
    if (const esp_err_t error = esp_wifi_set_config(WIFI_IF_AP, &settings); error != ESP_OK)
        return to_status(error);
    // An ESP32-C6 co-processor with old esp_hosted firmware (2.1.0 on the
    // JC8012 as shipped) answers ESP_OK but keeps its own hotspot, open and
    // named ESP_xxxxxx. Rather than leave that open, close it.
    wifi_config_t applied{};
    if (esp_wifi_get_config(WIFI_IF_AP, &applied) == ESP_OK
        && (applied.ap.ssid_len != settings.ap.ssid_len
            || std::memcmp(applied.ap.ssid, settings.ap.ssid, ssid_length) != 0
            || applied.ap.authmode != settings.ap.authmode))
    {
        ESP_LOGE(kTag, "The radio kept its own hotspot settings (co-processor firmware too old?): hotspot closed");
        (void)stop();
        settings_ignored_ = true;
        return Status::not_supported;
    }
    return Status::ok;
}

Status EspWifiAccessPoint::stop()
{
    if (!radio_.started())
        return Status::not_ready;
    wanted_.store(false);
    state_.store(LinkState::down);
    clients_.store(0);
    return radio_.enable_access_point(false);
}

void EspWifiAccessPoint::on_wifi_event(std::int32_t id)
{
    switch (id)
    {
        case WIFI_EVENT_AP_START:
            // Not wanted: stop() was called while the hotspot was starting.
            if (wanted_.load())
                state_.store(LinkState::up);
            break;
        case WIFI_EVENT_AP_STOP:
            // Still wanted: with the station running, esp_wifi_set_config()
            // restarts the hotspot, and another AP_START follows.
            state_.store(wanted_.load() ? LinkState::connecting : LinkState::down);
            clients_.store(0);
            break;
        case WIFI_EVENT_AP_STACONNECTED:
            clients_.store(static_cast<std::uint8_t>(clients_.load() + 1));
            break;
        case WIFI_EVENT_AP_STADISCONNECTED:
            if (clients_.load() > 0)
                clients_.store(static_cast<std::uint8_t>(clients_.load() - 1));
            break;
        default:
            break;
    }
}

}  // namespace brick::platform::esp32
