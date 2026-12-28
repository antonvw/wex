////////////////////////////////////////////////////////////////////////////////
// Name:      lsp.h
// Purpose:   Implementation of frame ui lsp methods.
// Author:    Anton van Wezenbeek
// Copyright: (c) 2026 Anton van Wezenbeek
////////////////////////////////////////////////////////////////////////////////

#include <wex/core/lsp.h>
#include <wex/syntax/stc.h>
#include <wex/ui/frame.h>

namespace wex
{
/// Returns a path from a uri, with any percent‐escapes in the string decoded.
path make_path_skip_uri(const std::string& uri);

/// Sets lsp code actions (quick fixes).
void set_lsp_code_actions(
  /// the frame to show actions in
  wex::frame* frame,
  /// the code actions to set
  const code_actions_t* actions);

/// Applies a workspace edit returned by a rename request.
void set_lsp_rename(
  /// the frame to apply edits in
  wex::frame* frame,
  /// the workspace edit to apply
  const workspace_edit_item* edit);

/// Sets lsp completions.
void set_lsp_completions(
  /// the stc to set completions on
  syntax::stc* stc,
  /// the completions to set
  const completions_t* completions,
  /// the frame to get trigger characters from
  wex::frame* frame);

/// Sets lsp diagnostics.
void set_lsp_diagnostics(
  /// the stc to set diagnostics on
  syntax::stc* stc,
  /// the diagnostics to set
  const diagnostics_t* diagnostics);

/// Sets lsp hover.
void set_lsp_hover(
  /// the frame to open files in
  wex::frame* frame,
  /// the stc to set hover on
  syntax::stc* stc,
  /// the hover to set
  const hover_t* hover);

/// Sets lsp inactive regions.
void set_lsp_inactive_regions(
  /// the frame to open files in
  wex::frame* frame,
  /// the regions to set
  const inactive_regions_item* item);

/// Sets lsp locations.
void set_lsp_location(
  /// the frame to open files in
  wex::frame* frame,
  /// the locations to set
  const location_item_t* locations);

/// Sets lsp on type formatting.
void set_lsp_on_type(
  /// the frame to open files in
  wex::frame* frame,
  /// the stc to set on type formatting on
  syntax::stc* stc,
  /// the on type formatting items to set
  const on_type_formatting_item_t* items);

/// Sets lsp error message.
void set_lsp_response_error(
  /// the parent window
  wxWindow* parent,
  /// the response error item to show
  const response_error_item* item);

/// Sets lsp show message.
void set_lsp_show_message(
  /// the parent window
  wxWindow* parent,
  /// the show message item to set
  const show_message_item* item);

/// Sets lsp signature help.
void set_lsp_signature_help(
  /// the stc to set signature help for
  factory::stc* stc,
  /// the signature_help_item
  const signature_help_item* item);

} // namespace wex
