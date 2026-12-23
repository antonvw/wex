////////////////////////////////////////////////////////////////////////////////
// Name:      stc/bind.cpp
// Purpose:   Implementation of class wex::stc method bind_all
// Author:    Anton van Wezenbeek
// Copyright: (c) 2018-2026 Anton van Wezenbeek
////////////////////////////////////////////////////////////////////////////////

#include <boost/tokenizer.hpp>
#include <wex/common/util.h>
#include <wex/core/config.h>
#include <wex/core/core.h>
#include <wex/core/log.h>
#include <wex/factory/bind.h>
#include <wex/factory/sort.h>
#include <wex/lsp/client.h>
#include <wex/stc/beautify.h>
#include <wex/stc/bind.h>
#include <wex/stc/entry-dialog.h>
#include <wex/stc/link.h>
#include <wex/stc/stc.h>
#include <wex/syntax/lexer-props.h>
#include <wex/syntax/lexers.h>
#include <wex/syntax/path-lexer.h>
#include <wex/ui/debug-entry.h>
#include <wex/ui/defs.h>
#include <wex/ui/frame.h>
#include <wex/ui/frd.h>
#include <wex/ui/menu.h>
#include <wx/accel.h>
#include <wx/msgdlg.h>
#include <wx/numdlg.h>
#include <wx/persist/toplevel.h>
#include <wx/timer.h>

#include "util.h"

namespace wex
{
bool do_show_hash(stc* stc, const std::function<void(const std::string&)>& f)
{
  const auto line(stc->GetLineText(stc->GetCurrentLine()));

  if (regex r("commit ([a-z0-9]+$)"); r.match(line) > 0)
  {
    if (f)
    {
      f(r[0]);
    }

    return true;
  }

  return false;
}

void edit_control_char(stc* stc)
{
  if (stc->GetSelectedText().length() > 2)
  {
    return;
  }

  const std::string& caption = _("Enter Control Character");
  if (stc->is_hexmode())
  {
    return stc->get_hexmode().control_char_dialog(caption);
  }

  if (stc->GetReadOnly())
  {
    if (stc->GetSelectedText().length() == 1)
    {
      const char        value = stc->GetSelectedText().GetChar(0);
      std::stringstream stream;
      stream << "hex: " << std::hex << value << " dec: " << value;
      wxMessageBox(stream.str(), _("Control Character"));
    }
    return;
  }

  static int value = ' '; // don't use 0 as default as nullptr is not handled
  if (stc->GetSelectedText().length() == 1)
  {
    value = stc->GetSelectedText().GetChar(0);
  }
  int new_value;
  if (
    (new_value = static_cast<int>(wxGetNumberFromUser(
       _("Input") + " 0 - 255:",
       wxEmptyString,
       caption,
       value,
       0,
       255,
       stc))) < 0)
  {
    return;
  }

  if (stc->GetSelectedText().length() == 1)
  {
    if (value != new_value)
    {
      stc->ReplaceSelection(std::to_string(static_cast<char>(new_value)));
    }

    stc->SetSelection(stc->GetCurrentPos(), stc->GetCurrentPos() + 1);
  }
  else
  {
    char buffer[2];
    buffer[0] = static_cast<char>(new_value);
    buffer[1] = 0;

    if (stc->get_vi().is_active())
    {
      stc->get_vi().command(std::string(buffer, 2));
    }
    else
    {
      stc->AddTextRaw(buffer, 1);
    }

    stc->process_char(new_value);
  }

  value = new_value;
}

const std::string get_properties(
  const lexer_props&           l,
  const std::vector<property>& props,
  wxStyledTextCtrl*            stc)
{
  return std::ranges::fold_left(
    props,
    std::string(),
    [stc, l](const std::string& a, const property& b)
    {
      return a + l.make_key(b.name(), stc->GetProperty(b.name()));
    });
}

void marker_move(stc* stc, bool next)
{
  auto line = next ? stc->MarkerNext(stc->get_current_line() + 1, 0xFFFF) :
                     stc->MarkerPrevious(stc->get_current_line() - 1, 0xFFFF);

  if (line == -1)
  {
    line = next ? stc->MarkerNext(0, 0xFFFF) :
                  stc->MarkerPrevious(stc->get_line_count() - 1, 0xFFFF);
  }

  if (line != -1)
  {
    stc->goto_line(line);
  }
  else
  {
    log::status(_("No markers present"));
  }
}
} // namespace wex

