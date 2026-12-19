// Tests of the Wi-Fi setup page and its parts: the HTTP server, form
// decoding, the captive DNS answer, the credential store and the portal
// itself, against the fakes in brick/mocks/NetworkFakes.h.
#include <cassert>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "brick/core/network/CaptiveDns.h"
#include "brick/core/network/HttpServer.h"
#include "brick/core/network/WifiCredentialStore.h"
#include "brick/core/network/WifiManager.h"
#include "brick/core/network/WifiSetupPortal.h"
#include "brick/interfaces/storage/IByteStorage.h"
#include "brick/mocks/Fakes.h"
#include "brick/mocks/NetworkFakes.h"

namespace
{

using brick::Status;
using brick::core::network::HttpMethod;
using brick::core::network::HttpRequest;
using brick::core::network::HttpResponse;
using brick::core::network::HttpServer;
using brick::core::network::WifiCredentialStore;
using brick::core::network::WifiManager;
using brick::core::network::WifiManagerConfig;
using brick::core::network::WifiManagerState;
using brick::interfaces::network::Ipv4Address;
using brick::interfaces::network::WifiAccessPointConfig;
using brick::interfaces::network::WifiCredentials;
using brick::mocks::FakeClock;
using brick::mocks::FakeTcpListener;
using brick::mocks::FakeTcpSocket;
using brick::mocks::FakeUdpSocket;
using brick::mocks::FakeWifiAccessPoint;
using brick::mocks::FakeWifiStation;
using brick::mocks::RecordingLogger;

bool starts_with(const std::string& text, const char* prefix)
{
    return text.compare(0, std::strlen(prefix), prefix) == 0;
}

bool contains(const std::string& text, const char* part)
{
    return text.find(part) != std::string::npos;
}

bool ends_with(const std::string& text, const char* suffix)
{
    const std::size_t length = std::strlen(suffix);
    return text.size() >= length && text.compare(text.size() - length, length, suffix) == 0;
}

void test_http_form_value()
{
    using brick::core::network::http_form_value;
    char value[16];
    assert(http_form_value("ssid=My+Net&password=a%26b%3D", "password", value, sizeof(value)));
    assert(std::strcmp(value, "a&b=") == 0);
    assert(http_form_value("ssid=My+Net&password=a%26b%3D", "ssid", value, sizeof(value)));
    assert(std::strcmp(value, "My Net") == 0);
    assert(http_form_value("ssid=&other=x", "ssid", value, sizeof(value)) && value[0] == '\0');
    assert(!http_form_value("assid=x", "ssid", value, sizeof(value)));
    assert(!http_form_value("ssid=0123456789abcdefXYZ", "ssid", value, sizeof(value)) && value[0] == '\0');
    assert(http_form_value("a=%zz%4", "a", value, sizeof(value)) && std::strcmp(value, "%zz%4") == 0);
}

void test_http_response()
{
    char         buffer[64];
    HttpResponse response(buffer, sizeof(buffer));
    response.start(200, "text/plain");
    assert(starts_with(response.data(), "HTTP/1.1 200 OK\r\nContent-Type: text/plain\r\n"));
    char         small[12];
    HttpResponse cut(small, sizeof(small));
    cut.escaped("<a href=\"x\">").number(-42);
    assert(cut.truncated() && std::strcmp(cut.data(), "&lt;a href=") == 0);
    HttpResponse digits(small, sizeof(small));
    digits.number(-1205).text(" ").number(0);
    assert(std::strcmp(digits.data(), "-1205 0") == 0);

    // Headers after start(), the blank line before the body.
    char         page[160];
    HttpResponse zipped(page, sizeof(page));
    zipped.start(200, "text/html").header("Content-Encoding", "gzip").text("<p>");
    assert(contains(zipped.data(), "Connection: close\r\nContent-Encoding: gzip\r\n\r\n<p>"));
    zipped.header("X-Late", "1");  // after the body: not written
    assert(zipped.truncated() && !contains(zipped.data(), "X-Late"));

    // Only headers: end() closes them.
    HttpResponse empty(page, sizeof(page));
    empty.start(204, "text/plain").header("X-A", "b");
    assert(!contains(empty.data(), "\r\n\r\n"));
    empty.end();
    empty.end();
    assert(ends_with(empty.data(), "X-A: b\r\n\r\n"));

    // Attached bytes end the body.
    static const std::uint8_t kBytes[] = { 1, 0, 2 };
    HttpResponse              attached(page, sizeof(page));
    attached.start(200, "application/octet-stream").attach(kBytes, sizeof(kBytes));
    assert(ends_with(attached.data(), "\r\n\r\n") && attached.attached() == kBytes && attached.attached_size() == 3);
    attached.text("more");
    assert(attached.truncated() && !contains(attached.data(), "more"));
}

/// Handler that records the request and answers with its path.
class EchoHandler final : public brick::core::network::IHttpHandler
{
public:
    HttpMethod  method = HttpMethod::other;
    std::string path, query, host, body;
    int         calls = 0;

