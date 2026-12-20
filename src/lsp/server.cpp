////////////////////////////////////////////////////////////////////////////////
// Name:      server.cpp
// Purpose:   Implementation of class wex::lsp::server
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

void server::log(const std::string& topic, const std::string& msg) const
{
  if (m_client->m_lexer.lsp_server_attribs().log())
  {
    wex::log::info("wex::lsp::server::" + topic)
      << m_client->m_lexer.lsp_server_attribs().name() << msg;
  }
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

  if (!exe)
  {
    wex::log("wex::lsp::server::setup") << exe.error() << "not found";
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
    wex::log(e) << "wex::lsp::server::setup"
                << m_client->m_lexer.lsp_server_attribs().name();
    return false;
  }

  m_worker_thread_input = std::jthread(
    [this](const std::stop_token& stop)
    {
      worker_thread_input(stop);
    });

  m_worker_thread_output = std::jthread(
    [this](const std::stop_token& stop)
    {
      worker_thread_output(stop);
    });

  return true;
}

void server::worker_thread_input(const std::stop_token& st)
{
  while (!st.stop_requested())
  {
    try
    {
      if (const auto& response = read(); !response.empty())
      {
        log("read", response);

        // We received a response from the server,
        // so we can set the state to RUNNING.
        if (m_state == state_t::INITIALIZING)
        {
          {
            std::lock_guard lock(m_queue_mutex);
            m_state = state_t::RUNNING;
          }
          m_queue_cv.notify_one();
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
      wex::log(e) << "wex::lsp::server::worker_thread_input";
    }
  }
}

void server::worker_thread_output(const std::stop_token& st)
{
  while (!st.stop_requested())
  {
    try
    {
      std::unique_lock lock(m_queue_mutex);

      m_queue_cv.wait(
        lock,
        st,
        [this]
        {
          // Normally we continue to pop from queue, but if we are initializing,
          // we wait for a response first.
          return !m_queue.empty() && m_state != state_t::INITIALIZING;
        });

      if (st.stop_requested())
      {
        break;
      }

      auto el = std::move(m_queue.front());
      m_queue.pop();

      lock.unlock();

      // If the response type is WAIT_FOR_RESPONSE,
      // we write this request, and set the state to INITIALIZING,
      // to prevent writing more requests until we get a response.
      write(el);

      if (el.resp_type == response_t::WAIT_FOR_RESPONSE)
      {
        std::lock_guard guard(m_queue_mutex);
        m_state = state_t::INITIALIZING;
      }
    }
    catch (const std::exception& e)
    {
      wex::log(e) << "wex::lsp::server::worker_thread_output";
    }
  }
}

bool server::write(
  const std::string&      text,
  const response_handler& resp,
  response_t              resp_type)
{
  if (!running())
  {
    return false;
  }

  if (resp != nullptr && m_client->m_event_handler != nullptr)
  {
    std::lock_guard lock(m_queue_mutex);
    m_client->m_rpc.register_handler(resp, resp_type);
  }

  {
    std::lock_guard lock(m_queue_mutex);
    m_queue.emplace(text, resp, resp_type);
  }

  m_queue_cv.notify_one();

  return true;
}

bool server::write(const queue& el)
{
  if (
    const auto bytes =
      boost::asio::write(*m_process, boost::asio::buffer(el.text));
    bytes != el.text.size())
  {
    wex::log("wex::lsp::server::write")
      << bytes << "bytes with buffer size" << el.text.size()
      << m_client->m_lexer.lsp_server_attribs().name() << el.text;
    return false;
  }

  log("write", el.text);

  return true;
}

} // namespace lsp
} // namespace wex