void wex::stc::bind_all()
{
  m_frame->bind_accelerators(
    this,
    {{wxACCEL_CTRL, 'D', id::stc::hex_dec_calltip},
     {wxACCEL_CTRL, 'Y', wxID_REDO},
     {wxACCEL_CTRL, 'Z', wxID_UNDO},
     {wxACCEL_CTRL, '=', id::stc::zoom_in},
     {wxACCEL_CTRL, '-', id::stc::zoom_out},
     {wxACCEL_CTRL, '0', id::stc::marker_previous},
     {wxACCEL_CTRL, '9', id::stc::marker_next},
     {wxACCEL_CTRL, WXK_INSERT, wxID_COPY},
     {wxACCEL_NORMAL, WXK_F3, ID_EDIT_FIND_NEXT},
     {wxACCEL_NORMAL, WXK_F4, ID_EDIT_FIND_PREVIOUS},
     {wxACCEL_NORMAL, WXK_F7, id::stc::diff_next},
     {wxACCEL_NORMAL, WXK_F8, id::stc::diff_previous},
     {wxACCEL_NORMAL, WXK_F9, id::stc::fold_all},
     {wxACCEL_NORMAL, WXK_F10, id::stc::unfold_all},
     {wxACCEL_NORMAL, WXK_F11, id::stc::uppercase},
     {wxACCEL_NORMAL, WXK_F12, id::stc::lowercase},
     {wxACCEL_NORMAL, WXK_DELETE, wxID_DELETE},
     {wxACCEL_SHIFT, WXK_INSERT, wxID_PASTE},
     {wxACCEL_SHIFT, WXK_DELETE, wxID_CUT}},
    m_data.menu().test(data::stc::MENU_DEBUG));

  Bind(
    wxEVT_LEAVE_WINDOW,
    [this](wxMouseEvent& event)
    {
      m_timer_dwell->StartOnce(GetMouseDwellTime() + 5);

      Bind(
        wxEVT_TIMER,
        [=, this](const wxTimerEvent& event)
        {
          CallTipCancel();
        },
        m_timer_id);

      event.Skip();
    });

  bind_wx();

  const auto no_event = [=, this](auto action)
  {
    return [action = std::move(action)](const wxCommandEvent&)
    {
      action();
    };
  };

  const auto lsp_action = [=, this](auto action)
  {
    return no_event(
      [this, action]
      {
        if (auto* client = m_frame->lsp_clients_find(path()); client != nullptr)
        {
          if (const auto& text(get_selected_text()); !text.empty())
          {
            find_replace_data::get()->set_find_string(text);
          }

          action(*client);
        }
      });
  };

  bind(this).command(
    {{[=, this](const wxCommandEvent& event)
      {
        m_vi->command(event.GetString());
      },
      id::stc::vi_command},

     {[=, this](const wxCommandEvent& event)
      {
        clear(false);
      },
      wxID_CLEAR},

     {[=, this](const wxCommandEvent& event)
      {
        jump_action();
      },
      wxID_JUMP_TO},

     {[=, this](wxCommandEvent& event)
      {
        get_find_string();
        event.Skip();
      },
      wxID_FIND},

     {[=, this](wxCommandEvent& event)
      {
        get_find_string();
        event.Skip();
      },
      wxID_REPLACE},

     {[=, this](const wxCommandEvent& event)
      {
        sort_action(event);
      },
      wxID_SORT_ASCENDING},

     {[=, this](const wxCommandEvent& event)
      {
        sort_action(event);
      },
      wxID_SORT_DESCENDING},

     {[=, this](const wxCommandEvent& event)
      {
        m_frame->debug_exe(event.GetId() - ID_EDIT_DEBUG_FIRST, this);
      },
      ID_EDIT_DEBUG_FIRST},

     {[=, this](const wxCommandEvent& event)
      {
        file_action(event);
      },
      ID_EDIT_FILE_ACTION},

     {[=, this](const wxCommandEvent& event)
      {
        browser_search(get_selected_text());
      },
      id::stc::open_www},

     {[=, this](const wxCommandEvent& event)
      {
        link_open(link_t().set(LINK_OPEN));
      },
      id::stc::open_link},

     {[=, this](const wxCommandEvent& event)
      {
        show_properties();
      },
      id::stc::show_properties},

     {[=, this](const wxCommandEvent& event)
      {
        edit_control_char(this);
      },
      ID_EDIT_CONTROL_CHAR},

     {[=, this](const wxCommandEvent& event)
      {
        AnnotationSetText(get_current_line(), event.GetString());
      },
      ID_EDIT_DEBUG_VARIABLE},

     {[=, this](const wxCommandEvent& event)
      {
        show_ascii_value();
      },
      id::stc::hex_dec_calltip},

     {[=, this](const wxCommandEvent& event)
      {
        MultiEdgeClearAll();
      },
      id::stc::edge_clear},

     {[=, this](const wxCommandEvent& event)
      {
        MultiEdgeAddLine(GetColumn(GetCurrentPos()), GetEdgeColour());
      },
      id::stc::edge_set},

     {[=, this](const wxCommandEvent& event)
      {
        LowerCase();
      },
      id::stc::lowercase},

     {[=, this](const wxCommandEvent& event)
      {
        UpperCase();
      },
      id::stc::uppercase},
     {[=, this](const wxCommandEvent& event)
      {
        fold(true);
      },
      id::stc::fold_all},

     {[=, this](const wxCommandEvent& event)
      {
        beautify().stc(*this);
      },
      id::stc::beautify},

     {[=, this](const wxCommandEvent& event)
      {
        for (int i = 0; i < get_line_count(); i++)
        {
          EnsureVisible(i);
        }
      },
      id::stc::unfold_all},

     {[=, this](const wxCommandEvent& event)
      {
        m_data
          .flags(
            data::stc::window_t().set(data::stc::WIN_HEX),
            data::control::XOR)
          .inject();
      },
      id::stc::hex},

     {[=, this](const wxCommandEvent& event)
      {
        config("blame.author").toggle(true);
        m_frame->vcs_blame(this);
      },
      id::stc::margin_text_author},

     {[=, this](const wxCommandEvent& event)
      {
        blame_revision();
      },
      id::stc::margin_text_blame_revision},

     {[=, this](const wxCommandEvent& event)
      {
        blame_revision("~1");
      },
      id::stc::margin_text_blame_revision_previous},

     {[=, this](const wxCommandEvent& event)
      {
        config("blame.date").toggle(true);
        m_frame->vcs_blame(this);
      },
      id::stc::margin_text_date},

     {[=, this](const wxCommandEvent& event)
      {
        config("blame.id").toggle(false);
        m_frame->vcs_blame(this);
      },
      id::stc::margin_text_id},

     {[=, this](const wxCommandEvent& event)
      {
        reset_margins(margin_t().set(MARGIN_TEXT));
        m_margin_text_click = -1;
      },
      id::stc::margin_text_hide},

     {[=, this](const wxCommandEvent& event)
      {
        SetZoom(++m_zoom);
      },
      id::stc::zoom_in},

     {[=, this](const wxCommandEvent& event)
      {
        SetZoom(--m_zoom);
      },
      id::stc::zoom_out},

     {[=, this](const wxCommandEvent& event)
      {
        find_replace_data::get()->set_search_down(true);
        find_next();
      },
      ID_EDIT_FIND_NEXT},

     {[=, this](const wxCommandEvent& event)
      {
        find_replace_data::get()->set_search_down(false);
        find_next();
      },
      ID_EDIT_FIND_PREVIOUS},

     {[=, this](const wxCommandEvent& event)
      {
        vcs_clear_diffs();
      },
      ID_CLEAR_DIFFS},

     {[=, this](const wxCommandEvent& event)
      {
        const int line(GetCurrentLine());
        AnnotationClearLine(line);

        if (
          const auto& it = m_marker_identifiers.find(line);
          it != m_marker_identifiers.end())
        {
          MarkerDeleteHandle(it->second);
          m_marker_identifiers.erase(it);
        }

        m_diffs.checkout(line);
      },
      id::stc::diff_checkout},

     {[=, this](const wxCommandEvent& event)
      {
        if (m_diffs.next())
        {
          m_diffs.status();
        }
      },
      id::stc::diff_next},

     {[=, this](const wxCommandEvent& event)
      {
        if (m_diffs.prev())
        {
          m_diffs.status();
        }
      },
      id::stc::diff_previous},

     {[=, this](const wxCommandEvent& event)
      {
        if (auto* client = m_frame->lsp_clients_find(path()); client != nullptr)
        {
          const int        line = GetCurrentLine();
          const range_item item(
            {line, 0},
            {line, GetLineEndPosition(line) - PositionFromLine(line)});
          client->code_action(path(), item);
        }
      },
      id::stc::lsp_quick_fix},

     {[=, this](const wxCommandEvent& event)
      {
        if (auto* client = m_frame->lsp_clients_find(path()); client != nullptr)
        {
          const int        end = get_line_count() - 1;
          const range_item item(
            {0, 0},
            {end, GetLineEndPosition(end) - PositionFromLine(end)});
          client->code_action(path(), item);
        }
      },
      id::stc::lsp_quick_fix_all},

     {[=, this](const wxCommandEvent& event)
      {
        link_open(link_t().set(LINK_OPEN_MIME));
      },
      id::stc::open_mime},

     {[=, this](const wxCommandEvent& event)
      {
        do_show_hash(
          this,
          [&, this](const std::string& hash)
          {
            m_frame->vcs_execute(
              "show " + hash,
              std::vector<wex::path>{m_data.head_path()});
          });
      },
      id::stc::show_hash},

     {[=, this](const wxCommandEvent& event)
      {
        const auto level        = GetFoldLevel(get_current_line());
        const auto line_to_fold = (level & wxSTC_FOLDLEVELHEADERFLAG) ?
                                    get_current_line() :
                                    GetFoldParent(get_current_line());
        ToggleFold(line_to_fold);
      },
      id::stc::toggle_fold},

     {[=, this](const wxCommandEvent& event)
      {
        m_renamed.clear();

        m_frame->vcs_execute(
          event.GetId() - ID_EDIT_VCS_LOWEST - 1,
          std::vector<wex::path>{path().data()});
      },
      ID_EDIT_VCS_LOWEST},

     {[=, this](const wxCommandEvent& event)
      {
        marker_move(this, true);
      },
      id::stc::marker_next},

     {[=, this](const wxCommandEvent& event)
      {
        marker_move(this, false);
      },
      id::stc::marker_previous}});

  bind(this).command(
    {{lsp_action(
        [this](auto& client)
        {
          client.declaration(path(), position_item(this));
        }),
      id::stc::lsp_declaration},

     {lsp_action(
        [this](auto& client)
        {
          client.definition(path(), position_item(this));
        }),
      id::stc::lsp_definition},

     {lsp_action(
        [this](auto& client)
        {
          client.find_references(path(), position_item(this));
        }),
      id::stc::lsp_find_references},

     {lsp_action(
        [this](auto& client)
        {
          client.implementation(path(), position_item(this));
        }),
      id::stc::lsp_implementation},

     {lsp_action(
        [this](auto& client)
        {
          const auto& selected = get_selected_text();

          if (
            const auto& old_name =
              selected.empty() ? get_word_at_pos(GetCurrentPos()) : selected;
            !old_name.empty())
          {
            stc_entry_dialog dlg(
              old_name,
              _("New name:"),
              data::window().title(_("Rename Symbol")));
            wxPersistentRegisterAndRestore(&dlg, dlg.GetTitle());

            if (
              dlg.ShowModal() == wxID_OK && !dlg.get_stc()->get_text().empty())
            {
              if (
                const auto& new_name = dlg.get_stc()->get_text();
                new_name != old_name)
              {
                client.rename(path(), position_item(this), new_name);
              }
            }
          }
        }),
      id::stc::lsp_rename},

     // location intentionally maps to definition:
     {lsp_action(
        [this](auto& client)
        {
          client.definition(path(), position_item(this));
        }),
      id::stc::lsp_location}});

  bind(this).command(
    {{[=, this](const wxCommandEvent& event)
      {
        eol_action(event);
      },
      id::stc::eol_dos,
      id::stc::eol_mac}});

  // Bind hover events
  Bind(wxEVT_STC_DWELLSTART, &stc::on_dwell_start, this);
  Bind(wxEVT_STC_DWELLEND, &stc::on_dwell_end, this);

  bind_other();
}

