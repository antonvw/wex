////////////////////////////////////////////////////////////////////////////////
// Name:      client.cpp
// Purpose:   Implementation of class wex::lsp::client
// Author:    Anton van Wezenbeek
// Copyright: (c) 2026 Anton van Wezenbeek
////////////////////////////////////////////////////////////////////////////////

#include <wex/core/config.h>
#include <wex/core/log.h>
#include <wex/lsp/client.h>
#include <wex/lsp/util.h>
#include <wex/syntax/lexers.h>
#include <wex/ui/defs.h>

#include <expected>
#include <utility>

#include <boost/process.hpp>

namespace wex
{
std::expected<boost::filesystem::path, std::string>
find_lsp_executable(const lexer& l)
{
  for (const auto& exe : std::vector<std::string>(
         {l.lsp_server_attribs().path(), l.lsp_server_attribs().name()}))
  {
    if (!exe.empty())
    {
      if (
        const auto& val(boost::process::environment::find_executable(exe));
        !val.empty())
      {
        return val;
      }

      return std::unexpected{exe};
    }
  }

  return std::unexpected{"empty lsp exe"};
}

boost::json::object make_object(
  const wex::path&     path,
  const position_item& p,
  bool                 include_declaration = false)
{
  boost::json::object params, text_doc, pos(p.json_object());

  text_doc["uri"] = path.uri();

  params["position"]     = pos;
  params["textDocument"] = text_doc;

  if (
    include_declaration && config(_("lsp.Find includes declaration")).get(true))
  {
    const auto context = boost::json::parse("{\"includeDeclaration\": true}");
    params["context"]  = context;
  }

  return params;
}

boost::json::array make_content_changes(
  const wex::path&   path,
  const lsp::client& cl,
  const range_item&  r,
  const std::string& text)
{
  boost::json::object obj;

  obj["range"]   = r.json_object();
  obj["version"] = cl.version(path.uri());
  obj["text"]    = text;

  boost::json::array content_changes{obj};

  return content_changes;
}

boost::json::object make_text_doc_identifier(const wex::path& path)
{
  boost::json::object obj;

  obj["uri"] = path.uri();

  return obj;
}

boost::json::object make_text_doc_item(
  const wex::path&   path,
  const lsp::client& cl,
  const std::string& text)
{
  boost::json::object obj;

  obj["uri"]        = path.uri();
  obj["languageId"] = cl.language_id();
  obj["version"]    = cl.version(path.uri());
  obj["text"]       = text;

  return obj;
}

namespace lsp
{
client::client(lexer lexer, wxEvtHandler* event_handler)
  : m_lexer(std::move(lexer))
  , m_rpc(event_handler)
  , m_event_handler(event_handler)
{
}

bool client::code_action(const wex::path& path, const range_item& range)
{
  if (!m_initialized)
  {
    return false;
  }

  boost::json::object params, text_doc, context;
  text_doc["uri"]        = path.uri();
  params["range"]        = range.json_object();
  params["textDocument"] = text_doc;

  boost::json::array diagnostics;

  // check whether confirmed range is within diagnostic range
  for (const auto& diagnostic : m_rpc.get_diagnostics().get(path.uri()))
  {
    const bool in_range = diagnostic.range.start.line >= range.start.line &&
                          diagnostic.range.end.line <= range.end.line;

    if (in_range)
    {
      boost::json::object diag;
      diag["range"]    = diagnostic.range.json_object();
      diag["message"]  = diagnostic.message;
      diag["severity"] = static_cast<int>(diagnostic.severity);

      if (!diagnostic.code.empty())
      {
        diag["code"] = diagnostic.code;
      }

      if (!diagnostic.source.empty())
      {
        diag["source"] = diagnostic.source;
      }

      diagnostics.emplace_back(diag);
    }
  }

  log::trace("code_action request") << diagnostics.size();

  context["diagnostics"] = diagnostics;

  boost::json::array only;
  only.emplace_back("quickfix");
  context["only"]   = only;
  params["context"] = context;

  return write(
    m_rpc.encode_request("textDocument/codeAction", params),
    [=, this](const json_rpc_message& msg)
    {
      auto* actions = new code_actions_t(msg);

      if (actions->changes.empty())
      {
        delete actions;
        log("lsp::code_action") << "no quick fixes returned by server";
      }
      else
      {
        log::trace("code_action response") << actions->changes.size();
        queue_event(m_event_handler, path.uri(), ID_LSP_CODE_ACTION, actions);
      }
    });
}

bool client::completion(
  const wex::path&     path,
  const position_item& pos,
  const std::string&   trigger,
  bool                 is_incomplete)
{
  if (!m_initialized)
  {
    return false;
  }

  // LSP Methods Implementation
  // send textDocument/completion request
  auto                obj(make_object(path, pos));
  boost::json::object context;

  if (!trigger.empty())
  {
    context["triggerCharacter"] = trigger;
    context["triggerKind"]      = 2;
  }
  else
  {
    context["triggerKind"] = (is_incomplete ? 3 : 1);
  }

  obj["context"] = context;

  return m_capabilities.support(capabilities::CAP_COMPLETION) &&
         write(
           m_rpc.encode_request("textDocument/completion", obj),
           [=, this](const json_rpc_message& msg)
           {
             if (msg.result.contains("items"))
             {
               queue_event(
                 m_event_handler,
                 path.uri(),
                 ID_LSP_CODE_COMPLETION,
                 new completions_t(pos, msg.result));
             }
           });
}

bool client::declaration(const wex::path& path, const position_item& pos)
{
  return m_capabilities.support(capabilities::CAP_DECLARATION) &&
         location(path, pos, ID_LSP_DECLARATION, "textDocument/declaration");
}

bool client::definition(const wex::path& path, const position_item& pos)
{
  return m_capabilities.support(capabilities::CAP_DEFINITION) &&
         location(path, pos, ID_LSP_DEFINITION, "textDocument/definition");
}

bool client::did_change(
  const wex::path&   path,
  const range_item&  range,
  const std::string& text)
{
  if (path.empty())
  {
    log("did_change on empty path");
    return false;
  }

  m_uri_versions[path.uri()] = version(path.uri()) + 1;

  // LSP Methods Implementation
  // send textDocument/didChange notification
  boost::json::object params, text_doc;
  text_doc["uri"]          = path.uri();
  params["textDocument"]   = text_doc;
  params["contentChanges"] = make_content_changes(path, *this, range, text);

  log::trace("did_change") << path << "range:" << range << "text:" << text
                           << "version:" << version(path.uri());

  return write(m_rpc.encode_notification("textDocument/didChange", params));
}

bool client::did_close(const wex::path& path)
{
  if (!path.file_exists())
  {
    return false;
  }

  // LSP Methods Implementation
  // send textDocument/didClose notification
  boost::json::object params, text_doc;
  text_doc["uri"]        = path.uri();
  params["textDocument"] = text_doc;

  return write(m_rpc.encode_notification("textDocument/didClose", params));
}

bool client::did_open(const wex::path& path, const std::string& text)
{
  if (!m_uri_versions.contains(path.uri()))
  {
    m_uri_versions[path.uri()] = 1;
  }

  // LSP Methods Implementation
  // send textDocument/didOpen notification
  boost::json::object params;
  params["textDocument"] = make_text_doc_item(path, *this, text);

  return write(m_rpc.encode_notification("textDocument/didOpen", params));
}

bool client::did_save(const wex::path& path)
{
  // LSP Methods Implementation
  // send textDocument/didSave notification
  boost::json::object params, text_doc;
  text_doc["uri"]        = path.uri();
  params["textDocument"] = text_doc;

  return write(m_rpc.encode_notification("textDocument/didSave", params));
}

const std::string& client::extensions() const
{
  return m_lexer.extensions();
}

bool client::find_references(const wex::path& path, const position_item& pos)
{
  return m_capabilities.support(capabilities::CAP_FIND_REFERENCES) &&
         location(path, pos, ID_LSP_FIND_REFERENCES, "textDocument/references");
}

bool client::hover(const wex::path& path, const position_item& pos)
{
  // LSP Methods Implementation
  // send textDocument/hover request
  return m_capabilities.support(capabilities::CAP_HOVER) &&
         path.file_exists() &&
         write(
           m_rpc.encode_request("textDocument/hover", make_object(path, pos)),
           [=, this](const json_rpc_message& msg)
           {
             if (msg.result.contains("contents"))
             {
               auto* hover = new hover_t(msg.result);
               hover->pos  = pos;

               queue_event(m_event_handler, path.uri(), ID_LSP_HOVER, hover);
             }
           });
}

bool client::implementation(const wex::path& path, const position_item& pos)
{
  return m_capabilities.support(capabilities::CAP_DEFINITION) &&
         location(
           path,
           pos,
           ID_LSP_IMPLEMENTATION,
           "textDocument/implementation");
}

bool client::initialize(const wex::path& root_path)
{
  if (!initialize_prepare())
  {
    return false;
  }

  // JSON-RPC Protocol Implementation
  // 1. Start process
  // 2. Send "initialize" request to server
  //    and parse server capabilities
  // 3. Send "initialized" notification

  boost::json::object params;
  params["processId"]    = boost::process::current_pid();
  params["rootPath"]     = root_path.string();
  params["capabilities"] = m_capabilities.client();

  m_listen_to_server = std::make_unique<listen_to_server>(this);

  return write(
    m_rpc.encode_request("initialize", params),
    [this](const json_rpc_message& msg)
    {
      if (msg.result.contains("capabilities"))
      {
        if (m_capabilities.set(msg.result.at("capabilities").as_object()))
        {
          log::info("lsp::capabilities")
            << m_lexer.lsp_server_attribs().name() << m_capabilities;
        }
        else
        {
          log("no capabilities supported on")
            << m_lexer.lsp_server_attribs().name();
        }

        if (!write(m_rpc.encode_notification("initialized")))
        {
          m_listen_to_server->request_stop();
          return false;
        }

        m_initialized = true;

        log::debug("lsp") << m_lexer.lsp_server_attribs().name()
                          << "initialized";
      }
      return m_initialized;
    });
}

bool client::initialize_prepare()
{
  const auto& exe(find_lsp_executable(m_lexer));

  if (!exe)
  {
    log("wex::lsp::client::initialize") << exe.error() << "not found";
    return false;
  }

  try
  {
    m_context = std::make_unique<boost::asio::io_context>();
    m_process = std::make_unique<boost::process::popen>(
      *m_context,
      exe.value(),
      m_lexer.lsp_server_attribs().arguments());
  }
  catch (std::exception& e)
  {
    log(e) << "wex::lsp::client::initialize"
           << m_lexer.lsp_server_attribs().name();
    return false;
  }

  return true;
}

bool client::is_running() const
{
  return m_process && m_process->running();
}

const std::string& client::language_id() const
{
  return m_lexer.scintilla_lexer();
}

bool client::location(
  const wex::path&     path,
  const position_item& pos,
  int                  id,
  const std::string&   method)
{
  return m_initialized && write(
    m_rpc.encode_request(
      method,
      make_object(path, pos, id == ID_LSP_FIND_REFERENCES)),
    [=, this](const json_rpc_message& msg)
    {
      auto* locations = new location_item_t;

      for (const auto& item : msg.result_array)
      {
        locations->emplace_back(item.as_object());
      }

      if (locations->empty())
      {
        delete locations;
      }
      else
      {
        queue_event(m_event_handler, path.uri(), id, locations);
      }
    });
}

const std::string& client::lsp_server() const
{
  return m_lexer.lsp_server_attribs().name();
}

bool client::on_type_formatting(
  const wex::path&     path,
  const position_item& pos,
  char                 c,
  bool                 use_tabs,
  int                  tab_size)
{
  // LSP Methods Implementation
  // send textDocument/onTypeFormatting request
  auto                obj(make_object(path, pos));
  boost::json::object options;
  obj["ch"]               = std::string(1, c);
  options["tabSize"]      = tab_size;
  options["insertSpaces"] = !use_tabs;
  obj["options"]          = options;

  return m_initialized && m_capabilities.support(capabilities::CAP_FORMATTING) &&
         write(
           m_rpc.encode_request("textDocument/onTypeFormatting", obj),
           [=, this](const json_rpc_message& msg)
           {
             auto* item = new on_type_formatting_item_t;

             for (const auto& elem : msg.result_array)
             {
               item->emplace_back(elem.as_object());
             }

             queue_event(m_event_handler, path.uri(), ID_LSP_FORMAT, item);
           });
}

bool client::shutdown()
{
  // JSON-RPC Protocol Implementation
  // 1. Send "shutdown" request
  // 2. Send "exit" notification
  // 3. Stop process

  if (m_listen_to_server != nullptr)
  {
    m_listen_to_server->request_stop();
  }

  if (m_process != nullptr)
  {
    m_process->terminate();
  }

  if (
    !m_initialized || !write(m_rpc.encode_request("shutdown")) ||
    !write(m_rpc.encode_notification("exit")))
  {
    return false;
  }

  m_initialized = false;
  m_uri_versions.clear();

  log::debug("lsp shutdown") << m_lexer.lsp_server_attribs().name();

  return true;
}

bool client::signature_help(const wex::path& path, const position_item& pos)
{
  // LSP Methods Implementation
  // send textDocument/signatureHelp request
  const auto& obj(make_object(path, pos));

  return m_initialized && m_capabilities.support(capabilities::CAP_SIGNATURE_HELP) &&
         write(
           m_rpc.encode_request("textDocument/signatureHelp", obj),
           [=, this](const json_rpc_message& msg)
           {
             auto* item = new signature_help_item(msg.result);

             queue_event(
               m_event_handler,
               path.uri(),
               ID_LSP_SIGNATURE_HELP,
               item);
           });

  return true;
}

int client::version(const std::string& uri) const
{
  if (const auto ver = m_uri_versions.find(uri); ver != m_uri_versions.end())
  {
    return ver->second;
  }

  return 0;
}

bool client::write(const std::string& text, response_handler resp)
{
  if (m_process == nullptr || !m_process->running())
  {
    return false;
  }

  if (boost::asio::write(*m_process, boost::asio::buffer(text)) != text.size())
  {
    log("wex::lsp::client::write")
      << m_lexer.lsp_server_attribs().name() << text;
    return false;
  }

  if (m_lexer.lsp_server_attribs().log())
  {
    log::info("lsp") << m_lexer.lsp_server_attribs().name() << "write" << text;
  }

  if (resp != nullptr && m_event_handler != nullptr)
  {
    m_rpc.register_handler(resp);
  }

  return true;
}
} // namespace lsp
} // namespace wex
