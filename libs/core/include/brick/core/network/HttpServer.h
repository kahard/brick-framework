#pragma once

#include <cstddef>
#include <cstdint>

#include "brick/Status.h"
#include "brick/core/time/Timer.h"
#include "brick/interfaces/logging/ILogger.h"
#include "brick/interfaces/network/ITcpListener.h"
#include "brick/interfaces/network/ITcpSocket.h"
#include "brick/interfaces/time/ITimeProvider.h"

namespace brick::core::network
{

enum class HttpMethod : std::uint8_t
{
    get,
    post,
    other,
};

/// A request as HttpServer read it. The strings point into the server's
/// request buffer and are valid only during IHttpHandler::handle().
struct HttpRequest
{
    HttpMethod  method       = HttpMethod::other;
    const char* path         = "";  ///< without the query, e.g. "/connect"
    const char* query        = "";  ///< after '?', still URL-encoded; "" without one
    const char* host         = "";  ///< the Host header without its port; "" without one
    const char* content_type = "";  ///< the Content-Type header; "" without one
    /// NUL-terminated, e.g. a URL-encoded form; "" for a body taken by an
    /// IHttpBodySink, whose size body_size still is.
    const char* body      = "";
    std::size_t body_size = 0;
};

class IHttpBodySource;

/// A response written into a fixed buffer: the status line and headers
/// first, then the body. The connection closes after it (no Content-Length
/// needed). Text that does not fit is cut; truncated() tells. The body may
/// end with bytes kept elsewhere (attach()), e.g. a page in flash, and then
/// with what an IHttpBodySource gives piece by piece (stream()).
class HttpResponse final
{
public:
    HttpResponse(char* buffer, std::size_t capacity);

    /// Writes the status line and the headers Content-Type, Cache-Control:
    /// no-store and Connection: close; call it once, before the body.
    HttpResponse& start(std::uint16_t status, const char* content_type = "text/html; charset=utf-8");
    /// One more header after start(), before the body ("Content-Encoding",
    /// "gzip"). After the body has begun it is not written (truncated()).
    HttpResponse& header(const char* name, const char* value);
    /// A complete "302 Found" to location, without a body.
    HttpResponse& redirect(const char* location);
    HttpResponse& text(const char* text);
    /// The text with &, <, >, " and ' as HTML entities, for user data.
    HttpResponse& escaped(const char* text);
    HttpResponse& number(long value);
    /// size bytes of the body as they are, zero bytes too (a file's header).
    HttpResponse& bytes(const void* data, std::size_t size);
    /// The rest of the body: size bytes sent from where they lie, without
    /// being copied, so they must stay there until the response is sent
    /// (flash, a buffer of the handler). Nothing can follow them (what does
    /// is not written: truncated()).
    HttpResponse& attach(const void* data, std::size_t size);
    /// The end of the body comes from source, after the buffer and the
    /// attached bytes, a piece at a time while the server sends: a body
    /// larger than any buffer, or one made as it goes (rows of a picture).
    /// The server calls source.finish() when the response has ended, also
    /// when it never went out. Nothing can follow it (truncated()).
    HttpResponse& stream(IHttpBodySource& source);
    /// Ends the headers when no body follows; HttpServer calls it after the
    /// handler.
    void end();

    const char*         data() const { return buffer_; }
    std::size_t         size() const { return size_; }
    const std::uint8_t* attached() const { return attached_; }
    std::size_t         attached_size() const { return attached_size_; }
    IHttpBodySource*    source() const { return source_; }
    bool                started() const { return started_; }
    bool                truncated() const { return truncated_; }

private:
    void append_(const char* text, std::size_t length);
    /// Ends the headers before the first byte of the body.
    bool body_();

    char*               buffer_;
    std::size_t         capacity_;
    std::size_t         size_          = 0;
    const std::uint8_t* attached_      = nullptr;
    std::size_t         attached_size_ = 0;
    IHttpBodySource*    source_        = nullptr;
    bool                started_       = false;
    bool                headers_open_  = false;  ///< after start(), before the body
    bool                truncated_     = false;
};

/// Takes the body of a request too large for the server's request buffer (an
/// uploaded file) piece by piece, as it arrives; see IHttpHandler::body_sink().
class IHttpBodySink
{
public:
    virtual ~IHttpBodySink() = default;

    /// The next bytes of the body. taken says how many it kept: none means
    /// come again (the server reads no more meanwhile). An error ends the
    /// request.
    virtual Status take(const std::uint8_t* data, std::size_t size, std::size_t& taken) = 0;
    /// The request has ended: ok, the whole body was taken; timeout, neither
    /// the client nor take() moved for HttpServer::kRequestTimeoutMs;
    /// not_ready, the client went away (nothing is sent) or the server
    /// stopped; otherwise what take() returned. Fill in the answer: without
    /// one the client gets 200, 408 or 400.
    virtual void finish(Status outcome, HttpResponse& response) = 0;
};

/// Gives the end of a response's body piece by piece, while HttpServer sends
/// it (HttpResponse::stream()): a frame buffer row by row, a log, a picture
/// made smaller as it goes. Nothing is copied into the server's buffers.
class IHttpBodySource
{
public:
    virtual ~IHttpBodySource() = default;

