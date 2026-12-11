// Tests of the MQTT 3.1.1 client (brick::core::network::MqttClient) over a
// fake socket: the bytes of every packet it writes, what it does with the
// broker's answers, keep-alive, retries, and topic matching (MqttTopic).
#include <cassert>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <string>
#include <vector>

#include "brick/core/network/MqttClient.h"
#include "brick/core/network/MqttTopic.h"
#include "brick/mocks/Fakes.h"
#include "brick/mocks/NetworkFakes.h"

namespace
{

using brick::Status;
using brick::core::network::IMqttHandler;
using brick::core::network::MqttClient;
using brick::core::network::MqttSettings;
using brick::core::network::MqttState;
using brick::core::network::MqttTopic;
using brick::mocks::FakeClock;
using brick::mocks::FakeDnsResolver;
using brick::mocks::FakeTcpSocket;

class RecordingHandler final : public IMqttHandler
{
public:
    struct Message
    {
        std::string topic;
        std::string payload;
        bool        retained = false;
    };

    std::vector<Message> messages;
    std::vector<bool>    connections;

    void on_message(const char* topic, const std::uint8_t* payload, std::size_t size, bool retained) override
    {
        messages.push_back({ topic, std::string(reinterpret_cast<const char*>(payload), size), retained });
    }
    void on_connection(bool connected) override { connections.push_back(connected); }
};

std::string bytes(std::initializer_list<int> values)
{
    std::string out;
    for (const int value : values)
        out.push_back(static_cast<char>(value));
    return out;
}

const std::string kConnAckOk = bytes({ 0x20, 0x02, 0x00, 0x00 });

MqttSettings basic_settings()
{
    MqttSettings settings;
    settings.host      = "broker";
    settings.client_id = "panel";
    return settings;
}

/// A client over fakes; the broker "broker" is 192.168.1.2.
struct Rig
{
    FakeDnsResolver  dns;
    FakeTcpSocket    socket;
    FakeClock        clock;
    RecordingHandler handler;
    MqttClient       client{ dns, socket, clock, handler };

    Rig()
    {
        dns.hosts["broker"] = { { 192, 168, 1, 2 } };
        socket.stay_open    = true;
    }

    void run(int rounds = 4)
    {
        for (int round = 0; round < rounds; ++round)
            client.update();
    }

    /// Started with settings and accepted by the broker; what was sent forgotten.
    void connect(const MqttSettings& settings = basic_settings())
    {
        const Status status = client.start(settings);
        assert(status == Status::ok);
        run();
        assert(client.state() == MqttState::handshaking);
        socket.response += kConnAckOk;
        run();
        assert(client.connected());
        socket.sent.clear();
    }

