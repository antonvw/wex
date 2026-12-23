////////////////////////////////////////////////////////////////////////////////
// Name:      capabilities.h
// Purpose:   Declaration of class wex::lsp::capabilities
// Author:    Anton van Wezenbeek
// Copyright: (c) 2026 Anton van Wezenbeek
////////////////////////////////////////////////////////////////////////////////

#pragma once

#include <bitset>
#include <boost/json.hpp>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

namespace wex
{
class menu;
class path;

namespace lsp
{
class client;
/// Server capabilities tracking.
class capabilities
{
public:
  /// Flags for capability support.
  enum
  {
    CAP_COMPLETION = 0,  ///< completion capability
    CAP_DECLARATION,     ///< declaration capability
    CAP_DEFINITION,      ///< definition capability
    CAP_FIND_REFERENCES, ///< definition capability
    CAP_FORMATTING,      ///< formatting capability
    CAP_HOVER,           ///< hover capability
    CAP_IMPLEMENTATION,  ///< implementation capability
    CAP_SIGNATURE_HELP,  ///< signature help capability
    CAP_RENAME,          ///< rename capability
  };

  /// A typedef containing capability flags.
  using capabilities_t = std::bitset<9>;

  /// Constructor, specify the client.
  capabilities(lsp::client* cl);

  /// Appends a menu entries, depending on capability for it.
  /// The menu text is derived from the support info, with Goto prefixed
  /// except for rename.
  /// Returns true if entry was appended.
  bool append_menu(
    /// path for which menu will be appended
    const path& p,
    /// menu to append to
    wex::menu* menu,
    /// vector of capabilities and event id's
    const std::vector<std::pair<
      /// required capability
      int,
      /// event id that will be done if selected
      int>>& v) const;

  /// Returns the wex client capabilities.
  boost::json::object client() const;

  /// Logs info about this class.
  std::stringstream log() const;

  /// Parses the server capabilities, and fills members.
  bool set(const boost::json::object& obj);

  /// Returns true if server supports specified capability.
  bool support(size_t cap) const;

  /// Returns the trigger completion characters.
  const std::vector<std::string>& trigger_completion_characters() const
  {
    return m_trigger_completion_characters;
  }

  /// Returns the trigger character for on type formatting.
  const std::string trigger_character() const
  {
    return m_first_trigger_character;
  }

  /// Returns the trigger signature help characters.
  const std::vector<std::string>& trigger_signature_help_characters() const
  {
    return m_trigger_signature_help_characters;
  }

private:
  lsp::client* m_client;

  capabilities_t                  m_support{0};
  static std::vector<std::string> m_support_info;

  std::vector<std::string> m_trigger_completion_characters,
    m_trigger_signature_help_characters;

  std::string m_first_trigger_character;
};

} // namespace lsp
} // namespace wex
