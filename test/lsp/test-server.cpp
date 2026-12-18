////////////////////////////////////////////////////////////////////////////////
// Name:      test-server.cpp
// Purpose:   Unit tests for LSP server
// Author:    Anton van Wezenbeek
// Copyright: (c) 2026 Anton van Wezenbeek
////////////////////////////////////////////////////////////////////////////////

#include <wex/lsp/client.h>
#include <wex/lsp/server.h>
#include <wex/syntax/lexers.h>
#include <wex/test/test.h>

TEST_CASE("wex::lsp::server")
{
  wex::lexers::get()->load_document();
  wex::lsp::client client(wex::lexer("cpp"));

  SECTION("constructor")
  {
    wex::lsp::server server(&client);

    REQUIRE(!server.running());
    REQUIRE(!server.write("xxx"));
  }

  SECTION("setup")
  {
    wex::lsp::server server(&client);

    REQUIRE(server.setup());
    REQUIRE(server.running());
    REQUIRE(server.write("xxx"));
    server.request_stop();
    REQUIRE(!server.running());
    REQUIRE(!server.write("xxx"));
  }
}
