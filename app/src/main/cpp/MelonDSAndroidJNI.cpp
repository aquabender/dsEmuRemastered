#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <jni.h>
#include <string>
#include <sstream>
#include <stdlib.h>
#include <pthread.h>
#include <array>
#include <atomic>
#include <future>
#include <memory>
#include <mutex>
#include <vector>
#include <unistd.h>
#include <cstdlib>
#include <time.h>
#include <MelonDS.h>
#include <MelonDSAudio.h>
#include <RomGbaSlotConfig.h>
#include <android/asset_manager_jni.h>
#include "UriFileHandler.h"
#include "JniEnvHandler.h"
#include "AndroidMelonEventMessenger.h"
#include "MelonDSAndroidInterface.h"
#include "MelonDSAndroidConfiguration.h"
#include "MelonDSAndroidCameraHandler.h"
#include "RetroAchievementsMapper.h"
#include "performancehint/ThreadSafePerformanceHintSession.h"
#include "performancehint/PerformanceHintManagerFactory.h"
#include "renderer/GlCompat.h"
#include "renderer/Widescreen.h"
#include "renderer/SceneLight.h"
#include "renderer/SmoothLetters.h"
#include "renderer/SeenTextures.h"
#include "renderer/TextureFilter.h"
#include "renderer/WideView.h"
#include "MelonInstance.h"
#include "StateFit.h"

#include "Platform.h"
#include "Savestate.h"

static_assert(SAVESTATE_MAJOR == 13 && SAVESTATE_MINOR == 0, "StateFit.cpp reads this version of the format");

// The core's own, without a declaration in its headers.
namespace MelonDSAndroid { extern std::shared_ptr<MelonInstance> instance; }

// The instance keeps the managers of its save files private. An explicit instantiation may name them all the same.
std::array<SaveManager*, 3> saveFilesOf(MelonDSAndroid::MelonInstance& instance);
template <auto Nds, auto Gba, auto Firmware> struct SaveFiles {
    friend std::array<SaveManager*, 3> saveFilesOf(MelonDSAndroid::MelonInstance& instance) {
        return { (instance.*Nds).get(), (instance.*Gba).get(), (instance.*Firmware).get() };
    }
};
template struct SaveFiles<&MelonDSAndroid::MelonInstance::ndsSave, &MelonDSAndroid::MelonInstance::gbaSave,
        &MelonDSAndroid::MelonInstance::firmwareSave>;

enum GbaSlotType {
    NONE = 0,
    GBA_ROM = 1,
    RUMBLE_PAK = 2,
    MEMORY_EXPANSION = 3,
};

void* emulate(void*);
MelonDSAndroid::RomGbaSlotConfig* buildGbaSlotConfig(GbaSlotType slotType, const char* romPath, const char* savePath);

pthread_t emuThread;
pthread_mutex_t emuThreadMutex = PTHREAD_MUTEX_INITIALIZER;
pthread_cond_t emuThreadCond = PTHREAD_COND_INITIALIZER;

// The app sets these while the emulation thread runs.
std::atomic_bool started = false;
std::atomic_bool stop = false;
std::atomic_bool paused = false;
std::atomic_bool isThreadReallyPaused = false;
// Frames that a paused game still draws. Guarded by emuThreadMutex.
int framesWhilePaused = 0;
int observedFrames = 0;
std::atomic<float> fps = 0;
std::atomic<int> targetFps = 60;
std::atomic<float> fastForwardSpeedMultiplier = 0;
std::atomic_bool limitFps = true;
std::atomic_bool isFastForwardEnabled = false;
// Frames of normal play, and how often something else came in between: a pause or a frame of fast forward.
std::atomic<u32> playedFrames = 0, playBreaks = 0;

jobject globalCameraManager;
MelonDSAndroidCameraHandler* androidCameraHandler;

static const int64_t FRAME_DURATION_60FPS_NS = 16666666;
static const int64_t FRAME_DURATION_1000FPS_NS = 1000000; // 1ms. Used as frame time when fast-forward is enabled
ThreadSafePerformanceHintSession* performanceHintSession = nullptr;