    void handle(const HttpRequest& request, HttpResponse& response) override
    {
        ++calls;
        method = request.method;
        path   = request.path;
        query  = request.query;
        host   = request.host;
        body.assign(request.body, request.body_size);
        response.start(200, "text/plain").text("path=").text(request.path);
    }
};

struct ServerRig
{
    FakeClock       clock;
    RecordingLogger logger;
    FakeTcpListener listener;
    EchoHandler     handler;
    char            request[256]{};
    char            response[256]{};
    HttpServer      server{ listener, clock, logger, handler, request, sizeof(request), response, sizeof(response) };

    void serve(FakeTcpSocket& client, int updates = 40)
    {
        listener.incoming.push_back(&client);
        for (int index = 0; index < updates; ++index)
        {
            clock.now += 1;
            server.update();
        }
    }
};

void test_http_server_answers_get_and_post()
{
    ServerRig rig;
    assert(rig.server.start(8080) == Status::ok && rig.listener.port == 8080);

    FakeTcpSocket get;
    get.response   = "GET /scan?x=1 HTTP/1.1\r\nHost: 192.168.4.1:80\r\nAccept: */*\r\n\r\n";
    get.chunk_size = 7;
    get.stay_open  = true;
    get.send_limit = 10;  // the answer goes out over several update() calls
    rig.serve(get);
    assert(rig.handler.calls == 1 && rig.handler.method == HttpMethod::get);
    assert(rig.handler.path == "/scan" && rig.handler.query == "x=1" && rig.handler.host == "192.168.4.1");
    assert(starts_with(get.sent, "HTTP/1.1 200 OK\r\n") && contains(get.sent, "\r\n\r\npath=/scan"));
    assert(get.closes == 1 && !rig.server.busy());

    FakeTcpSocket post;
    post.response   = "POST /connect HTTP/1.1\r\ncontent-length: 21\r\n\r\nssid=home&password=x";
    post.chunk_size = 5;
    post.stay_open  = true;
    rig.serve(post);
    // One byte short: the server waits for the rest, then gives up.
    assert(rig.handler.calls == 1 && post.sent.empty());
    rig.clock.now += HttpServer::kRequestTimeoutMs;
    rig.server.update();
    rig.server.update();
    assert(starts_with(post.sent, "HTTP/1.1 408 ") && post.closes == 1);

    FakeTcpSocket full;
    full.response  = "POST /connect HTTP/1.1\r\nContent-Length: 20\r\n\r\nssid=home&password=x";
    full.stay_open = true;
    rig.serve(full);
    assert(rig.handler.calls == 2 && rig.handler.method == HttpMethod::post);
    assert(rig.handler.body == "ssid=home&password=x" && rig.server.served() == 2);
}

/// Answers with a page of bytes kept elsewhere, larger than the server's
/// response buffer and with zero bytes in it.
class AttachHandler final : public brick::core::network::IHttpHandler
{
public:
    std::uint8_t page[700]{};

    AttachHandler()
    {
        for (std::size_t index = 0; index < sizeof(page); ++index)
            page[index] = static_cast<std::uint8_t>(index % 7);
    }

    void handle(const HttpRequest&, HttpResponse& response) override
    {
        response.start(200, "text/html").header("Content-Encoding", "gzip").attach(page, sizeof(page));
    }
};

void test_http_server_sends_attached_bodies()
{
    FakeClock       clock;
    RecordingLogger logger;
    FakeTcpListener listener;
    AttachHandler   handler;
    char            request[256]{};
    char            response[128]{};
    HttpServer      server{ listener, clock, logger, handler, request, sizeof(request), response, sizeof(response) };
    assert(server.start(80) == Status::ok);

    FakeTcpSocket client;
    client.response   = "GET / HTTP/1.1\r\n\r\n";
    client.stay_open  = true;
    client.send_limit = 50;  // the headers and the page over many update() calls
    listener.incoming.push_back(&client);
    for (int index = 0; index < 60; ++index)
    {
        clock.now += 1;
        server.update();
    }
    const std::size_t body = client.sent.find("\r\n\r\n") + 4;
    assert(starts_with(client.sent, "HTTP/1.1 200 OK\r\n") && contains(client.sent, "Content-Encoding: gzip\r\n"));
    assert(client.sent.size() - body == sizeof(handler.page));
    assert(std::memcmp(client.sent.data() + body, handler.page, sizeof(handler.page)) == 0);
    assert(client.closes == 1 && !server.busy() && server.served() == 1);
}

/// Answers with a binary header in the buffer and rows from a source, as a
/// screenshot does; counts the source's calls and how it ended.
class StreamHandler final : public brick::core::network::IHttpHandler, public brick::core::network::IHttpBodySource
{
public:
    std::uint8_t row[100]{};
    int          rows      = 9;  ///< pieces to give
    int          given     = 0;
    int          idle      = 0;  ///< no_data answers before each piece
    int          waited    = 0;
    int          finishes  = 0;
    Status       outcome   = Status::error;
    Status       fail_with = Status::ok;  ///< returned instead of the 5th piece