void wex::stc::build_popup_menu(menu& menu)
{
  const auto& sel(get_selected_text());
  bool        annotation_allow_goto_definition = true;

  if (
    const auto annotation(AnnotationGetText(GetCurrentLine()).ToStdString());
    !annotation.empty())
  {
    if (regex r("(.*) \\(fix(es)? available\\)"); r.search(annotation) > 0)
    {
      if (const auto caption(r[0]); r.back() == "es")
      {
        menu.append(
          {{id::stc::lsp_quick_fix, "Fix " + truncate_middle(caption, 20)},
           {id::stc::lsp_quick_fix_all, "Fix All"}});
      }
      else
      {
        menu.append(
          {{id::stc::lsp_quick_fix, "Fix " + truncate_middle(caption, 20)}});
      }
    }
    else if (regex r("file not found \\("); r.search(annotation) == 0)
    {
      annotation_allow_goto_definition = false;
    }
  }

  if (
    get_current_line() == 0 && sel.empty() &&
    !lexers::get()->get_lexers().empty())
  {
    menu.append({{id::stc::show_properties, _("Properties")}});
  }

  if (GetEdgeMode() == wxSTC_EDGE_MULTILINE)
  {
    menu.append(
      {{},
       {id::stc::edge_set, _("Edge Column")},
       {id::stc::edge_clear, _("Edge Column Reset")}});
  }

  if (m_diffs.size() > 0 && current_line_contains_diff_marker())
  {
    menu.append({{id::stc::diff_checkout, _("Checkout Diff")}});
  }

  const bool added_link = build_popup_menu_link(menu);

  if (
    m_data.menu().test(data::stc::MENU_DEBUG) &&
    matches_one_of(path().extension(), m_frame->debug_entry()->extensions()))
  {
    m_frame->debug_add_menu(menu, true);
  }

  if (m_data.menu().test(data::stc::MENU_VCS))
  {
    if (get_lexer().scintilla_lexer() == "yaml")
    {
      if (do_show_hash(this, nullptr))
      {
        menu.append({{}, {id::stc::show_hash, _("show hash")}});
      }
    }

    if (path().file_exists() && m_frame->vcs_dir_exists(path()))
    {
      menu.append({{}, {path(), m_frame}});
    }
  }

  if (
    const auto& lnk(link().get_link_pairs(GetCurLine()));
    !sel.empty() || (!lnk.empty() && !added_link) ||
    !get_word_at_pos(GetCurrentPos()).empty())
  {
    if (
      const auto* client = m_frame->lsp_clients_find(path());
      client != nullptr && path().file_exists())
    {
      if (sel.empty() && !lnk.empty())
      {
        if (annotation_allow_goto_definition)
        {
          client->get_capabilities().append_menu(
            path(),
            &menu,
            {{lsp::capabilities::CAP_DEFINITION, id::stc::lsp_location},
             {lsp::capabilities::CAP_RENAME, id::stc::lsp_rename}});
        }
      }
      else
      {
        client->get_capabilities().append_menu(
          path(),
          &menu,
          {{lsp::capabilities::CAP_DECLARATION, id::stc::lsp_declaration},
           {lsp::capabilities::CAP_DEFINITION, id::stc::lsp_definition},
           {lsp::capabilities::CAP_FIND_REFERENCES,
            id::stc::lsp_find_references},
           {lsp::capabilities::CAP_RENAME, id::stc::lsp_rename}});
      }
    }
  }

  if (!get_vi().is_active() && GetTextLength() > 0)
  {
    menu.append({{}, {wxID_FIND}});
  }

  build_popup_menu_edit(menu);

  if (m_data.menu().test(data::stc::MENU_OPEN_WWW) && !sel.empty())
  {
    menu.append({{}, {id::stc::open_www, _("&Browse")}});
  }

  // Folding if nothing selected, property is set,
  // and we have a lexer.
  if (
    sel.empty() && GetProperty("fold") == "1" && get_lexer().is_ok() &&
    !get_lexer().scintilla_lexer().empty())
  {
    menu.append(
      {{},
       {id::stc::toggle_fold, _("&Toggle Fold\tCtrl+T")},
       {id::stc::fold_all, _("&Fold All Lines\tF9")},
       {id::stc::unfold_all, _("&Unfold All Lines\tF10")}});
  }
}

