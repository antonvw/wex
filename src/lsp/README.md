# LSP Implementation Guide for wex

## Overview

This library contains Language Server Process classes for wex.
It uses the ui and predecessor wex libraries.

LSP enables integration with language servers, providing features:

- Code completion
- Code formatting
- Diagnostics (errors, warnings, hints)
- Find references
- Hover information
- Jump to declaration / definition
- Rename refactoring
- Signature help information

### Design Principles

- **Integration with existing infrastructure:**
  - Uses `boost::process` for process management
  - Leverage `boost.JSON` for JSON-RPC protocol
  - Uses existing UI components for diagnostics display

- **Event-driven architecture:**
   - Async communication with language servers
   - wxWidgets event system for notifications

- **Extensible design:**
   - Support multiple language servers, configurable by
     changing the wex-lexers.xml, and a Set LSP Server dialog

## Implementation

**Key classes:**
- library wex::core lsp.h offers the base lsp data structs
  for message types for request/response/notification

- library wex::ui
  - adds LSP menu items to invoke LSP methods from wex::lsp
    using virtual methods

  - connects the events from the wex::lsp lib to
    implement the ui LSP changes

- library wex::lsp
  - client managing communication to the LSP server
  - the received methods from wex::ui all result in writes to the server,
    and received reads from the server are sent as events to the 
    wex::ui

## JSON-RPC Example

```cpp
// Sending a request
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "initialize",
  "params": {
    "processId": 1234,
    "rootPath": "/home/user/project",
    "capabilities": {}
  }
}

// Receiving a response
{
  "jsonrpc": "2.0",
  "id": 1,
  "result": {
    "capabilities": {
      "hoverProvider": true,
      "completionProvider": {"triggerCharacters": ["."]},
      "definitionProvider": true
    }
  }
}

// Receiving a notification
{
  "jsonrpc": "2.0",
  "method": "textDocument/publishDiagnostics",
  "params": {
    "uri": "file:///home/user/project/main.cpp",
    "diagnostics": [{
      "range": {"start": {"line": 5, "character": 10}, "end": {...}},
      "severity": 1,
      "message": "Variable not declared"
    }]
  }
}
```

## References

- [LSP Specification](https://microsoft.github.io/language-server-protocol/specifications/lsp/3.17/specification/)
- [LSP Examples](https://github.com/microsoft/language-server-protocol/tree/gh-pages/_specifications)
- [JSON-RPC 2.0 Spec](https://www.jsonrpc.org/specification)
