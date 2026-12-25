////////////////////////////////////////////////////////////////////////////////
// Name:      test-lsp.cpp
// Purpose:   Unit tests for LSP core methods
// Author:    Anton van Wezenbeek
// Copyright: (c) 2026 Anton van Wezenbeek
////////////////////////////////////////////////////////////////////////////////

#include <wex/core/log-none.h>
#include <wex/core/lsp.h>
#include <wex/test/test.h>
#include <wx/frame.h>

#include "test-lsp-item.h"

void shared_test(
  wxStyledTextCtrl*                        stc,
  const wex::code_action_edit_change_item& item)
{
  CAPTURE(item.new_text);
  REQUIRE(item.range.start.to_pos(stc) == 10);
  REQUIRE(item.range.end.to_pos(stc) == 14);
  REQUIRE(item.new_text == "formatted");
  REQUIRE(item.replace_target(stc) == 5);
  REQUIRE(stc->GetText() == "This is a formatted string for editing");
}

TEST_CASE("wex::lsp")
{
  auto frame = new wxFrame(nullptr, wxID_ANY, "test");
  frame->Show();

  auto* stc = new wxStyledTextCtrl(frame);

  SECTION("workspace_edit_item")
  {
    const auto obj = string_to_json(R"(
      {
        "changes": {
          "file:///project/one.cpp": [{
            "range": {
              "start": {"line": 1, "character": 2},
              "end": {"line": 1, "character": 5}
            },
            "newText": "renamed"
          }]
        },
        "documentChanges": [{
          "textDocument": {
            "uri": "file:///project/two.cpp",
            "version": 1
          },
          "edits": [{
            "range": {
              "start": {"line": 3, "character": 0},
              "end": {"line": 3, "character": 4}
            },
            "newText": "renamed"
          }]
        }]
      })");

    const wex::workspace_edit_item item(obj);
    REQUIRE(item.changes.size() == 2);
    REQUIRE(item.changes.at("file:///project/one.cpp").size() == 1);
    REQUIRE(item.changes.at("file:///project/two.cpp").size() == 1);
    REQUIRE(
      item.changes.at("file:///project/two.cpp").front().new_text == "renamed");
  }

  SECTION("code_action_item")
  {
    const std::string text = R"(
    {
    "id": 3,
    "jsonrpc": "2.0",
    "result": [{
        "arguments": [{
            "changes": {
              "file:///Users/anton/wex/src/ex/vi/vi.cpp": [
                {
                  "newText": "",
                  "range": {
                    "end": {
                      "character": 0,
                      "line": 22
                    },
                    "start": {
                      "character": 0,
                      "line": 21
                    }
                  }
                }
              ]
            }
        }],
        "command": "clangd.applyFix",
        "title": "Apply fix: remove #include directive"
      }]
    }
    )";

    const auto parsed = boost::json::parse(text);
    auto       obj    = parsed.as_object();

    wex::json_rpc_message msg;
    msg.result_array = obj["result"].as_array();
    wex::code_action_item item(msg);

    REQUIRE(item.changes.size() == 1);
  }

  SECTION("completion_item_element")
  {
    const auto obj(string_to_json("{\"range\":{\
         \"end\":{\"character\":30,\"line\":1153},\
         \"start\":{\"character\":19,\"line\":1151}}}"));

    wex::completion_item_element item(obj);
    REQUIRE(item.insert_text.empty());
    REQUIRE(item.kind == 0);
    REQUIRE(item.detail.empty());
    REQUIRE(item.documentation.empty());
  }

  SECTION("completion_item")
  {
    wex::completion_item item(wex::position_item(0, 0), boost::json::object());

    REQUIRE(item.pos.line == 0);
    REQUIRE(item.pos.character == 0);
  }

  SECTION("diagnostic_item")
  {
    const auto obj(string_to_json("{\
      \"range\": {\
        \"start\": { \"line\": 3, \"character\": 10 },\
        \"end\":   { \"line\": 4, \"character\": 15 }\
      },\
      \"severity\": 1,\
      \"code\": \"TS2345\",\
      \"source\": \"typescript\",\
      \"message\": \"Argument of type 'string' is not assignable to parameter of type 'number'.\"\
    }"));

    wex::diagnostic_item item(obj);
    REQUIRE(item.range.start.line == 3);
    REQUIRE(item.range.start.character == 10);
    REQUIRE(item.range.end.line == 4);
    REQUIRE(item.range.end.character == 15);
  }

  SECTION("hover_item")
  {
    const auto obj(string_to_json("{\
      \"contents\": {\
        \"kind\": \"markdown\",\
        \"value\": \"### add(a, b)\\n\\nAdds two numbers and returns the result\"\
      },\
      \"range\": {\
        \"start\": { \"line\": 10, \"character\": 2 },\
        \"end\":   { \"line\": 10, \"character\": 5 }\
      }\
    }"));

    wex::hover_item item(obj);
    CAPTURE(item.contents);
    REQUIRE(item.contents.starts_with("\"### add"));
    REQUIRE(item.kind == "markdown");
  }

  SECTION("inactive_regions_item")
  {
    wex::inactive_regions_item item(test_inactive_regions());
    CAPTURE(item.uri);
    REQUIRE(item.ranges.size() == 1);
    REQUIRE(item.ranges[0].start.line == 1);
  }

  SECTION("json_to_string")
  {
    const auto obj(string_to_json("{\
      \"range\": {\
        \"start\": { \"line\": \"0\", \"character\": 10 },\
        \"mid\": { \"line\": 0, \"character\": 10 },\
        \"end\": { \"line\": 1, \"character\": 14 }\
      },\
      \"line2\": \"5\",\
      \"newText\": \"formatted\"\
      }"));

    wex::log_none off;

    REQUIRE(wex::json_to_string(obj, "ewText").empty());
    REQUIRE(wex::json_to_string(obj, "range").empty());
    REQUIRE(wex::json_to_string(obj, "line").empty());
    REQUIRE(wex::json_to_string(obj, "line2") == "5");
    REQUIRE(wex::json_to_string(obj, "newText") == "formatted");
  }

  SECTION("location_item")
  {
    const auto obj(string_to_json("{\
       \"uri\": \"file:///project/src/utils.ts\",\
       \"range\": {\
         \"start\": { \"line\": 10, \"character\": 2 },\
         \"end\": { \"line\": 11, \"character\": 5 }\
       }}"));

    wex::location_item item(obj);
    REQUIRE(item.uri == "file:///project/src/utils.ts");
    REQUIRE(item.range.start.line == 10);
    REQUIRE(item.range.start.character == 2);
    REQUIRE(item.range.end.line == 11);
    REQUIRE(item.range.end.character == 5);
  }

  SECTION("position_item")
  {
    const wex::position_item item;
    REQUIRE(item.line == 0);
    REQUIRE(item.character == 0);
    REQUIRE(item.to_pos(stc) == 0);
    REQUIRE(item.empty());

    stc->SetText("xx\nxx yy zz aa bb cc");
    stc->DocumentEnd();
    const wex::position_item item2(stc);
    REQUIRE(item2.line == 1);
    REQUIRE(item2.character == 17);
    REQUIRE(!item2.empty());

    stc->SetTargetRange(0, 25);
    REQUIRE(stc->SearchInTarget("cc") == 18);
    stc->SetSelection(stc->GetTargetStart(), stc->GetTargetEnd());
    const wex::position_item item3(stc);
    REQUIRE(item3.line == 1);
    REQUIRE(item3.character == 15);
  }

  SECTION("range_item")
  {
    wex::range_item item;
    REQUIRE(item.start.line == 0);
    REQUIRE(item.start.character == 0);
    REQUIRE(item.end.line == 0);
    REQUIRE(item.end.character == 0);
    REQUIRE(item.empty());

    item.set_target(stc);
    REQUIRE(stc->GetTargetStart() == 0);
    REQUIRE(stc->GetTargetEnd() == 0);

    const auto obj(string_to_json("{\"range\":{\
         \"end\":{\"character\":30,\"line\":1153},\
         \"start\":{\"character\":19,\"line\":1151}}}"));

    REQUIRE(item.set(obj));
    REQUIRE(item.start.line == 1151);
    REQUIRE(item.start.character == 19);
    REQUIRE(item.end.line == 1153);
    REQUIRE(item.end.character == 30);
    REQUIRE(!item.empty());
  }

  SECTION("response_error_item")
  {
    const std::string text = R"foo(
    {"code":-32001,
     "message":"invalid name: the chosen name xxxx is not a valid identifier"}
    )foo";

    const auto parsed = boost::json::parse(text);
    auto       obj    = parsed.as_object();

    wex::response_error_item item(obj);

    REQUIRE(item.code == -32001);
    REQUIRE(
      item.message ==
      "invalid name: the chosen name xxxx is not a valid identifier");
    REQUIRE(
      wex::response_error_item::error_code(-32002) == "ServerNotInitialized");
  }

  SECTION("shared")
  {
    const auto obj(string_to_json("{\
      \"range\": {\
        \"start\": { \"line\": 0, \"character\": 10 },\
        \"end\": { \"line\": 0, \"character\": 14 }\
      },\
      \"newText\": \"formatted\"\
      }"));

    stc->SetText("This is a test string for editing");

    SECTION("code_action_edit_change_item")
    {
      wex::code_action_edit_change_item item(obj);
      shared_test(stc, item);
    }

    SECTION("on_type_formatting")
    {
      wex::on_type_formatting_item item(obj);
      shared_test(stc, item);
    }
  }

  SECTION("show_message_item")
  {
    const auto obj(string_to_json("{\
      \"type\": 1,\
      \"message\": \"Build succeeded in 1.24s\"\
    }"));

    wex::show_message_item item(obj);
    REQUIRE(item.type == 1);
    REQUIRE(item.is_show);
    CAPTURE(item.message);
    REQUIRE(item.message.starts_with("Build succ"));
  }

  SECTION("signature_help")
  {
    const std::string text = R"foo(
    {
      "signatures": [
        {
          "label": "sendMessage(text: string, retries: number)",
          "parameters": [
            { "label": [10,30], "documentation": "Message to send."},
            { "label": [32,40], "documentation": "Number of retry attempts." }
          ]
        }
      ],
      "activeSignature": 0,
      "activeParameter": 1
    }
    )foo";

    const auto parsed = boost::json::parse(text);
    auto       obj    = parsed.as_object();

    wex::signature_help_item item(obj);
    REQUIRE(item.active_signature == 0);
    REQUIRE(item.active_parameter == 1);
    REQUIRE(item.signatures.size() == 1);
    REQUIRE(item.signatures.front().label.starts_with("sendMessage"));
    REQUIRE(item.signatures.front().parameters.size() == 2);
    REQUIRE(item.signatures.front().parameters.front().label_start == 10);
    REQUIRE(
      item.signatures.front().parameters.front().documentation ==
      "Message to send.");
  }
}