namespace {
// Only the emulator thread may replace the core's list while frames are running.
// The camera request is independent of edits to the user's game codes.
std::mutex codeMutex;
std::list<MelonDSAndroid::Cheat> userCodes;
bool horizonWide = false;
std::atomic_bool codesChanged{false};

void queueCodes(std::list<MelonDSAndroid::Cheat> codes) {
    std::lock_guard<std::mutex> lock(codeMutex);
    userCodes = std::move(codes);
    codesChanged = true;
}

void applyPendingCodes() {
    if (!codesChanged.load()) return;
    std::lock_guard<std::mutex> lock(codeMutex);
    auto codes = userCodes;
    if (horizonWide) {
        // Prism Horizon ARM9 owns this word immediately after PEN. Only reply
        // to RDY1 with WID1. No profile-supplied addresses or instructions.
        codes.push_back({{0x52300004, 0x52445931, 0x02300004, 0x57494431}});
    }
    MelonDSAndroid::setCodeList(std::move(codes));
    codesChanged = false;
}

// New settings also wait for the emulator thread. The core reads them during a frame and then marks
// them as applied, so settings that arrive in between would be lost.
std::mutex configurationMutex;
std::unique_ptr<MelonDSAndroid::EmulatorConfiguration> pendingConfiguration;

void queueConfiguration(std::unique_ptr<MelonDSAndroid::EmulatorConfiguration> configuration) {
    std::lock_guard<std::mutex> lock(configurationMutex);
    pendingConfiguration = std::move(configuration);
}

// Held while the core opens, starts or pauses its sound stream.
std::mutex soundMutex;

void applyPendingConfiguration() {
    std::unique_lock<std::mutex> lock(configurationMutex);
    auto configuration = std::move(pendingConfiguration);
    lock.unlock();
    if (!configuration) return;
    const auto sound = configuration->audioSettings;
    std::lock_guard<std::mutex> soundLock(soundMutex);
    MelonDSAndroid::updateEmulatorConfiguration(std::move(configuration));
    // The core decides by the volume from before the change if it needs a sound stream. Now it knows the new one.
    MelonDSAndroid::updateAudioSettings(sound);
    // Another volume or delay gets a new stream, which stays silent until somebody starts it.
    if (!paused) MelonDSAndroid::startAudio();
}

/// After a pause request the emulation thread still finishes its frame. States may only be
/// saved or loaded after that.
void awaitPause() {
    while (started && paused && !isThreadReallyPaused);
}

/// Held while a frame runs, while a state is saved or loaded, and while the core shuts down. A paused game
/// can still draw a frame at any time, so waiting for the pause is not enough to keep them apart.
std::mutex frameMutex;

bool loadState(const std::string& path) {
    std::lock_guard<std::mutex> lock(frameMutex);
    if (MelonDSAndroid::instance == nullptr) return false;
    const bool loaded = MelonDSAndroid::loadState(path.c_str());
    Twinleaf::Widescreen::MemoryReplaced();
    Twinleaf::WideView::MemoryReplaced();
    return loaded;
}

/// Held while the emulator starts or stops. The app can be closed during a start.
std::mutex lifeMutex;

/// The drawing thread holds this from the wait for a picture until the picture is on the panels. The picture belongs to
/// the emulator, so nobody may free or replace the emulator in between.
std::mutex presentMutex;

/// Whoever frees or replaces the emulator takes this first, and the drawing thread passes it before every picture.
/// Otherwise that thread could take presentMutex again and again before the other one wakes up.
std::mutex presentGate;

/// How a game starts. The emulator thread gets this and loads the state before the first frame.
struct Start {
    std::string state;
    std::promise<bool> loaded;
};

std::string toString(JNIEnv* env, jstring text) {
    if (text == nullptr) return {};
    const char* characters = env->GetStringUTFChars(text, nullptr);
    std::string result = characters;
    env->ReleaseStringUTFChars(text, characters);
    return result;
}
}

