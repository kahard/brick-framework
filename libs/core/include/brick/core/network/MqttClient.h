#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

#include "brick/Status.h"
#include "brick/core/network/IMqttHandler.h"
#include "brick/interfaces/network/IDnsResolver.h"
#include "brick/interfaces/network/ITcpSocket.h"
#include "brick/interfaces/time/ITimeProvider.h"

namespace brick::core::network
{

/// Where and as whom an MqttClient connects. The texts are copied by
/// MqttClient::start().
struct MqttSettings
{
    const char*   host         = nullptr;  ///< the broker: a name or a dotted address
    std::uint16_t port         = 1883;
    const char*   client_id    = nullptr;  ///< unique among the broker's clients
    const char*   user         = nullptr;  ///< nullptr or "": no user name
    const char*   password     = nullptr;  ///< nullptr or "": no password
    std::uint16_t keep_alive_s = 30;       ///< 0: no keep-alive
    /// The last will: the broker publishes it when the client goes away
    /// without saying so (nullptr: none), e.g. "panel/hall/online" = "0".
    const char* will_topic   = nullptr;
    const char* will_payload = nullptr;
    bool        will_retain  = true;
};

enum class MqttState : std::uint8_t
{
    idle,         ///< not started, or stopped
    resolving,    ///< looking the broker's name up
    connecting,   ///< opening the TCP connection
    handshaking,  ///< CONNECT sent, waiting for the broker's answer
    connected,
    waiting,  ///< after a failure, before the next try
};

/// Constant name of the state for logs and screens, e.g. "connected".
constexpr const char* to_string(MqttState state)
{
    switch (state)
    {
        case MqttState::idle:
            return "idle";
        case MqttState::resolving:
            return "resolving";
        case MqttState::connecting:
            return "connecting";
        case MqttState::handshaking:
            return "handshaking";
        case MqttState::connected:
            return "connected";
        case MqttState::waiting:
            return "waiting";
    }
    return "unknown";
}

/// MQTT 3.1.1 client over one ITcpSocket, without heap: fixed buffers for
/// the packets, the subscriptions and the QoS 1 messages not yet
/// acknowledged. Call update() from the loop; it never blocks.
///
/// It connects with a clean session, keeps the connection alive and, when
/// the connection fails or ends, tries again after 1, 2, 4 ... 32 s. The
/// subscriptions are kept: subscribe() before or after start(), they are
/// sent again after every connection. Messages are published with QoS 0 or
/// 1 (QoS 1 ones still unacknowledged are sent again after a reconnection);
/// subscriptions receive with QoS 0 or 1. Plain TCP only (no TLS).
///
/// A received packet larger than kReceiveCapacity is skipped and counted
/// (dropped()); the following ones are read as usual.
class MqttClient final
{
public:
    static constexpr std::size_t   kHostCapacity        = 64;
    static constexpr std::size_t   kClientIdCapacity    = 48;
    static constexpr std::size_t   kUserCapacity        = 64;
    static constexpr std::size_t   kPasswordCapacity    = 96;
    static constexpr std::size_t   kWillTopicCapacity   = 128;
    static constexpr std::size_t   kWillPayloadCapacity = 32;
    static constexpr std::size_t   kMaxSubscriptions    = 32;
    static constexpr std::size_t   kFilterCapacity      = 128;    ///< with the NUL
    static constexpr std::size_t   kTopicCapacity       = 256;    ///< of a message received, with the NUL
    static constexpr std::size_t   kSendCapacity        = 2048;   ///< packets queued for the socket
    static constexpr std::size_t   kReceiveCapacity     = 2048;   ///< the largest packet received
    static constexpr std::size_t   kMaxInFlight         = 4;      ///< QoS 1 messages waiting for PUBACK
    static constexpr std::size_t   kInFlightCapacity    = 512;    ///< the largest QoS 1 message sent
    static constexpr std::uint32_t kTimeoutMs           = 10000;  ///< to look up, connect and be accepted
    static constexpr std::uint32_t kFirstRetryMs        = 1000;
    static constexpr std::uint32_t kLongestRetryMs      = 32000;

    MqttClient(interfaces::network::IDnsResolver& dns, interfaces::network::ITcpSocket& socket,
               interfaces::time::ITimeProvider& time, IMqttHandler& handler)
        : dns_(dns), socket_(socket), time_(time), handler_(handler)
    {
    }

    MqttClient(const MqttClient&)            = delete;
    MqttClient& operator=(const MqttClient&) = delete;

    /// Starts connecting (stopping a connection there was). Status::
    /// invalid_argument when there is no host or client id, or a text does
    /// not fit its capacity. Failures to connect are retried, not returned.
    Status start(const MqttSettings& settings);
    /// Says goodbye to the broker when connected (no last will then) and
    /// closes the connection. The subscriptions stay for the next start().
    void stop();
    void update();

    /// Adds a subscription (qos 0 or 1), sent at once when connected and
    /// after every connection. Status::ok also when it is there already;
    /// Status::invalid_argument for a filter that is not valid or too
    /// long; Status::no_memory when kMaxSubscriptions are there.
    Status subscribe(const char* filter, std::uint8_t qos = 0);
    /// Removes a subscription (and tells the broker when connected).
    /// Status::not_found when there is none with this filter.
    Status unsubscribe(const char* filter);
    /// Removes every subscription.
    void unsubscribe_all();

