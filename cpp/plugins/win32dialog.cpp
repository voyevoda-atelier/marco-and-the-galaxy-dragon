#include "ncbind.hpp"

#define NCB_MODULE_NAME TJS_W("win32dialog.dll")

// Win32 dialog templates cannot be shown on the supported platforms. Besides
// messageBox, this script class gives the members that wrapper scripts
// (wamsoft's win32dialog.tjs, k2compat) touch while being loaded or created,
// so that they load: the Header/Items/Bitmap sub-classes and an open() that
// reports the dialog as cancelled.
static void InitPlugin_WIN32Dialog() {
    TVPExecuteScript(TJS_W(
        "class WIN32Dialog {\n"
        "  class Header { function Header() {} function store() {}"
        "    property dlgItems { getter { return 0; } setter(v) {} } }\n"
        "  class Items { function Items() {} function store() {} }\n"
        "  class Bitmap { function Bitmap(layer) {} }\n"
        "  function WIN32Dialog(owner) {}\n"
        "  function finalize() {}\n"
        "  function messageBox(message, caption, type) {"
        "    return !System.inform(message, caption, 2); }\n"
        "  function open(window) { return 2; }\n" // IDCANCEL
        "  function close(result) {}\n"
        "  function store() {}\n"
        "  function loadResource() {}\n"
        "}"));
}

NCB_PRE_REGIST_CALLBACK(InitPlugin_WIN32Dialog);
