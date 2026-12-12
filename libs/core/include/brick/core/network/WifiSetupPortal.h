#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>

#include "brick/Status.h"
#include "brick/core/network/CaptiveDns.h"
#include "brick/core/network/HttpServer.h"
#include "brick/core/network/WifiCredentialStore.h"
#include "brick/core/network/WifiManager.h"
#include "brick/interfaces/logging/ILogger.h"
#include "brick/interfaces/network/ITcpListener.h"
#include "brick/interfaces/network/IUdpSocket.h"
#include "brick/interfaces/network/IWifiAccessPoint.h"
#include "brick/interfaces/network/IWifiStation.h"
#include "brick/interfaces/time/ITimeProvider.h"

namespace brick::core::network
{

struct WifiSetupPortalConfig
{
    const char* title = "BRICK";  ///< the device's name on the page
    /// Its own web server's port; 0: none, another server passes it the
    /// requests it serves() (handle()).
    std::uint16_t http_port = 80;
    /// Where the page is, starting and ending with '/', e.g. "/wifi/" beside
    /// another server's pages; its forms and links are below it.
    const char* path = "/";
};

/// Wi-Fi setup page of a device. It is served on the hotspot, where a DNS
/// that points every name at the device makes a phone open it by itself
/// (captive portal), and on the joined network, at the device's address. The
/// page lists the networks of the last scan and takes a network and its
/// password: they go to the store and the manager joins one of the store's
/// networks (the hotspot closes once that works). The networks kept are
/// listed, each with "Forget"; without any the store says "no network" and
/// the hotspot opens again. Call update() from the loop.
class WifiSetupPortal final : public IHttpHandler
{
public:
    static constexpr std::size_t kRequestBytes  = 1024;
    static constexpr std::size_t kResponseBytes = 3072;

    /// dns_socket: UDP socket for the captive DNS, nullptr for none (the page
    /// is then at http://<hotspot address>/ only).
    WifiSetupPortal(WifiManager& wifi, WifiCredentialStore& store, interfaces::network::IWifiStation& station,
                    interfaces::network::IWifiAccessPoint& access_point, interfaces::network::ITcpListener& listener,
                    interfaces::network::IUdpSocket* dns_socket, interfaces::time::ITimeProvider& time,
                    interfaces::logging::ILogger& logger);

    /// Starts the web server (none for http_port 0); the DNS follows the
    /// hotspot in update().
    Status start(const WifiSetupPortalConfig& config = {});
    void   stop();
    void   update();
    bool   running() const { return started_ && (config_.http_port == 0 || http_.running()); }
    /// For a button held down: forgets every network (the store says "no
    /// network"), leaves the network and opens the hotspot.
    Status forget_network();

    /// Whether a request another server received is for it: its pages (below
    /// path) and, while the hotspot is up, everything asked of the hotspot's
    /// address or of a name the captive DNS answered.
    bool serves(const HttpRequest& request) const;
    void handle(const HttpRequest& request, HttpResponse& response) override;

private:
    enum class Action : std::uint8_t
    {
        none,
        join,
        forget,
    };

    /// With another server the answer to a form goes out before the radio
    /// changes networks: so long after it.
    static constexpr std::uint32_t kActionDelayMs = 500;

    void page_(HttpResponse& response);
    void status_(HttpResponse& response);
    void networks_(HttpResponse& response);
    void saved_(HttpResponse& response);
    void head_(HttpResponse& response);
    void connect_(const HttpRequest& request, HttpResponse& response);
    void forget_(const HttpRequest& request, HttpResponse& response);
    void run_action_();
    void follow_hotspot_();
    /// "http://a.b.c.d<path>" of the hotspot; false while it is down.
    bool hotspot_url_(char* text, std::size_t capacity) const;
    /// The request's path below config_.path ("/" for the page itself);
    /// nullptr for one outside it.
    const char* local_path_(const char* path) const;

    WifiManager&                           wifi_;
    WifiCredentialStore&                   store_;
    interfaces::network::IWifiStation&     station_;
    interfaces::network::IWifiAccessPoint& access_point_;
    interfaces::time::ITimeProvider&       time_;
    interfaces::logging::ILogger&          logger_;
    WifiSetupPortalConfig                  config_{};
    std::array<char, kRequestBytes>        request_{};
    std::array<char, kResponseBytes>       response_{};
    HttpServer                             http_;
    std::optional<CaptiveDns>              dns_;
    Action                                 action_    = Action::none;
    std::uint32_t                          action_at_ = 0;
    bool                                   started_   = false;
};

}  // namespace brick::core::network