void wex::stc::build_popup_menu_edit(menu& menu)
{
  menu.append({{}, {menu_item::EDIT}});

  if (GetReadOnly())
  {
    return;
  }

  const bool  beautify_add(beautify().is_active() && !beautify().is_auto());
  const auto& sel(get_selected_text());

  if (!get_vi().is_active() && GetTextLength() > 0)
  {
    menu.append({{wxID_REPLACE}});
  }

  if (!sel.empty())
  {
    auto* menuSelection = new wex::menu(
      menu.style(),
      {{id::stc::uppercase, _("&Uppercase\tF11")},
       {id::stc::lowercase, _("&Lowercase\tF12")}});

    if (beautify_add)
    {
      menuSelection->append({{}, {id::stc::beautify, _("&Beautify")}});
    }

    if (get_number_of_lines(sel) > 1)
    {
      menuSelection->append(
        {{},
         {new wex::menu(
            menu.style(),
            {{wxID_SORT_ASCENDING}, {wxID_SORT_DESCENDING}}),
          _("&Sort")}});
    }

    menu.append({{}, {menuSelection, _("&Selection")}});
  }

  if (CanUndo() || CanRedo())
  {
    menu.append({{}});

    if (CanUndo())
    {
      menu.append({{wxID_UNDO}});
    }

    if (CanRedo())
    {
      menu.append({{wxID_REDO}});
    }
  }

  if (sel.empty() && m_diffs.size() > 0)
  {
    menu.append({{ID_CLEAR_DIFFS, _("Clear Diffs")}});
  }

  if (sel.empty() && beautify_add && beautify().is_supported(get_lexer()))
  {
    menu.append({{}, {id::stc::diff_checkout, _("&Beautify")}});
  }
}

