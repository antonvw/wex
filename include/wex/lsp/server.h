////////////////////////////////////////////////////////////////////////////////
// Name:      server.h
// Purpose:   Declaration of class wex::lsp::server
// Author:    Anton van Wezenbeek
// Copyright: (c) 2026 Anton van Wezenbeek
////////////////////////////////////////////////////////////////////////////////

#pragma once

#include <condition_variable>
#include <queue>
#include <stop_token>
#include <thread>

#include <boost/asio.hpp>
#include <boost/process.hpp>

#include <wex/lsp/json-rpc.h>

namespace wex
{
namespace lsp
{
class client;

/// Offers a class that interfaces with the Language Server Protocol server.
/// The responses are passed to the client.
class server
{
public:
  enum class response_t
  {
    NONE,              ///< No response expected.
    WAIT_FOR_RESPONSE, ///< Wait for response from server (during
                       ///< initialization).
    EXPECT_RESPONSE,   ///< Expect response from server, but do not wait for it.
  };

  enum class state_t
  {
    NONE,         ///< Not started yet.
    INITIALIZING, ///< Waiting for server to respond to initialize request.
    RUNNING,      ///< Server is running.
  };

  /// Constructor, specify client.
  server(client* cl);

  /// Destructor.
  ~server() = default;

  /// Request to stop listening.
  void request_stop();

  /// Returns true if process is running.
  bool running() const;

  /// Sets up the server and starts worker threads.
  /// Returns false if the server could not be started, for example
  /// if the executable is not found.
  bool setup();

  /// Writes to server.
  bool write(
    const std::string&      text,
    const response_handler& resp      = nullptr,
    response_t              resp_type = response_t::NONE);

private:
  struct queue
  {
    std::string      text;
    response_handler handler;
    response_t       resp_type;
  };

  void log(const std::string& topic, const std::string& msg) const;

  std::string read();

  void worker_thread_input(const std::stop_token& st);
  void worker_thread_output(const std::stop_token& st);

  bool write(const queue& el);

  client* m_client;

  std::atomic<state_t> m_state{state_t::NONE};

  std::jthread m_worker_thread_input, m_worker_thread_output;

  std::unique_ptr<boost::asio::io_context> m_context;
  std::unique_ptr<boost::process::popen>   m_process;

  std::queue<queue>           m_queue;
  std::mutex                  m_queue_mutex;
  std::condition_variable_any m_queue_cv;
};
} // namespace lsp
} // namespace wex
