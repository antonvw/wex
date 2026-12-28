////////////////////////////////////////////////////////////////////////////////
// Name:      json-rpc.cpp
// Purpose:   Implementation of JSON-RPC 2.0 protocol handler
// Author:    Anton van Wezenbeek
// Copyright: (c) 2026 Anton van Wezenbeek
////////////////////////////////////////////////////////////////////////////////

#include <boost/algorithm/string.hpp>

#include <wex/core/log.h>
#include <wex/lsp/json-rpc.h>
#include <wex/lsp/server.h>
#include <wex/lsp/util.h>
#include <wex/ui/defs.h>
#include <wx/app.h>
#include <wx/event.h>

#include "timeout.h"

namespace wex
{
std::string make_output(const boost::json::object& obj)
{
  const auto&       json_str(boost::json::serialize(obj));
  const auto&       header = lsp::json_rpc::header_part_content_field() +
                             std::to_string(json_str.length());
  const std::string output = header + "\r\n\r\n" + json_str;

  return output;
}

std::string make_method(
  boost::json::object        obj,
  const std::string&         method,
  const boost::json::object& params)
{
  obj["jsonrpc"] = "2.0";
  obj["method"]  = method;
  obj["params"]  = params;

  return make_output(obj);
}

namespace lsp
{

json_rpc::json_rpc(wxEvtHandler* eh)
  : m_event_handler(eh)
{
}

json_rpc_message json_rpc::decode(const std::string& data) const
{
  const size_t pos = data.find("\r\n\r\n");
  std::string  json_str =
    (pos != std::string::npos ? data.substr(pos + 4) : data);

  // prevent invalid json
  boost::algorithm::replace_all(json_str, ",\"result\":null", ",\"result\":[]");

  json_rpc_message msg;

  try
  {
    auto parsed = boost::json::parse(json_str);
    auto obj    = parsed.as_object();

    if (const auto jsonrpc(json_to_string(obj, "jsonrpc")); jsonrpc != "2.0")
    {
      log::status("unexpected jsonrpc") << jsonrpc;
    }

    if (obj.contains("id"))
    {
      msg.id = boost::json::value_to<int>(obj["id"]);
    }

    if (obj.contains("method"))
    {
      msg.method = boost::json::value_to<std::string>(obj["method"]);
    }
    else if (obj.contains("result") || obj.contains("error"))
    {
      msg.is_error = obj.contains("error");

      if (obj.contains("result"))
      {
        if (obj["result"].is_array())
        {
          msg.result_array = obj["result"].as_array();
        }
        else
        {
          msg.result = obj["result"].as_object();
        }
      }

      if (obj.contains("error"))
      {
        msg.error = obj["error"].as_object();
      }
    }

    if (obj.contains("params"))
    {
      msg.params = obj["params"].as_object();
    }
  }
  catch (std::exception& e)
  {
    log(e) << "wex::lsp::json_rpc::decode:" << json_str;
    return json_rpc_message();
  }

  return msg;
}

std::string
json_rpc::encode_error(int id, int code, const std::string& message) const
{
  boost::json::object error;
  error["code"]    = code;
  error["message"] = message;

  boost::json::object response;
  response["jsonrpc"] = "2.0";
  response["id"]      = id;
  response["error"]   = error;

  return make_output(response);
}

std::string json_rpc::encode_notification(
  const std::string&         method,
  const boost::json::object& params) const
{
  return make_method(boost::json::object(), method, params);
}

std::string json_rpc::encode_request(
  const std::string&         method,
  const boost::json::object& params) const
{
  boost::json::object request;
  request["id"] = m_id;

  return make_method(request, method, params);
}

std::string
json_rpc::encode_response(int id, const boost::json::object& result) const
{
  boost::json::object response;
  response["jsonrpc"] = "2.0";
  response["id"]      = id;
  response["result"]  = result;

  return make_output(response);
}

bool json_rpc::handle_response(const json_rpc_message& msg)
{
  if (msg.id > 0)
  {
    return handle_response_with_id(msg);
  }

  if (msg.method == "textDocument/publishDiagnostics")
  {
    return handle_publish_diagnostics(msg);
  }

  if (msg.method == "window/logMessage" || msg.method == "window/showMessage")
  {
    return handle_show_message(msg);
  }

  if (msg.method == "textDocument/inactiveRegions")
  {
    return handle_inactive_regions(msg);
  }

  if (!msg.method.empty())
  {
    log("wex::lsp::json_rpc unhandled") << msg.method;
  }

  return false;
}

bool json_rpc::handle_response_with_id(const json_rpc_message& msg)
{
  const auto it = m_handlers.find(msg.id);

  if (it == m_handlers.end())
  {
    log("wex::lsp::json_rpc::handle_response")
      << msg.id << "not found size:" << m_handlers.size();
    return false;
  }

  if (!msg.is_error)
  {
    it->second(msg);
  }
  else
  {
    queue_event(
      m_event_handler,
      std::string(),
      ID_LSP_RESPONSE_ERROR,
      new response_error_item(msg.error));
  }

  m_handlers.erase(it);

  if (const auto timeout = m_timeouts.find(msg.id); timeout != m_timeouts.end())
  {
    if (timeout->second->expired())
    {
      log("json response expired") << msg.id;
    }
    else
    {
      log::info("json response within time") << msg.id;
    }

    delete timeout->second;

    m_timeouts.erase(timeout);
  }
  else if (!m_timeouts.empty())
  {
    for (auto it = m_timeouts.begin(); it != m_timeouts.end();)
    {
      if (it->second->expired())
      {
        log("other json response expired") << it->first;
        delete it->second;
        it = m_timeouts.erase(it);
      }
      else
      {
        it++;
      }
    }
  }

  log::info("json response handled") << msg.id;

  return true;
}

std::string json_rpc::header_part_content_field()
{
  return "Content-Length: ";
}

void json_rpc::register_handler(
  const response_handler& handler,
  const response_t&       resp_type)
{
  if (handler == nullptr)
  {
    return;
  }

  const auto id = m_id++;

  m_handlers[id] = handler;

  log::info("json response registered") << id;

  if (resp_type != response_t::NONE && m_event_handler != nullptr)
  {
    m_timeouts[id] = new timeout(std::chrono::seconds(5));
  }
}

} // namespace lsp
} // namespace wex
