////////////////////////////////////////////////////////////////////////////////
// Name:      test-event-key.cpp
// Purpose:   Implementation for wex unit testing
// Author:    Anton van Wezenbeek
// Copyright: (c) 2026 Anton van Wezenbeek
////////////////////////////////////////////////////////////////////////////////

#ifndef __WXMSW__
#include <X11/keysym.h>
#endif

#include <wex/test/test.h>
#include <wex/ui/event-key.h>

TEST_CASE("wex::event_key")
{
  SECTION("normal")
  {
    wex::event_key ek(WXK_SPACE);

    REQUIRE(!ek.is_dead_key());
    REQUIRE(ek.dead_key_convert().empty());
  }

#ifndef __WXMSW__
  SECTION("dead")
  {
    wex::event_key ek(XK_dead_tilde);

    REQUIRE(ek.is_dead_key());
    REQUIRE(ek.dead_key_convert() == "~");
  }
#endif
}
