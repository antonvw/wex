////////////////////////////////////////////////////////////////////////////////
// Name:      lsp.cpp
// Purpose:   Implementation of classes related to Language Server Protocol
//            support in wex.
// Author:    Anton van Wezenbeek
// Copyright: (c) 2026 Anton van Wezenbeek
////////////////////////////////////////////////////////////////////////////////

#include <boost/algorithm/string.hpp>
#include <utility>

#include <wex/core/log.h>
#include <wex/core/lsp.h>

namespace wex
{
template <typename T>
void set_container(
  const std::string&         name,
  const boost::json::object& obj,
  std::vector<T>&            container)
{
  if (auto tc = obj.if_contains(name); tc && tc->is_array())
  {
    std::ranges::transform(
      tc->as_array(),
      std::back_inserter(container),
      [](const auto& i)
      {
        return i.as_object();
      });
  }
}

std::string
json_to_string(const boost::json::value& val, const std::string& key)
{
  try
  {
    return val.is_object() && val.as_object().contains(key) ?
             val.at(key).as_string().c_str() :
             std::string();
  }
  catch (const std::exception& e)
  {
    log(e) << "wex::json_to_string" << key;
  }

  return std::string();
}

code_action_item::code_action_item(const json_rpc_message& msg)
{
  std::vector<code_action_edit_item> edits;

  for (const auto& item : msg.result_array)
  {
    // kind and command not yet used
    const auto& title(json_to_string(item, "title"));

    for (const auto& sub : item.at("arguments").as_array())
    {
      if (!title.contains("remove all"))
      {
        edits.emplace_back(sub.as_object());
      }
    }
  }

  for (auto& edit : edits)
  {
    for (auto& [url, change] : edit.changes)
    {
      changes[url].append_range(change);
    }
  }
}

std::stringstream code_action_item::log() const
{
  std::stringstream ss;

  ss << "changes size: " << changes.size();

  return ss;
}

code_action_edit_change_item::code_action_edit_change_item(
  const range_item& rnge,
  std::string       nw_text)
  : range(rnge)
  , new_text(std::move(nw_text))
{
}

std::stringstream code_action_edit_change_item::log() const
{
  std::stringstream ss;

  ss << "new_text: " << new_text << range.log().str();

  return ss;
}

int code_action_edit_change_item::replace_target(wxStyledTextCtrl* stc) const
{
  range.set_target(stc);
  const int old_target_size = stc->GetTargetText().size();
  return stc->ReplaceTarget(new_text) - old_target_size;
}

code_action_edit_item::code_action_edit_item(const boost::json::object& obj)
{
  const auto add_edits =
    [this](const std::string& uri, const boost::json::value& edits_value)
  {
    std::vector<code_action_edit_change_item> ones;

    for (const auto& edit_value : edits_value.as_array())
    {
      ones.emplace_back(edit_value.as_object());
    }

    changes[uri].append_range(ones);
  };

  if (const auto it = obj.if_contains("changes"); it && it->is_object())
  {
    for (const auto& [uri, edits] : it->as_object())
    {
      add_edits(std::string(uri.data(), uri.size()), edits);
    }
  }

  if (const auto it = obj.if_contains("documentChanges"); it && it->is_array())
  {
    for (const auto& change : it->as_array())
    {
      if (
        change.is_object() && change.as_object().contains("textDocument") &&
        change.as_object().contains("edits"))
      {
        const auto& text_document =
          change.as_object().at("textDocument").as_object();
        if (
          const auto uri = text_document.if_contains("uri");
          uri && uri->is_string())
        {
          add_edits(uri->as_string().c_str(), change.as_object().at("edits"));
        }
      }
    }
  }
}

code_action_edit_change_item::code_action_edit_change_item(
  const boost::json::object& obj)
  : new_text(json_to_string(obj, "newText"))
  , range(obj)
{
}

completion_item::completion_item(
  const position_item&       p,
  const boost::json::object& obj)
  : pos(p)
{
  if (!obj.empty())
  {
    elements.reserve(obj.at("items").as_array().size());

    for (const auto& item : obj.at("items").as_array())
    {
      elements.emplace_back(item.as_object());
    }
  }
}

completion_item_element::completion_item_element(std::string text)
  : insert_text(std::move(text))
{
}

completion_item_element::completion_item_element(const boost::json::object& obj)
  : insert_text(boost::algorithm::trim_copy(json_to_string(obj, "insertText")))
  , detail(json_to_string(obj, "detail"))
  , kind(obj.contains("kind") ? obj.at("kind").as_int64() : 0)
{
  if (obj.contains("documentation"))
  {
    // The documentation is an array, not yet handled
    // documentation =
  }
}

diagnostic_item::diagnostic_item(
  const range_item& r,
  std::string       msg,
  severity_t        s)
  : range(r)
  , message(std::move(msg))
  , severity(s)
{
}

diagnostic_item::diagnostic_item(const boost::json::object& obj)
  : range(obj)
  , code(json_to_string(obj, "code"))
  , message(json_to_string(obj, "message"))
  , source(json_to_string(obj, "source"))
  , severity(static_cast<wex::severity_t>(obj.at("severity").as_int64()))
{
}

std::stringstream diagnostic_item::log() const
{
  std::stringstream ss;

  ss << range.log().str() << " message: " << message << " code: " << code;

  return ss;
}

hover_item::hover_item(const position_item& p, std::string c)
  : pos(p)
  , contents(std::move(c))
{
}

hover_item::hover_item(const boost::json::object& obj)
{
  const auto& con(obj.at("contents"));
  const auto& val(con.at("value").as_string());

  contents = boost::json::serialize(val);
  kind     = json_to_string(con, "kind");
}

inactive_regions_item::inactive_regions_item(const boost::json::object& obj)
  : uri(obj.at("textDocument").at("uri").as_string().data())
{
  if (obj.contains("regions"))
  {
    for (const auto& region : obj.at("regions").as_array())
    {
      range_item ri;
      ri.start = region.at("start").as_object();
      ri.end   = region.at("end").as_object();
      ranges.emplace_back(ri);
    }
  }
  else
  {
    log("inactive_regions_item") << boost::json::serialize(obj);
  }
}

location_item::location_item(std::string u, const range_item& r)
  : uri(std::move(u))
  , range(r)
{
}

location_item::location_item(const boost::json::object& obj)
  : range(obj)
  , uri(obj.at("uri").as_string().data())
{
}

on_type_formatting_item::on_type_formatting_item(
  const range_item& rnge,
  std::string       nw_text)
  : code_action_edit_change_item(rnge, std::move(nw_text))
{
}

on_type_formatting_item::on_type_formatting_item(const boost::json::object& obj)
  : code_action_edit_change_item(obj)
{
}

parameter_information_item::parameter_information_item(
  const boost::json::object& obj)
  : documentation(json_to_string(obj, "documentation"))
{
  const auto& label = obj.at("label").as_array();

  label_start = label.at(0).as_int64();
  label_end   = label.at(1).as_int64();
}

position_item::position_item(int l, int c)
  : line(l)
  , character(c)
{
}

int set_char_pos(wxStyledTextCtrl* stc, int line)
{
  int pos;

  if (const auto current(stc->GetSelectionStart()); current != -1)
  {
    pos = current;
  }
  else
  {
    pos = stc->GetCurrentPos();
  }

  return pos - stc->PositionFromLine(line);
}

position_item::position_item(wxStyledTextCtrl* stc)
  : line(stc->LineFromPosition(stc->GetCurrentPos()))
  , character(set_char_pos(stc, line))
{
}

position_item::position_item(const boost::json::object& obj)
  : line(obj.at("line").as_int64())
  , character(obj.at("character").as_int64())
{
}

bool position_item::empty() const
{
  return line == 0 && character == 0;
}

boost::json::object position_item::json_object() const
{
  boost::json::object obj;

  obj["line"]      = line;
  obj["character"] = character;

  return obj;
}

std::stringstream position_item::log() const
{
  std::stringstream ss;

  ss << "line: " << line << " char: " << character;

  return ss;
}

int position_item::to_pos(wxStyledTextCtrl* stc) const
{
  return stc->PositionFromLine(line) + character;
}

range_item::range_item(const position_item& strt, const position_item& nd)
  : start(strt)
  , end(nd)
{
}

range_item::range_item(const boost::json::object& obj)
{
  set(obj);
}

bool range_item::empty() const
{
  return start.empty() && end.empty();
}

boost::json::object range_item::json_object() const
{
  boost::json::object obj;

  obj["start"] = start.json_object();
  obj["end"]   = end.json_object();

  return obj;
}

std::map<int, std::string> response_error_item::error_codes = {
  {-32700, "ParseError"},
  {-32600, "InvalidRequest"},
  {-32601, "MethodNotFound"},
  {-32602, "InvalidParams"},
  {-32603, "InternalError"},
  {-32002, "ServerNotInitialized"},
  {-32001, "UnknownErrorCode"},
  {-32803, "RequestFailed"},
  {-32802, "ServerCancelled"},
  {-32801, "ContentModified"},
  {-32800, "RequestCancelled"}};

response_error_item::response_error_item(const boost::json::object& obj)
  : message(json_to_string(obj, "message"))
  , code(obj.at("code").as_int64())
{
}

std::string response_error_item::error_code(int code)
{
  if (auto it = error_codes.find(code); it != error_codes.end())
  {
    return it->second;
  }

  return "Unknown error";
}

bool range_item::set(const boost::json::object& obj)
{
  if (!obj.contains("range"))
  {
    return false;
  }

  const auto& ro = obj.at("range");

  start = position_item(ro.at("start").as_object());
  end   = position_item(ro.at("end").as_object());

  return true;
}

std::stringstream range_item::log() const
{
  std::stringstream ss;

  ss << "start: " << start.log().str() << " end: " << end.log().str();

  return ss;
}

show_message_item::show_message_item(
  std::string msg,
  message_t   t,
  bool        is_show_item)
  : type(t)
  , message(std::move(msg))
  , is_show(is_show_item)
{
}

show_message_item::show_message_item(
  const boost::json::object& obj,
  bool                       is_show_item)
  : type(
      obj.contains("type") ?
        static_cast<show_message_item::message_t>(obj.at("type").as_int64()) :
        show_message_item::INFO)
  , is_show(is_show_item)
  , message(json_to_string(obj, "message"))
{
}

signature_help_item::signature_help_item(const boost::json::object& obj)
  : active_parameter(
      obj.contains("activeParameter") ? obj.at("activeParameter").as_int64() :
                                        0)
  , active_signature(
      obj.contains("activeSignature") ? obj.at("activeSignature").as_int64() :
                                        0)
{
  set_container("signatures", obj, signatures);

  if (!signatures.empty())
  {
    if (active_signature >= signatures.size())
    {
      log("lsp signature-help signature too large")
        << active_signature << signatures.size()
        << " in: " << boost::json::serialize(obj);
      is_error = true;
    }
    else if (
      const auto& as(signatures[active_signature]);
      active_parameter >= as.parameters.size() && !as.parameters.empty())
    {
      log("lsp signature-help parameter too large")
        << active_parameter << as.parameters.size()
        << " in: " << boost::json::serialize(obj);
      is_error = true;
    }
  }
}

signature_information_item::signature_information_item(
  const boost::json::object& obj)
  : documentation(json_to_string(obj, "message"))
  , label(json_to_string(obj, "label"))
{
  set_container("parameters", obj, parameters);
}

workspace_edit_item::workspace_edit_item(const boost::json::object& obj)
{
  code_action_edit_item edit(obj);
  changes = std::move(edit.changes);
}

} // namespace wex
