"""Cap the size of a POST body before the framework reads it.

WebServer's own _parseRequest mallocs and reads a POST body, plain or url
encoded, entirely into heap before any handler of ours runs, sized to
whatever the client's own Content-Length header declares. requireAuth
never gets a chance to refuse a large one first, because the memory is
already spent by the time it would run. The framework version this project
pins gives no hook to refuse it first.

This patches Parsing.cpp in place, right before readBytesWithTimeout, to
answer 413 and close the connection before it allocates anything for a
plain or url encoded body over core/web_limits.h's
WEB_MAX_POST_BODY_BYTES. Multipart uploads never reach that call, and
canRaw handlers, the firmware upload at /update among them, read in
small fixed chunks regardless of declared size, so neither needs the cap
and neither is touched by it. The check has to sit at this call site
rather than as soon as Content-Length is parsed from the header, since
the request's Content-Type, and so whether this call runs at all, is not
yet known that early.

The package is shared by every project on this machine that builds with
the same framework version, and the edit stays there after this project
is gone. So both inserted parts sit behind a check: the include only when
core/web_limits.h can be found, and the cap only when that header defined
WEB_MAX_POST_BODY_BYTES. Any other project, or a library such as
WiFiManager that pulls in WebServer, builds the stock library. This
project sets WEB_REQUIRE_BODY_CAP, so if its own build ever stops finding
the header, the build fails rather than leaving the cap out. Another
project that patches this same file has to insert exactly the same lines,
or each build swaps the other's text back and forth.

Runs as a pre script, so the platform builder compiles the patched file.
Idempotent: a marker in the inserted lines lets a repeat build and a fresh
checkout both work without re-patching or failing. A file patched with the
older lines, which had no check around them, gets them swapped for the
current ones. If the vendored file no longer contains the line this
expects, most likely because platformio.ini now pins a newer framework
release with this file reshaped, the build fails rather than shipping
without the cap, because the only way to see that a large POST body is no
longer refused is to send one.
"""

import os
import sys

_MARKER = "tef668x body cap"
# Lines patched in by builds before the marker above, which cannot be
# swapped for the current ones because their text is not kept here.
_OLD_MARKERS = ("ticket 28",)
_INCLUDE_TARGET = '#include "detail/mimetable.h"'
_INCLUDE_PATCH = (
    _INCLUDE_TARGET + '\n#if __has_include("core/web_limits.h")\n'
    '#include "core/web_limits.h"\n#endif'
)
_CAP_TARGET = "    } else if (!isForm) {\n"
_CAP_LINES = (
    "      if (webPostBodyTooLarge(_clientContentLength, WEB_MAX_POST_BODY_BYTES)) {"
    " // " + _MARKER + "\n"
    '        client.println(F("HTTP/1.1 413 Payload Too Large"));\n'
    '        client.println(F("Connection: close"));\n'
    "        client.println();\n"
    "        return false;\n"
    "      }\n"
)
_CAP_PATCH = (
    _CAP_TARGET
    + "#ifdef WEB_MAX_POST_BODY_BYTES\n"
    + _CAP_LINES
    + "#elif defined(WEB_REQUIRE_BODY_CAP)\n"
    + '#error "core/web_limits.h not found, POST bodies would not be capped"\n'
    + "#endif\n"
)
# The same two edits as written before they had a check around them. They
# hold the marker too, so a file with them is swapped, not patched twice.
_UNGUARDED_INCLUDE = _INCLUDE_TARGET + '\n#include "core/web_limits.h"\n'
_UNGUARDED_CAP = _CAP_TARGET + _CAP_LINES


def patched_text(text):
    """The file's text with the cap in place, or None when it already is.

    Raises ValueError when the lines this looks for are not there.
    """
    if _CAP_PATCH in text and _INCLUDE_PATCH in text:
        return None
    if _UNGUARDED_CAP in text and _UNGUARDED_INCLUDE in text:
        text = text.replace(_UNGUARDED_INCLUDE, _INCLUDE_PATCH + "\n", 1)
        return text.replace(_UNGUARDED_CAP, _CAP_PATCH, 1)
    if _MARKER in text or any(m in text for m in _OLD_MARKERS):
        raise ValueError(
            "it holds an older form of this patch that cannot be swapped "
            "by itself. Reinstall the framework package (delete it under "
            "~/.platformio/packages and build again)"
        )
    if _INCLUDE_TARGET not in text or _CAP_TARGET not in text:
        raise ValueError(
            "expected lines not found, the vendored WebServer library has "
            "changed shape. Update _INCLUDE_TARGET and _CAP_TARGET to match "
            "it, so POST bodies stay capped by size and a large upload "
            "cannot use up the heap"
        )
    text = text.replace(_INCLUDE_TARGET, _INCLUDE_PATCH, 1)
    return text.replace(_CAP_TARGET, _CAP_PATCH, 1)


def _patch():
    platform = env.PioPlatform()  # noqa: F821
    path = os.path.join(
        platform.get_package_dir("framework-arduinoespressif32"),
        "libraries",
        "WebServer",
        "src",
        "Parsing.cpp",
    )
    with open(path, "r") as f:
        text = f.read()

    try:
        text = patched_text(text)
    except ValueError as e:
        sys.exit("tools/patch_webserver.py: %s: %s." % (path, e))
    if text is None:
        return

    with open(path, "w") as f:
        f.write(text)
    print(
        "tools/patch_webserver.py: capped POST bodies at "
        "WEB_MAX_POST_BODY_BYTES in %s" % path
    )


try:
    Import  # noqa: F821  provided by PlatformIO
except NameError:
    pass  # loaded on its own, to check patched_text
else:
    Import("env")  # noqa: F821
    _patch()
