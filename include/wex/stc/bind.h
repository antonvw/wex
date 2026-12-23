////////////////////////////////////////////////////////////////////////////////
// Name:      bind.h
// Purpose:   Declaration of bind id's
// Author:    Anton van Wezenbeek
// Copyright: (c) 2020-2026 Anton van Wezenbeek
////////////////////////////////////////////////////////////////////////////////

#pragma once

#include <wx/defs.h>

namespace wex::id
{
enum stc
{
  beautify = wxID_HIGHEST + 1,
  diff_checkout,
  diff_next,
  diff_previous,
  edge_clear,
  edge_set,
  eol_dos,
  eol_unix,
  eol_mac,
  fold_all,
  hex,
  hex_dec_calltip,
  lowercase,
  // range
  lsp_declaration,
  lsp_definition,
  lsp_find_references,
  lsp_implementation,
  lsp_location,
  lsp_rename,
  lsp_quick_fix,
  lsp_quick_fix_all,
  //
  margin_text_author,
  margin_text_blame_revision,
  margin_text_blame_revision_previous,
  margin_text_date,
  margin_text_hide,
  margin_text_id,
  marker_next,
  marker_previous,
  open_link,
  open_mime,
  open_www,
  show_hash,
  show_properties,
  toggle_fold,
  unfold_all,
  uppercase,
  vi_command,
  zoom_in,
  zoom_out,
};
} // namespace wex::id