bool wex::stc::build_popup_menu_link(menu& menu)
{
  const auto& sel(get_selected_text());
  bool        added = false;

  if (m_data.menu().test(data::stc::MENU_OPEN_LINK))
  {
    if (sel.empty() && link_open(link_t().set(LINK_OPEN_MIME).set(LINK_CHECK)))
    {
      menu.append({{}, {id::stc::open_mime, _("&Preview")}});
    }
    else if (
      std::string link;
      link_open(link_t().set(LINK_OPEN).set(LINK_CHECK), &link))
    {
      menu.append({{}, {id::stc::open_link, _("Open") + " " + link}});
      added = true;
    }
  }

  return added;
}

void wex::stc::check_brace()
{
  if (!config(_("stc.Show match")).get(true))
  {
    return;
  }

  if (is_hexmode())
  {
    m_hexmode.highlight_other();
  }
  else if (!check_brace(GetCurrentPos()))
  {
    check_brace(GetCurrentPos() - 1);
  }
}

bool wex::stc::check_brace(int pos)
{
  if (
    const auto brace_match = BraceMatch(pos);
    brace_match != wxSTC_INVALID_POSITION)
  {
    BraceHighlight(pos, brace_match);
    return true;
  }

  BraceHighlight(wxSTC_INVALID_POSITION, wxSTC_INVALID_POSITION);
  return false;
}

