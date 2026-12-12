////////////////////////////////////////////////////////////////////////////////
// Name:      event-key.cpp
// Purpose:   Implementation of class event_key
// Author:    Anton van Wezenbeek
// Copyright: (c) 2026 Anton van Wezenbeek
////////////////////////////////////////////////////////////////////////////////

#ifndef __WXMSW__
#include <X11/keysym.h>
#endif

#include <wex/ui/event-key.h>

wex::event_key::event_key(int code)
  : m_key_code(code)
{
}

// Without this code pressing a tilde (on gtk, osx is ok, but
// does no harm, results in a dead tilde char, activated by
// pressing a second tilde.
std::string wex::event_key::dead_key_convert() const
{
  switch (m_key_code)
  {
#ifndef __WXMSW__
    case XK_dead_tilde:
      return "~";
    case XK_dead_grave:
      return "`";
    case XK_dead_acute:
      return "'";
    case XK_dead_diaeresis:
      return "\"";
    case XK_dead_circumflex:
      return "^";
#endif
    default:
      return {};
  }
}

bool wex::event_key::is_dead_key() const
{
#ifndef __WXMSW__
  return m_key_code >= XK_dead_grave && m_key_code <= XK_dead_currency;
#endif

  return false;
}
