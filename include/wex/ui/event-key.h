////////////////////////////////////////////////////////////////////////////////
// Name:      event-key.h
// Purpose:   Declaration of class event_key
// Author:    Anton van Wezenbeek
// Copyright: (c) 2026 Anton van Wezenbeek
////////////////////////////////////////////////////////////////////////////////

#pragma once

#include <wx/event.h>

namespace wex
{
/// Offers a class to convert some raw key code events.
class event_key
{
public:
  /// Constructor, provide key code.
  explicit event_key(int raw_key_code);

  /// Converts some dead keys to a string.
  std::string dead_key_convert() const;

  /// Returns true if this is a dead key (X11 term).
  bool is_dead_key() const;

private:
  const long m_key_code;
};
}; // namespace wex
