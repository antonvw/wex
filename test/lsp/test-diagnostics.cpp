////////////////////////////////////////////////////////////////////////////////
// Name:      diagnostics-test.cpp
// Purpose:   Unit tests for LSP diagnostics storage
// Author:    Anton van Wezenbeek
// Copyright: (c) 2026 Anton van Wezenbeek
////////////////////////////////////////////////////////////////////////////////

#include <wex/lsp/diagnostics.h>
#include <wex/test/test.h>

TEST_CASE("wex::lsp::diagnostics")
{
  wex::lsp::diagnostics diags;

  SECTION("add_and_get")
  {
    wex::diagnostic_item d(
      wex::range_item(),
      "Error: undeclared variable",
      wex::severity_t::ERRORS);

    diags.add("file:///test.cpp", d);

    auto result = diags.get("file:///test.cpp");
    REQUIRE(result.size() == 1);
    REQUIRE(result[0].message == "Error: undeclared variable");
    REQUIRE(result[0].severity == wex::severity_t::ERRORS);
    REQUIRE(result[0].source.empty());
  }

  SECTION("clear")
  {
    wex::diagnostic_item d(wex::range_item(), "Test diagnostic");
    diags.add("file:///test.cpp", d);

    diags.clear("file:///test.cpp");

    REQUIRE(diags.get("file:///test.cpp").empty());
  }

  SECTION("multiple_documents")
  {
    wex::diagnostic_item d1(wex::range_item(), "Error in file1"),
      d2(wex::range_item(), "Error in file2");

    diags.add("file:///file1.cpp", d1);
    diags.add("file:///file2.cpp", d2);

    REQUIRE(diags.get("file:///file1.cpp").size() == 1);
    REQUIRE(diags.get("file:///file2.cpp").size() == 1);
    REQUIRE(diags.get("file:///file1.cpp")[0].message == "Error in file1");
    REQUIRE(diags.get("file:///file2.cpp")[0].message == "Error in file2");
  }

  SECTION("severity_levels")
  {
    wex::diagnostic_item d_error(
      wex::range_item(),
      "This is an error",
      wex::severity_t::ERRORS),
      d_warning(
        wex::range_item(),
        "This is a warning",
        wex::severity_t::WARNING),
      d_info(wex::range_item(), "This is info"),
      d_hint(wex::range_item(), "This is a hint", wex::severity_t::HINT);

    diags.add("file:///test.cpp", d_error);
    diags.add("file:///test.cpp", d_warning);
    diags.add("file:///test.cpp", d_info);
    diags.add("file:///test.cpp", d_hint);

    auto results = diags.get("file:///test.cpp");
    REQUIRE(results.size() == 4);
    REQUIRE(results[0].severity == wex::severity_t::ERRORS);
    REQUIRE(results[1].severity == wex::severity_t::WARNING);
    REQUIRE(results[2].severity == wex::severity_t::INFO);
    REQUIRE(results[3].severity == wex::severity_t::HINT);
  }
}
