// Asks the typeface of the device for the outlines of characters. Only the Java side knows it (LetterOutlines.kt).
#pragma once

#include <jni.h>

#include "renderer/GameFonts.h"
#include "renderer/TypefacePen.h"

namespace LetterOutlines
{
/// Call it on a thread of Java. Only there the classes of the app can be found.
void Setup(JNIEnv* env);

/// Empty if the device has no such character. For any thread.
Twinleaf::TypefacePen::Outline Get(melonDS::u16 character, Twinleaf::GameFont::Encoding numbers);
}
