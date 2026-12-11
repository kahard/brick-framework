#include "brick/core/network/MqttClient.h"

#include <cstring>

#include "brick/core/network/MqttTopic.h"

namespace brick::core::network
{

namespace
{
    // The first byte of a packet: the type in the upper four bits, flags below.
    constexpr std::uint8_t kConnect     = 0x10;
    constexpr std::uint8_t kConnAck     = 0x20;
    constexpr std::uint8_t kPublish     = 0x30;
    constexpr std::uint8_t kPubAck      = 0x40;
    constexpr std::uint8_t kSubscribe   = 0x82;  ///< with the flags it must have
    constexpr std::uint8_t kSubAck      = 0x90;
    constexpr std::uint8_t kUnsubscribe = 0xA2;  ///< with the flags it must have
    constexpr std::uint8_t kPingReq     = 0xC0;
    constexpr std::uint8_t kPingResp    = 0xD0;
    constexpr std::uint8_t kDisconnect  = 0xE0;
    constexpr std::uint8_t kTypeMask    = 0xF0;
    constexpr std::uint8_t kDup         = 0x08;
    constexpr std::uint8_t kRetain      = 0x01;
    constexpr std::uint8_t kQosShift    = 1;
    constexpr std::uint8_t kQosMask     = 0x03;

    // CONNECT's flags.
    constexpr std::uint8_t kCleanSession = 0x02;
    constexpr std::uint8_t kWillFlag     = 0x04;
    constexpr std::uint8_t kWillRetain   = 0x20;
    constexpr std::uint8_t kPasswordFlag = 0x40;
    constexpr std::uint8_t kUserFlag     = 0x80;

    constexpr char          kProtocolName[]    = "MQTT";
    constexpr std::size_t   kProtocolNameSize  = sizeof(kProtocolName) - 1;
    constexpr std::uint8_t  kProtocolLevel     = 4;                                  ///< 3.1.1
    constexpr std::size_t   kConnectHeader     = 2 + kProtocolNameSize + 1 + 1 + 2;  ///< name, level, flags, keep-alive
    constexpr std::uint8_t  kSubscribeRefused  = 0x80;
    constexpr std::size_t   kIdSize            = 2;
    constexpr std::size_t   kLengthSize        = 2;  ///< before a text
    constexpr std::size_t   kAckSize           = 4;  ///< a whole PUBACK
    constexpr std::size_t   kRoundsAnUpdate    = 8;  ///< receive() calls in one update()
    constexpr std::uint8_t  kLengthMore        = 0x80;
    constexpr std::uint8_t  kLengthDigit       = 0x7F;
    constexpr std::size_t   kLengthShift       = 7;
    constexpr std::size_t   kLongestLengthBits = 21;  ///< four bytes of length
    constexpr std::uint32_t kMillisPerSecond   = 1000;
    constexpr std::uint16_t kLastId            = 0xFFFF;

    /// Bytes of the remaining-length field for remaining.
    std::size_t length_size(std::size_t remaining)
    {
        return remaining < 0x80U ? 1 : remaining < 0x4000U ? 2 : remaining < 0x200000U ? 3 : 4;
    }

    /// The whole packet: its first byte, the length field and the rest.
    std::size_t packet_size(std::size_t remaining)
    {
        return 1 + length_size(remaining) + remaining;
    }

    /// strlen() that stops at limit.
    std::size_t bounded_length(const char* text, std::size_t limit)
    {
        std::size_t length = 0;
        while (length < limit && text[length] != '\0')
            ++length;
        return length;
    }

    /// Copies text (nullptr: "") with its NUL; false when it does not fit.
    template <std::size_t N>
    bool copy_text(const char* text, std::array<char, N>& out)
    {
        const char*       from   = text != nullptr ? text : "";
        const std::size_t length = bounded_length(from, N);
        if (length == N)
            return false;
        std::memcpy(out.data(), from, length);
        out[length] = '\0';
        return true;
    }

