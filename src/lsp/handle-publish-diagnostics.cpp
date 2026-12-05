////////////////////////////////////////////////////////////////////////////////
// Name:      handle-publish-diagnostics.cpp
// Purpose:   protocol handler for diagnostics notifications
// Author:    Anton van Wezenbeek
// Copyright: (c) 2026 Anton van Wezenbeek
////////////////////////////////////////////////////////////////////////////////

#include <wex/lsp/json-rpc.h>
#include <wex/lsp/util.h>
#include <wex/ui/defs.h>

namespace wex
{
namespace lsp
{
bool json_rpc::handle_publish_diagnostics(const json_rpc_message& msg)
{
  const auto uri_it   = msg.params.find("uri");
  const auto diags_it = msg.params.find("diagnostics");

  if (
    uri_it == msg.params.end() || diags_it == msg.params.end() ||
    !uri_it->value().is_string() || !diags_it->value().is_array())
  {
    return false;
  }

  auto* payload = new diagnostics_t;

  const std::string uri(uri_it->value().as_string().data());
  m_diagnostics.clear(uri);

  for (const auto& diag_json : diags_it->value().as_array())
  {
    const diagnostic_item item(diag_json.as_object());
    payload->emplace_back(item);
    m_diagnostics.add(uri, item);
  }

  queue_event(
    m_event_handler,
    uri_it->value().as_string().data(),
    ID_LSP_DIAGNOSTICS,
    payload);

  return true;
}

} // namespace lsp
} // namespace wex