bool wex::stc::current_line_contains_diff_marker()
{
  return std::ranges::any_of(
    m_marker_diffs,
    [this](const auto& it)
    {
      return MarkerGet(get_current_line()) & (1 << it.number());
    });
}

void wex::stc::eol_action(const wxCommandEvent& event)
{
  if (GetReadOnly())
  {
    log::status(_("Document is readonly"));
  }
  else
  {
    if (is_hexmode())
    {
      log::status(_("Not allowed in hex mode"));
    }
    else
    {
      int eol_mode = wxSTC_EOL_LF; // default id::stc::eol_unix
      if (event.GetId() == id::stc::eol_dos)
      {
        eol_mode = wxSTC_EOL_CRLF;
      }
      else if (event.GetId() == id::stc::eol_mac)
      {
        eol_mode = wxSTC_EOL_CR;
      }

      ConvertEOLs(eol_mode);
      SetEOLMode(eol_mode);
      m_frame->update_statusbar(this, "PaneFileType");
    }
  }
}

void wex::stc::file_action(const wxCommandEvent& event)
{
  switch (event.GetInt())
  {
    case stc_file::FILE_LOAD:
      if (
        get_lexer().scintilla_lexer().empty() &&
        GetLength() < config("stc.max.Size lexer").get(1000000))
      {
        auto l(path_lexer(path()).lexer());

        // If not in visual mode, inform the rfw lexer.
        if (l.scintilla_lexer() == "rfw" && !is_visual())
        {
          l.add_keywords("EX", 1);
        }

        get_lexer().set(l);
        config_get();
      }

      guess_type_and_modeline();
      log::status(_("Opened")) << path();
      log::info("opened") << path();
      fold();

      // This is to take care that current dir follows page selection.
      // Which is convenient for git grep, ls etc. and opening from stc
      // window.
      path::current(path().data().parent_path());

      if (!m_data.inject())
      {
        properties_message();
      }
      // Remember, no EmptyUndoBuffer here, since the
      // lsp rename refactoring, as that as done before the FILE_LOAD,
      // and needs to be undone.
      break;

    case stc_file::FILE_LOAD_SYNC:
      EmptyUndoBuffer();
      use_modification_markers(true);

      if (!m_data.inject())
      {
        properties_message();
      }
      break;

    case stc_file::FILE_SAVE_AS:
      get_lexer().set(path_lexer(path()).lexer());
      SetName(path().string());
      [[fallthrough]];

    case stc_file::FILE_SAVE:
      SetReadOnly(path().is_readonly());
      marker_delete_all_change();
      log::status(_("Saved")) << path();
      log::info("saved") << path();
      break;
  }

  if (path_lexer(path()).lexer().language() == "xml")
  {
    if (
      const pugi::xml_parse_result result =
        pugi::xml_document().load_file(path().string().c_str());
      !result)
    {
      xml_error(path(), &result, this);
    }
  }
}

