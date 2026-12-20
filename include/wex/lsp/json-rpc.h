////////////////////////////////////////////////////////////////////////////////
// Name:      json-rpc.h
// Purpose:   Declaration of JSON-RPC 2.0 protocol handler
// Author:    Anton van Wezenbeek
// Copyright: (c) 2026 Anton van Wezenbeek
////////////////////////////////////////////////////////////////////////////////

#pragma once

#include <boost/json.hpp>
#include <functional>
#include <string>
#include <unordered_map>

#include <wx/event.h>

#include <wex/lsp/diagnostics.h>

namespace wex
{
class timeout;

namespace lsp
{
/// Callback for handling JSON-RPC responses.
using response_handler = std::function<void(const json_rpc_message&)>;

enum class response_t;

/// Handles JSON-RPC 2.0 protocol for LSP.
class json_rpc
{
public:
  /// Returns the JSON-RPC fixed content field header.
  static std::string header_part_content_field();

  /// Default constructor, provide event handler.
  json_rpc(wxEvtHandler* eh = nullptr);

  /// Decodes a JSON-RPC message from string.
  /// Returns parsed message, or empty if parsing failed.
  json_rpc_message decode(
    /// Raw message data
    const std::string& data) const;

  /// Encodes a JSON-RPC error response to string.
  /// Return encoded message string.
  std::string encode_error(
    /// request ID
    int id,
    /// error code
    int code,
    /// error message
    const std::string& message) const;

  /// Encodes a JSON-RPC notification to string.
  /// Returns encoded message string.
  std::string encode_notification(
    /// RPC method name
    const std::string& method,
    /// method parameters
    const boost::json::object& params = boost::json::object()) const;

  /// Encodes a JSON-RPC request to string.
  /// Returns encoded message string.
  std::string encode_request(
    /// RPC method name
    const std::string& method,
    /// method parameters
    const boost::json::object& params = boost::json::object()) const;

  /// Encodes a JSON-RPC response to string.
  /// Returns encoded message string.
  std::string encode_response(
    /// request ID
    int id,
    /// result
    const boost::json::object& result) const;

  /// Returns the diagnostics.
  const diagnostics& get_diagnostics() const { return m_diagnostics; }

  /// Handles an incoming response.
  /// Returns false if msg is not handled.
  bool handle_response(const json_rpc_message& msg);

  /// Registers a response handler for last request ID.
  void register_handler(
    /// callback to invoke when response arrives
    const response_handler& handler,
    /// the response type
    const response_t& resp_type);

private:
  /// Handles an incoming notifications.
  /// Returns false if msg is not handled.

  bool handle_inactive_regions(const json_rpc_message& notification);
  bool handle_publish_diagnostics(const json_rpc_message& notification);
  bool handle_response_with_id(const json_rpc_message& msg);
  bool handle_show_message(const json_rpc_message& notification) const;

  diagnostics m_diagnostics;

  int m_id{1};

  std::unordered_map<int, response_handler> m_handlers;
  std::unordered_map<int, timeout*>         m_timeouts;

  wxEvtHandler* m_event_handler;
};

} // namespace lsp
} // namespace wex
