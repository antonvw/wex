////////////////////////////////////////////////////////////////////////////////
// Name:      server.cpp
// Purpose:   Implementation of client::server
// Author:    Anton van Wezenbeek
// Copyright: (c) 2026 Anton van Wezenbeek
////////////////////////////////////////////////////////////////////////////////

#include <expected>
#include <thread>

#include <boost/asio.hpp>
#include <boost/process.hpp>

#include <wex/core/log.h>
#include <wex/core/regex.h>
#include <wex/lsp/client.h>
#include <wex/lsp/json-rpc.h>
#include <wex/lsp/server.h>

namespace wex
{
namespace lsp
{
std::expected<boost::filesystem::path, std::string>
find_lsp_executable(const lexer& l)
{
  for (const auto& exe : std::vector<std::string>(
         {l.lsp_server_attribs().path(), l.lsp_server_attribs().name()}))
  {
    if (!exe.empty())
    {
      if (
        const auto& val(boost::process::environment::find_executable(exe));
        !val.empty())
      {
        return val;
      }

      return std::unexpected{exe};
    }
  }

  return std::unexpected{"empty lsp exe"};
}

server::server(client* cl)
  : m_client(cl)
{
}

std::string server::read()
{
  std::string               data, response;
  size_t                    n, max = UINT_MAX, total = 0;
  boost::system::error_code ec;

  while ((n = boost::asio::read_until(
            *m_process,
            boost::asio::dynamic_buffer(data),
            "}",
            ec)) > 0 ||
         !data.size())
  {
    if (ec == boost::asio::error::eof)
    {
      return std::string();
    }

    response += data.substr(0, n);
    total += n;
    data.erase(0, n);

    if (max == UINT_MAX)
    {
      if (
        regex r(json_rpc().header_part_content_field() + "([0-9]+).*");
        r.match(response) > 0)
      {
        const size_t header_length =
          json_rpc().header_part_content_field().size() + r[0].size() + 4;

        max = stoi(r[0]) + header_length;
      }
      else
      {
        boost::system::error_code json_ec;
        boost::json::parse(response, json_ec);

        if (json_ec.value() == boost::system::errc::success)
        {
          break;
        }

        if (!response.starts_with("{"))
        {
          log::warning("incorrect json rpc ignored") << response;
          return "{}";
        }
      }
    }

    if (total == max)
    {
      break;
    }
  }

  return response;
}

void server::request_stop()
{
  m_worker_thread_input.request_stop();
  m_worker_thread_output.request_stop();

  if (m_process != nullptr)
  {
    m_process->terminate();
  }
}

bool server::running() const
{
  return m_process != nullptr && m_process->running();
}

bool server::setup()
{
  const auto& exe(find_lsp_executable(m_client->m_lexer));

  // should be in bool setup
  if (!exe)
  {
    log("wex::lsp::client::initialize") << exe.error() << "not found";
    return false;
  }

  try
  {
    m_context = std::make_unique<boost::asio::io_context>();
    m_process = std::make_unique<boost::process::popen>(
      *m_context,
      exe.value(),
      m_client->m_lexer.lsp_server_attribs().arguments());
  }
  catch (std::exception& e)
  {
    log(e) << "wex::lsp::client::initialize"
           << m_client->m_lexer.lsp_server_attribs().name();
    return false;
  }

  m_worker_thread_input =
    std::jthread(&server::worker_thread_input, this, std::stop_token());

  m_worker_thread_output =
    std::jthread(&server::worker_thread_output, this, std::stop_token());

  return true;
}

void server::worker_thread_input(const std::stop_token& st)
{
  while (!st.stop_requested() && running())
  {
    try
    {
      if (const auto& response = read(); !response.empty())
      {
        if (m_client->m_lexer.lsp_server_attribs().log())
        {
          log::info("lsp") << m_client->m_lexer.lsp_server_attribs().name()
                           << "read" << response;
        }

        const auto& response_rpc(m_client->m_rpc.decode(response));
        m_client->m_rpc.handle_response(response_rpc);
      }
      else
      {
        break;
      }
    }
    catch (const std::exception& e)
    {
      log(e) << "wex::lsp::server::run";
    }
  }
}

void server::worker_thread_output(const std::stop_token& st)
{
  while (!st.stop_requested())
  {
    try
    {
      if (!m_queue.empty() && m_allow_write)
      {
        auto& el(m_queue.front());

        write(el);

//        if (el.id != -1 && el.method == "initialize")
        {
          // wait for response on initialize before continueing writing
          // a timeout should be set
          //m_allow_write = false;
        }

        m_queue.pop();
      }
    }
    catch (const std::exception& e)
    {
      log(e) << "wex::lsp::listen_to_server::worker_thread_output";
    }
  }
}

bool server::write(const std::string& text, response_handler resp)
{
  m_queue.emplace(text, resp);

  return true;
}

bool server::write(queue_t& el)
{
  if (
    boost::asio::write(*m_process, boost::asio::buffer(el.first)) !=
    el.first.size())
  {
    log("wex::lsp::server::write")
      << m_client->m_lexer.lsp_server_attribs().name() << el.first;
    return false;
  }

  if (m_client->m_lexer.lsp_server_attribs().log())
  {
    log::info("lsp") << m_client->m_lexer.lsp_server_attribs().name() << "write"
                     << el.first;
  }

  if (el.second != nullptr && m_client->m_event_handler != nullptr)
  {
    m_client->m_rpc.register_handler(el.second);
  }

  return true;
}

} // namespace lsp
} // namespace wex
