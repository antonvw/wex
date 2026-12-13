////////////////////////////////////////////////////////////////////////////////
// Name:      test-lexer-lsp-server-attribs.cpp
// Purpose:   Implementation for wex unit testing
// Author:    Anton van Wezenbeek
// Copyright: (c) 2026 Anton van Wezenbeek
////////////////////////////////////////////////////////////////////////////////

#include <pugixml.hpp>
#include <wex/syntax/lexer-lsp-server-attribs.h>
#include <wex/test/test.h>

TEST_CASE("wex::lsp_server_attribs")
{
  wex::lsp_server_attributes attribs;

  SECTION("constructor")
  {
    REQUIRE(attribs.name().empty());
    REQUIRE(!attribs.log());
    REQUIRE(attribs.arguments().empty());
    REQUIRE(attribs.path().empty());
  }

  SECTION("parse")
  {
    pugi::xml_document doc;

    REQUIRE(doc.load_string("\
    <lexer name=\"cpp\"\
      lsp=\"clangd\"\
      lsp-log=\"true\"\
      lsp-args=\"--log=error; --space\"\
      lsp-path=\"bin/clangd\">\
    </lexer>"));

    auto node = doc.document_element();
    attribs.parse(&node);
    REQUIRE(attribs.name() == "clangd");
    REQUIRE(attribs.log());
    REQUIRE(attribs.arguments().front() == "--log=error");
    REQUIRE(attribs.arguments().back() == "--space");
    REQUIRE(attribs.path() == "bin/clangd");
  }
}