    StreamHandler()
    {
        for (std::size_t index = 0; index < sizeof(row); ++index)
            row[index] = static_cast<std::uint8_t>(index * 3);
    }

    void handle(const HttpRequest&, HttpResponse& response) override
    {
        const std::uint8_t head[4] = { 'B', 0, 'M', 0 };
        response.start(200, "image/bmp").bytes(head, sizeof(head)).stream(*this);
        response.text("more");  // nothing goes after the source
        assert(response.truncated());
    }

    Status next(const std::uint8_t*& data, std::size_t& size) override
    {
        if (waited < idle)
        {
            ++waited;
            return Status::no_data;
        }
        waited = 0;
        if (given == 4 && fail_with != Status::ok)
            return fail_with;
        size = 0;
        if (given == rows)
            return Status::ok;
        ++given;
        data = row;
        size = sizeof(row);
        return Status::ok;
    }

    void finish(Status ending) override
    {
        ++finishes;
        outcome = ending;
    }
};

struct StreamRig
{
    FakeClock       clock;
    RecordingLogger logger;
    FakeTcpListener listener;
    StreamHandler   handler;
    char            request[256]{};
    char            response[128]{};
    HttpServer      server{ listener, clock, logger, handler, request, sizeof(request), response, sizeof(response) };

    void serve(FakeTcpSocket& client, int updates)
    {
        client.response  = "GET /shot HTTP/1.1\r\n\r\n";
        client.stay_open = true;
        listener.incoming.push_back(&client);
        for (int index = 0; index < updates; ++index)
        {
            clock.now += 1;
            server.update();
        }
    }
};

void test_http_server_streams_bodies_from_a_source()
{
    // Pieces larger than one send, a source that is not always ready.
    StreamRig rig;
    assert(rig.server.start(80) == Status::ok);
    rig.handler.idle = 1;
    FakeTcpSocket client;
    client.send_limit = 64;
    rig.serve(client, 200);
    const std::size_t body = client.sent.find("\r\n\r\n") + 4;
    assert(starts_with(client.sent, "HTTP/1.1 200 OK\r\nContent-Type: image/bmp\r\n"));
    assert(client.sent.size() - body == 4 + 9 * sizeof(rig.handler.row));
    assert(std::memcmp(client.sent.data() + body, "B\0M\0", 4) == 0);
    for (int index = 0; index < 9; ++index)
        assert(std::memcmp(client.sent.data() + body + 4 + index * sizeof(rig.handler.row), rig.handler.row,
                           sizeof(rig.handler.row))
               == 0);
    assert(rig.handler.finishes == 1 && rig.handler.outcome == Status::ok);
    assert(client.closes == 1 && !rig.server.busy() && rig.server.served() == 1);

    // A source that fails part way: the connection closes, the source hears it.
    StreamRig failing;
    assert(failing.server.start(80) == Status::ok);
    failing.handler.fail_with = Status::error;
    FakeTcpSocket cut;
    failing.serve(cut, 50);
    assert(failing.handler.finishes == 1 && failing.handler.outcome == Status::error);
    assert(cut.closes == 1 && !failing.server.busy());

    // A client that takes nothing more: dropped after the timeout.
    StreamRig stalled;
    assert(stalled.server.start(80) == Status::ok);
    FakeTcpSocket slow;
    slow.send_limit = 0;
    stalled.serve(slow, 20);
    assert(stalled.handler.finishes == 0 && stalled.server.busy());
    stalled.clock.now += HttpServer::kRequestTimeoutMs;
    stalled.server.update();
    assert(stalled.handler.finishes == 1 && stalled.handler.outcome == Status::timeout && slow.closes == 1);

    // A source that never has anything: the same.
    StreamRig idle;
    assert(idle.server.start(80) == Status::ok);
    idle.handler.idle = 1000000;
    FakeTcpSocket waiting;
    idle.serve(waiting, 20);
    idle.clock.now += HttpServer::kRequestTimeoutMs;
    idle.server.update();
    assert(idle.handler.finishes == 1 && idle.handler.outcome == Status::timeout);

    // A server stopped in the middle tells the source.
    StreamRig stopped;
    assert(stopped.server.start(80) == Status::ok);
    FakeTcpSocket halted;
    halted.send_limit = 0;
    stopped.serve(halted, 5);
    stopped.server.stop();
    assert(stopped.handler.finishes == 1 && stopped.handler.outcome == Status::not_ready && halted.closes == 1);

    // The client goes away: the source hears not_ready.
    StreamRig gone;
    assert(gone.server.start(80) == Status::ok);
    FakeTcpSocket leaving;
    leaving.send_limit = 0;
    gone.serve(leaving, 5);
    leaving.close();
    gone.server.update();
    assert(gone.handler.finishes == 1 && gone.handler.outcome == Status::not_ready);
}

void test_http_server_rejects_large_requests()
{
    ServerRig     rig;
    FakeTcpSocket body;
    body.response  = "POST / HTTP/1.1\r\nContent-Length: 999\r\n\r\nx";
    body.stay_open = true;
    assert(rig.server.start(80) == Status::ok);
    rig.serve(body);
    assert(starts_with(body.sent, "HTTP/1.1 413 ") && rig.handler.calls == 0);

    FakeTcpSocket headers;
    headers.response   = "GET / HTTP/1.1\r\nCookie: " + std::string(400, 'c');
    headers.chunk_size = 64;
    headers.stay_open  = true;
    rig.serve(headers);
    assert(starts_with(headers.sent, "HTTP/1.1 431 ") && rig.handler.calls == 0);

    // A client that closes early is dropped without an answer.
    FakeTcpSocket gone;
    gone.response = "GET / HTTP/1.1\r\n";
    rig.serve(gone);
    assert(gone.sent.empty() && gone.closes == 1 && !rig.server.busy());
}

std::vector<std::uint8_t> dns_query(const char* name, std::uint16_t type, bool edns)
{
    std::vector<std::uint8_t> query = { 0x12, 0x34, 0x01, 0x00, 0, 1,
                                        0,    0,    0,    0,    0, static_cast<std::uint8_t>(edns ? 1 : 0) };
    for (const char* label = name; *label != '\0';)
    {
        const char*       dot    = std::strchr(label, '.');
        const std::size_t length = dot == nullptr ? std::strlen(label) : static_cast<std::size_t>(dot - label);
        query.push_back(static_cast<std::uint8_t>(length));
        query.insert(query.end(), label, label + length);
        label += length + (dot == nullptr ? 0 : 1);
    }
    query.insert(query.end(), { 0, 0, static_cast<std::uint8_t>(type), 0, 1 });
    if (edns)
        query.insert(query.end(), { 0, 0, 41, 0x10, 0, 0, 0, 0, 0, 0, 0 });
    return query;
}

/// Handler that takes large bodies through a sink, a few bytes at a time.
class UploadHandler final : public brick::core::network::IHttpHandler, public brick::core::network::IHttpBodySink
{
public:
    std::string body, path, content_type;
    std::size_t announced  = 0;
    std::size_t per_take   = 7;
    int         idle_takes = 0;  ///< takes that keep nothing before each one that keeps
    std::size_t fail_after = static_cast<std::size_t>(-1);
    Status      outcome    = Status::busy;
    int         finishes   = 0;
    int         idle_left  = 0;
    bool        want_body  = true;