extern "C"
{
JNIEXPORT void JNICALL
Java_me_magnum_melonds_MelonEmulator_setHorizonWide(JNIEnv*, jobject, jboolean enabled)
{
    std::lock_guard<std::mutex> lock(codeMutex);
    horizonWide = enabled;
    codesChanged = true;
}

/// The values are groups, each written as its size and then address, original and wide per number.
JNIEXPORT void JNICALL
Java_me_magnum_melonds_MelonEmulator_setWidescreen(JNIEnv* env, jobject, jintArray values, jfloat shape)
{
    std::vector<jint> numbers(env->GetArrayLength(values));
    env->GetIntArrayRegion(values, 0, jsize(numbers.size()), numbers.data());

    std::vector<Twinleaf::WidePatch::Group> groups;
    for (size_t i = 0; i < numbers.size();)
    {
        const size_t count = numbers[i++];
        if (count > (numbers.size() - i) / 3) return;
        auto& group = groups.emplace_back();
        for (size_t j = 0; j < count; j++, i += 3)
        {
            // Main memory only, whatever the app sends.
            if ((numbers[i] & 0xFF000001) != 0x02000000) return;
            group.push_back({u32(numbers[i]), u16(numbers[i + 1]), u16(numbers[i + 2])});
        }
    }
    Twinleaf::Widescreen::Set(Twinleaf::WidePatch(std::move(groups)), shape);
}

JNIEXPORT jint JNICALL
Java_me_magnum_melonds_MelonEmulator_getWidescreenState(JNIEnv*, jobject)
{
    return Twinleaf::Widescreen::Status();
}

JNIEXPORT void JNICALL
Java_me_magnum_melonds_MelonEmulator_setWideWorld(JNIEnv*, jobject, jboolean enabled)
{
    Twinleaf::WideView::Set(enabled);
}

JNIEXPORT jint JNICALL
Java_me_magnum_melonds_MelonEmulator_getWideWorldState(JNIEnv*, jobject)
{
    return Twinleaf::WideView::Status();
}

JNIEXPORT void JNICALL
Java_me_magnum_melonds_MelonEmulator_setTextures(JNIEnv*, jobject, jint style)
{
    Twinleaf::TextureFilter::Choose(style);
}

JNIEXPORT void JNICALL
Java_me_magnum_melonds_MelonEmulator_setShadows(JNIEnv*, jobject, jint strength)
{
    Twinleaf::SceneLight::Shadows = strength;
}

JNIEXPORT void JNICALL
Java_me_magnum_melonds_MelonEmulator_setRimLight(JNIEnv*, jobject, jint strength)
{
    Twinleaf::SceneLight::Rim = strength;
}

JNIEXPORT void JNICALL
Java_me_magnum_melonds_MelonEmulator_setSunShadows(JNIEnv*, jobject, jint strength)
{
    Twinleaf::SceneLight::Sun = strength;
}

JNIEXPORT void JNICALL
Java_me_magnum_melonds_MelonEmulator_setLetters(JNIEnv*, jobject, jint style)
{
    Twinleaf::SmoothLetters::Choose(Twinleaf::LetterLook(style));
}

JNIEXPORT jint JNICALL
Java_me_magnum_melonds_MelonEmulator_getKnownLetters(JNIEnv*, jobject)
{
    return Twinleaf::SmoothLetters::Known;
}

JNIEXPORT jint JNICALL
Java_me_magnum_melonds_MelonEmulator_getDrawnLetters(JNIEnv*, jobject)
{
    return Twinleaf::SmoothLetters::Drawn;
}

JNIEXPORT jboolean JNICALL
Java_me_magnum_melonds_MelonEmulator_hasUnfinishedLetters(JNIEnv*, jobject)
{
    return Twinleaf::SmoothLetters::Unfinished;
}

JNIEXPORT jstring JNICALL
Java_me_magnum_melonds_MelonEmulator_takeShaderProblem(JNIEnv* env, jobject)
{
    std::string text = Twinleaf::Gl::TakeProblem();
    if (text.empty()) return nullptr;
    // The text comes from the maker of the graphics chip, and Java only takes a kind of UTF-8.
    for (char& letter : text)
        if (letter != '\n' && (letter < ' ' || letter > '~')) letter = '?';
    return env->NewStringUTF(text.c_str());
}

JNIEXPORT jint JNICALL
Java_me_magnum_melonds_MelonEmulator_getMissingTextures(JNIEnv*, jobject)
{
    return Twinleaf::TextureFilter::Missing;
}

JNIEXPORT void JNICALL
Java_me_magnum_melonds_MelonEmulator_setupEmulator(JNIEnv* env, jobject thiz, jobject emulatorConfiguration, jobject cameraManager, jobject screenshotBuffer)
{
    MelonDSAndroid::EmulatorConfiguration finalEmulatorConfiguration = MelonDSAndroidConfiguration::buildEmulatorConfiguration(env, emulatorConfiguration);
    fastForwardSpeedMultiplier = finalEmulatorConfiguration.fastForwardSpeedMultiplier;

    globalCameraManager = env->NewGlobalRef(cameraManager);

    auto androidEventMessenger = std::make_shared<AndroidMelonEventMessenger>();
    androidCameraHandler = new MelonDSAndroidCameraHandler(jniEnvHandler, globalCameraManager);
    u32* screenshotBufferPointer = (u32*) env->GetDirectBufferAddress(screenshotBuffer);

    {
        std::lock_guard<std::mutex> lock(codeMutex);
        userCodes.clear();
        horizonWide = false;
        codesChanged = false;
    }
    Twinleaf::Widescreen::Reset();
    Twinleaf::WideView::Reset();
    Twinleaf::TextureFilter::Choose(0);
    Twinleaf::SceneLight::Shadows = 0;
    Twinleaf::SceneLight::Rim = 0;
    Twinleaf::SceneLight::Sun = 0;
    Twinleaf::SmoothLetters::Reset();
    Twinleaf::SeenTextures::Current().Clear();
    queueConfiguration(nullptr);
    MelonDSAndroid::setConfiguration(std::move(finalEmulatorConfiguration));
    {
        std::lock_guard<std::mutex> turn(presentGate);
        std::lock_guard<std::mutex> lock(presentMutex);
        MelonDSAndroid::setup(androidCameraHandler, std::move(androidEventMessenger), screenshotBufferPointer, 0);
    }
    paused = false;
}

JNIEXPORT void JNICALL
Java_me_magnum_melonds_MelonEmulator_setupCheats(JNIEnv* env, jobject thiz, jobjectArray cheats)
{
    jsize cheatCount = env->GetArrayLength(cheats);
    if (cheatCount < 1) {
        queueCodes({});
        return;
    }

    jclass cheatClass = env->GetObjectClass(env->GetObjectArrayElement(cheats, 0));
    jfieldID codeField = env->GetFieldID(cheatClass, "code", "Ljava/lang/String;");

    std::list<MelonDSAndroid::Cheat> internalCheats;

    for (int i = 0; i < cheatCount; ++i) {
        jobject cheat = env->GetObjectArrayElement(cheats, i);
        jstring code = (jstring) env->GetObjectField(cheat, codeField);
        const char* codeStringPtr = env->GetStringUTFChars(code, JNI_FALSE);
        std::string codeString = codeStringPtr;
        // Since each part of a cheat code has 8 characters (4 bytes), we can add 1 to the length (to ensure that each part has a matching space separator) and divide by 9
        // (part length + space separator) to calculate the total number of parts in the cheat
        size_t codeLength = (codeString.size() + 1) / 9;

        bool isBad = false;
        std::size_t start = 0;
        std::size_t end = 0;

        MelonDSAndroid::Cheat internalCheat;
        internalCheat.code.reserve(codeLength);

        // Split code string into sections separated by a space
        while ((end = codeString.find(' ', start)) != std::string::npos) {
            if (end != start) {
                char* endPointer;
                std::string sectionString = codeString.substr(start, end - start);
                // Each code section must be 4 bytes (8 hex characters)
                if (sectionString.size() != 8) {
                    isBad = true;
                    break;
                }

                unsigned long section = strtoul(sectionString.c_str(), &endPointer, 16);
                if (*endPointer == 0) {
                    internalCheat.code.push_back((u32) section);
                } else {
                    isBad = true;
                    break;
                }
            }
            start = end + 1;
        }

        if (!isBad && end != start) {
            char* endPointer;
            std::string sectionString = codeString.substr(start, end - start);
            if (sectionString.size() != 8) {
                isBad = true;
            } else {
                unsigned long section = strtoul(sectionString.c_str(), &endPointer, 16);
                internalCheat.code.push_back((u32) section);
            }
        }

        env->ReleaseStringUTFChars(code, codeStringPtr);

        if (isBad) {
            continue;
        }

        internalCheats.push_back(internalCheat);
    }

    queueCodes(std::move(internalCheats));
}

JNIEXPORT void JNICALL
Java_me_magnum_melonds_MelonEmulator_setupAchievements(JNIEnv* env, jobject thiz, jobjectArray achievements, jobjectArray leaderboards, jstring richPresenceScript)
{
    std::list<MelonDSAndroid::RetroAchievements::RAAchievement> internalAchievements;
    std::list<MelonDSAndroid::RetroAchievements::RALeaderboard> internalLeaderboards;
    mapAchievementsFromJava(env, achievements, internalAchievements);
    mapLeaderboardsFromJava(env, leaderboards, internalLeaderboards);

    std::optional<std::string> richPresence = std::nullopt;

    if (richPresenceScript != nullptr)
    {
        jboolean isStringCopy;
        const char* richPresenceString = env->GetStringUTFChars(richPresenceScript, &isStringCopy);
        richPresence = richPresenceString;

        if (isStringCopy)
            env->ReleaseStringUTFChars(richPresenceScript, richPresenceString);
    }

    MelonDSAndroid::setupAchievements(internalAchievements, internalLeaderboards, richPresence);
}

JNIEXPORT void JNICALL
Java_me_magnum_melonds_MelonEmulator_unloadRetroAchievementsData(JNIEnv* env, jobject thiz)
{
    MelonDSAndroid::unloadRetroAchievementsData();
}

JNIEXPORT jstring JNICALL
Java_me_magnum_melonds_MelonEmulator_getRichPresenceStatus(JNIEnv* env, jobject thiz)
{
    std::string richPresenceString = MelonDSAndroid::getRichPresenceStatus();
    if (richPresenceString.empty())
        return nullptr;
    else
        return env->NewStringUTF(richPresenceString.c_str());
}

JNIEXPORT jobjectArray JNICALL
Java_me_magnum_melonds_MelonEmulator_getRuntimeAchievements(JNIEnv* env, jobject thiz)
{
    jclass simpleRuntimeAchievementClass = env->FindClass("me/magnum/melonds/domain/model/retroachievements/RASimpleRuntimeAchievement");
    jmethodID simpleRuntimeAchievementConstructor = env->GetMethodID(simpleRuntimeAchievementClass, "<init>", "(JII)V");

    auto runtimeAchievements = MelonDSAndroid::getRuntimeAchievements();

    jobjectArray achievements = env->NewObjectArray(runtimeAchievements.size(), simpleRuntimeAchievementClass, nullptr);

    int index = 0;
    for (const auto &item: runtimeAchievements)
    {
        jobject simpleRuntimeAchievement = env->NewObject(simpleRuntimeAchievementClass, simpleRuntimeAchievementConstructor, item.id, (jint) item.value, (jint) item.target);
        env->SetObjectArrayElement(achievements, index++, simpleRuntimeAchievement);
    }

    return achievements;
}

JNIEXPORT jint JNICALL
Java_me_magnum_melonds_MelonEmulator_loadRomInternal(JNIEnv* env, jobject thiz, jstring romPath, jstring sramPath, jint gbaSlotType, jstring gbaRomPath, jstring gbaSramPath)
{
    jboolean isCopy = JNI_FALSE;
    const char* rom = romPath == nullptr ? nullptr : env->GetStringUTFChars(romPath, &isCopy);
    const char* sram = sramPath == nullptr ? nullptr : env->GetStringUTFChars(sramPath, &isCopy);
    const char* gbaRom = gbaRomPath == nullptr ? nullptr : env->GetStringUTFChars(gbaRomPath, &isCopy);
    const char* gbaSram = gbaSramPath == nullptr ? nullptr : env->GetStringUTFChars(gbaSramPath, &isCopy);

    MelonDSAndroid::RomGbaSlotConfig* gbaSlotConfig = buildGbaSlotConfig((GbaSlotType) gbaSlotType, gbaRom, gbaSram);
    int result = MelonDSAndroid::loadRom(rom, sram, gbaSlotConfig);
    delete gbaSlotConfig;

    if (isCopy == JNI_TRUE) {
        if (romPath) env->ReleaseStringUTFChars(romPath, rom);
        if (sramPath) env->ReleaseStringUTFChars(sramPath, sram);
        if (gbaRomPath) env->ReleaseStringUTFChars(gbaRomPath, gbaRom);
        if (gbaSramPath) env->ReleaseStringUTFChars(gbaSramPath, gbaSram);
    }

    return result;
}

JNIEXPORT jint JNICALL
Java_me_magnum_melonds_MelonEmulator_bootFirmwareInternal(JNIEnv* env, jobject thiz) {
    return MelonDSAndroid::bootFirmware();
}

/// Returns false if there is a state and it could not be loaded. The game starts from the beginning then.
JNIEXPORT jboolean JNICALL
Java_me_magnum_melonds_MelonEmulator_startEmulationInternal(JNIEnv* env, jobject thiz, jstring state)
{
    std::lock_guard<std::mutex> lock(lifeMutex);
    if (MelonDSAndroid::instance == nullptr) return false;

    auto start = std::make_unique<Start>();
    start->state = toString(env, state);
    auto loaded = start->loaded.get_future();

    stop = false;
    isThreadReallyPaused = false;
    framesWhilePaused = 0;
    limitFps = true;
    targetFps = 60;
    isFastForwardEnabled = false;

    pthread_create(&emuThread, NULL, emulate, start.release());
    pthread_setname_np(emuThread, "EmulatorThread");

    started = true;
    return loaded.get();
}

JNIEXPORT void JNICALL
Java_me_magnum_melonds_MelonEmulator_presentFrame(JNIEnv* env, jobject thiz, jlong deadlineNs, jobject renderFrameCallback)
{
    jclass presentFrameWrapperClass = env->GetObjectClass(renderFrameCallback);
    jmethodID renderFrameMethodId = env->GetMethodID(presentFrameWrapperClass, "renderFrame", "(ZIFI)V");

    std::optional<std::chrono::time_point<std::chrono::steady_clock>> deadlineTime;
    if (deadlineNs > 0)
    {
        std::chrono::nanoseconds deadline(deadlineNs);
        deadlineTime = std::make_optional(std::chrono::time_point<std::chrono::steady_clock>(deadline));
    }
    else
    {
        deadlineTime = std::nullopt;
    }

    {
        std::lock_guard<std::mutex> turn(presentGate);
    }
    std::lock_guard<std::mutex> present(presentMutex);
    Frame* presentationFrame = MelonDSAndroid::getPresentationFrame(deadlineTime);
    EGLDisplay currentDisplay = eglGetCurrentDisplay();

    if (presentationFrame != nullptr && presentationFrame->presentFence)
    {
        eglDestroySyncKHR(currentDisplay, presentationFrame->presentFence);
        presentationFrame->presentFence = 0;
    }

    if (presentationFrame != nullptr)
    {
        eglWaitSyncKHR(currentDisplay, presentationFrame->renderFence, 0);
        env->CallVoidMethod(renderFrameCallback, renderFrameMethodId, true, (jint) presentationFrame->frameTexture,
                            (jdouble) Twinleaf::Widescreen::ShapeOf(presentationFrame),
                            (jint) Twinleaf::WideView::SidesOf(presentationFrame));
        EGLSyncKHR presentFence = eglCreateSyncKHR(currentDisplay, EGL_SYNC_FENCE_KHR, nullptr);
        presentationFrame->presentFence = presentFence;
    }
    else
    {
        env->CallVoidMethod(renderFrameCallback, renderFrameMethodId, false, 0, 1.0, 0);
    }
}

JNIEXPORT jfloat JNICALL
Java_me_magnum_melonds_MelonEmulator_getFPS(JNIEnv* env, jobject thiz)
{
    return fps;
}

JNIEXPORT jlong JNICALL
Java_me_magnum_melonds_MelonEmulator_getPlayed(JNIEnv* env, jobject thiz)
{
    return jlong(uint64_t(playBreaks) << 32 | playedFrames);
}

JNIEXPORT void JNICALL
Java_me_magnum_melonds_MelonEmulator_pauseEmulation(JNIEnv* env, jobject thiz)
{
    pthread_mutex_lock(&emuThreadMutex);
    // Also before a start. A game that finishes loading in the background has to wait there.
    paused = true;
    pthread_mutex_unlock(&emuThreadMutex);

    std::lock_guard<std::mutex> lock(soundMutex);
    MelonDSAndroid::pause();
}

JNIEXPORT void JNICALL
Java_me_magnum_melonds_MelonEmulator_resumeEmulation(JNIEnv* env, jobject thiz)
{
    pthread_mutex_lock(&emuThreadMutex);
    paused = false;
    pthread_cond_broadcast(&emuThreadCond);
    pthread_mutex_unlock(&emuThreadMutex);

    std::lock_guard<std::mutex> lock(soundMutex);
    MelonDSAndroid::resume();
}

JNIEXPORT void JNICALL
Java_me_magnum_melonds_MelonEmulator_resetEmulation(JNIEnv* env, jobject thiz) {
    pthread_mutex_lock(&emuThreadMutex);
    if (!stop) {
        if (paused) {
            pthread_mutex_unlock(&emuThreadMutex);
        } else {
            pthread_mutex_unlock(&emuThreadMutex);
            Java_me_magnum_melonds_MelonEmulator_pauseEmulation(env, thiz);
        }

        // Make sure that the thread is really paused to avoid data corruption
        while (!isThreadReallyPaused);
        {
            std::lock_guard<std::mutex> lock(frameMutex);
            MelonDSAndroid::reset();
        }
        Java_me_magnum_melonds_MelonEmulator_resumeEmulation(env, thiz);
    } else {
        // If the emulation is stopping, just ignore it
        pthread_mutex_unlock(&emuThreadMutex);
    }
}

JNIEXPORT void JNICALL
Java_me_magnum_melonds_MelonEmulator_drawWhilePaused(JNIEnv* env, jobject thiz, jint frames)
{
    if (!started) return;
    pthread_mutex_lock(&emuThreadMutex);
    if (!stop && paused) {
        framesWhilePaused = frames;
        // The thread counts as running from here on, so that a state waits for these frames.
        isThreadReallyPaused = false;
        pthread_cond_broadcast(&emuThreadCond);
    }
    pthread_mutex_unlock(&emuThreadMutex);
}

JNIEXPORT jboolean JNICALL
Java_me_magnum_melonds_MelonEmulator_saveStateInternal(JNIEnv* env, jobject thiz, jstring path)
{
    const std::string file = toString(env, path);
    awaitPause();
    std::lock_guard<std::mutex> lock(frameMutex);
    if (MelonDSAndroid::instance == nullptr) return false;
    // A state always holds the game's own numbers, so it also loads with widescreen off.
    Twinleaf::Widescreen::Originals originals;
    return MelonDSAndroid::saveState(file.c_str());
}

JNIEXPORT jboolean JNICALL
Java_me_magnum_melonds_MelonEmulator_loadStateInternal(JNIEnv* env, jobject thiz, jstring path)
{
    const std::string file = toString(env, path);
    awaitPause();
    return loadState(file);
}

/// The core writes a save file two seconds after the game has saved. This writes it now.
JNIEXPORT void JNICALL
Java_me_magnum_melonds_MelonEmulator_writeSaveFiles(JNIEnv* env, jobject thiz)
{
    awaitPause();
    std::lock_guard<std::mutex> lock(frameMutex);
    if (MelonDSAndroid::instance == nullptr) return;
    for (SaveManager* file : saveFilesOf(*MelonDSAndroid::instance)) {
        if (file == nullptr || file->GetPath().empty()) continue;
        file->CheckFlush();
        file->FlushSecondaryBuffer();
    }
}

/// Compares a state with the game that is loaded and has not started yet. See StateFit.h for the results.
JNIEXPORT jint JNICALL
Java_me_magnum_melonds_MelonEmulator_compareStateInternal(JNIEnv* env, jobject thiz, jstring path)
{
    std::vector<u8> state;
    if (auto file = melonDS::Platform::OpenFile(toString(env, path), melonDS::Platform::FileMode::Read)) {
        state.resize(melonDS::Platform::FileLength(file));
        if (!state.empty() && melonDS::Platform::FileRead(state.data(), state.size(), 1, file) == 0) state.clear();
        melonDS::Platform::CloseFile(file);
    }

    std::lock_guard<std::mutex> lock(frameMutex);
    melonDS::Savestate game;
    if (state.empty() || MelonDSAndroid::instance == nullptr || !MelonDSAndroid::instance->saveState(&game) || game.Error)
        return Twinleaf::StateFit::None;
    return Twinleaf::StateFit::Compare(state.data(), state.size(), static_cast<const u8*>(game.Buffer()), game.Length());
}

JNIEXPORT jboolean JNICALL
Java_me_magnum_melonds_MelonEmulator_loadRewindState(JNIEnv* env, jobject thiz, jobject rewindSaveState) {
    bool result = true;

    pthread_mutex_lock(&emuThreadMutex);
    if (!stop) {
        bool wasPaused = paused;
        if (paused) {
            pthread_mutex_unlock(&emuThreadMutex);
        } else {
            pthread_mutex_unlock(&emuThreadMutex);
            Java_me_magnum_melonds_MelonEmulator_pauseEmulation(env, thiz);
        }

        jclass rewindSaveStateClass = env->FindClass("me/magnum/melonds/ui/emulator/rewind/model/RewindSaveState");
        jfieldID bufferField = env->GetFieldID(rewindSaveStateClass, "buffer", "Ljava/nio/ByteBuffer;");
        jfieldID bufferContentSizeField = env->GetFieldID(rewindSaveStateClass, "bufferContentSize", "J");
        jfieldID screenshotBufferField = env->GetFieldID(rewindSaveStateClass, "screenshotBuffer", "Ljava/nio/ByteBuffer;");
        jfieldID frameField = env->GetFieldID(rewindSaveStateClass, "frame", "I");
        jobject buffer = env->GetObjectField(rewindSaveState, bufferField);
        jlong bufferContentSize = env->GetLongField(rewindSaveState, bufferContentSizeField);
        jobject screenshotBuffer = env->GetObjectField(rewindSaveState, screenshotBufferField);
        jint frame = (int) env->GetIntField(rewindSaveState, frameField);

        // Make sure that the thread is really paused to avoid data corruption
        while (!isThreadReallyPaused);

        melonDS::RewindSaveState state = melonDS::RewindSaveState {
            .buffer = (u8*) env->GetDirectBufferAddress(buffer),
            .bufferSize = (u32) env->GetDirectBufferCapacity(buffer),
            .bufferContentSize = (u32) bufferContentSize,
            .screenshot = (u8*) env->GetDirectBufferAddress(screenshotBuffer),
            .screenshotSize = (u32) env->GetDirectBufferCapacity(screenshotBuffer),
            .frame = frame
        };

        {
            std::lock_guard<std::mutex> lock(frameMutex);
            result = MelonDSAndroid::loadRewindState(state);
            Twinleaf::Widescreen::MemoryReplaced();
            Twinleaf::WideView::MemoryReplaced();
        }

        // Resume emulation if it was running
        if (!wasPaused) {
            Java_me_magnum_melonds_MelonEmulator_resumeEmulation(env, thiz);
        }
    } else {
        // If the emulation is stopping, just ignore it
        pthread_mutex_unlock(&emuThreadMutex);
    }

    return result;
}

JNIEXPORT jobject JNICALL
Java_me_magnum_melonds_MelonEmulator_getRewindWindow(JNIEnv* env, jobject thiz) {
    auto currentRewindWindow = MelonDSAndroid::getRewindWindow();

    jclass rewindSaveStateClass = env->FindClass("me/magnum/melonds/ui/emulator/rewind/model/RewindSaveState");
    jmethodID rewindSaveStateConstructor = env->GetMethodID(rewindSaveStateClass, "<init>", "(Ljava/nio/ByteBuffer;JLjava/nio/ByteBuffer;I)V");

    jclass listClass = env->FindClass("java/util/ArrayList");
    jmethodID listConstructor = env->GetMethodID(listClass, "<init>", "()V");
    jmethodID listAddMethod = env->GetMethodID(listClass, "add", "(ILjava/lang/Object;)V");
    jobject rewindStateList = env->NewObject(listClass, listConstructor);

    int index = 0;
    for (auto state : currentRewindWindow.rewindStates) {
        jobject stateBuffer = env->NewDirectByteBuffer(state.buffer, state.bufferSize);
        jobject stateScreenshot = env->NewDirectByteBuffer(state.screenshot, state.screenshotSize);
        jobject rewindSaveState = env->NewObject(rewindSaveStateClass, rewindSaveStateConstructor, stateBuffer, (jlong) state.bufferContentSize, stateScreenshot, state.frame);
        env->CallVoidMethod(rewindStateList, listAddMethod, index++, rewindSaveState);
    }

    jclass rewindWindowClass = env->FindClass("me/magnum/melonds/ui/emulator/rewind/model/RewindWindow");
    jmethodID rewindWindowConstructor = env->GetMethodID(rewindWindowClass, "<init>", "(ILjava/util/ArrayList;)V");
    jobject rewindWindow = env->NewObject(rewindWindowClass, rewindWindowConstructor, currentRewindWindow.currentFrame, rewindStateList);
    return rewindWindow;
}

JNIEXPORT void JNICALL
Java_me_magnum_melonds_MelonEmulator_stopEmulation(JNIEnv* env, jobject thiz)
{
    std::lock_guard<std::mutex> life(lifeMutex);
    if (started)
    {
        pthread_mutex_lock(&emuThreadMutex);
        stop = true;
        paused = false;
        started = false;
        pthread_cond_broadcast(&emuThreadCond);
        pthread_mutex_unlock(&emuThreadMutex);

        pthread_join(emuThread, NULL);
    }

    {
        // A state may still be on the way to its file, and a picture on the way to the panels.
        std::lock_guard<std::mutex> lock(frameMutex);
        std::lock_guard<std::mutex> turn(presentGate);
        std::lock_guard<std::mutex> picture(presentMutex);
        MelonDSAndroid::cleanup();
    }

    env->DeleteGlobalRef(globalCameraManager);

    globalCameraManager = nullptr;

    delete androidCameraHandler;
}

JNIEXPORT void JNICALL
Java_me_magnum_melonds_MelonEmulator_onScreenTouch(JNIEnv* env, jobject thiz, jint x, jint y)
{
    MelonDSAndroid::touchScreen(x, y);
}

JNIEXPORT void JNICALL
Java_me_magnum_melonds_MelonEmulator_onScreenRelease(JNIEnv* env, jobject thiz)
{
    MelonDSAndroid::releaseScreen();
}

JNIEXPORT void JNICALL
Java_me_magnum_melonds_MelonEmulator_onKeyPress(JNIEnv* env, jobject thiz, jint key)
{
    MelonDSAndroid::pressKey(key);
}

JNIEXPORT void JNICALL
Java_me_magnum_melonds_MelonEmulator_onKeyRelease(JNIEnv* env, jobject thiz, jint key)
{
    MelonDSAndroid::releaseKey(key);
}

JNIEXPORT jboolean JNICALL
Java_me_magnum_melonds_MelonEmulator_takeScreenshot(JNIEnv* env, jobject thiz)
{
    return MelonDSAndroid::takeScreenshot();
}

JNIEXPORT void JNICALL
Java_me_magnum_melonds_MelonEmulator_setFastForwardEnabled(JNIEnv* env, jobject thiz, jboolean enabled)
{
    isFastForwardEnabled = enabled;
    if (enabled) {
        limitFps = fastForwardSpeedMultiplier > 0;
        targetFps = int(60 * fastForwardSpeedMultiplier);
    } else {
        limitFps = true;
        targetFps = 60;
    }

    if (performanceHintSession != nullptr) {
        if (enabled) {
            if (fastForwardSpeedMultiplier > 0) {
                auto frameDurationNs = static_cast<int64_t>(FRAME_DURATION_60FPS_NS / fastForwardSpeedMultiplier);
                performanceHintSession->updateTargetWorkDuration(frameDurationNs);
            } else {
                performanceHintSession->updateTargetWorkDuration(FRAME_DURATION_1000FPS_NS);
            }
        } else {
            performanceHintSession->updateTargetWorkDuration(FRAME_DURATION_60FPS_NS);
        }
    }
}

JNIEXPORT void JNICALL
Java_me_magnum_melonds_MelonEmulator_setMicrophoneEnabled(JNIEnv* env, jobject thiz, jboolean enabled)
{
    if (enabled)
        MelonDSAndroid::userEnableMic();
    else
        MelonDSAndroid::userDisableMic();
}

JNIEXPORT void JNICALL
Java_me_magnum_melonds_MelonEmulator_updateEmulatorConfiguration(JNIEnv* env, jobject thiz, jobject emulatorConfiguration)
{
    MelonDSAndroid::EmulatorConfiguration newConfiguration = MelonDSAndroidConfiguration::buildEmulatorConfiguration(env, emulatorConfiguration);

    fastForwardSpeedMultiplier = newConfiguration.fastForwardSpeedMultiplier;

    queueConfiguration(std::make_unique<MelonDSAndroid::EmulatorConfiguration>(std::move(newConfiguration)));

    if (isFastForwardEnabled) {
        limitFps = fastForwardSpeedMultiplier > 0;
        targetFps = int(60 * fastForwardSpeedMultiplier);

        if (performanceHintSession != nullptr) {
            if (fastForwardSpeedMultiplier > 0) {
                auto frameDurationNs = static_cast<int64_t>(FRAME_DURATION_60FPS_NS / fastForwardSpeedMultiplier);
                performanceHintSession->updateTargetWorkDuration(frameDurationNs);
            } else {
                performanceHintSession->updateTargetWorkDuration(FRAME_DURATION_1000FPS_NS);
            }
        }
    }
}
}

