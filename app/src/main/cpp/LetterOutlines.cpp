#include "LetterOutlines.h"

#include "JniEnvHandler.h"
#include "MelonDSAndroidInterface.h"

namespace
{
jclass Outlines = nullptr;
jmethodID Of = nullptr;
}

void LetterOutlines::Setup(JNIEnv* env)
{
    jclass found = env->FindClass("me/magnum/melonds/common/LetterOutlines");
    Outlines = (jclass) env->NewGlobalRef(found);
    Of = env->GetStaticMethodID(Outlines, "of", "(II)[F");
    env->DeleteLocalRef(found);
}

Twinleaf::TypefacePen::Outline LetterOutlines::Get(melonDS::u16 character, Twinleaf::GameFont::Encoding numbers)
{
    JNIEnv* env = Of ? jniEnvHandler->getCurrentThreadEnv() : nullptr;
    if (!env) return {};
    auto* array = (jfloatArray) env->CallStaticObjectMethod(Outlines, Of, jint(character), jint(numbers));
    if (env->ExceptionCheck())
    {
        // The letter can be drawn without its outline.
        env->ExceptionDescribe();
        env->ExceptionClear();
        return {};
    }
    if (!array) return {};

    std::vector<float> values(size_t(env->GetArrayLength(array)));
    env->GetFloatArrayRegion(array, 0, jsize(values.size()), values.data());
    // Threads of the emulator stay in native code, so nothing else frees it.
    env->DeleteLocalRef(array);
    Twinleaf::TypefacePen::Outline outline;
    for (size_t at = 0; at < values.size();)
    {
        auto& line = outline.emplace_back(size_t(values[at++]));
        for (auto& point : line) point = {values[at], values[at + 1]}, at += 2;
    }
    return outline;
}
