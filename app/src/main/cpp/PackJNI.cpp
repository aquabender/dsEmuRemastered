// Carries one HD pack from Kotlin to the renderer. See TexturePack.h for the threads involved.
#include <jni.h>
#include <android/bitmap.h>
#include <string.h>

#include "renderer/TexturePack.h"

using Twinleaf::PackFont;
using Twinleaf::PackImage;
using Twinleaf::TexturePack;

namespace
{
using Handle = std::shared_ptr<TexturePack>;

const Handle& from(jlong handle) { return *reinterpret_cast<Handle*>(handle); }

/// Copies a bitmap, which Android already stores as premultiplied RGBA.
PackImage copyPixels(JNIEnv* env, jobject bitmap)
{
    PackImage image;
    AndroidBitmapInfo info;
    void* pixels;
    if (!bitmap || AndroidBitmap_getInfo(env, bitmap, &info) != ANDROID_BITMAP_RESULT_SUCCESS
        || info.format != ANDROID_BITMAP_FORMAT_RGBA_8888
        || AndroidBitmap_lockPixels(env, bitmap, &pixels) != ANDROID_BITMAP_RESULT_SUCCESS)
        return image;

    const size_t row = size_t(info.width) * 4;
    image.Width = int(info.width);
    image.Height = int(info.height);
    image.Pixels.resize(row * info.height);
    for (size_t y = 0; y < info.height; y++)
        memcpy(&image.Pixels[y * row], static_cast<const char*>(pixels) + y * info.stride, row);
    AndroidBitmap_unlockPixels(env, bitmap);
    return image;
}
}

extern "C"
{
JNIEXPORT jlong JNICALL
Java_me_magnum_melonds_packs_NativePack_create(JNIEnv*, jobject)
{
    return reinterpret_cast<jlong>(new Handle(std::make_shared<TexturePack>()));
}

JNIEXPORT jboolean JNICALL
Java_me_magnum_melonds_packs_NativePack_addTexture(JNIEnv* env, jobject, jlong handle, jstring name, jboolean smooth)
{
    const char* text = env->GetStringUTFChars(name, nullptr);
    if (!text) return false;
    const bool added = from(handle)->AddTexture(text, smooth);
    env->ReleaseStringUTFChars(name, text);
    return added;
}

JNIEXPORT jboolean JNICALL
Java_me_magnum_melonds_packs_NativePack_addFont(JNIEnv* env, jobject, jlong handle, jobject source, jobject redrawn, jint scale, jintArray cells)
{
    PackFont font;
    font.Scale = scale;
    font.Source = copyPixels(env, source);
    font.Redrawn = copyPixels(env, redrawn);
    font.Cells.resize(env->GetArrayLength(cells) / 4);
    static_assert(sizeof(PackFont::Cell) == 4 * sizeof(jint));
    env->GetIntArrayRegion(cells, 0, jsize(font.Cells.size() * 4), reinterpret_cast<jint*>(font.Cells.data()));

    // The store checked these when the pack was installed. Nothing here may read outside a sheet.
    if (scale < 1 || !font.Source.Valid() || !font.Redrawn.Valid()
        || font.Redrawn.Width != font.Source.Width * scale || font.Redrawn.Height != font.Source.Height * scale)
        return false;
    for (const auto& cell : font.Cells)
        if (cell.X < 0 || cell.Y < 0 || cell.Width < 1 || cell.Height < 1 || cell.Width > 64 || cell.Height > 64
            || cell.X > font.Source.Width - cell.Width || cell.Y > font.Source.Height - cell.Height)
            return false;
    from(handle)->AddFont(std::move(font));
    return true;
}

JNIEXPORT void JNICALL
Java_me_magnum_melonds_packs_NativePack_use(JNIEnv*, jobject, jlong handle)
{
    TexturePack::SetCurrent(from(handle));
}

JNIEXPORT jint JNICALL
Java_me_magnum_melonds_packs_NativePack_awaitRequest(JNIEnv*, jobject, jlong handle)
{
    return from(handle)->AwaitRequest();
}

JNIEXPORT void JNICALL
Java_me_magnum_melonds_packs_NativePack_deliver(JNIEnv* env, jobject, jlong handle, jint image, jobject bitmap)
{
    from(handle)->Deliver(image, copyPixels(env, bitmap));
}

JNIEXPORT jintArray JNICALL
Java_me_magnum_melonds_packs_NativePack_counts(JNIEnv* env, jobject, jlong handle)
{
    const TexturePack& pack = *from(handle);
    const jint values[] = {pack.TexturesSeen, pack.TexturesReplaced, pack.GlyphsReplaced};
    const jintArray result = env->NewIntArray(3);
    if (result) env->SetIntArrayRegion(result, 0, 3, values);
    return result;
}

JNIEXPORT void JNICALL
Java_me_magnum_melonds_packs_NativePack_close(JNIEnv*, jobject, jlong handle)
{
    if (TexturePack::Current() == from(handle)) TexturePack::SetCurrent(nullptr);
    from(handle)->Close();
}

JNIEXPORT void JNICALL
Java_me_magnum_melonds_packs_NativePack_release(JNIEnv*, jobject, jlong handle)
{
    delete reinterpret_cast<Handle*>(handle);
}
}