MelonDSAndroid::RomGbaSlotConfig* buildGbaSlotConfig(GbaSlotType slotType, const char* romPath, const char* savePath)
{
    if (slotType == GbaSlotType::GBA_ROM && romPath != nullptr)
    {
        MelonDSAndroid::RomGbaSlotConfigGbaRom* gbaSlotConfigGbaRom = new MelonDSAndroid::RomGbaSlotConfigGbaRom {
            .romPath = std::string(romPath),
            .savePath = savePath ? std::string(savePath) : "",
        };
        return (MelonDSAndroid::RomGbaSlotConfig*) gbaSlotConfigGbaRom;
    }
    else if (slotType == GbaSlotType::RUMBLE_PAK)
    {
        return (MelonDSAndroid::RomGbaSlotConfig*) new MelonDSAndroid::RomGbaSlotRumblePak;
    }
    else if (slotType == GbaSlotType::MEMORY_EXPANSION)
    {
        return (MelonDSAndroid::RomGbaSlotConfig*) new MelonDSAndroid::RomGbaSlotConfigMemoryExpansion;
    }
    else
    {
        return (MelonDSAndroid::RomGbaSlotConfig*) new MelonDSAndroid::RomGbaSlotConfigNone;
    }
}

double getCurrentMillis() {
    timespec now;
    clock_gettime(CLOCK_MONOTONIC, &now);
    return (now.tv_sec * 1000.0) + now.tv_nsec / 1000000.0;
}

