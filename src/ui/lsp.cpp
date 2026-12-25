////////////////////////////////////////////////////////////////////////////////
// Name:      lsp.cpp
// Purpose:   Implementation of ui lsp methods.
// Author:    Anton van Wezenbeek
// Copyright: (c) 2026 Anton van Wezenbeek
////////////////////////////////////////////////////////////////////////////////

#include <algorithm>
#include <ranges>

#include <boost/algorithm/string.hpp>
#include <boost/url.hpp>
#include <wex/core/core.h>
#include <wex/core/log.h>
#include <wex/factory/stc-undo.h>
#include <wex/syntax/indicator.h>
#include <wex/syntax/lexers.h>
#include <wx/infobar.h>
#include <wx/menu.h>
#include <wx/msgdlg.h>

#include "lsp.h"

namespace wex
{
path make_path_skip_uri(const std::string& uri)
{
  const boost::urls::url u(uri);
  return path(u.path());
}

void set_lsp_code_actions(wex::frame* frame, const code_actions_t* actions)
{
  size_t actions_done{0};

  std::stringstream ss;

  ss << " action.edits: " << actions->changes.size();

  for (const auto& change : actions->changes)
  {
    ss << " changes: " << change.second.size();

    const auto& file(change.first);
    const auto& changes(change.second);

    if (auto* stc = frame->open_file(make_path_skip_uri(file)); stc != nullptr)
    {
      stc_undo undo(stc);

      for (const auto& each : changes | std::views::reverse)
      {
        log::trace("set_lsp_code_actions") << file << each.log() << ss.str();
        each.replace_target(stc);
        actions_done++;
      }
    }
  }

  log::status("applied") << actions_done << "quick fix(es)";

  delete actions;
}

void set_lsp_completions(
  syntax::stc*         stc,
  const completions_t* completions,
  wex::frame*          frame)
{
  const auto         wsp = stc->WordStartPosition(stc->GetCurrentPos(), true);
  const std::string& filter(stc->GetTextRange(wsp, stc->GetCurrentPos()));

  if (
    !filter.empty() || frame->lsp_clients_trigger_completion(
                         frame->lsp_clients_find(stc->path()),
                         std::string(1, stc->GetCharAt(wsp))))
  {
    const char  separator = 3;
    std::string auto_complete_list;

    for (const auto& comp : completions->elements)
    {
      if (comp.insert_text.starts_with(filter))
      {
        auto_complete_list += comp.insert_text + separator;
      }
    }

    if (!auto_complete_list.empty())
    {
      const auto old(stc->AutoCompGetSeparator());
      stc->AutoCompSetSeparator(separator);
      stc->AutoCompShow(stc->GetCurrentPos() - wsp, auto_complete_list);
      stc->AutoCompSetSeparator(old);
    }
    else
    {
      stc->AutoCompCancel();
    }
  }
}

void set_lsp_diagnostics(syntax::stc* stc, const diagnostics_t* diagnostics)
{
  stc->AnnotationSetVisible(wxSTC_ANNOTATION_HIDDEN);
  stc->SetIndicatorCurrent(indicator::IND_ERROR);
  stc->IndicatorClearRange(0, stc->GetTextLength());
  stc->AnnotationClearAll();

  for (const auto& diag : *diagnostics)
  {
    stc->set_indicator(
      indicator(indicator::IND_ERROR),
      stc->PositionFromLine(diag.range.start.line),
      stc->GetLineEndPosition(diag.range.end.line));

    stc->AnnotationSetText(
      diag.range.start.line,
      lexer().align_text(
        diag.message + " (" + std::to_string(static_cast<int>(diag.severity)) +
        ")"));
  }

  delete diagnostics;
}

void set_lsp_hover(wex::frame* frame, syntax::stc* stc, const hover_t* hover)
{
  if (stc->popup_menu_is_shown())
  {
    return;
  }

  auto text(hover->contents.substr(1, hover->contents.size() - 2));
  boost::algorithm::replace_all(text, "\\n", "\n");
  frame->calltip_show(
    stc->get_word_at_pos(hover->pos.to_pos(stc)) + " Information",
    hover->pos.to_pos(stc),
    text,
    stc);
}

void set_lsp_inactive_regions(
  wex::frame*                  frame,
  const inactive_regions_item* item)
{
  if (
    auto* stc = dynamic_cast<syntax::stc*>(
      frame->open_file(make_path_skip_uri(item->uri)));
    stc != nullptr)
  {
    if (
      const indicator ind(indicator::IND_INACTIVE_CODE);
      lexers::get()->get_indicator(ind).apply(stc))
    {
      stc->IndicatorSetAlpha(ind.number(), 80);
      stc->IndicatorSetOutlineAlpha(ind.number(), 0);

      for (const auto& range : item->ranges)
      {
        stc->set_indicator(
          indicator(wex::indicator::IND_INACTIVE_CODE),
          stc->PositionFromLine(range.start.line),
          stc->GetLineEndPosition(range.end.line));
      }
    }
  }

  delete item;
}

void set_lsp_location(wex::frame* frame, const location_item_t* locations)
{
  for (const auto& loc : *locations)
  {
    data::control control;

    if (!loc.range.empty())
    {
      control.line(loc.range.start.line + 1);
      control.col(loc.range.start.character + 1);
      control.end_line(loc.range.end.line + 1);
      control.end_col(loc.range.end.character + 1);
    }

    const data::stc data(control);

    frame->open_file(make_path_skip_uri(loc.uri), data);
  }

  delete locations;
}

void set_lsp_on_type(
  wex::frame*                      frame,
  syntax::stc*                     stc,
  const on_type_formatting_item_t* items)
{
  // the items should first be sorted, because the language server
  // may return them in any order
  on_type_formatting_item_t sorted_items(items->begin(), items->end());

  std::ranges::sort(
    sorted_items,
    [stc](const auto& a, const auto& b)
    {
      return a.range.start.to_pos(stc) < b.range.start.to_pos(stc);
    });

  int        caret_delta = 0;
  const auto caret       = stc->GetCurrentPos();

  // apply the sorted items to the stc, and in reverse order to avoid messing
  // up the positions of the remaining items.
  // Only edit updates after the caret should contribute to
  // cursor movement. See review comment in pull request 128:
  // https://github.com/antonvw/wex/pull/1288
  for (const auto& item : sorted_items | std::views::reverse)
  {
    const auto delta(item.replace_target(stc));

    if (const auto start = item.range.start.to_pos(stc); start <= caret)
    {
      caret_delta += delta;
    }
  }

  stc->SetCurrentPos(caret + caret_delta);
  stc->SelectNone();
}

// see also set_lsp_code_actions, that uses a reverse view,
// perhaps combine these at some time
void set_lsp_rename(wex::frame* frame, const workspace_edit_item* edit)
{
  size_t edits_done{0};

  for (const auto& [uri, edits] : edit->changes)
  {
    if (auto* stc = frame->open_file(make_path_skip_uri(uri)); stc != nullptr)
    {
      stc_undo undo(stc);
      auto     sorted_edits(edits);

      std::ranges::sort(
        sorted_edits,
        [stc](const auto& a, const auto& b)
        {
          return a.range.start.to_pos(stc) > b.range.start.to_pos(stc);
        });

      for (const auto& each : sorted_edits)
      {
        each.replace_target(stc);
        edits_done++;
      }
    }
  }

  log::status("renamed") << edits_done << " occurrence(s)";

  delete edit;
}

void set_lsp_response_error(wxWindow* parent, const response_error_item* item)
{
  wxMessageBox(item->message, response_error_item::error_code(item->code));

  log("lsp response error") << item->message;
}

void set_lsp_show_message(wxWindow* parent, const show_message_item* item)
{
  if (!item->is_show)
  {
    switch (item->type)
    {
      case show_message_item::DEBUG:
        log::debug(item->message);
        break;
      case show_message_item::ERRORS:
        log(item->message);
        break;
      case show_message_item::INFO:
        log::info(item->message);
        break;
      case show_message_item::LOG:
        log::trace(item->message);
        break;
      case show_message_item::WARNING:
        log::warning(item->message);
        break;
      default:
        log("unhandled lsp show_message type") << static_cast<int>(item->type);
    }
  }
  else
  {
    auto* info = new wxInfoBar(parent);
    info->ShowMessage(item->message);
  }

  delete item;
}

void set_lsp_signature_help(factory::stc* stc, const signature_help_item* item)
{
  if (!item->is_error && !item->signatures.empty())
  {
    const auto sig = item->active_signature;
    const auto par = item->active_parameter;

    if (const auto& sp(item->signatures[sig].parameters); !sp.empty())
    {
      const auto& label = item->signatures[sig].label.substr(
        sp[par].label_start,
        sp[par].label_end - sp[par].label_start);

      stc->CallTipShow(stc->GetCurrentPos(), label);
    }
  }

  delete item;
}
} // namespace wex
