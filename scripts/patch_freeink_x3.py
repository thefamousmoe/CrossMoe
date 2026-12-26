"""
PlatformIO pre-build script: patch the FreeInk X3 (UC8253) display driver.

Problem:
  After a direct gray pass, the driver forces a full flashing refresh for the
  next black-and-white paint, even when the app has asked to scrub the panel.
  Turning from a picture page, or opening a menu over it, then draws the screen,
  flashes black, and draws it again.

Fix:
  When the app sets crossmoeDropDirectGray (only for a paint over a direct gray
  page), skipInitialResync() also forgets that direct gray is on the panel and
  drops the full sync queued when the gray pass ended, so that paint is a single
  HALF pass. Every other caller of skipInitialResync() behaves as before.

Applied idempotently - safe to run on every build. Fails the build if the
driver no longer matches, so an SDK update cannot silently drop the fix.
"""

Import("env")
import os

MARKER = "// CrossMoe patch: a scrub may follow direct gray"
OLD = "void Uc8253X3Driver::skipInitialResync() {\n"
NEW = 'extern "C" bool crossmoeDropDirectGray;  // defined in lib/hal/HalDisplay.cpp\n\n' + OLD + "".join(
    "  " + line + "\n"
    for line in (
        MARKER,
        "if (crossmoeDropDirectGray) {",
        "  _directGrayOnPanel = false;",
        "  _forceFullSyncNext = false;",
        "  _forcedConditionPassesNext = 0;",
        "}",
    )
)


def patch_freeink_x3(env):
    driver = os.path.join(
        env["PROJECT_DIR"],
        "freeink-sdk", "libs", "display", "FreeInkDisplay", "src", "driver",
        "Uc8253X3Driver.cpp",
    )
    with open(driver, "r", encoding="utf-8", newline="") as f:
        content = f.read()
    if MARKER in content:
        return
    eol = "\r\n" if "\r\n" in content else "\n"
    old = OLD.replace("\n", eol)
    if content.count(old) != 1:
        raise RuntimeError("patch_freeink_x3: expected text not found once in " + driver)
    content = content.replace(old, NEW.replace("\n", eol))
    with open(driver, "w", encoding="utf-8", newline="") as f:
        f.write(content)
    print("patch_freeink_x3: patched Uc8253X3Driver.cpp")


patch_freeink_x3(env)
