////////////////////////////////////////////////////////////////////////////////
// Name:      listen-to-server.h
// Purpose:   Declaration of class wex::lsp::listen_to_server
// Author:    Anton van Wezenbeek
// Copyright: (c) 2026 Anton van Wezenbeek
////////////////////////////////////////////////////////////////////////////////

#pragma once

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

/// Offers a class that listens to the Language Server Protocol server.
/// The responses are passed to the client.
class listen_to_server
{
public:
  /// Constructor, specify client, starts listening.
  listen_to_server(client* cl);

  /// Request to stop listening.
  void request_stop();

  /// Returns true if process is running.
  bool running() const;

  /// Sets up the server.
  bool setup();

  /// Writes to server.
  bool write(const std::string& text, response_handler resp = nullptr);

private:
  std::string read();
  void        run(const std::stop_token& st);

  client* m_client;

  std::jthread m_worker_thread;

  std::unique_ptr<boost::asio::io_context> m_context;
  std::unique_ptr<boost::process::popen>   m_process;
};
} // namespace lsp
} // namespace wex
