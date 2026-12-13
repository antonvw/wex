////////////////////////////////////////////////////////////////////////////////
// Name:      lexer.h
// Purpose:   Declaration of wex::lsp_server_attributes class
// Author:    Anton van Wezenbeek
// Copyright: (c) 2026 Anton van Wezenbeek
////////////////////////////////////////////////////////////////////////////////

#pragma once

#include <string>
#include <vector>

namespace pugi
{
class xml_node;
}; // namespace pugi

namespace wex
{

/// This class offers lsp server data as read from the lexers file.
class lsp_server_attributes
{
public:
  /// Returns the lsp server arguments.
  const std::vector<std::string>& arguments() const { return m_arguments; }

  /// Returns lsp server logging (default off).
  bool log() const { return m_log; }

  /// Returns the lsp server.
  const std::string& name() const { return m_name; }

  /// Parse the xml node for lsp attributes.
  void parse(const pugi::xml_node* node);

  /// Return the lsp server path (default empty).
  const std::string& path() const { return m_path; }

private:
  bool        m_log{false};
  std::string m_name, m_path;

  std::vector<std::string> m_arguments;
};
}; // namespace wex