void wex::stc::filetype_menu()
{
  // The order here should be the same as the defines for wxSTC_EOL_CRLF.
  // So the FindItemByPosition can work
  auto* menu = new wex::menu(
    {{id::stc::eol_dos, "&DOS", menu_item::CHECK},
     {id::stc::eol_mac, "&Mac", menu_item::CHECK},
     {id::stc::eol_unix, "&Unix", menu_item::CHECK},
     {}});

  auto* hex = menu->AppendCheckItem(id::stc::hex, "&Hex");

  menu->FindItemByPosition(GetEOLMode())->Check();

  if (is_hexmode())
  {
    hex->Check();
  }

  PopupMenu(menu);

  delete menu;
}

void wex::stc::jump_action()
{
  if (is_hexmode())
  {
    m_hexmode.goto_dialog();
  }
  else if (
    static long val;
    (val = wxGetNumberFromUser(
       _("Input") + " 1 - " + std::to_string(get_line_count()) + ":",
       wxEmptyString,
       _("Enter Line Number"),
       m_data.control().line(), // initial value
       1,
       get_line_count(),
       this)) > 0)
  {
    m_data.control().line(val);
    data::stc(data::control().line(val)).set_stc(this).inject();
  }
}

void wex::stc::on_dwell_end(wxStyledTextEvent& event)
{
  if (CallTipActive())
  {
    CallTipCancel();
  }
}