    void handle(const HttpRequest&, HttpResponse& response) override
    {
        response.start(200, "text/plain").text("small");
    }

    brick::core::network::IHttpBodySink* body_sink(const HttpRequest& request) override
    {
        path         = request.path;
        content_type = request.content_type;
        announced    = request.body_size;
        assert(request.body[0] == '\0');
        return want_body ? this : nullptr;
    }

    Status take(const std::uint8_t* data, std::size_t size, std::size_t& taken) override
    {
        taken = 0;
        if (body.size() >= fail_after)
            return Status::invalid_argument;
        if (idle_left > 0)
        {
            --idle_left;
            return Status::ok;
        }
        idle_left = idle_takes;
        taken     = size < per_take ? size : per_take;
        body.append(reinterpret_cast<const char*>(data), taken);
        return Status::ok;
    }

    void finish(Status result, HttpResponse& response) override
    {
        outcome = result;
        ++finishes;
        if (result == Status::invalid_argument)
            response.start(415, "text/plain").text("not this");
        else if (is_ok(result))
            response.start(200, "text/plain").text("took ").number(static_cast<long>(body.size()));
    }
};

struct UploadRig
{
    FakeClock       clock;
    RecordingLogger logger;
    FakeTcpListener listener;
    UploadHandler   handler;
    char            request[256]{};
    char            response[256]{};
    HttpServer      server{ listener, clock, logger, handler, request, sizeof(request), response, sizeof(response) };

