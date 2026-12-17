////////////////////////////////////////////////////////////////////////////////
// Name:      server.h
// Purpose:   Declaration of class wex::lsp::server
// Author:    Anton van Wezenbeek
// Copyright: (c) 2026 Anton van Wezenbeek
////////////////////////////////////////////////////////////////////////////////

#pragma once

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
  /// Constructor, specify client, starts listening.
  server(client* cl);

  /// Request to stop listening.
  void request_stop();

  /// Returns true if process is running.
  bool running() const;

  /// Sets up the server.
  bool setup();

  /// Writes to server.
  bool write(const std::string& text, response_handler resp = nullptr);

private:
  using queue_t = std::pair<std::string, response_handler>;

  std::string read();

  void worker_thread_input(const std::stop_token& st);
  void worker_thread_output(const std::stop_token& st);

  bool write(queue_t& el);

  client* m_client;

  std::queue<queue_t> m_queue;

  std::atomic<bool> m_allow_write{true};

  std::jthread m_worker_thread_input, m_worker_thread_output;

  std::unique_ptr<boost::asio::io_context> m_context;
  std::unique_ptr<boost::process::popen>   m_process;
};
} // namespace lsp
} // namespace wex