    /// The next piece of the body: size bytes at data, which stay there
    /// until the next call or finish(). ok with size 0: the body has ended;
    /// no_data: nothing yet, come again (for at most
    /// HttpServer::kRequestTimeoutMs); another status ends the response
    /// where it is (the connection closes).
    virtual Status next(const std::uint8_t*& data, std::size_t& size) = 0;
    /// The response has ended: ok, all of it was sent; timeout, the client
    /// took nothing (or next() gave nothing) for HttpServer::kRequestTimeoutMs;
    /// not_ready, the client went away or the server stopped; otherwise what
    /// next() returned. Called once for each stream().
    virtual void finish(Status outcome) = 0;
};

/// What a server answers; called from HttpServer::update().
class IHttpHandler
{
public:
    virtual ~IHttpHandler()                                                 = default;
    virtual void handle(const HttpRequest& request, HttpResponse& response) = 0;
    /// A request whose body does not fit the request buffer: who takes the
    /// body, or nullptr to refuse it (413). The request's strings are valid
    /// only during this call; its body is empty, body_size its length.
    virtual IHttpBodySink* body_sink(const HttpRequest& request)
    {
        (void)request;
        return nullptr;
    }
};

/// Value of field name in a URL-encoded form ("ssid=My+Net&password=a%26b"),
/// decoded into value. false when the field is missing or does not fit
/// (value is then empty).
bool http_form_value(const char* form, const char* name, char* value, std::size_t capacity);

/// Small HTTP/1.1 server for a device's own pages (e.g. Wi-Fi setup): one
/// connection at a time, a request of up to the request buffer (headers and
/// body), a response built whole in the response buffer and sent while
/// update() runs. A larger body goes to the handler's IHttpBodySink, a
/// buffer at a time; a larger answer comes from an IHttpBodySource, a piece
/// at a time. It never blocks; other connections wait in the listener.
class HttpServer final
{
public:
    /// A client that sends its request slower than this is dropped, and so is
    /// one whose body an IHttpBodySink takes no more of for this long, or one
    /// that takes no more of the answer.
    static constexpr std::uint32_t kRequestTimeoutMs = 5000;

    HttpServer(interfaces::network::ITcpListener& listener, interfaces::time::ITimeProvider& time,
               interfaces::logging::ILogger& logger, IHttpHandler& handler, char* request_buffer,
               std::size_t request_capacity, char* response_buffer, std::size_t response_capacity);

    /// Starts listening on port. Status::invalid_argument without buffers
    /// (the request one needs room for headers, e.g. 1 KB).
    Status start(std::uint16_t port);
    void   stop();
    /// Accepts, reads, answers and closes; call it from the loop.
    void update();
    bool running() const { return running_; }
    /// A client is being read or answered.
    bool busy() const { return state_ != State::idle; }
    /// Requests answered since start().
    std::uint32_t served() const { return served_; }

private:
    enum class State : std::uint8_t
    {
        idle,
        reading,
        streaming,  ///< the body goes to sink_
        sending,
    };

    void read_();
    void stream_();
    /// The request with sink_ has ended: its answer goes out.
    void end_stream_(Status outcome);
    void send_();
    /// The next bytes to send from the source: false when there are none
    /// now (the response may have ended: state_).
    bool next_piece_();
    /// What the response says goes out next.
    void answer_(HttpResponse& response);
    /// true once the whole request is in the buffer; answers errors itself.
    bool complete_request_(HttpRequest& request);
    void answer_error_(std::uint16_t status);
    /// Closes the connection; a source hears outcome.
    void finish_(Status outcome = Status::ok);

    interfaces::network::ITcpListener& listener_;
    interfaces::logging::ILogger&      logger_;
    IHttpHandler&                      handler_;
    core::time::Timer                  timer_;
    char*                              request_;
    std::size_t                        request_capacity_;
    char*                              response_;
    std::size_t                        response_capacity_;
    const std::uint8_t*                attached_      = nullptr;  ///< the response's body after the buffer
    std::size_t                        attached_size_ = 0;
    IHttpBodySource*                   source_        = nullptr;  ///< the rest of the response's body
    const std::uint8_t*                piece_         = nullptr;  ///< of source_, not sent yet
    std::size_t                        piece_size_    = 0;
    interfaces::network::ITcpSocket*   client_        = nullptr;
    IHttpBodySink*                     sink_          = nullptr;
    std::size_t                        body_left_     = 0;  ///< bytes of the body still to read
    std::size_t                        pending_       = 0;  ///< read, not yet taken by sink_
    std::size_t                        pending_at_    = 0;
    State                              state_         = State::idle;
    std::size_t                        received_      = 0;
    std::size_t                        response_size_ = 0;
    std::size_t                        sent_          = 0;
    std::uint32_t                      served_        = 0;
    bool                               running_       = false;
};

}  // namespace brick::core::network