    void serve(FakeTcpSocket& client, int updates)
    {
        listener.incoming.push_back(&client);
        for (int index = 0; index < updates; ++index)
        {
            clock.now += 1;
            server.update();
        }
    }
};

std::string upload_request(const std::string& body, const char* content_length = nullptr)
{
    return "POST /firmware HTTP/1.1\r\nHost: 10.0.0.2\r\nContent-Type: application/octet-stream\r\n"
           "Content-Length: "
           + (content_length != nullptr ? std::string(content_length) : std::to_string(body.size())) + "\r\n\r\n"
           + body;
}

void test_http_server_streams_large_bodies()
{
    std::string body(3001, '\0');
    for (std::size_t index = 0; index < body.size(); ++index)
        body[index] = static_cast<char>(index * 7 + index / 251);

    UploadRig rig;
    assert(rig.server.start(80) == Status::ok);
    FakeTcpSocket client;
    client.response        = upload_request(body);
    client.chunk_size      = 50;
    client.stay_open       = true;
    rig.handler.idle_takes = 2;  // the sink keeps up only every third call
    rig.serve(client, 3000);
    assert(rig.handler.path == "/firmware" && rig.handler.content_type == "application/octet-stream");
    assert(rig.handler.announced == body.size() && rig.handler.body == body);
    assert(rig.handler.finishes == 1 && rig.handler.outcome == Status::ok);
    assert(starts_with(client.sent, "HTTP/1.1 200 ") && contains(client.sent, "took 3001"));
    assert(client.closes == 1 && !rig.server.busy() && rig.server.served() == 1);

    // A handler without a sink still refuses such a body.
    rig.handler.want_body = false;
    FakeTcpSocket refused;
    refused.response  = upload_request(body);
    refused.stay_open = true;
    rig.serve(refused, 50);
    assert(starts_with(refused.sent, "HTTP/1.1 413 ") && rig.handler.finishes == 1);
}

void test_http_server_body_sink_endings()
{
    const std::string body(2000, 'x');

    // The sink refuses part way: its own answer goes out.
    UploadRig rig;
    assert(rig.server.start(80) == Status::ok);
    rig.handler.per_take   = 300;
    rig.handler.fail_after = 900;
    FakeTcpSocket refused;
    refused.response  = upload_request(body);
    refused.stay_open = true;
    rig.serve(refused, 200);
    assert(rig.handler.outcome == Status::invalid_argument && starts_with(refused.sent, "HTTP/1.1 415 "));
    assert(refused.closes == 1 && !rig.server.busy());

    // The client goes away before the end: the sink hears it, nobody is answered.
    UploadRig gone;
    assert(gone.server.start(80) == Status::ok);
    FakeTcpSocket leaving;
    leaving.response = upload_request(body.substr(0, 500), "2000");
    gone.serve(leaving, 400);
    assert(gone.handler.outcome == Status::not_ready && gone.handler.finishes == 1);
    assert(leaving.sent.empty() && leaving.closes == 1 && !gone.server.busy());

    // A sink that stops taking: after the timeout the client gets 408.
    UploadRig stuck;
    assert(stuck.server.start(80) == Status::ok);
    stuck.handler.fail_after = static_cast<std::size_t>(-1);
    stuck.handler.idle_takes = 1000000;
    FakeTcpSocket waiting;
    waiting.response  = upload_request(body);
    waiting.stay_open = true;
    stuck.serve(waiting, 20);
    assert(stuck.handler.finishes == 0 && stuck.server.busy());
    stuck.clock.now += HttpServer::kRequestTimeoutMs;
    stuck.server.update();
    stuck.server.update();
    assert(stuck.handler.outcome == Status::timeout && starts_with(waiting.sent, "HTTP/1.1 408 "));

    // A server stopped in the middle tells the sink.
    UploadRig stopped;
    assert(stopped.server.start(80) == Status::ok);
    stopped.handler.idle_takes = 1000000;
    FakeTcpSocket cut;
    cut.response  = upload_request(body);
    cut.stay_open = true;
    stopped.serve(cut, 10);
    stopped.server.stop();
    assert(stopped.handler.outcome == Status::not_ready && cut.closes == 1);
}

void test_captive_dns_answer()
{
    using brick::core::network::captive_dns_answer;
    const Ipv4Address device{ { 192, 168, 4, 1 } };

    std::vector<std::uint8_t> message = dns_query("connectivitycheck.gstatic.com", 1, true);
    const std::size_t         asked   = message.size();
    message.resize(512);
    const std::size_t size = captive_dns_answer(message.data(), asked, message.size(), device);
    assert(size == asked - 11 + 16);  // the EDNS record dropped, one answer added
    assert(message[0] == 0x12 && message[1] == 0x34);
    assert(message[2] == 0x85 && message[3] == 0x80);  // response, authoritative, recursion desired + available
    assert(message[7] == 1 && message[11] == 0);
    assert(message[size - 4] == 192 && message[size - 3] == 168 && message[size - 2] == 4 && message[size - 1] == 1);

    message                = dns_query("example.com", 28, false);  // AAAA: no address to give
    const std::size_t aaaa = message.size();
    message.resize(512);
    assert(captive_dns_answer(message.data(), aaaa, message.size(), device) == aaaa && message[7] == 0);

    std::uint8_t answer_flag[12] = { 0, 0, 0x80, 0, 0, 1 };  // a response, not a query
    assert(captive_dns_answer(answer_flag, sizeof(answer_flag), sizeof(answer_flag), device) == 0);
    std::vector<std::uint8_t> cut = dns_query("example.com", 1, false);
    assert(captive_dns_answer(cut.data(), cut.size() - 3, cut.size(), device) == 0);

    FakeUdpSocket                    socket;
    RecordingLogger                  logger;
    brick::core::network::CaptiveDns dns(socket, logger);
    assert(dns.start(device) == Status::ok && socket.port == 53);
    const brick::interfaces::network::Endpoint phone{ { { 192, 168, 4, 2 } }, 5353 };
    socket.incoming.emplace_back(phone, dns_query("example.com", 1, false));
    dns.update();
    assert(dns.answered() == 1 && socket.sent.size() == 1 && socket.sent[0].first.port == 5353);
    dns.stop();
    assert(!socket.opened);
}

/// IByteStorage in a vector, blank (0xFF) at start.
class MemoryStorage final : public brick::interfaces::storage::IByteStorage
{
public:
    std::vector<std::uint8_t> bytes  = std::vector<std::uint8_t>(256, 0xFF);
    int                       writes = 0;

