"""Phone keyboard Enter: SDL sends the "\\n" as text, which SDL itself then drops (control
character), so the game never sees an Enter. Make that "\\n" press a real Enter
(GameActivity.pressKey). Run from the repository root before the Gradle build."""
import re
import sys

PATH = "src/ThirdParty/SDL/android-project/app/src/main/java/org/libsdl/app/SDLInputConnection.java"
source = open(PATH, encoding="utf-8").read()
if "GameActivity.pressKey" in source:
    print("Enter patch already applied")
    sys.exit(0)

pattern = re.compile(
    r"(if \(codePoint == '\\n'\) \{\s*if \(SDLActivity\.onNativeSoftReturnKey\(\)\) \{\s*return;\s*\})(\s*\})")
patched, count = pattern.subn(
    r"\1\n                        com.eminence.mumobile.GameActivity.pressKey("
    r"android.view.KeyEvent.KEYCODE_ENTER);\2", source, count=1)
if count != 1:
    sys.exit("SDLInputConnection.java changed: review the Enter patch")
open(PATH, "w", encoding="utf-8").write(patched)
print("Enter patch applied")
