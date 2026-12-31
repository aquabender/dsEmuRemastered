// Shows the app which textures the game has used so far, see renderer/SeenTextures.h.
#include <jni.h>
#include <android/bitmap.h>
#include <string.h>

#include "renderer/SeenTextures.h"

using Twinleaf::SeenTextures;
using Twinleaf::TextureStyle;

extern "C"
{
JNIEXPORT jintArray JNICALL
Java_me_magnum_melonds_packs_SeenTextures_list(JNIEnv* env, jobject)
{
    const SeenTextures::List list = SeenTextures::Current().Order();
    const jint head[] = {jint(list.OnScreen), list.Full};
    const jintArray result = env->NewIntArray(jsize(2 + list.Numbers.size()));
    if (!result) return nullptr;
    env->SetIntArrayRegion(result, 0, 2, head);
    env->SetIntArrayRegion(result, 2, jsize(list.Numbers.size()), list.Numbers.data());
    return result;
}

JNIEXPORT jstring JNICALL
Java_me_magnum_melonds_packs_SeenTextures_name(JNIEnv* env, jobject, jint number)
{
    const auto texture = SeenTextures::Current().Get(number);
    return texture ? env->NewStringUTF(SeenTextures::Name(*texture).c_str()) : nullptr;
}

/// The colors of the texels as Android writes them, with alpha first.
JNIEXPORT jintArray JNICALL
Java_me_magnum_melonds_packs_SeenTextures_texels(JNIEnv* env, jobject, jint number)
{
    const auto texture = SeenTextures::Current().Get(number);
    if (!texture) return nullptr;
    const std::vector<Twinleaf::u8> texels = SeenTextures::Decode(*texture).Texels;
    std::vector<jint> colors(texels.size() / 4);
    for (size_t i = 0; i < colors.size(); i++)
    {
        const auto level = [&](int channel) { return (texels[i * 4 + channel] * 255u + 124) / 248; };
        if (level(3)) colors[i] = jint(level(3) << 24 | level(0) << 16 | level(1) << 8 | level(2));
    }
    const jintArray result = env->NewIntArray(jsize(colors.size()));
    if (result) env->SetIntArrayRegion(result, 0, jsize(colors.size()), colors.data());
    return result;
}

/// Draws a texture into a bitmap that is two or four times as large.
JNIEXPORT jboolean JNICALL
Java_me_magnum_melonds_packs_SeenTextures_enlarge(JNIEnv* env, jobject, jint number, jint style, jobject bitmap)
{
    const auto texture = SeenTextures::Current().Get(number);
    AndroidBitmapInfo info;
    if (!texture || AndroidBitmap_getInfo(env, bitmap, &info) != ANDROID_BITMAP_RESULT_SUCCESS || info.format != ANDROID_BITMAP_FORMAT_RGBA_8888)
        return false;

    static const std::atomic<bool> stop = false;
    const auto plain = SeenTextures::Decode(*texture);
    const auto image = Twinleaf::Enlarge(plain, style == 1 ? TextureStyle::Smooth : TextureStyle::Sharp, stop, int(info.width) / plain.Width).Image;
    void* pixels;
    if (!image.Valid() || image.Width != int(info.width) || image.Height != int(info.height)
        || AndroidBitmap_lockPixels(env, bitmap, &pixels) != ANDROID_BITMAP_RESULT_SUCCESS)
        return false;
    const size_t row = size_t(info.width) * 4;
    for (size_t y = 0; y < info.height; y++)
        memcpy(static_cast<char*>(pixels) + y * info.stride, &image.Pixels[y * row], row);
    AndroidBitmap_unlockPixels(env, bitmap);
    return true;
}
}