    /// Queues a message (qos 0 or 1). Status::not_ready when not connected;
    /// Status::busy when the send buffer (or, for QoS 1, every in-flight
    /// slot) is full now; Status::invalid_argument for a topic that is not
    /// a valid name, qos above 1, or a message that never fits.
    Status publish(const char* topic, const std::uint8_t* payload, std::size_t size, bool retain = false,
                   std::uint8_t qos = 0);
    /// The same with a NUL-terminated text as the payload.
    Status publish(const char* topic, const char* text, bool retain = false, std::uint8_t qos = 0);

    MqttState state() const { return state_; }
    bool      connected() const { return state_ == MqttState::connected; }
    /// Why the last try failed or the last connection ended (Status::ok
    /// while connected): Status::timeout, Status::not_found (no such host),
    /// Status::not_ready (the broker closed it), Status::error (refused:
    /// see refusal(), or a broken packet).
    Status last_error() const { return error_; }
    /// The broker's reason for refusing the last connection (CONNACK): 0
    /// none, 1 protocol version, 2 client id, 3 server unavailable, 4 user
    /// name or password, 5 not authorised.
    std::uint8_t refusal() const { return refusal_; }
    /// Packets received too large for kReceiveCapacity (skipped) and
    /// messages whose topic did not fit kTopicCapacity (not delivered).
    std::uint32_t dropped() const { return dropped_; }
    /// Subscriptions the broker refused (SUBACK 0x80).
    std::uint32_t refused_subscriptions() const { return refused_subscriptions_; }
    /// How long until the next try, while waiting.
    std::uint32_t retry_in_ms() const;

private:
    enum class Slot : std::uint8_t
    {
        free,
        wanted,   ///< to be sent to the broker
        sent,     ///< the broker has it (or it is on its way)
        leaving,  ///< to be unsubscribed
    };

    struct Subscription
    {
        std::array<char, kFilterCapacity> filter{};
        std::uint8_t                      qos  = 0;
        Slot                              slot = Slot::free;
    };

    struct InFlight
    {
        std::uint16_t                               id   = 0;  ///< 0: the slot is free
        std::uint16_t                               size = 0;
        std::array<std::uint8_t, kInFlightCapacity> bytes{};
    };

    void connect_();
    void fail_(Status why);
    /// Empties the buffers; the subscriptions are to be sent again.
    void          forget_link_();
    void          accepted_();
    bool          flush_();
    void          receive_();
    void          parse_();
    bool          handle_(std::uint8_t header, const std::uint8_t* body, std::size_t size);
    bool          deliver_(std::uint8_t header, const std::uint8_t* body, std::size_t size);
    void          pump_subscriptions_();
    void          keep_alive_();
    void          queue_connect_();
    std::size_t   room_() const { return kSendCapacity - tx_size_; }
    void          put_(std::uint8_t byte) { tx_[tx_size_++] = byte; }
    void          put16_(std::uint16_t value);
    void          put_text_(const char* text, std::size_t length);
    void          put_header_(std::uint8_t type, std::size_t remaining);
    std::uint16_t next_id_();
    std::uint32_t since_() const;

    interfaces::network::IDnsResolver& dns_;
    interfaces::network::ITcpSocket&   socket_;
    interfaces::time::ITimeProvider&   time_;
    IMqttHandler&                      handler_;

    std::array<char, kHostCapacity>        host_{};
    std::array<char, kClientIdCapacity>    client_id_{};
    std::array<char, kUserCapacity>        user_{};
    std::array<char, kPasswordCapacity>    password_{};
    std::array<char, kWillTopicCapacity>   will_topic_{};
    std::array<char, kWillPayloadCapacity> will_payload_{};
    std::uint16_t                          port_         = 1883;
    std::uint16_t                          keep_alive_s_ = 0;
    bool                                   will_retain_  = true;

    MqttState                        state_   = MqttState::idle;
    Status                           error_   = Status::not_ready;
    std::uint8_t                     refusal_ = 0;
    interfaces::network::Ipv4Address address_;
    std::uint32_t                    since_ms_              = 0;              ///< when the state began
    std::uint32_t                    wait_ms_               = 0;              ///< of this wait
    std::uint32_t                    retry_ms_              = kFirstRetryMs;  ///< of the next wait
    std::uint32_t                    sent_ms_               = 0;              ///< the last packet queued
    std::uint32_t                    ping_ms_               = 0;
    bool                             ping_due_              = false;  ///< PINGREQ without PINGRESP yet
    std::uint16_t                    last_id_               = 0;
    std::uint32_t                    dropped_               = 0;
    std::uint32_t                    refused_subscriptions_ = 0;
    std::size_t                      skip_                  = 0;  ///< bytes left of a packet too large

    std::array<std::uint8_t, kSendCapacity>     tx_{};
    std::size_t                                 tx_size_ = 0;
    std::array<std::uint8_t, kReceiveCapacity>  rx_{};
    std::size_t                                 rx_size_ = 0;
    std::array<char, kTopicCapacity>            topic_{};
    std::array<Subscription, kMaxSubscriptions> subscriptions_{};
    std::array<InFlight, kMaxInFlight>          in_flight_{};
};

}  // namespace brick::core::network