    /// The broker sends packet; the client reads it.
    void receive(const std::string& packet)
    {
        socket.response += packet;
        run();
    }
};

void test_topics()
{
    assert(MqttTopic::matches("home/hall/lamp", "home/hall/lamp"));
    assert(!MqttTopic::matches("home/hall/lamp", "home/hall/lamps"));
    assert(!MqttTopic::matches("home/hall", "home/hall/lamp"));
    assert(MqttTopic::matches("home/+/lamp", "home/hall/lamp"));
    assert(!MqttTopic::matches("home/+/lamp", "home/hall/x/lamp"));
    assert(MqttTopic::matches("home/#", "home/hall/lamp"));
    assert(MqttTopic::matches("home/#", "home"));
    assert(MqttTopic::matches("#", "home/hall"));
    assert(MqttTopic::matches("+/+", "/finance"));
    assert(MqttTopic::matches("sport/+", "sport/"));
    assert(!MqttTopic::matches("sport/+", "sport"));
    assert(!MqttTopic::matches("#", "$SYS/uptime"));
    assert(!MqttTopic::matches("+/uptime", "$SYS/uptime"));
    assert(MqttTopic::matches("$SYS/#", "$SYS/uptime"));
    assert(!MqttTopic::matches("", "a"));

    assert(MqttTopic::valid_name("home/hall/lamp"));
    assert(!MqttTopic::valid_name(""));
    assert(!MqttTopic::valid_name("home/+/lamp"));
    assert(!MqttTopic::valid_name("home/#"));

    assert(MqttTopic::valid_filter("home/+/lamp"));
    assert(MqttTopic::valid_filter("home/#"));
    assert(MqttTopic::valid_filter("#"));
    assert(MqttTopic::valid_filter("+"));
    assert(!MqttTopic::valid_filter("home/ha+ll"));
    assert(!MqttTopic::valid_filter("home/#/lamp"));
    assert(!MqttTopic::valid_filter("home#"));
    assert(!MqttTopic::valid_filter(""));
}

void test_connect()
{
    Rig          rig;
    const Status status = rig.client.start(basic_settings());
    assert(status == Status::ok);
    assert(rig.client.state() == MqttState::resolving);
    rig.run();
    assert(rig.socket.remote.address.octets[3] == 2 && rig.socket.remote.port == 1883);
    // CONNECT 3.1.1, clean session, keep-alive 30 s, client "panel".
    assert(rig.socket.sent
           == bytes({ 0x10, 0x11, 0x00, 0x04, 'M', 'Q', 'T', 'T', 0x04, 0x02, 0x00, 0x1E, 0x00, 0x05 }) + "panel");
    assert(rig.client.state() == MqttState::handshaking);
    assert(rig.handler.connections.empty());
    rig.receive(kConnAckOk);
    assert(rig.client.connected());
    assert(rig.client.last_error() == Status::ok);
    assert(rig.handler.connections == std::vector<bool>{ true });
}

void test_connect_with_user_and_will()
{
    Rig          rig;
    MqttSettings settings = basic_settings();
    settings.user         = "u";
    settings.password     = "pw";
    settings.will_topic   = "p/online";
    settings.will_payload = "0";
    settings.keep_alive_s = 60;
    const Status status   = rig.client.start(settings);
    assert(status == Status::ok);
    rig.run();
    // Flags: user, password, will retained, will, clean session.
    const std::string expected = bytes({ 0x10, 37, 0x00, 0x04, 'M', 'Q', 'T', 'T', 0x04, 0xE6, 0x00, 60, 0x00, 0x05 })
                                 + "panel" + bytes({ 0x00, 0x08 }) + "p/online" + bytes({ 0x00, 0x01 }) + "0"
                                 + bytes({ 0x00, 0x01 }) + "u" + bytes({ 0x00, 0x02 }) + "pw";
    assert(rig.socket.sent == expected);
}

void test_settings_checked()
{
    Rig          rig;
    MqttSettings settings = basic_settings();
    settings.host         = "";
    assert(rig.client.start(settings) == Status::invalid_argument);
    settings          = basic_settings();
    settings.password = "secret";  // without a user name
    assert(rig.client.start(settings) == Status::invalid_argument);
    settings            = basic_settings();
    settings.will_topic = "p/+";
    assert(rig.client.start(settings) == Status::invalid_argument);
    std::string long_host(MqttClient::kHostCapacity, 'h');
    settings      = basic_settings();
    settings.host = long_host.c_str();
    assert(rig.client.start(settings) == Status::invalid_argument);
    assert(rig.client.state() == MqttState::idle);
}

void test_subscriptions()
{
    Rig    rig;
    Status status = rig.client.subscribe("a/b");
    assert(status == Status::ok);
    status = rig.client.subscribe("a/b");  // there already
    assert(status == Status::ok);
    status = rig.client.subscribe("c/+", 1);
    assert(status == Status::ok);
    status = rig.client.subscribe("c/#/d");
    assert(status == Status::invalid_argument);
    status = rig.client.subscribe("e", 2);
    assert(status == Status::invalid_argument);

    status = rig.client.start(basic_settings());
    assert(status == Status::ok);
    rig.run();
    rig.socket.sent.clear();
    rig.receive(kConnAckOk);
    // Both sent after the broker accepted the connection, ids 1 and 2.
    assert(rig.socket.sent
           == bytes({ 0x82, 0x08, 0x00, 0x01, 0x00, 0x03 }) + "a/b" + bytes({ 0x00 })
                  + bytes({ 0x82, 0x08, 0x00, 0x02, 0x00, 0x03 }) + "c/+" + bytes({ 0x01 }));
    rig.receive(bytes({ 0x90, 0x03, 0x00, 0x01, 0x00 }) + bytes({ 0x90, 0x03, 0x00, 0x02, 0x80 }));
    assert(rig.client.refused_subscriptions() == 1);

    rig.socket.sent.clear();
    status = rig.client.unsubscribe("a/b");
    assert(status == Status::ok);
    status = rig.client.unsubscribe("a/b");
    assert(status == Status::not_found);
    rig.run();
    assert(rig.socket.sent == bytes({ 0xA2, 0x07, 0x00, 0x03, 0x00, 0x03 }) + "a/b");

    // Too many.
    Rig  full;
    char filter[16];
    for (std::size_t index = 0; index < MqttClient::kMaxSubscriptions; ++index)
    {
        (void)std::snprintf(filter, sizeof(filter), "t/%u", static_cast<unsigned>(index));
        status = full.client.subscribe(filter);
        assert(status == Status::ok);
    }
    status = full.client.subscribe("one/more");
    assert(status == Status::no_memory);
    full.client.unsubscribe_all();
    status = full.client.subscribe("one/more");
    assert(status == Status::ok);
}

void test_receive()
{
    Rig rig;
    rig.connect();
    rig.socket.chunk_size = 3;  // packets split anywhere
    rig.receive(bytes({ 0x30, 0x05, 0x00, 0x01, 't', 'h', 'i' })
                + bytes({ 0x31, 0x06, 0x00, 0x01, 'u', 'O', 'N', '!' }));
    rig.run(8);
    assert(rig.handler.messages.size() == 2);
    assert(rig.handler.messages[0].topic == "t" && rig.handler.messages[0].payload == "hi");
    assert(!rig.handler.messages[0].retained);
    assert(rig.handler.messages[1].topic == "u" && rig.handler.messages[1].payload == "ON!");
    assert(rig.handler.messages[1].retained);
    assert(rig.socket.sent.empty());

    // QoS 1: acknowledged with its id.
    rig.receive(bytes({ 0x32, 0x07, 0x00, 0x01, 't', 0x00, 0x07, 'o', 'k' }));
    rig.run(4);
    assert(rig.handler.messages.size() == 3 && rig.handler.messages[2].payload == "ok");
    assert(rig.socket.sent == bytes({ 0x40, 0x02, 0x00, 0x07 }));
}

void test_large_packet_skipped()
{
    Rig rig;
    rig.connect();
    rig.socket.chunk_size = 700;
    // A message of 3000 bytes: more than the client holds.
    const std::size_t remaining = 3000;
    std::string       large =
        bytes({ 0x30, static_cast<int>((remaining & 0x7F) | 0x80), static_cast<int>(remaining >> 7), 0x00, 0x01, 'L' });
    large += std::string(remaining - 3, 'x');
    rig.receive(large + bytes({ 0x30, 0x04, 0x00, 0x01, 's', '1' }));
    rig.run(8);
    assert(rig.client.dropped() == 1);
    assert(rig.handler.messages.size() == 1 && rig.handler.messages[0].topic == "s");
    assert(rig.client.connected());
}

void test_publish()
{
    Rig    rig;
    Status status = rig.client.publish("x", "1");
    assert(status == Status::not_ready);
    rig.connect();
    status = rig.client.publish("x", "1", true);
    assert(status == Status::ok);
    status = rig.client.publish("x/+", "1");
    assert(status == Status::invalid_argument);
    status = rig.client.publish("x", "1", false, 2);
    assert(status == Status::invalid_argument);
    rig.run();
    assert(rig.socket.sent == bytes({ 0x31, 0x04, 0x00, 0x01, 'x', '1' }));

    // Two bytes of length from 128 on.
    rig.socket.sent.clear();
    const std::string payload(200, 'p');
    status = rig.client.publish("x", reinterpret_cast<const std::uint8_t*>(payload.data()), payload.size());
    assert(status == Status::ok);
    rig.run();
    assert(rig.socket.sent == bytes({ 0x30, 0xCB, 0x01, 0x00, 0x01, 'x' }) + payload);

    // Too large ever, and too large for now.
    const std::string huge(MqttClient::kSendCapacity, 'h');
    status = rig.client.publish("x", huge.c_str());
    assert(status == Status::invalid_argument);
    rig.socket.send_limit = 0;  // the socket takes nothing
    const std::string half(1000, 'h');
    status = rig.client.publish("x", half.c_str());
    assert(status == Status::ok);
    status = rig.client.publish("x", half.c_str());
    assert(status == Status::ok);
    status = rig.client.publish("x", half.c_str());
    assert(status == Status::busy);
}

void test_publish_qos1_again_after_reconnection()
{
    Rig rig;
    rig.connect();
    Status status = rig.client.publish("x", "1", false, 1);
    assert(status == Status::ok);
    rig.run();
    const std::string first = bytes({ 0x32, 0x06, 0x00, 0x01, 'x', 0x00, 0x01, '1' });
    assert(rig.socket.sent == first);

    // The connection breaks before PUBACK: sent again, marked as a duplicate.
    rig.socket.response.clear();
    rig.socket.stay_open = false;
    rig.run();
    assert(rig.client.state() == MqttState::waiting);
    assert(rig.client.last_error() == Status::not_ready);
    assert(rig.handler.connections == (std::vector<bool>{ true, false }));
    rig.socket.stay_open = true;
    rig.socket.sent.clear();
    rig.clock.now += MqttClient::kFirstRetryMs;
    rig.run();
    rig.socket.sent.clear();
    rig.receive(kConnAckOk);
    assert(rig.socket.sent == bytes({ 0x3A, 0x06, 0x00, 0x01, 'x', 0x00, 0x01, '1' }));

    // Acknowledged: not again after the next reconnection.
    rig.receive(bytes({ 0x40, 0x02, 0x00, 0x01 }));
    rig.socket.response.clear();
    rig.socket.stay_open = false;
    rig.run();
    rig.socket.stay_open = true;
    rig.clock.now += MqttClient::kFirstRetryMs;
    rig.run();
    rig.socket.sent.clear();
    rig.receive(kConnAckOk);
    assert(rig.socket.sent.empty());
}

void test_keep_alive()
{
    Rig rig;
    rig.connect();
    rig.clock.now = 29999;
    rig.run();
    assert(rig.socket.sent.empty());
    rig.clock.now = 30000;
    rig.run();
    assert(rig.socket.sent == bytes({ 0xC0, 0x00 }));
    rig.receive(bytes({ 0xD0, 0x00 }));

    rig.socket.sent.clear();
    rig.clock.now = 60000;
    rig.run();
    assert(rig.socket.sent == bytes({ 0xC0, 0x00 }));
    // No answer for another period: the connection is gone.
    rig.clock.now = 89999;
    rig.run();
    assert(rig.client.connected());
    rig.clock.now = 90000;
    rig.run();
    assert(rig.client.state() == MqttState::waiting);
    assert(rig.client.last_error() == Status::timeout);
    assert(rig.handler.connections == (std::vector<bool>{ true, false }));
}

void test_refused_and_retried()
{
    Rig          rig;
    const Status status = rig.client.start(basic_settings());
    assert(status == Status::ok);
    rig.run();
    rig.receive(bytes({ 0x20, 0x02, 0x00, 0x05 }));  // not authorised
    assert(rig.client.state() == MqttState::waiting);
    assert(rig.client.last_error() == Status::error);
    assert(rig.client.refusal() == 5);
    assert(rig.handler.connections.empty());
    assert(rig.client.retry_in_ms() == 1000);

    // The next tries after 1 s, then 2 s.
    rig.socket.response.clear();
    rig.clock.now = 999;
    rig.run();
    assert(rig.client.state() == MqttState::waiting);
    rig.clock.now = 1000;
    rig.run();
    assert(rig.client.state() == MqttState::handshaking);
    rig.receive(bytes({ 0x20, 0x02, 0x00, 0x05 }));
    assert(rig.client.retry_in_ms() == 2000);

    // Accepted: the pause starts again from 1 s.
    rig.socket.response.clear();
    rig.clock.now = 3000;
    rig.run();
    rig.receive(kConnAckOk);
    assert(rig.client.connected() && rig.client.refusal() == 0);
    rig.socket.response.clear();
    rig.socket.stay_open = false;
    rig.run();
    assert(rig.client.retry_in_ms() == 1000);
}

void test_unknown_host_and_silent_broker()
{
    Rig          rig;
    MqttSettings settings = basic_settings();
    settings.host         = "nowhere";
    Status status         = rig.client.start(settings);
    assert(status == Status::ok);
    rig.run();
    assert(rig.client.state() == MqttState::waiting);
    assert(rig.client.last_error() == Status::not_found);

    // A broker that never answers CONNECT.
    Rig quiet;
    status = quiet.client.start(basic_settings());
    assert(status == Status::ok);
    quiet.run();
    quiet.clock.now = MqttClient::kTimeoutMs;
    quiet.run();
    assert(quiet.client.state() == MqttState::waiting);
    assert(quiet.client.last_error() == Status::timeout);
}

void test_stop()
{
    Rig rig;
    rig.connect();
    Status status = rig.client.subscribe("a");
    assert(status == Status::ok);
    rig.run();
    rig.socket.sent.clear();
    rig.client.stop();
    assert(rig.socket.sent == bytes({ 0xE0, 0x00 }));
    assert(rig.client.state() == MqttState::idle);
    assert(rig.handler.connections == (std::vector<bool>{ true, false }));

    // The subscription is sent again after the next start.
    rig.socket.sent.clear();
    rig.socket.response.clear();
    status = rig.client.start(basic_settings());
    assert(status == Status::ok);
    rig.run();
    rig.socket.sent.clear();
    rig.receive(kConnAckOk);
    assert(rig.socket.sent == bytes({ 0x82, 0x06, 0x00, 0x02, 0x00, 0x01 }) + "a" + bytes({ 0x00 }));
}

/// Publishes from inside on_message, as an application answering a command.
class EchoHandler final : public IMqttHandler
{
public:
    MqttClient* client  = nullptr;
    int         answers = 0;