void* emulate(void* argument)
{
    double startTick = getCurrentMillis();
    double lastTick = startTick;
    double lastMeasureFpsTick = startTick;
    double frameLimitError = 0.0;

    MelonDSAndroid::start();
    {
        std::lock_guard<std::mutex> lock(soundMutex);
        if (paused) MelonDSAndroid::pause();
    }
    {
        const std::unique_ptr<Start> start(static_cast<Start*>(argument));
        start->loaded.set_value(start->state.empty() || loadState(start->state));
    }

    auto manager = PerformanceHintManagerFactory::create(jniEnvHandler);
    performanceHintSession = new ThreadSafePerformanceHintSession(std::move(manager));
    if (performanceHintSession != nullptr) {
        performanceHintSession->createSession(gettid(), FRAME_DURATION_60FPS_NS);
    }

    for (;;)
    {
        pthread_mutex_lock(&emuThreadMutex);
        if (!paused) {
            framesWhilePaused = 0;
        } else if (framesWhilePaused == 0) {
            playBreaks++;
            isThreadReallyPaused = true;
            while (paused && !stop && framesWhilePaused == 0)
                pthread_cond_wait(&emuThreadCond, &emuThreadMutex);

            frameLimitError = 0;
            lastTick = getCurrentMillis();
            isThreadReallyPaused = false;
            playBreaks++;
        }
        if (framesWhilePaused > 0) framesWhilePaused--;

        if (stop) {
            pthread_mutex_unlock(&emuThreadMutex);
            break;
        }

        pthread_mutex_unlock(&emuThreadMutex);

        auto frameStart = std::chrono::steady_clock::now();

        u32 nLines;
        {
            std::lock_guard<std::mutex> lock(frameMutex);
            applyPendingCodes();
            applyPendingConfiguration();
            nLines = MelonDSAndroid::loop();
        }

        auto frameDuration = std::chrono::steady_clock::now() - frameStart;
        if (performanceHintSession != nullptr)
            performanceHintSession->reportActualWorkDuration(std::chrono::nanoseconds(frameDuration).count());

        double currentTick = getCurrentMillis();
        double delay = currentTick - lastTick;

        // All times are in ms
        double frameTimeStep = (double) nLines / ((float) targetFps * 263.0) * 1000.0;
        if (frameTimeStep < 1)
            frameTimeStep = 1;

        if (limitFps)
        {
            frameLimitError += frameTimeStep - delay;
            if (frameLimitError < -frameTimeStep)
                frameLimitError = -frameTimeStep;
            if (frameLimitError > frameTimeStep)
                frameLimitError = frameTimeStep;

            if (round(frameLimitError) > 0.0)
            {
                timespec sleepTime = {
                    .tv_sec = 0,
                    .tv_nsec = (long) (frameLimitError * 1000000),
                };
                clock_nanosleep(CLOCK_MONOTONIC, 0, &sleepTime, nullptr);
                double timeAfterSleep = getCurrentMillis();
                frameLimitError -= timeAfterSleep - currentTick;
                currentTick = timeAfterSleep;
            }

            lastTick = currentTick;
        } else {
            frameLimitError = 0;
            lastTick = getCurrentMillis();
        }

        if (paused || isFastForwardEnabled) playBreaks++;
        else playedFrames++;

        observedFrames++;
        if (observedFrames >= 30) {
            fps = (observedFrames * 1000.0) / (lastTick - lastMeasureFpsTick);
            lastMeasureFpsTick = lastTick;
            observedFrames = 0;
        }
    }

    if (performanceHintSession != nullptr) {
        performanceHintSession->destroySession();

        delete performanceHintSession;
        performanceHintSession = nullptr;
    }

    MelonDSAndroid::stop();
    pthread_exit(NULL);
}