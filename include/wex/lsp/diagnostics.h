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
  /// Adds a diagnostic for a document.
  void add(const std::string& uri, const diagnostic_item& diag);

  /// Clears all diagnostics for a document.
  void clear(const std::string& uri);

  /// Returns all diagnostics for a specific document URI.
  diagnostics_t get(const std::string& uri) const;

private:
  std::unordered_map<std::string, diagnostics_t> m_diagnostics;
};

} // namespace lsp
} // namespace wex