    void on_message(const char*, const std::uint8_t*, std::size_t, bool) override
    {
        if (client != nullptr && client->publish("echo", "1") == Status::ok)
            ++answers;
    }
    void on_connection(bool) override {}
};

void test_publish_from_handler()
{
    FakeDnsResolver dns;
    FakeTcpSocket   socket;
    FakeClock       clock;
    EchoHandler     handler;
    MqttClient      client(dns, socket, clock, handler);
    handler.client      = &client;
    dns.hosts["broker"] = { { 10, 0, 0, 1 } };
    socket.stay_open    = true;
    const Status status = client.start(basic_settings());
    assert(status == Status::ok);
    for (int round = 0; round < 4; ++round)
        client.update();
    socket.response += kConnAckOk + bytes({ 0x30, 0x04, 0x00, 0x01, 't', 'x' });
    for (int round = 0; round < 4; ++round)
        client.update();
    assert(handler.answers == 1);
    assert(socket.sent.size() >= 9);
    assert(socket.sent.substr(socket.sent.size() - 9) == bytes({ 0x30, 0x07, 0x00, 0x04 }) + "echo" + "1");
}

}  // namespace

int main()
{
    test_topics();
    test_connect();
    test_connect_with_user_and_will();
    test_settings_checked();
    test_subscriptions();
    test_receive();
    test_large_packet_skipped();
    test_publish();
    test_publish_qos1_again_after_reconnection();
    test_keep_alive();
    test_refused_and_retried();
    test_unknown_host_and_silent_broker();
    test_stop();
    test_publish_from_handler();
    std::printf("brick_mqtt_tests: all passed\n");
    return 0;
}
