////////////////////////////////////////////////////////////////////////////////
// Name:      diagnostics.h
// Purpose:   Declaration of class wex::lsp::diagnostics
// Author:    Anton van Wezenbeek
// Copyright: (c) 2026 Anton van Wezenbeek
////////////////////////////////////////////////////////////////////////////////

#pragma once

#include <string>
#include <unordered_map>

#include <wex/core/lsp.h>

namespace wex
{
namespace lsp
{
/// Manages diagnostics received from language server.
class diagnostics
{
public:
  /// Returns all diagnostics for a specific document URI.
  diagnostics_t get(const std::string& uri) const;

  /// Sets a diagnostic for a document URI.
  void set(const std::string& uri, const diagnostics_t& diag);

private:
  std::unordered_map<std::string, diagnostics_t> m_uri_diagnostics;
};

} // namespace lsp
} // namespace wex
