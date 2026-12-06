////////////////////////////////////////////////////////////////////////////////
// Name:      diagnostics.cpp
// Purpose:   Implementation of class wex::lsp::diagnostics
// Author:    Anton van Wezenbeek
// Copyright: (c) 2026 Anton van Wezenbeek
////////////////////////////////////////////////////////////////////////////////

#include <wex/lsp/diagnostics.h>

namespace wex
{
namespace lsp
{
diagnostics_t diagnostics::get(const std::string& uri) const
{
  if (
    const auto it = m_uri_diagnostics.find(uri); it != m_uri_diagnostics.end())
  {
    return it->second;
  }

  static const std::vector<diagnostic_item> empty;
  return empty;
}

void diagnostics::set(const std::string& uri, const diagnostics_t& diag)
{
  m_uri_diagnostics.erase(uri);
  m_uri_diagnostics.emplace(uri, diag);
}

} // namespace lsp
} // namespace wex
