////////////////////////////////////////////////////////////////////////////////
// Name:      lexer.cpp
// Purpose:   Implementation of wex::lsp_server_attributes class
// Author:    Anton van Wezenbeek
// Copyright: (c) 2026 Anton van Wezenbeek
////////////////////////////////////////////////////////////////////////////////

#include <boost/algorithm/string.hpp>
#include <boost/tokenizer.hpp>
#include <pugixml.hpp>

#include <wex/syntax/lexer-lsp-server-attribs.h>

namespace wex
{
std::vector<std::string> tokenize_string(const std::string& text)
{
  std::vector<std::string> out;

  for (const auto& it : boost::tokenizer<boost::char_separator<char>>(
         text,
         boost::char_separator<char>(";")))
  {
    const auto& trim(boost::algorithm::trim_copy(std::string(it)));
    out.emplace_back(trim);
  }

  return out;
}
} // namespace wex

void wex::lsp_server_attributes::parse(const pugi::xml_node* node)
{
  m_arguments = tokenize_string(node->attribute("lsp-args").value());
  m_log       = node->attribute("lsp-log").value();
  m_name      = node->attribute("lsp").value();
  m_path      = node->attribute("lsp-path").value();
}
