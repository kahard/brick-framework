#include "brick/core/network/WifiSetupPortal.h"

#include <cstring>

#include "brick/core/network/Ipv4.h"
#include "brick/core/network/WifiConfigCheck.h"

namespace brick::core::network
{

using interfaces::network::LinkState;

namespace
{
    constexpr char kTag[] = "brick_wifi_setup";

    constexpr char kStyle[] = "<style>body{font-family:sans-serif;margin:1em auto;max-width:28em;padding:0 1em}"
                              "input,select,button{display:block;width:100%;box-sizing:border-box;font-size:1em;"
                              "padding:.5em;margin:.3em 0 1em}</style>";

    /// A name a phone looked up through the captive DNS: not an address, and
    /// not one the phone resolves itself.
    bool captive_name(const char* host)
    {
        interfaces::network::Ipv4Address address;
        return host[0] != '\0' && std::strcmp(host, "localhost") != 0 && !parse_ipv4(host, address);
    }
}  // namespace

WifiSetupPortal::WifiSetupPortal(WifiManager& wifi, WifiCredentialStore& store,
                                 interfaces::network::IWifiStation&     station,
                                 interfaces::network::IWifiAccessPoint& access_point,
                                 interfaces::network::ITcpListener&     listener,
                                 interfaces::network::IUdpSocket* dns_socket, interfaces::time::ITimeProvider& time,
                                 interfaces::logging::ILogger& logger)
    : wifi_(wifi), store_(store), station_(station), access_point_(access_point), time_(time), logger_(logger),
      http_(listener, time, logger, *this, request_.data(), request_.size(), response_.data(), response_.size())
{
    if (dns_socket != nullptr)
        dns_.emplace(*dns_socket, logger);
}

Status WifiSetupPortal::start(const WifiSetupPortalConfig& config)
{
    config_ = config;
    if (config_.path == nullptr || config_.path[0] != '/' || config_.path[std::strlen(config_.path) - 1] != '/')
        return Status::invalid_argument;
    action_  = Action::none;
    started_ = false;
    if (config.http_port != 0)
        if (const Status status = http_.start(config.http_port); !is_ok(status))
            return status;
    started_ = true;
    return Status::ok;
}

void WifiSetupPortal::stop()
{
    http_.stop();
    started_ = false;
    if (dns_)
        dns_->stop();
}

void WifiSetupPortal::update()
{
    if (!running())
        return;
    if (config_.http_port != 0)
    {
        http_.update();
        // The answer to the form goes out before the radio changes networks.
        if (!http_.busy())
            run_action_();
    }
    else if (action_ != Action::none && time_.millis() - action_at_ >= kActionDelayMs)
        run_action_();
    follow_hotspot_();
    if (dns_)
        dns_->update();
}

bool WifiSetupPortal::serves(const HttpRequest& request) const
{
    if (!running())
        return false;
    if (local_path_(request.path) != nullptr && std::strcmp(config_.path, "/") != 0)
        return true;
    interfaces::network::IpInfo info;
    if (access_point_.link_state() != LinkState::up || !is_ok(access_point_.ip_info(info)))
        return false;
    if (captive_name(request.host))
        return true;
    interfaces::network::Ipv4Address address;
    return parse_ipv4(request.host, address) && address == info.address;
}

void WifiSetupPortal::handle(const HttpRequest& request, HttpResponse& response)
{
    // A name that is not an address came through the captive DNS: a phone's
    // connectivity check or a page the user typed. Send it to the setup page.
    char       url[48];
    const bool hotspot = hotspot_url_(url, sizeof(url));
    if (hotspot && captive_name(request.host))
    {
        response.redirect(url);
        return;
    }
    const char* path = local_path_(request.path);
    if (path == nullptr)
    {
        if (hotspot)
            response.redirect(url);
        return;
    }
    if (std::strcmp(path, "/") == 0 && request.method == HttpMethod::get)
        page_(response);
    else if (std::strcmp(path, "/scan") == 0 && request.method == HttpMethod::get)
    {
        (void)wifi_.request_scan();
        response.redirect(config_.path);
    }
    else if (std::strcmp(path, "/connect") == 0 && request.method == HttpMethod::post)
        connect_(request, response);
    else if (std::strcmp(path, "/forget") == 0 && request.method == HttpMethod::post)
        forget_(request, response);
}

const char* WifiSetupPortal::local_path_(const char* path) const
{
    // config_.path without its last '/': "/wifi" for "/wifi/", "" for "/".
    const std::size_t length = std::strlen(config_.path) - 1;
    if (std::strncmp(path, config_.path, length) != 0)
        return nullptr;
    const char* rest = path + length;
    if (rest[0] == '\0')
        return "/";
    return rest[0] == '/' ? rest : nullptr;
}

void WifiSetupPortal::head_(HttpResponse& response)
{
    response.start(200);
    response.text("<!DOCTYPE html><html><head><meta charset=\"utf-8\">"
                  "<meta name=\"viewport\" content=\"width=device-width,initial-scale=1\"><title>");
    response.escaped(config_.title).text(" Wi-Fi</title>").text(kStyle).text("</head><body><h1>");
    response.escaped(config_.title).text("</h1>");
}

void WifiSetupPortal::page_(HttpResponse& response)
{
    head_(response);
    status_(response);
    response.text("<form method=\"post\" action=\"").text(config_.path).text("connect\"><label>Network");
    response.text("<select name=\"ssid\">");
    networks_(response);
    response.text("</select></label><label>Or a hidden network<input name=\"other\" maxlength=\"32\"></label>"
                  "<label>Password<input name=\"password\" type=\"password\" maxlength=\"63\"></label>"
                  "<button>Connect</button></form><p><a href=\"");
    response.text(config_.path).text("scan\">Scan again</a></p>");
    saved_(response);
    response.text("</body></html>");
}

void WifiSetupPortal::saved_(HttpResponse& response)
{
    if (store_.count() == 0)
        return;
    if (store_.capacity() > 1)
        response.text("<p>Networks the device remembers, the last chosen first:</p>");
    for (std::size_t index = 0; index < store_.count(); ++index)
    {
        const char* ssid = store_.networks()[index].ssid;
        response.text("<form method=\"post\" action=\"").text(config_.path).text("forget\">");
        response.text("<input type=\"hidden\" name=\"ssid\" value=\"").escaped(ssid).text("\">");
        response.text("<button>Forget ").escaped(ssid).text("</button></form>");
    }
}

void WifiSetupPortal::status_(HttpResponse& response)
{
    const auto* network = wifi_.current_network();
    response.text("<p>");
    switch (wifi_.state())
    {
        case WifiManagerState::connected:
        {
            interfaces::network::IpInfo info;
            char                        address[kIpv4TextCapacity] = "?";
            if (is_ok(station_.ip_info(info)))
                (void)format_ipv4(info.address, address, sizeof(address));
            response.text("Connected to <b>").escaped(network->ssid).text("</b>, address ").text(address);
            break;
        }
        case WifiManagerState::connecting:
            response.text("Joining <b>").escaped(network->ssid).text("</b>");
            break;
        default:
            if (wifi_.known_network_count() == 0)
                response.text("No network set up yet");
            else if (wifi_.last_failure() != interfaces::network::WifiFailure::none)
                response.text("Not connected: ").text(to_string(wifi_.last_failure())).text("; still trying");
            else
                response.text("Looking for the network");
            break;
    }
    response.text(".</p>");
}

void WifiSetupPortal::networks_(HttpResponse& response)
{
    const auto* current = wifi_.current_network();
    std::size_t shown   = 0;
    for (std::size_t index = 0; index < wifi_.network_count(); ++index)
    {
        const auto& network = wifi_.networks()[index];
        if (network.ssid[0] == '\0')
            continue;  // hidden: typed in below
        response.text("<option value=\"").escaped(network.ssid).text("\"");
        if (current != nullptr && same_ssid(current->ssid, network.ssid))
            response.text(" selected");
        response.text(">").escaped(network.ssid).text(" (").number(network.rssi_dbm).text(" dBm");
        response.text(network.security == interfaces::network::WifiSecurity::open ? ", open)</option>" : ")</option>");
        ++shown;
    }
    if (shown == 0)
        response.text("<option value=\"\">No networks found yet</option>");
}

void WifiSetupPortal::connect_(const HttpRequest& request, HttpResponse& response)
{
    char ssid[interfaces::network::kWifiSsidMaxLength + 1];
    char other[interfaces::network::kWifiSsidMaxLength + 1];
    char password[interfaces::network::kWifiPasswordMaxLength + 1];
    (void)http_form_value(request.body, "ssid", ssid, sizeof(ssid));
    (void)http_form_value(request.body, "other", other, sizeof(other));
    (void)http_form_value(request.body, "password", password, sizeof(password));
    const bool                           hidden = other[0] != '\0';
    interfaces::network::WifiCredentials credentials{ hidden ? other : ssid, password, hidden };
    const Status                         status = store_.save(credentials);
    head_(response);
    if (!is_ok(status))
    {
        response.text("<p>Not saved: ")
            .text(status == Status::invalid_argument ?
                      "choose a network; the password has 8 to 63 characters (or none for an open network)" :
                      to_string(status))
            .text(".</p><p><a href=\"/\">Back</a></p></body></html>");
        return;
    }
    logger_.info(kTag, "Network %s set on the setup page", credentials.ssid);
    action_    = Action::join;
    action_at_ = time_.millis();
    response.text("<p>Joining <b>").escaped(credentials.ssid);
    response.text("</b>. The hotspot closes once the device is connected; this page is then at the device's "
                  "address in that network (its screen shows it).</p><p><a href=\"");
    response.text(config_.path).text("\">Status</a></p></body></html>");
}

void WifiSetupPortal::forget_(const HttpRequest& request, HttpResponse& response)
{
    // One network by name, or (no name) all of them.
    char ssid[interfaces::network::kWifiSsidMaxLength + 1];
    (void)http_form_value(request.body, "ssid", ssid, sizeof(ssid));
    const Status status = ssid[0] != '\0' ? store_.forget(ssid) : store_.forget();
    head_(response);
    if (!is_ok(status))
    {
        response.text("<p>Not forgotten: ").text(to_string(status)).text(".</p><p><a href=\"");
        response.text(config_.path).text("\">Back</a></p></body></html>");
        return;
    }
    logger_.info(kTag, "Network %s forgotten on the setup page", ssid[0] != '\0' ? ssid : "(all)");
    action_    = Action::forget;
    action_at_ = time_.millis();
    if (store_.count() > 0)
        response
            .text("<p>Network forgotten. The device joins another network it remembers, or opens its "
                  "hotspot while none is in range.</p><p><a href=\"")
            .text(config_.path)
            .text("\">Back</a></p></body></html>");
    else
        response.text("<p>Network forgotten. The device leaves it and opens its hotspot again; join the hotspot "
                      "to set up a network.</p></body></html>");
}

Status WifiSetupPortal::forget_network()
{
    if (const Status status = store_.forget(); !is_ok(status))
        return status;
    action_ = Action::none;
    logger_.info(kTag, "Network forgotten");
    return wifi_.set_networks(nullptr, 0);
}

void WifiSetupPortal::run_action_()
{
    const Action action = action_;
    action_             = Action::none;
    if (action == Action::none)
        return;
    // The store's networks moved: the manager takes them again.
    const Status status = wifi_.set_networks(store_.networks(), store_.count());
    if (!is_ok(status))
        logger_.error(kTag, "Changing the network failed: %s", to_string(status));
}

void WifiSetupPortal::follow_hotspot_()
{
    if (!dns_)
        return;
    const bool up = access_point_.link_state() == LinkState::up;
    if (up && !dns_->running())
    {
        interfaces::network::IpInfo info;
        if (!is_ok(access_point_.ip_info(info)))
            return;
        if (const Status status = dns_->start(info.address); !is_ok(status))
            logger_.warning(kTag, "Captive DNS not started: %s", to_string(status));
    }
    else if (!up && dns_->running())
        dns_->stop();
}

bool WifiSetupPortal::hotspot_url_(char* text, std::size_t capacity) const
{
    interfaces::network::IpInfo info;
    char                        address[kIpv4TextCapacity];
    if (access_point_.link_state() != LinkState::up || !is_ok(access_point_.ip_info(info))
        || !is_ok(format_ipv4(info.address, address, sizeof(address))))
        return false;
    HttpResponse url(text, capacity);
    url.text("http://").text(address).text(config_.path);
    return !url.truncated();
}

}  // namespace brick::core::network
