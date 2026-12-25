////////////////////////////////////////////////////////////////////////////////
// Name:      lsp-frame-bind.cpp
// Purpose:   Implementation of frame::bind_lsp.
// Author:    Anton van Wezenbeek
// Copyright: (c) 2026 Anton van Wezenbeek
////////////////////////////////////////////////////////////////////////////////

#include <wex/core/core.h>
#include <wex/factory/bind.h>
#include <wex/ui/defs.h>

#include "lsp.h"

#define LSP_HANDLE(TYPE, FUNCTION)                                             \
  {[=, this](const wxCommandEvent& event)                                      \
   {                                                                           \
     if (                                                                      \
       auto* item = static_cast<TYPE*>(event.GetClientData());                 \
       item != nullptr)                                                        \
     {                                                                         \
       FUNCTION(this, item);                                                   \
     }                                                                         \
   }}

#define LSP_HANDLE_OPEN(TYPE, FUNCTION)                                        \
  [=, this](const wxCommandEvent& event)                                       \
  {                                                                            \
    data::stc data;                                                            \
    data.allow_change_page(false);                                             \
    if (                                                                       \
      auto* stc = open_file(make_path_skip_uri(event.GetString()), data);      \
      stc != nullptr)                                                          \
    {                                                                          \
      auto* item = static_cast<TYPE*>(event.GetClientData());                  \
      FUNCTION(this, dynamic_cast<syntax::stc*>(stc), item);                   \
      delete item;                                                             \
    }                                                                          \
  }

void wex::frame::bind_lsp()
{
  bind(this).command(
    {{[=, this](const wxCommandEvent& event)
      {
        auto* item = static_cast<code_actions_t*>(event.GetClientData());

        if (item != nullptr && !item->changes.empty())
        {
          set_lsp_code_actions(this, item);
        }
      },
      ID_LSP_CODE_ACTION},

     {[=, this](const wxCommandEvent& event)
      {
        auto* item = static_cast<completions_t*>(event.GetClientData());

        if (
          auto* stc = open_file(make_path_skip_uri(event.GetString()));
          stc != nullptr)
        {
          set_lsp_completions(dynamic_cast<syntax::stc*>(stc), item, this);
        }

        delete item;
      },
      ID_LSP_CODE_COMPLETION},

     {LSP_HANDLE(location_item_t, set_lsp_location), ID_LSP_DECLARATION},

     {LSP_HANDLE(location_item_t, set_lsp_location), ID_LSP_DEFINITION},

     {LSP_HANDLE(location_item_t, set_lsp_location), ID_LSP_FIND_REFERENCES},

     {[=, this](const wxCommandEvent& event)
      {
        auto* item = static_cast<diagnostics_t*>(event.GetClientData());

        if (
          const path& cur(make_path_skip_uri(event.GetString())); is_open(cur))
        {
          if (auto* stc = open_file(cur); stc != nullptr)
          {
            set_lsp_diagnostics(dynamic_cast<syntax::stc*>(stc), item);
          }
        }
        else
        {
          delete item;
        }
      },
      ID_LSP_DIAGNOSTICS},

     {[=, this](const wxCommandEvent& event)
      {
        set_lsp_response_error(
          static_cast<response_error_item*>(event.GetClientData()));
      },
      ID_LSP_RESPONSE_ERROR},

     {LSP_HANDLE_OPEN(on_type_formatting_item_t, set_lsp_on_type),
      ID_LSP_FORMAT},

     {LSP_HANDLE_OPEN(hover_t, set_lsp_hover), ID_LSP_HOVER},

     {LSP_HANDLE(location_item_t, set_lsp_location), ID_LSP_IMPLEMENTATION},

     {[=, this](const wxCommandEvent& event)
      {
        if (
          auto* item = static_cast<workspace_edit_item*>(event.GetClientData());
          item != nullptr)
        {
          set_lsp_rename(this, item);
        }
      },
      ID_LSP_RENAME},

     {[=, this](const wxCommandEvent& event)
      {
        if (
          auto* item = static_cast<workspace_edit_item*>(event.GetClientData());
          item != nullptr)
        {
          set_lsp_rename(this, item);
        }
      },
      ID_LSP_RENAME},

     {[=, this](const wxCommandEvent& event)
      {
        if (
          auto* item = static_cast<show_message_item*>(event.GetClientData());
          item != nullptr)
        {
          set_lsp_show_message(this, item);
        }
      },
      ID_LSP_SHOW_MESSAGE},

     {[=, this](const wxCommandEvent& event)
      {
        set_lsp_signature_help(
          get_stc(),
          static_cast<signature_help_item*>(event.GetClientData()));
      },
      ID_LSP_SIGNATURE_HELP}

    });
}