    std::uint16_t read16(const std::uint8_t* bytes)
    {
        return static_cast<std::uint16_t>((bytes[0] << 8) | bytes[1]);
    }
}  // namespace

// --- what the application calls --------------------------------------------------------------------

Status MqttClient::start(const MqttSettings& settings)
{
    stop();
    if (settings.host == nullptr || settings.host[0] == '\0' || settings.client_id == nullptr
        || settings.client_id[0] == '\0')
        return Status::invalid_argument;
    const bool will = settings.will_topic != nullptr && settings.will_topic[0] != '\0';
    if (!copy_text(settings.host, host_) || !copy_text(settings.client_id, client_id_)
        || !copy_text(settings.user, user_) || !copy_text(settings.password, password_)
        || !copy_text(will ? settings.will_topic : nullptr, will_topic_)
        || !copy_text(will ? settings.will_payload : nullptr, will_payload_))
        return Status::invalid_argument;
    if ((will && !MqttTopic::valid_name(will_topic_.data())) || (password_[0] != '\0' && user_[0] == '\0'))
        return Status::invalid_argument;  // MQTT 3.1.1 has no password without a user name
    port_         = settings.port;
    keep_alive_s_ = settings.keep_alive_s;
    will_retain_  = settings.will_retain;
    retry_ms_     = kFirstRetryMs;
    refusal_      = 0;
    error_        = Status::busy;
    connect_();
    return Status::ok;
}

void MqttClient::stop()
{
    if (state_ == MqttState::idle)
        return;
    const bool was_connected = connected();
    if (was_connected && room_() >= 2)
    {
        // Goodbye, best effort: the broker then forgets the last will.
        put_(kDisconnect);
        put_(0);
        std::size_t sent = 0;
        (void)socket_.send(tx_.data(), tx_size_, sent);
    }
    dns_.cancel();
    socket_.close();
    forget_link_();
    state_ = MqttState::idle;
    if (was_connected)
        handler_.on_connection(false);
}

Status MqttClient::subscribe(const char* filter, std::uint8_t qos)
{
    if (!MqttTopic::valid_filter(filter) || bounded_length(filter, kFilterCapacity) == kFilterCapacity || qos > 1)
        return Status::invalid_argument;
    Subscription* free = nullptr;
    for (Subscription& subscription : subscriptions_)
    {
        if (subscription.slot == Slot::free)
        {
            if (free == nullptr)
                free = &subscription;
            continue;
        }
        if (std::strcmp(subscription.filter.data(), filter) != 0)
            continue;
        if (subscription.slot == Slot::leaving || subscription.qos != qos)
        {
            subscription.qos  = qos;
            subscription.slot = Slot::wanted;
        }
        return Status::ok;
    }
    if (free == nullptr)
        return Status::no_memory;
    (void)copy_text(filter, free->filter);
    free->qos  = qos;
    free->slot = Slot::wanted;
    return Status::ok;
}

Status MqttClient::unsubscribe(const char* filter)
{
    if (filter == nullptr)
        return Status::invalid_argument;
    for (Subscription& subscription : subscriptions_)
    {
        if (subscription.slot == Slot::free || subscription.slot == Slot::leaving
            || std::strcmp(subscription.filter.data(), filter) != 0)
            continue;
        subscription.slot = subscription.slot == Slot::sent ? Slot::leaving : Slot::free;
        return Status::ok;
    }
    return Status::not_found;
}

void MqttClient::unsubscribe_all()
{
    for (Subscription& subscription : subscriptions_)
        if (subscription.slot == Slot::sent)
            subscription.slot = Slot::leaving;
        else if (subscription.slot == Slot::wanted)
            subscription.slot = Slot::free;
}

Status MqttClient::publish(const char* topic, const std::uint8_t* payload, std::size_t size, bool retain,
                           std::uint8_t qos)
{
    if (!MqttTopic::valid_name(topic) || qos > 1 || (payload == nullptr && size > 0) || size > kSendCapacity)
        return Status::invalid_argument;
    const std::size_t topic_length = bounded_length(topic, kSendCapacity);
    const std::size_t remaining    = kLengthSize + topic_length + (qos > 0 ? kIdSize : 0) + size;
    const std::size_t total        = packet_size(remaining);
    if (total > kSendCapacity || (qos > 0 && total > kInFlightCapacity))
        return Status::invalid_argument;
    if (!connected())
        return Status::not_ready;
    if (room_() < total)
        return Status::busy;
    InFlight* slot = nullptr;
    if (qos > 0)
    {
        for (InFlight& message : in_flight_)
            if (message.id == 0)
            {
                slot = &message;
                break;
            }
        if (slot == nullptr)
            return Status::busy;
    }
    const std::size_t at = tx_size_;
    put_header_(static_cast<std::uint8_t>(kPublish | (qos << kQosShift) | (retain ? kRetain : 0)), remaining);
    put_text_(topic, topic_length);
    if (slot != nullptr)
    {
        slot->id = next_id_();
        put16_(slot->id);
    }
    if (size > 0)
    {
        std::memcpy(tx_.data() + tx_size_, payload, size);
        tx_size_ += size;
    }
    if (slot != nullptr)
    {
        slot->size = static_cast<std::uint16_t>(total);
        std::memcpy(slot->bytes.data(), tx_.data() + at, total);
    }
    sent_ms_ = time_.millis();
    return Status::ok;
}

Status MqttClient::publish(const char* topic, const char* text, bool retain, std::uint8_t qos)
{
    if (text == nullptr)
        return Status::invalid_argument;
    return publish(topic, reinterpret_cast<const std::uint8_t*>(text), bounded_length(text, kSendCapacity + 1), retain,
                   qos);
}

std::uint32_t MqttClient::retry_in_ms() const
{
    if (state_ != MqttState::waiting)
        return 0;
    const std::uint32_t waited = since_();
    return waited >= wait_ms_ ? 0 : wait_ms_ - waited;
}

void MqttClient::update()
{
    switch (state_)
    {
        case MqttState::idle:
            return;
        case MqttState::waiting:
            if (since_() >= wait_ms_)
                connect_();
            return;
        case MqttState::resolving:
        {
            const Status status = dns_.result(address_);
            if (status == Status::busy)
            {
                if (since_() >= kTimeoutMs)
                    fail_(Status::timeout);
                return;
            }
            if (!is_ok(status))
            {
                fail_(status);
                return;
            }
            const Status connecting = socket_.connect({ address_, port_ });
            if (!is_ok(connecting))
            {
                fail_(connecting);
                return;
            }
            state_    = MqttState::connecting;
            since_ms_ = time_.millis();
            return;
        }
        case MqttState::connecting:
        {
            const Status status = socket_.poll_connect();
            if (status == Status::busy)
            {
                if (since_() >= kTimeoutMs)
                    fail_(Status::timeout);
                return;
            }
            if (!is_ok(status))
            {
                fail_(status);
                return;
            }
            queue_connect_();
            state_    = MqttState::handshaking;
            since_ms_ = time_.millis();
            break;  // sent at once below
        }
        case MqttState::handshaking:
            if (since_() >= kTimeoutMs)
            {
                fail_(Status::timeout);
                return;
            }
            break;
        case MqttState::connected:
            break;
    }
    if (!flush_())
        return;
    receive_();
    if (state_ != MqttState::connected)
        return;
    pump_subscriptions_();
    keep_alive_();
    if (state_ == MqttState::connected)
        (void)flush_();
}

// --- the connection ----------------------------------------------------------------------------------

void MqttClient::connect_()
{
    forget_link_();
    since_ms_           = time_.millis();
    const Status status = dns_.resolve(host_.data());
    if (!is_ok(status))
    {
        fail_(status);
        return;
    }
    state_ = MqttState::resolving;
}

void MqttClient::fail_(Status why)
{
    const bool was_connected = connected();
    dns_.cancel();
    socket_.close();
    forget_link_();
    error_    = why;
    state_    = MqttState::waiting;
    since_ms_ = time_.millis();
    wait_ms_  = retry_ms_;
    retry_ms_ = retry_ms_ >= kLongestRetryMs / 2 ? kLongestRetryMs : retry_ms_ * 2;
    if (was_connected)
        handler_.on_connection(false);
}

void MqttClient::forget_link_()
{
    tx_size_  = 0;
    rx_size_  = 0;
    skip_     = 0;
    ping_due_ = false;
    // A clean session: the broker forgets the subscriptions with the connection.
    for (Subscription& subscription : subscriptions_)
        if (subscription.slot == Slot::sent)
            subscription.slot = Slot::wanted;
        else if (subscription.slot == Slot::leaving)
            subscription.slot = Slot::free;
}

void MqttClient::accepted_()
{
    state_    = MqttState::connected;
    since_ms_ = time_.millis();
    sent_ms_  = since_ms_;
    error_    = Status::ok;
    refusal_  = 0;
    retry_ms_ = kFirstRetryMs;
    ping_due_ = false;
    // QoS 1 messages the broker may not have got: again, marked as such.
    for (const InFlight& message : in_flight_)
        if (message.id != 0 && room_() >= message.size)
        {
            std::memcpy(tx_.data() + tx_size_, message.bytes.data(), message.size);
            tx_[tx_size_] = static_cast<std::uint8_t>(tx_[tx_size_] | kDup);
            tx_size_ += message.size;
        }
    handler_.on_connection(true);
}

void MqttClient::queue_connect_()
{
    const std::size_t client       = bounded_length(client_id_.data(), kClientIdCapacity);
    const std::size_t user         = bounded_length(user_.data(), kUserCapacity);
    const std::size_t password     = bounded_length(password_.data(), kPasswordCapacity);
    const std::size_t will_topic   = bounded_length(will_topic_.data(), kWillTopicCapacity);
    const std::size_t will_payload = bounded_length(will_payload_.data(), kWillPayloadCapacity);
    std::size_t       remaining    = kConnectHeader + kLengthSize + client;
    std::uint8_t      flags        = kCleanSession;
    if (will_topic > 0)
    {
        remaining += kLengthSize + will_topic + kLengthSize + will_payload;
        flags = static_cast<std::uint8_t>(flags | kWillFlag | (will_retain_ ? kWillRetain : 0));
    }
    if (user > 0)
    {
        remaining += kLengthSize + user;
        flags = static_cast<std::uint8_t>(flags | kUserFlag);
    }
    if (password > 0)
    {
        remaining += kLengthSize + password;
        flags = static_cast<std::uint8_t>(flags | kPasswordFlag);
    }
    tx_size_ = 0;
    put_header_(kConnect, remaining);
    put_text_(kProtocolName, kProtocolNameSize);
    put_(kProtocolLevel);
    put_(flags);
    put16_(keep_alive_s_);
    put_text_(client_id_.data(), client);
    if (will_topic > 0)
    {
        put_text_(will_topic_.data(), will_topic);
        put_text_(will_payload_.data(), will_payload);
    }
    if (user > 0)
        put_text_(user_.data(), user);
    if (password > 0)
        put_text_(password_.data(), password);
    sent_ms_ = time_.millis();
}

void MqttClient::pump_subscriptions_()
{
    for (Subscription& subscription : subscriptions_)
    {
        if (subscription.slot != Slot::wanted && subscription.slot != Slot::leaving)
            continue;
        const bool        joining   = subscription.slot == Slot::wanted;
        const std::size_t length    = bounded_length(subscription.filter.data(), kFilterCapacity);
        const std::size_t remaining = kIdSize + kLengthSize + length + (joining ? 1 : 0);
        if (room_() < packet_size(remaining))
            return;  // the rest after the next send
        put_header_(joining ? kSubscribe : kUnsubscribe, remaining);
        put16_(next_id_());
        put_text_(subscription.filter.data(), length);
        if (joining)
            put_(subscription.qos);
        subscription.slot = joining ? Slot::sent : Slot::free;
        sent_ms_          = time_.millis();
    }
}

void MqttClient::keep_alive_()
{
    if (keep_alive_s_ == 0)
        return;
    const std::uint32_t period = static_cast<std::uint32_t>(keep_alive_s_) * kMillisPerSecond;
    const std::uint32_t now    = time_.millis();
    if (ping_due_)
    {
        if (now - ping_ms_ >= period)
            fail_(Status::timeout);
        return;
    }
    if (now - sent_ms_ >= period && room_() >= 2)
    {
        put_(kPingReq);
        put_(0);
        ping_due_ = true;
        ping_ms_  = now;
        sent_ms_  = now;
    }
}

// --- bytes -------------------------------------------------------------------------------------------

bool MqttClient::flush_()
{
    std::size_t done = 0;
    // Each round sends something or ends the loop.
    while (done < tx_size_)
    {
        std::size_t  sent   = 0;
        const Status status = socket_.send(tx_.data() + done, tx_size_ - done, sent);
        if (status == Status::busy || (is_ok(status) && sent == 0))
            break;
        if (!is_ok(status))
        {
            fail_(status == Status::not_ready ? Status::not_ready : Status::error);
            return false;
        }
        done += sent;
    }
    if (done > 0)
    {
        std::memmove(tx_.data(), tx_.data() + done, tx_size_ - done);
        tx_size_ -= done;
    }
    return true;
}

void MqttClient::receive_()
{
    parse_();  // what waited for room to answer
    for (std::size_t round = 0; round < kRoundsAnUpdate; ++round)
    {
        if (state_ != MqttState::handshaking && state_ != MqttState::connected)
            return;
        if (rx_size_ == kReceiveCapacity)
            return;  // a packet waits for room in the send buffer
        std::size_t  received = 0;
        const Status status   = socket_.receive(rx_.data() + rx_size_, kReceiveCapacity - rx_size_, received);
        if (status == Status::no_data || (is_ok(status) && received == 0))
            return;
        if (!is_ok(status))
        {
            fail_(status == Status::not_ready ? Status::not_ready : Status::error);
            return;
        }
        if (skip_ > 0)
        {
            // The rest of a packet too large: dropped as it comes.
            const std::size_t skipped = skip_ < received ? skip_ : received;
            std::memmove(rx_.data() + rx_size_, rx_.data() + rx_size_ + skipped, received - skipped);
            skip_ -= skipped;
            received -= skipped;
        }
        rx_size_ += received;
        parse_();
    }
}

void MqttClient::parse_()
{
    std::size_t at = 0;
    while (at < rx_size_)
    {
        // The fixed header: the first byte, then the length in 1 to 4 bytes.
        std::size_t index       = at + 1;
        std::size_t remaining   = 0;
        std::size_t shift       = 0;
        bool        length_read = false;
        while (index < rx_size_ && shift <= kLongestLengthBits)
        {
            const std::uint8_t digit = rx_[index++];
            remaining |= static_cast<std::size_t>(digit & kLengthDigit) << shift;
            if ((digit & kLengthMore) == 0)
            {
                length_read = true;
                break;
            }
            shift += kLengthShift;
        }
        if (!length_read)
        {
            if (shift > kLongestLengthBits)
            {
                fail_(Status::error);
                return;
            }
            break;  // the rest of the header has not come yet
        }
        const std::size_t header = index - at;
        if (header + remaining > kReceiveCapacity)
        {
            // Too large to hold: what is here goes now, the rest as it comes.
            ++dropped_;
            skip_ = header + remaining - (rx_size_ - at);
            at    = rx_size_;
            break;
        }
        if (rx_size_ - at < header + remaining)
            break;  // not all of it here yet
        const bool handled = handle_(rx_[at], rx_.data() + index, remaining);
        if (state_ != MqttState::handshaking && state_ != MqttState::connected)
            return;  // failed or stopped: the buffers are reset
        if (!handled)
            break;  // waits for room to answer
        at += header + remaining;
    }
    if (at > 0)
    {
        std::memmove(rx_.data(), rx_.data() + at, rx_size_ - at);
        rx_size_ -= at;
    }
}

bool MqttClient::handle_(std::uint8_t header, const std::uint8_t* body, std::size_t size)
{
    const std::uint8_t type = static_cast<std::uint8_t>(header & kTypeMask);
    if (state_ == MqttState::handshaking)
    {
        if (type != kConnAck || size < 2)
        {
            fail_(Status::error);
            return false;
        }
        if (body[1] != 0)
        {
            fail_(Status::error);
            refusal_ = body[1];
            return false;
        }
        accepted_();
        return true;
    }
    switch (type)
    {
        case kPublish:
            return deliver_(header, body, size);
        case kPubAck:
            if (size >= kIdSize)
            {
                const std::uint16_t id = read16(body);
                for (InFlight& message : in_flight_)
                    if (message.id == id)
                        message.id = 0;
            }
            return true;
        case kSubAck:
            for (std::size_t index = kIdSize; index < size; ++index)
                if (body[index] == kSubscribeRefused)
                    ++refused_subscriptions_;
            return true;
        case kPingResp:
            ping_due_ = false;
            return true;
        default:
            return true;  // UNSUBACK and what a client does not expect
    }
}

bool MqttClient::deliver_(std::uint8_t header, const std::uint8_t* body, std::size_t size)
{
    const std::uint8_t qos = static_cast<std::uint8_t>((header >> kQosShift) & kQosMask);
    if (qos == 1 && room_() < kAckSize)
        return false;  // its PUBACK must fit
    if (size < kLengthSize)
    {
        fail_(Status::error);
        return false;
    }
    const std::size_t topic_length = read16(body);
    const std::size_t id_size      = qos > 0 ? kIdSize : 0;
    if (kLengthSize + topic_length + id_size > size)
    {
        fail_(Status::error);
        return false;
    }
    const std::uint8_t* payload = body + kLengthSize + topic_length + id_size;
    const std::size_t   length  = size - kLengthSize - topic_length - id_size;
    if (qos == 1)
    {
        // Acknowledged before it is delivered: the handler may stop the client.
        put_(kPubAck);
        put_(2);
        put16_(read16(body + kLengthSize + topic_length));
        sent_ms_ = time_.millis();
    }
    if (topic_length >= kTopicCapacity)
    {
        ++dropped_;
        return true;
    }
    std::memcpy(topic_.data(), body + kLengthSize, topic_length);
    topic_[topic_length] = '\0';
    handler_.on_message(topic_.data(), payload, length, (header & kRetain) != 0);
    return true;
}

// --- writing packets ---------------------------------------------------------------------------------

void MqttClient::put16_(std::uint16_t value)
{
    put_(static_cast<std::uint8_t>(value >> 8));
    put_(static_cast<std::uint8_t>(value & 0xFFU));
}

void MqttClient::put_text_(const char* text, std::size_t length)
{
    put16_(static_cast<std::uint16_t>(length));
    std::memcpy(tx_.data() + tx_size_, text, length);
    tx_size_ += length;
}

void MqttClient::put_header_(std::uint8_t type, std::size_t remaining)
{
    put_(type);
    // Seven bits a byte, the lowest first; the top bit says another follows.
    for (std::size_t digit = 0; digit < 4; ++digit)
    {
        const std::uint8_t low = static_cast<std::uint8_t>(remaining & kLengthDigit);
        remaining >>= kLengthShift;
        put_(remaining > 0 ? static_cast<std::uint8_t>(low | kLengthMore) : low);
        if (remaining == 0)
            return;
    }
}

std::uint16_t MqttClient::next_id_()
{
    last_id_ = last_id_ == kLastId ? 1 : static_cast<std::uint16_t>(last_id_ + 1);
    return last_id_;
}

std::uint32_t MqttClient::since_() const
{
    return time_.millis() - since_ms_;
}

}  // namespace brick::core::network
