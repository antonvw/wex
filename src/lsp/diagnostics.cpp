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
void diagnostics::add(const std::string& uri, const diagnostic_item& diag)
{
  m_diagnostics[uri].push_back(diag);
}

void diagnostics::clear(const std::string& uri)
{
  m_diagnostics.erase(uri);
}

diagnostics_t diagnostics::get(const std::string& uri) const
{
  if (const auto it = m_diagnostics.find(uri); it != m_diagnostics.end())
  {
    return it->second;
  }

  static const std::vector<diagnostic_item> empty;
  return empty;
}

} // namespace lsp
} // namespace wex