    Status read(std::uint32_t address, void* data, std::size_t size) override
    {
        if (address + size > bytes.size())
            return Status::invalid_argument;
        std::memcpy(data, bytes.data() + address, size);
        return Status::ok;
    }
    Status write(std::uint32_t address, const void* data, std::size_t size) override
    {
        if (address + size > bytes.size())
            return Status::invalid_argument;
        std::memcpy(bytes.data() + address, data, size);
        ++writes;
        return Status::ok;
    }
};

void test_wifi_credential_store()
{
    MemoryStorage       storage;
    WifiCredentialStore store(storage, 16);
    assert(store.load() == Status::not_found && !store.stored() && store.network() == nullptr);
    assert(store.save({ "home", "short" }) == Status::invalid_argument && storage.writes == 0);
    assert(store.save({ "home", "password1" }) == Status::ok);
    assert(std::strcmp(store.network()->ssid, "home") == 0);

    WifiCredentialStore again(storage, 16);
    assert(again.load() == Status::ok && std::strcmp(again.network()->password, "password1") == 0);
    assert(!again.network()->hidden);
    assert(again.forget() == Status::ok && again.stored() && again.network() == nullptr);
    WifiCredentialStore forgotten(storage, 16);
    assert(forgotten.load() == Status::ok && forgotten.stored() && forgotten.network() == nullptr);

    assert(forgotten.save({ "lab", "", true }) == Status::ok);
    storage.bytes[16 + 6] ^= 0x01;  // a damaged record is not used
    WifiCredentialStore damaged(storage, 16);
    assert(damaged.load() == Status::not_found && damaged.network() == nullptr);
}

std::vector<std::string> ssids_of(const WifiCredentialStore& store)
{
    std::vector<std::string> ssids;
    for (std::size_t index = 0; index < store.count(); ++index)
        ssids.emplace_back(store.networks()[index].ssid);
    return ssids;
}

void test_wifi_credential_store_keeps_several()
{
    using List = std::vector<std::string>;
    MemoryStorage storage;
    storage.bytes.resize(1024, 0xFF);
    // A network saved by a one-place store (earlier versions) is read.
    WifiCredentialStore single(storage, 32);
    assert(single.save({ "old", "password0" }) == Status::ok);
    WifiCredentialStore store(storage, 32, 3);
    assert(store.capacity() == 3 && WifiCredentialStore::footprint(3) == 3 * WifiCredentialStore::kRecordBytes);
    assert(store.load() == Status::ok && ssids_of(store) == List{ "old" });

    assert(store.save({ "home", "password1" }) == Status::ok);
    assert(store.save({ "office", "password2" }) == Status::ok);
    assert(ssids_of(store) == (List{ "office", "home", "old" }));
    // Chosen again: first, with its new password; nothing is lost.
    assert(store.save({ "home", "password9" }) == Status::ok);
    assert(ssids_of(store) == (List{ "home", "office", "old" }));
    assert(std::strcmp(store.network()->password, "password9") == 0);
    // A fourth: the one chosen longest ago goes.
    assert(store.save({ "lab", "", true }) == Status::ok);
    assert(ssids_of(store) == (List{ "lab", "home", "office" }));
    assert(store.networks()[0].hidden && !store.networks()[1].hidden);

    WifiCredentialStore again(storage, 32, 3);
    assert(again.load() == Status::ok && ssids_of(again) == (List{ "lab", "home", "office" }));
    assert(again.networks()[0].hidden && std::strcmp(again.networks()[1].password, "password9") == 0);

    assert(again.forget("cafe") == Status::not_found);
    assert(again.forget("home") == Status::ok && ssids_of(again) == (List{ "lab", "office" }));
    WifiCredentialStore shorter(storage, 32, 3);
    assert(shorter.load() == Status::ok && ssids_of(shorter) == (List{ "lab", "office" }));
    // A damaged later record ends the list.
    storage.bytes[32 + WifiCredentialStore::kRecordBytes + 8] ^= 0x01;
    WifiCredentialStore damaged(storage, 32, 3);
    assert(damaged.load() == Status::ok && ssids_of(damaged) == List{ "lab" });

    assert(shorter.forget("lab") == Status::ok && shorter.forget("office") == Status::ok);
    assert(shorter.stored() && shorter.count() == 0 && shorter.network() == nullptr);
    WifiCredentialStore none(storage, 32, 3);
    assert(none.load() == Status::ok && none.stored() && none.count() == 0);
    // More places than it keeps: cut to kMaxNetworks.
    WifiCredentialStore large(storage, 0, 99);
    assert(large.capacity() == WifiCredentialStore::kMaxNetworks);
}

struct PortalRig
{
    FakeClock                             clock;
    RecordingLogger                       logger;
    FakeWifiStation                       station;
    FakeWifiAccessPoint                   hotspot;
    FakeTcpListener                       listener;
    FakeUdpSocket                         dns_socket;
    MemoryStorage                         storage;
    WifiCredentialStore                   store{ storage };
    WifiManager                           manager{ station, clock, logger, &hotspot };
    brick::core::network::WifiSetupPortal portal{
        manager, store, station, hotspot, listener, &dns_socket, clock, logger
    };
    const WifiAccessPointConfig setup{ "BRICK-SETUP", "brick-setup" };
    std::vector<FakeTcpSocket*> clients;