void wex::stc::on_dwell_start(wxStyledTextEvent& event)
{
  if (
    auto* client = m_frame->lsp_clients_find(path());
    client != nullptr && get_selected_text().empty() &&
    event.GetPosition() != wxSTC_INVALID_POSITION)
  {
    const auto event_line(LineFromPosition(event.GetPosition()));
    client->hover(
      path(),
      position_item(
        event_line,
        event.GetPosition() - PositionFromLine(event_line)));
  }
}

void wex::stc::show_ascii_value(bool byte_only)
{
  if (CallTipActive())
  {
    CallTipCancel();
  }

  const auto pos = GetCurrentPos();

  if (byte_only)
  {
    const auto c(GetCharAt(pos));
    CallTipShow(pos, std::to_string(c));
    return;
  }

  if (is_hexmode())
  {
    CallTipShow(pos, get_hexmode().get_info());
    return;
  }

  const auto& sel  = get_selected_text();
  auto        word = (!sel.empty() ? sel : get_word_at_pos(pos));

  if (const auto& desc(describe_basefields(word)); !desc.empty())
  {
    CallTipShow(pos, desc);
    clipboard_add(desc);
  }
}

void wex::stc::show_properties()
{
  const std::string propnames(PropertyNames());
  const lexer_props l;
  auto properties = (!propnames.empty() ? l.make_section("Current properties") :
                                          std::string()) +
                    // Add current (global and lexer) properties.
                    get_properties(l, lexers::get()->properties(), this) +
                    get_properties(l, get_lexer().properties(), this);

  // Add available properties.
  if (!propnames.empty())
  {
    properties += "\n" + l.make_section("Available properties");

    for (const auto& it : boost::tokenizer<boost::char_separator<char>>(
           propnames,
           boost::char_separator<char>("\n")))
    {
      properties += l.make_key(it, GetProperty(it), DescribeProperty(it));
    }
  }

  if (m_prop_dialog == nullptr)
  {
    m_prop_dialog = new stc_entry_dialog(
      properties,
      std::string(),
      data::window().button(wxOK).title(_("Properties")),
      data::stc(data::window().size({400, 550})));
    m_prop_dialog->get_stc()->get_lexer().set(l);
    m_prop_dialog->get_stc()->get_vi().use(ex::mode_t::VISUAL);
  }
  else
  {
    m_prop_dialog->get_stc()->get_vi().mode().command();
    m_prop_dialog->get_stc()->set_text(properties);
  }

  m_prop_dialog->Show();
}

void wex::stc::sort_action(const wxCommandEvent& event)
{
  if (SelectionIsRectangle())
  {
    factory::sort(
      event.GetId() == wxID_SORT_ASCENDING ?
        factory::sort::sort_t() :
        factory::sort::sort_t().set(factory::sort::SORT_DESCENDING))
      .selection(this);
  }
  else if (
    const auto pos(wxGetNumberFromUser(
      _("Input") + ":",
      wxEmptyString,
      _("Enter Sort Position"),
      GetColumn(GetCurrentPos()),
      1,
      std::max(GetColumn(GetLineEndPosition(get_current_line())), 80),
      this));
    pos > 0)
  {
    factory::sort(
      event.GetId() == wxID_SORT_ASCENDING ?
        factory::sort::sort_t() :
        factory::sort::sort_t().set(factory::sort::SORT_DESCENDING),
      pos - 1)
      .selection(this);
  }
}

void wex::stc::unified_diff_clear()
{
  std::ranges::for_each(
    m_marker_diffs,
    [this](const auto& it)
    {
      MarkerDeleteAll(it.number());
    });

  AnnotationClearAll();
  IndicatorClearRange(0, GetTextLength() - 1);
  m_marker_identifiers.clear();
}

void wex::stc::vcs_clear_diffs()
{
  if (m_diffs.size() > 0)
  {
    unified_diff_clear();

    m_diffs.clear();
    m_diffs.status();
  }
}