    void update(int times = 1)
    {
        for (int index = 0; index < times; ++index)
        {
            clock.now += 10;
            manager.update();
            portal.update();
        }
    }

    std::string request(const std::string& text)
    {
        auto* client      = new FakeTcpSocket;
        client->response  = text;
        client->stay_open = true;
        clients.push_back(client);
        listener.incoming.push_back(client);
        update(5);
        return client->sent;
    }

    ~PortalRig()
    {
        for (FakeTcpSocket* client : clients)
            delete client;
    }
};

void test_wifi_setup_portal()
{
    PortalRig rig;
    rig.station.visible = { FakeWifiStation::network("home", -50), FakeWifiStation::network("cafe <&>", -70) };
    WifiManagerConfig config;
    config.fallback_access_point = &rig.setup;
    assert(rig.manager.start(config) == Status::ok);
    assert(rig.portal.start() == Status::ok && rig.listener.port == 80);
    rig.update(3);
    assert(rig.manager.access_point_active() && rig.dns_socket.opened);  // the DNS follows the hotspot

    // A phone's connectivity check lands on the setup page.
    std::string answer = rig.request("GET /generate_204 HTTP/1.1\r\nHost: connectivitycheck.gstatic.com\r\n\r\n");
    assert(starts_with(answer, "HTTP/1.1 302 Found\r\nLocation: http://192.168.4.1/\r\n"));

    answer = rig.request("GET / HTTP/1.1\r\nHost: 192.168.4.1\r\n\r\n");
    assert(starts_with(answer, "HTTP/1.1 200 OK") && contains(answer, "No network set up yet"));
    assert(contains(answer, "<option value=\"home\">home (-50 dBm)</option>"));
    assert(contains(answer, "cafe &lt;&amp;&gt;") && !contains(answer, "/forget"));

    answer = rig.request("POST /connect HTTP/1.1\r\nHost: 192.168.4.1\r\nContent-Length: 21\r\n\r\n"
                         "ssid=home&password=x1");
    assert(contains(answer, "Not saved") && !rig.store.stored());

    const char form[] = "ssid=home&other=&password=password1";
    answer = rig.request(std::string("POST /connect HTTP/1.1\r\nContent-Length: ") + std::to_string(sizeof(form) - 1)
                         + "\r\n\r\n" + form);
    assert(contains(answer, "Joining <b>home</b>") && rig.store.network() != nullptr);
    rig.update(3);
    assert(rig.manager.known_network_count() == 1 && rig.station.joined_ssids.back() == "home");
    rig.station.join();
    rig.update(3);
    assert(rig.manager.state() == WifiManagerState::connected && !rig.manager.access_point_active());
    assert(!rig.dns_socket.opened);  // the hotspot closed, so did the DNS

    answer = rig.request("GET / HTTP/1.1\r\nHost: 192.168.1.20\r\n\r\n");
    assert(contains(answer, "Connected to <b>home</b>") && contains(answer, "action=\"/forget\""));

    answer = rig.request("POST /forget HTTP/1.1\r\nHost: 192.168.1.20\r\nContent-Length: 0\r\n\r\n");
    assert(contains(answer, "Network forgotten"));
    rig.update(3);
    assert(rig.manager.known_network_count() == 0 && rig.manager.access_point_active());
    assert(rig.station.disconnects > 0 && rig.store.stored() && rig.store.network() == nullptr);

    // A hidden network is typed in.
    const char hidden[] = "ssid=home&other=lab&password=";
    answer = rig.request(std::string("POST /connect HTTP/1.1\r\nContent-Length: ") + std::to_string(sizeof(hidden) - 1)
                         + "\r\n\r\n" + hidden);
    assert(contains(answer, "Joining <b>lab</b>") && rig.store.network()->hidden);
    rig.update(3);
    assert(rig.manager.known_network_count() == 1);

    // A button held down forgets it without the page.
    assert(rig.portal.forget_network() == Status::ok);
    assert(rig.manager.known_network_count() == 0 && rig.store.stored() && rig.store.network() == nullptr);
    rig.portal.stop();
    assert(!rig.listener.listening && !rig.dns_socket.opened);
}

/// What another server does with the requests the portal serves.
std::string ask(brick::core::network::WifiSetupPortal& portal, brick::core::network::HttpMethod method,
                const char* path, const char* host, const char* body = "")
{
    static char                       buffer[4096];
    brick::core::network::HttpRequest request;
    request.method    = method;
    request.path      = path;
    request.host      = host;
    request.body      = body;
    request.body_size = std::strlen(body);
    brick::core::network::HttpResponse response(buffer, sizeof(buffer));
    if (!portal.serves(request))
        return "(not served)";
    portal.handle(request, response);
    response.end();
    return std::string(buffer, response.size());
}

void test_wifi_setup_portal_beside_another_server()
{
    using brick::core::network::HttpMethod;
    PortalRig rig;
    rig.storage.bytes.resize(1024, 0xFF);
    WifiCredentialStore                   store(rig.storage, 0, 3);
    brick::core::network::WifiSetupPortal portal{ rig.manager,  store,   rig.station, rig.hotspot,
                                                  rig.listener, nullptr, rig.clock,   rig.logger };
    rig.station.visible = { FakeWifiStation::network("home", -50), FakeWifiStation::network("office", -60) };
    const auto step     = [&](int times)
    {
        for (int index = 0; index < times; ++index)
        {
            rig.update(1);
            portal.update();
        }
    };
    WifiManagerConfig config;
    config.fallback_access_point = &rig.setup;
    assert(rig.manager.start(config) == Status::ok);
    assert(portal.start({ "Panel", 0, "wifi" }) == Status::invalid_argument);
    assert(portal.start({ "Panel", 0, "/wifi/" }) == Status::ok && portal.running() && !rig.listener.listening);
    step(3);
    assert(rig.manager.access_point_active());

    // On the hotspot: everything; elsewhere only its own pages.
    std::string answer = ask(portal, HttpMethod::get, "/", "192.168.4.1");
    assert(starts_with(answer, "HTTP/1.1 302 Found\r\nLocation: http://192.168.4.1/wifi/\r\n"));
    answer = ask(portal, HttpMethod::get, "/generate_204", "connectivitycheck.gstatic.com");
    assert(contains(answer, "Location: http://192.168.4.1/wifi/"));
    assert(ask(portal, HttpMethod::get, "/", "192.168.1.20") == "(not served)");
    assert(ask(portal, HttpMethod::get, "/", "localhost") == "(not served)");
    assert(ask(portal, HttpMethod::get, "/api/tiles", "192.168.1.20") == "(not served)");
    answer = ask(portal, HttpMethod::get, "/wifi", "192.168.1.20");
    assert(contains(answer, "action=\"/wifi/connect\"") && contains(answer, "href=\"/wifi/scan\""));

    // Two networks chosen: both kept and known to the manager, after the answer.
    answer = ask(portal, HttpMethod::post, "/wifi/connect", "192.168.4.1", "ssid=office&password=password2");
    assert(contains(answer, "Joining <b>office</b>"));
    step(1);
    assert(rig.manager.known_network_count() == 0);  // not yet: the answer goes out first
    rig.clock.now += 500;
    step(1);
    assert(rig.manager.known_network_count() == 1);
    answer = ask(portal, HttpMethod::post, "/wifi/connect", "192.168.4.1", "ssid=home&password=password1");
    rig.clock.now += 500;
    step(3);
    assert(rig.manager.known_network_count() == 2 && store.count() == 2);
    rig.station.join();
    step(3);
    assert(rig.manager.state() == WifiManagerState::connected && !rig.manager.access_point_active());
    // The hotspot closed: a name is no longer the portal's.
    assert(ask(portal, HttpMethod::get, "/", "connectivitycheck.gstatic.com") == "(not served)");

    answer = ask(portal, HttpMethod::get, "/wifi/", "192.168.1.20");
    assert(contains(answer, "Networks the device remembers"));
    assert(contains(answer, "value=\"home\"><button>Forget home") && contains(answer, "Forget office"));
    answer = ask(portal, HttpMethod::post, "/wifi/forget", "192.168.1.20", "ssid=office");
    assert(contains(answer, "joins another network it remembers"));
    rig.clock.now += 500;
    step(3);
    assert(store.count() == 1 && rig.manager.known_network_count() == 1);
    assert(std::strcmp(store.network()->ssid, "home") == 0);
    answer = ask(portal, HttpMethod::post, "/wifi/forget", "192.168.1.20", "ssid=home");
    assert(contains(answer, "opens its hotspot again"));
    rig.clock.now += 500;
    step(3);
    assert(store.count() == 0 && rig.manager.access_point_active());
}

}  // namespace

int main()
{
    test_http_form_value();
    test_http_response();
    test_http_server_answers_get_and_post();
    test_http_server_sends_attached_bodies();
    test_http_server_streams_bodies_from_a_source();
    test_http_server_rejects_large_requests();
    test_http_server_streams_large_bodies();
    test_http_server_body_sink_endings();
    test_captive_dns_answer();
    test_wifi_credential_store();
    test_wifi_credential_store_keeps_several();
    test_wifi_setup_portal();
    test_wifi_setup_portal_beside_another_server();
    std::puts("brick_setup_portal_tests: all passed");
    return 0;
}
